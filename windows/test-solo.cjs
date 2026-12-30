// Local-only WebSocket fixture. No API keys, account or playback required.
const http=require('node:http'),fs=require('node:fs'),crypto=require('node:crypto')
const {spawn}=require('node:child_process')
const path=require('node:path')
const server=http.createServer()
const commands=[]
const base=path.join(__dirname,'test-output','mock-solo')
const send=(s,obj)=>{
 const payload=Buffer.from(JSON.stringify(obj))
 if(payload.length>=126)throw Error('Oversized response')
 s.write(Buffer.concat([Buffer.from([129,payload.length]),payload]))
}
server.on('upgrade',(req,s)=>{
 const accept=crypto.createHash('sha1').update(req.headers['sec-websocket-key']+'258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64')
 s.write('HTTP/1.1 101 Switching Protocols\r\nConnection: Upgrade\r\nUpgrade: websocket\r\nSec-WebSocket-Accept: '+accept+'\r\n\r\n')
 send(s,{type:'auth_state',device_name:'Spotiblood PC',is_active:false,logged_in:true})
 send(s,{type:'playback_state',status:'paused',is_active:true,position:{position_ms:4300}})
 let buf=Buffer.alloc(0)
 s.on('error',()=>{})
 s.on('data',chunk=>{
  buf=Buffer.concat([buf,chunk])
  while(buf.length>=6){
   if((buf[0]&15)===8){s.end(Buffer.from([136,0]));return}
   const n=buf[1]&127
   if(n>=126||!(buf[1]&128))throw Error('Unexpected frame type')
   if(buf.length<6+n)return
   const payload=buf.subarray(6,6+n)
   for(let i=0;i<n;i++)payload[i]^=buf[2+i%4]
   const req=JSON.parse(payload)
   commands.push(req)
   send(s,{type:'command_result',command:req.command})
   buf=buf.subarray(6+n)
  }
 })
})
server.listen(0,'127.0.0.1',()=>{
 fs.mkdirSync(base,{recursive:true})
 fs.writeFileSync(path.join(base,'ws.port'),String(server.address().port))
 const proc=spawn(path.join(__dirname,'../out/Spotiblood.exe'),['--test-solo'],{cwd:__dirname,windowsHide:true,timeout:12000})
 proc.on('exit',code=>{
  server.close()
  const ok=commands.map(c=>c.command).join(',')==='activate,play,pause,seek,set_volume,set_repeat_track,set_repeat_context'&&commands[1].uri==='spotify:track:test'&&commands[3].position_ms===45000&&commands[4].volume===47&&commands[6].enabled
  console.log('Soloist local control fixture',code,commands)
  process.exitCode=code===0&&ok?0:1
 })
})

