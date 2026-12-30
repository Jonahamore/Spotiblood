// Run the embedded playback bridge against a fake SDK without network or audio.
const assert = require('node:assert/strict');
const vm = require('node:vm');
const fs = require('node:fs');
const path = require('node:path');
const source = fs.readFileSync(path.join(__dirname, 'playback.html'), 'utf8').split('<script>')[1].split('</script>')[0];
const events = [], calls = [], listeners = {}, button = {hidden:true};
let commands = [], volume = 60, failuresLeft=0;
const state = {paused:false,loading:true,position:0,duration:31000,track_window:{current_track:{id:'test-track'}}};
class Player {
  addListener(name,fn){ listeners[name]=fn }
  connect(){ listeners.ready({device_id:'sdk-test-device'}); return Promise.resolve(true) }
  getCurrentState(){ return Promise.resolve(state) }
  async setVolume(v){ calls.push(['volume',v]) }
  async activateElement(){ calls.push('activate') }
  async pause(){ calls.push('pause'); state.paused=true }
  async resume(){ calls.push('resume'); state.paused=false }
  async nextTrack(){ calls.push('next') }
  async previousTrack(){ calls.push('previous') }
  async seek(ms){ calls.push(['seek',ms]); state.position=ms }
}
const context=vm.createContext({
  location:{hash:'#test'}, history:{replaceState(){}}, Spotify:{Player},
  document:{getElementById:k=>k==='start'?button:{},createElement:()=>({}),head:{appendChild(){}}},
  window:{addEventListener(){}}, setTimeout(){},clearTimeout(){},
  async fetch(url,options){
    assert.equal(options.headers['X-Spotiblood'],url==='/init'?'test':'session');
    if (url==='/init')return {ok:true,text:()=>JSON.stringify({session:'session',volume})};
    if (url==='/sync' && failuresLeft>0){failuresLeft--;throw Error('temporary disconnect')}
    if (url==='/sync')return {ok:true,text:()=>JSON.stringify({volume,commands:commands.splice(0)})};
    events.push(url);
    return {ok:true,text:()=>'ok'};
  }
});
vm.runInContext(source,context);
(async()=>{
  await context.window.onSpotifyWebPlaybackSDKReady();
  await context.sync();
  assert(events.includes('/ready/sdk-test-device'));
  listeners.player_state_changed(state);
  assert(events.includes('/state/test-track/2/0/31000'));
  failuresLeft=3;
  for(let i=0;i<3;i++)await context.sync();
  assert(!events.includes('/offline'));
  state.loading=false;
  commands.push('pause','seek?position_ms=1777','resume','next','previous');
  volume=41;
  await context.sync();
  assert(events.includes('/state/test-track/0/1777/31000'));
  assert(events.includes('/state/test-track/1/1777/31000'));
  assert.deepEqual(calls.slice(-6),[['volume',0.41],'pause',['seek',1777],'resume','next','previous']);
  listeners.autoplay_failed();
  assert.equal(button.hidden,false);
  await button.onclick();
  assert.deepEqual(calls.slice(-2),['activate','resume']);
  assert.equal(button.hidden,true);
  assert(events.includes('/activated'));
  console.log('PASS browser SDK controls, position, volume and activation');
})().catch(e=>{console.error(e);process.exitCode=1});
