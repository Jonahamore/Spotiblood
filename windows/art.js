// Original record sleeve designs. Run once with Node 22+ to regenerate resources.
const fs=require('fs'),z=require('zlib')
function u(x){let b=Buffer.alloc(4);b.writeUInt32BE(x>>>0);return b}
function chunk(name,data){let b=Buffer.concat([Buffer.from(name),data]);return Buffer.concat([u(data.length),b,u(z.crc32(b))])}
const {sin,cos,atan2,hypot,abs,pow,sqrt,max,min,floor,exp,PI}=Math
let seed=37;function noise(){seed=(Math.imul(1664525,seed)+1013904223)>>>0;return seed/4294967296-.5}
function clamp(t){return min(1,max(0,t))}
function mix(a,b,t){t=clamp(t);return a.map((v,i)=>v+(b[i]-v)*t)}
let dark=[15,7,10],white=[255,242,238],red=[247,28,57]
function png(name,w,h,fn,aa=2){
 let a=Buffer.alloc(h*(4*w+1)),p=0
 for(let y=0;y<h;y++){p++;for(let x=0;x<w;x++){
 let rgb=[0,0,0,0]
 for(let i=0;i<aa;i++)for(let j=0;j<aa;j++){
 let c=fn((x+(i+.5)/aa)/w,(y+(j+.5)/aa)/h)
 for(let k=0;k<4;k++)rgb[k]+=(c[k]??255)/(aa*aa)
 }
 for(let k=0;k<4;k++)a[p++]=min(255,max(0,Math.round(rgb[k])))
 }}
 let file=Buffer.concat([Buffer.from('89504e470d0a1a0a','hex'),chunk('IHDR',Buffer.concat([u(w),u(h),Buffer.from([8,6,0,0,0])])),chunk('IDAT',z.deflateSync(a,{level:9})),chunk('IEND',Buffer.alloc(0))])
 fs.writeFileSync(name+'.png',file);return file
}
function grain(c,amp){let d=noise()*amp;return c.map(v=>v+d)}
function mark(x,y,s){x=abs(x/s);y=abs(y/s);let u=Math.round(x*3)
return u<=2 && hypot(x-u/3,max(0,y-[.65,.43,.18][u]))<.101}
let ico=png('icon',128,128,(x,y)=>{
let X=abs(x-.5),Y=y-.598
if((Y<-.244?X>.782*(y-.015):hypot(X,Y)>.391))return [0,0,0,0]
return mark(X,Y,.36)?[255,247,240]:mix([255,52,68],[201,0,31],y*y+.12*x)
},4)
fs.writeFileSync("app.ico",Buffer.concat([Buffer.from("0000010001008080000001002000","hex"),Buffer.from(u(ico.length)).reverse(),Buffer.from("16000000","hex"),ico]))
function disc(x,y){
 let r=hypot(x,y),a=atan2(y,x)
 if(r>.99)return r>.996?dark:[255,79,94]
 if(r<.023)return [10,12,10]
 if(r<.032)return [255,220,222]
 if(r<.348){
 let X=.91*x-.414*y,Y=.414*x+.91*y
 if(abs(r-.323)<.003||abs(r-.109)<.002||mark(X,Y+.21,.092))return dark
 if(abs(X)<.115&&Y>.158&&Y<.222&&((Y-.158)%.016<.006)&&abs(X)<(.115-.81*(Y-.158)))return dark
 if(abs(Y)<.028&&X<-.14&&X>-.27&&((X+.27)%.012<.004))return dark
 if(X>.16&&X<.26&&abs(Y)<.022&&((Y+.022)%.016<.007))return dark
 return grain([255,207,206],21)
 }
 let f=pow(abs(cos(a+1.03)),19)*46+pow(abs(cos(a-.53)),10)*15+pow(abs(cos(a+1.5)),48)*22
 let g=sin(660*r+1.3*sin(56*r)+.2*sin(a))*7+sin(1150*r)*3+4*sin(r*54)
 let v=(r<.40||r>.959||((r-.4)%.126)<.008)? 7+f*.45:15+f*(1+g*.035)+g
 let core=sin(a*3+sin(18*r+a*4)*.21+sin(11*a+r)*.08),glow=.5+.5*sin(3*a+.9)
 let m=sin(3*a+2*r+sin(5*a+12*r+sin(a*6-11*r)))*.5+.5
 let b=clamp(.14+.74*glow+.17*core+.18*m+.10*sin(r*8+a*4))
 let edge=clamp((r-.962)*44)+.48*clamp((.398-r)*20)
 let base=mix([19,1,5],[191,0,21],b)
 let shine=pow(abs(cos(a+.9)),55)*.7+pow(abs(cos(a-1.1)),39)*.39
 base=mix(base,[255,14,33],edge)
 return grain([base[0]+v*1.25-8+g*2+shine*46,base[1]+.42*v+shine*64,base[2]+v*.55+shine*52],12)
}
png('banner',1440,432,(u,v)=>{
 let x=(u-.743)*3.333,y=v-.51,r=hypot(x,y)
 let z=x-.37*v+.24*sin(x*2.5+y*4.6+.6*sin(x*5-v*3))+.055*sin(x*6+y*9)
 let h=.5+.5*sin(z*8.1+1.3*sin(z*3+v*4)+.33*sin(z*17-3*v))
 let c=mix([27,0,8],[179,4,27],h*h*.89+.11)
 c=mix(c,[255,35,57],pow(h,10)*.86)
 c=mix(c,[255,96,102],.43*pow(h,90))
 for(let i=0;i<3;i++)if(abs(hypot(x+.036,y-.03)-.855-i*.047)<.002)c=mix(c,[255,106,118],.52)
 if(r<.762)c=disc(x/.762,y/.762)
 else c=mix(c,[7,0,1],.65*exp(-max(0,hypot(x-.024,y-.06)-.75)*20))
 return grain(mix([42+u*63+23*v,6+u*4,13+u*13],c,.11+.89*clamp((u-.336)*5.2)),u<.4?6:12)
},2)
for(let k=0;k<5;k++)png('art'+k,320,320,(u,v)=>{
 let x=u-.5,y=v-.5,r=hypot(x,y),a=atan2(y,x),c
 if(k===0){
 c=mix([101,0,23],[255,37,61],.28*u+.42*v+.45*(.5+.5*sin(10*x+5*sin(2*y)+2*u*u)))
 let X=x*3.9,Y=-y*3.9+.05
 if((X*X+Y*Y-1)**3-X*X*Y**3<0)c=white
 }else if(k===1){
 c=mix([31,8,17],[136,0,30],v+.3*u)
 let X=x*.96-y*.28,Y=x*.28+y*.96
 if(hypot(X,Y+.095)<.329)c=disc(X/.329,(Y+.095)/.329)
 if(abs(X)<.365&&Y<.272&&Y>-.032-.082*clamp((-X-.021)*16))c=[255,194,192]
 if(abs(X)<.365&&Y<.272&&Y>-.028)c=mix([255,105,113],[220,16,46],Y*3)
 if(abs(X)<.1&&abs(Y-.114)<.014)c=dark
 }else if(k===2){
 c=mix([254,74,88],[255,191,186],u*.4+v*.6)
 for(let i=0;i<7;i++)if(abs(hypot(x-.1+i*.057,y+.12-i*.059)-.283)<.014)c=[147,0,25]
 let X=x-.1,Y=y+.12
 if(hypot(X,Y)<.292)c=dark
 if(hypot(X,Y)<.025||abs(X)<.014&&Y<0&&Y>-.196||abs(Y-X*.59)<.018&&X>0&&X<.139)c=[255,182,177]
 }else if(k===3){
 c=mix([74,2,20],[174,4,32],u+v*.37)
 let X=.906*x+.423*y,Y=-.423*x+.906*y
 for(let i=0;i<5;i++){let z=Y+.30-i*.132
 if(abs(X)<.332&&z>0&&z<.116)c=mix([157,0,26],[255,85,110],z*8.4)
 if(abs(X)<.332&&abs(z)<.015)c=[255,195,188]}
 if(hypot(x-.213,y-.18)<.208)c=dark
 if(x>.155&&x<.337&&abs(y-.18)<(.337-x)*.64)c=white
 }else{
 c=mix([254,53,56],[180,0,23],v)
 let i=Math.round(x/.096)
 if(abs(i)<5&&hypot(x-i*.096,max(0,abs(y)-[.07,.16,.31,.23,.12,.29,.36,.185,.08][i+4]))<.034)c=[32,2,9]
 }
 return grain(c,18)
},3)
