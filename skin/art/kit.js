// watercolour night-sky kit matched to the Daydream logo
const NAVY='#0e1838', CREAM='#fff1da', INK='#16204a';
const PAL={rose:['#f7b6c8','#fbd3cf','#d9b4ea','#fff0dc'],sky:['#a9d3f2','#c6e9ea','#c3b8f0','#eef6ff'],mint:['#b0e6cf','#dff2c4','#a9d8ee','#fbf6d6'],
 lilac:['#c9b3f1','#e6c4ee','#a9c0f4','#f6e9ff'],gold:['#ffe0a3','#ffc9a8','#f9b7c1','#fff6da'],peach:['#ffc7a6','#ffb3b8','#ffe2b5','#fff3e2']};
function rng(s){return()=>{s=(s*1664525+1013904223)>>>0;return s/4294967296}}
function wash(c,x,y,w,h,pal,seed){const r=rng(seed);c.fillStyle=pal[0];c.fillRect(x,y,w,h);
 for(let i=0;i<16;i++){const R=(0.25+r()*0.45)*Math.min(Math.max(w,h),320),X=x+r()*w,Y=y+r()*h,g=c.createRadialGradient(X,Y,R*.1,X,Y,R),k=pal[(i%4)];
  g.addColorStop(0,k+'dd');g.addColorStop(.75,k+'77');g.addColorStop(1,k+'00');c.fillStyle=g;c.fillRect(x,y,w,h)}
 // paper grain and pigment edges
 for(let i=0;i<w*h/55;i++){c.fillStyle=r()>.5?'rgba(255,255,255,.13)':'rgba(120,90,170,.07)';const s=1+r()*2.2;c.fillRect(x+r()*w,y+r()*h,s,s)}}
function star(c,x,y,R,col=CREAM,a=1){c.save();c.globalAlpha=a;c.fillStyle=col;c.shadowColor='#ffe6b0';c.shadowBlur=R*.9;c.beginPath();
 for(let i=0;i<4;i++){const t=i*Math.PI/2;c[i?'lineTo':'moveTo'](x+Math.sin(t)*R,y-Math.cos(t)*R);const u=t+Math.PI/2;c.quadraticCurveTo(x+Math.sin(t+.785)*R*.12,y-Math.cos(t+.785)*R*.12,x+Math.sin(u)*R,y-Math.cos(u)*R)}c.fill();c.restore()}
function cloudPath(w,h,seed){const r=rng(seed),p=new Path2D(),b=h*.80;const n=Math.max(4,Math.round(w/(h*.42)));
 p.roundRect(h*.10,h*.42,w-h*.2,h*.5,h*.24);
 for(let i=0;i<n;i++){const t=(i+.5)/n,e=Math.sin(Math.PI*t),R=h*(.17+.13*e+.07*r()),x=h*.22+t*(w-h*.44),y=Math.max(R+6,h*.50-e*h*.16-r()*h*.03);const q=new Path2D();q.arc(x,y,R,0,7);p.addPath(q)}
 return p}
function cloud(c,x,y,w,h,pal,seed,o={}){const W=Math.ceil(w),H=Math.ceil(h);const k=document.createElement('canvas');k.width=W;k.height=H;const d=k.getContext('2d');
 const p=cloudPath(w,h,seed);d.lineJoin='round';d.strokeStyle=o.line||'#fff3df';d.lineWidth=7;d.stroke(p);d.globalCompositeOperation='source-over';
 const m=document.createElement('canvas');m.width=W;m.height=H;const e=m.getContext('2d');e.fill(p);e.globalCompositeOperation='source-in';
 const t=document.createElement('canvas');t.width=W;t.height=H;wash(t.getContext('2d'),0,0,W,H,pal,seed+9);
 const g=t.getContext('2d').createLinearGradient(0,0,0,H);g.addColorStop(0,'rgba(255,255,255,.28)');g.addColorStop(.6,'rgba(255,255,255,0)');g.addColorStop(1,'rgba(120,100,190,.25)');const tc=t.getContext('2d');tc.fillStyle=g;tc.fillRect(0,0,W,H);
 e.drawImage(t,0,0);d.drawImage(m,0,0);
 c.save();c.globalAlpha=o.a??1;c.shadowColor=o.glow||'rgba(190,170,255,.45)';c.shadowBlur=o.blur??22;c.drawImage(k,x,y);c.restore()}
function moon(c,x,y,R,phase,pal,seed,on,glow=20){ // phase 0..1 lit fraction
 c.save();c.beginPath();c.arc(x,y,R,0,7);c.fillStyle='#1b2752';if(on){c.shadowColor=pal[0];c.shadowBlur=glow}c.fill();c.shadowBlur=0;
 c.beginPath();c.arc(x,y,R,-Math.PI/2,Math.PI/2);const k=1-2*phase;c.ellipse(x,y,Math.abs(k)*R,R,0,Math.PI/2,-Math.PI/2,k>0);c.closePath();c.save();c.clip();wash(c,x-R,y-R,2*R,2*R,pal,seed);
 c.fillStyle=on?'rgba(255,255,255,.12)':'rgba(14,24,56,.10)';c.fillRect(x-R,y-R,2*R,2*R);c.restore();
 c.strokeStyle=on?'#fff6e6':'rgba(255,241,218,.45)';c.lineWidth=on?6:2.5;c.beginPath();c.arc(x,y,R,0,7);c.stroke();c.restore()}
function sky(c,w,h,seed=7,low='#5b4a8c'){const g=c.createLinearGradient(0,0,0,h);g.addColorStop(0,'#0b1330');g.addColorStop(.55,'#1b2556');g.addColorStop(1,low);c.fillStyle=g;c.fillRect(0,0,w,h);
 const r=rng(seed);for(let i=0;i<w*h/7500;i++){c.fillStyle=`rgba(255,241,218,${.12+r()*.45})`;c.beginPath();c.arc(r()*w,r()*h*.85,.7+r()*1.5,0,7);c.fill()}
 for(let i=0;i<w/110;i++)star(c,r()*w,r()*h*.6,4+r()*6,CREAM,.25+r()*.35)}
function pill(c,x,y,w,h,on,pal,seed,rad=22){c.save();c.beginPath();c.roundRect(x,y,w,h,rad);
 if(on){c.shadowColor=pal[0]+'aa';c.shadowBlur=9;c.fillStyle=pal[0];c.fill();c.shadowBlur=0;c.save();c.clip();wash(c,x,y,w,h,pal,seed);c.restore();c.lineWidth=5;c.strokeStyle='#fff6e6';c.stroke()}
 else{c.fillStyle='rgba(13,21,52,.92)';c.fill();c.lineWidth=2.5;c.strokeStyle='rgba(255,241,218,.38)';c.stroke()}c.restore()}
const F={art:s=>`900 ${s}px Elsie`,b:s=>`700 ${s}px Tit`,s:s=>`600 ${s}px Tit`};
function T(c,t,x,y,f,col=CREAM,al='center'){c.font=f;c.fillStyle=col;c.textAlign=al;c.textBaseline='middle';c.fillText(t,x,y)}
function track(c,x,y,w,v,pal){c.save();c.lineCap='round';c.lineWidth=20;c.strokeStyle='#0a1230';c.beginPath();c.moveTo(x,y);c.lineTo(x+w,y);c.stroke();c.lineWidth=12;const X=x+w*v;if(v>0){c.strokeStyle=pal[0];c.beginPath();c.moveTo(x,y);c.lineTo(X,y);c.stroke()}c.restore();moon(c,X,y,23,1,PAL.gold,3,true)}
function vtrack(c,x,y,h,v,pal){c.save();c.lineCap='round';c.lineWidth=22;c.strokeStyle='#0a1230';c.beginPath();c.moveTo(x,y);c.lineTo(x,y+h);c.stroke();const Y=y+h*(1-v);c.lineWidth=13;c.strokeStyle=pal[0];c.beginPath();c.moveTo(x,y+h);c.lineTo(x,Y);c.stroke();c.restore();moon(c,x,Y,27,1,PAL.gold,3,true)}
