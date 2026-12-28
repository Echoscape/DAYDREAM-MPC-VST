// Every picture on Daydream's five pages. bg(): a page's background with its fixed words. put(): one picture placed on a
// page. The size and place of each picture go to layout.json, which build_skins.py turns into the MPC's touch controls.
const SOFT='#cfd5f5', LINE='#fff6e6';
const MOONS=[PAL.rose,PAL.peach,PAL.gold,PAL.mint,PAL.sky,PAL.lilac,PAL.rose,PAL.gold];
const STYLES=['Hyperpop','Slushwave','PluggnB','Future R&B','K-Pop','Future Bass','French Touch','Euphoric EDM','Lo-fi','Synthwave'];
const TILE=[PAL.rose,PAL.sky,PAL.lilac,PAL.gold,PAL.peach,PAL.mint,PAL.gold,PAL.sky,PAL.peach,PAL.lilac];
const PARTS=[['CHORDS',PAL.rose],['BASS',PAL.sky],['MELODY',PAL.gold],['ARP',PAL.mint],['DRUMS',PAL.lilac],['VOLUME',PAL.peach]];
const FRAMES=41, out=[];
function put(name,x,y,w,h,draw){out.push({name,x,y,w,h,draw})}
function strip(name,x,y,w,h,n,draw){out.push({name,x,y,w,h,frames:n,draw:c=>{for(let i=0;i<n;i++){c.save();c.translate(0,i*h);c.beginPath();c.rect(0,0,w,h);c.clip();draw(c,i,i/(n-1));c.restore()}}})}
const bg=(name,draw)=>put(name,0,0,1280,628,draw);
const dimmed=(c,x,y,w,h)=>{c.save();c.globalCompositeOperation='source-atop';c.fillStyle='rgba(255,255,255,.38)';c.fillRect(x,y,w,h);c.restore()};
// A cloud button: _off as it rests, _on while a finger is on it.
function cloudButton(name,x,y,w,h,pal,seed,text,size){const m=10;for(const on of[0,1])put(name+(on?'_on':'_off'),x-m,y-m,w+2*m,h+2*m,c=>{cloud(c,m,m,w,h,pal,seed,{blur:on?18:10,glow:on?'#fff6e6':undefined});if(on)dimmed(c,0,0,w+2*m,h+2*m);T(c,text,m+w/2,m+h*.62,F.b(size),INK)})}
// A choice button: lit pastel when chosen, dark with an outline when not.
function choice(name,x,y,w,h,text,size,pal,seed,rad=20){const m=8;for(const on of[0,1])put(name+(on?'_on':'_off'),x-m,y-m,w+2*m,h+2*m,c=>{pill(c,m,m,w,h,on,pal,seed,rad);T(c,text,m+w/2,m+h/2+1,F.b(size),on?INK:SOFT)})}

// ---- DREAM
bg('bg_dream',c=>{sky(c,1280,628,7,'#6a5398');T(c,'closest to your idea',44,392,F.s(27),SOFT,'left');T(c,'wildest',1236,392,F.s(27),SOFT,'right')});
put('dots',300,384,830,20,c=>{c.strokeStyle='rgba(255,241,218,.4)';c.lineWidth=2.5;c.setLineDash([.1,12]);c.lineCap='round';c.beginPath();c.moveTo(6,10);c.lineTo(824,10);c.stroke()});
strip('style_name',36,8,560,100,10,(c,i)=>T(c,STYLES[i],8,50,F.art(64),CREAM,'left'));
MOONS.forEach((p,i)=>{const w=178,h=246,cx=100+i*154.3,y=Math.round(118-Math.sin(Math.PI*i/7)*30);for(const on of[0,1])put(`moon${i+1}_${on?'on':'off'}`,Math.round(cx-w/2),y,w,h,c=>{const R=on?64:57;c.save();moon(c,w/2,90,R,.14+i*.123,p,20+i,on,24);c.restore();T(c,String(i+1),w/2,on?198:190,F.b(on?52:42),on?'#ffffff':'#dfe3fa')})});
cloudButton('new',30,418,418,196,PAL.rose,5,'NEW DREAMS',44);
for(let i=1;i<=8;i++)cloudButton('more'+i,470,436,340,176,PAL.sky,8,'MORE LIKE '+i,36);
cloudButton('save',832,446,200,164,PAL.gold,12,'SAVE',38);
cloudButton('save_all',1048,446,210,164,PAL.gold,21,'SAVE ALL',34);

// ---- STYLE
bg('bg_style',c=>{sky(c,1280,628,31,'#4b4384');[['WILD',PAL.rose],['BUSY',PAL.mint],['SWING',PAL.sky],['LOOSE',PAL.lilac]].forEach(([n],i)=>{const x=24+i*310;pill(c,x,414,302,194,false,PAL.rose,1,24);T(c,n,x+26,456,F.b(34),CREAM,'left')})});
STYLES.forEach((s,i)=>{const w=236,h=178,m=6,p=TILE[i];for(const on of[0,1])put(`style${i}_${on?'on':'off'}`,24+(i%5)*248-m,20+(i/5|0)*192-m,w+2*m,h+2*m,c=>{const x=m,y=m;c.save();c.beginPath();c.roundRect(x,y,w,h,24);c.clip();
  const g=c.createLinearGradient(0,y,0,y+h);g.addColorStop(0,'#141e48');g.addColorStop(1,p[2]);c.fillStyle=g;c.fillRect(x,y,w,h);moon(c,x+42+((i*83)%150),y+50,28,.2+((i*37)%75)/100,p,i+3,on);
  star(c,x+30+((i*83+95)%180),y+30,8,CREAM,.8);star(c,x+24+((i*83+140)%190),y+66,5,CREAM,.6);cloud(c,x-26,y+72,w+52,140,p,40+i,{blur:0});if(!on){c.fillStyle='rgba(14,24,56,.10)';c.fillRect(x,y,w,h)}c.restore();
  c.save();if(on){c.shadowColor=LINE;c.shadowBlur=6}c.beginPath();c.roundRect(x,y,w,h,24);c.lineWidth=on?7:2.5;c.strokeStyle=on?LINE:'rgba(255,241,218,.4)';c.stroke();c.restore();T(c,s,x+w/2,y+142,F.b(35),INK)})});
[PAL.rose,PAL.mint,PAL.sky,PAL.lilac].forEach((p,i)=>strip('feel'+i,24+i*310+10,500,282,96,FRAMES,(c,_,v)=>track(c,36,48,210,v,p)));

// ---- START
const ICON=[(c,x,y,on)=>{moon(c,x,y,44,.35,PAL.gold,4,true);star(c,x-16,y-6,14,CREAM)},
 (c,x,y)=>{for(let i=0;i<4;i++){c.fillStyle='#fffaf0';c.strokeStyle=INK;c.lineWidth=4;c.beginPath();c.roundRect(x-64+i*32,y-44,32,88,6);c.fill();c.stroke()}for(const i of[0,1,2]){c.fillStyle=INK;c.fillRect(x-41+i*32,y-44,18,50)}},
 (c,x,y)=>{c.fillStyle='#f7b6c8';c.strokeStyle=INK;c.lineWidth=5;c.beginPath();c.moveTo(x-58,y-16);c.lineTo(x-58,y+26);c.ellipse(x,y+26,58,20,0,Math.PI,0,true);c.lineTo(x+58,y-16);c.fill();c.stroke();c.fillStyle='#fffaf0';c.beginPath();c.ellipse(x,y-16,58,21,0,0,7);c.fill();c.stroke()},
 (c,x,y)=>{c.fillStyle='#fffaf0';c.strokeStyle=INK;c.lineWidth=5;c.beginPath();c.moveTo(x-38,y-46);c.lineTo(x+14,y-46);c.lineTo(x+38,y-22);c.lineTo(x+38,y+46);c.lineTo(x-38,y+46);c.closePath();c.fill();c.stroke();c.fillStyle='#a08ae0';[[-24,-8,26],[-6,10,30],[-24,26,20]].forEach(([a,b,w])=>c.fillRect(x+a,y+b,w,10))}];
bg('bg_start',c=>{sky(c,1280,628,58,'#4a4a8c');T(c,'Where should the dream start?',44,54,F.art(46),CREAM,'left');pill(c,24,390,612,216,false,PAL.rose,1,26);
 ['KEY','LENGTH IN BARS'].forEach((a,i)=>{pill(c,644+i*310,390,302,216,false,PAL.rose,1,26);T(c,a,795+i*310,428,F.b(32),SOFT)});T(c,'double-tap for a list',795,566,F.s(27),SOFT)});
[['THE STYLE','makes it all up',PAL.gold],['MY KEYS','play chords or a tune',PAL.rose],['MY DRUMS','play a beat',PAL.mint],['A MIDI FILE','from your drive',PAL.sky]].forEach(([a,b,p],i)=>{const m=8;for(const on of[0,1])put(`start${i}_${on?'on':'off'}`,24+i*310-m,100-m,302+2*m,268+2*m,c=>{pill(c,m,m,302,268,on,p,60+i,30);ICON[i](c,m+151,m+76,on);T(c,a,m+151,m+170,F.b(40),on?INK:CREAM);T(c,b,m+151,m+220,F.s(27),on?INK:SOFT)})});
const say=(name,lines)=>put(name,44,404,name=='say_file'?576:lines[0].length>30?576:340,name=='say_file'?50:lines.length*44+12,c=>lines.forEach((l,i)=>T(c,l,10,28+i*44,F.s(32),CREAM,'left')));
say('say_style',['Daydream makes up its own chords,','bass, melody and drums in the','style you picked. Nothing to do here.']);
say('say_keys',['Press play on the MPC,','then play your part.']);
say('say_drums',['Press play on the MPC,','then play your beat.']);
say('say_file',['Add your own in Daydream/MIDI In']);
say('say_dream',['These dreams grew out of one you','liked. Tap a card above to start','from something else.']);
cloudButton('over',378,440,244,158,PAL.rose,12,'START OVER',32);
choice('file_prev',52,524,250,64,'PREVIOUS',32,PAL.sky,81);choice('file_next',358,524,250,64,'NEXT',32,PAL.sky,82);
['AUTO','4','8','16'].forEach((t,i)=>choice('bars'+i,970+(i%2)*137,458+(i/2|0)*70,129,62,t,34,PAL.mint,84+i,18));

// ---- MIX
bg('bg_mix',c=>{sky(c,1280,628,77,'#544690');PARTS.forEach(([n,p],i)=>{const x=24+i*207;pill(c,x,18,197,592,false,p,1,26);T(c,n,x+98,56,F.b(38),p[0])})});
PARTS.forEach(([n,p],i)=>{const x=24+i*207,h=i<5?264:456;strip('level'+i,x+38,86,120,h,FRAMES,(c,_,v)=>vtrack(c,60,34,h-68,v,p));if(i<5)['CHANGE','KEEP','OFF'].forEach((t,j)=>choice(`part${i}_${j}`,x+16,396+j*68,165,60,t,32,p,90+j+i,18))});

// ---- SETUP
bg('bg_setup',c=>{sky(c,1280,628,91,'#443f80');[['PADS PICK DREAMS','Pads 1 to 8 choose, 9 makes new ones, 10 more like it'],['FIRST PAD','The note your pad 1 sends'],['PLAY SOUND','When Daydream is heard'],['MIDI OUT','Computers only. The MPC ignores it.']].forEach(([a,b],i)=>{const y=20+i*150;pill(c,24,y,1232,138,false,PAL.rose,1,26);T(c,a,56,y+48,F.b(38),CREAM,'left');T(c,b,56,y+96,F.s(27),SOFT,'left')})});
put('pad_note',1024-8,197-8,206+16,84+16,c=>pill(c,8,8,206,84,true,PAL.mint,73,22));
[['pads',0,['OFF','ON'],PAL.rose],['play',2,['WITH MPC','ALWAYS','NEVER'],PAL.sky],['midi',3,['OFF','ON'],PAL.lilac]].forEach(([k,row,o,p])=>o.forEach((t,j)=>choice(k+j,1230-(o.length-j)*216+10,47+row*150,206,84,t,33,p,70+row*3+j,22)));

async function names(){await Promise.all(['900 20px Elsie','600 20px Tit','700 20px Tit'].map(f=>document.fonts.load(f)));return out.map(({name,x,y,w,h,frames})=>({name,x,y,w,h,frames:frames||1}))}
function render(name){const o=out.find(o=>o.name==name),k=document.createElement('canvas');k.width=o.w;k.height=o.h*(o.frames||1);o.draw(k.getContext('2d'));return k.toDataURL('image/png').split(',')[1]}
