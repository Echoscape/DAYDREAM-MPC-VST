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

// ---- DREAM again: a star marks the dream a cable has moved to
MOONS.forEach((p,i)=>put('now'+(i+1),Math.round(100+i*154.3)+58-36,Math.round(118-Math.sin(Math.PI*i/7)*30)+40-36,72,72,c=>star(c,36,36,22,'#ffffff')));

// ---- PADS: the four corners of an MPCe pad
const CORNER=[PAL.sky,PAL.rose,PAL.lilac,PAL.gold], PW=640, PH=500, QW=310, QH=240;
const cornerAt=k=>[(k%2)*(PW-QW),(k>>1)*(PH-QH)];
bg('bg_pads',c=>{sky(c,1280,628,113,'#4f468a');pill(c,24,534,640,78,false,PAL.rose,1,24);[['LEFT-RIGHT',44],['UP-DOWN',274],['PRESS',478]].forEach(([t,x])=>T(c,t,x,574,F.b(26),SOFT,'left'));
 [['MPCe PADS',20],['CORNERS',142]].forEach(([t,y])=>{pill(c,688,y,568,110,false,PAL.rose,1,26);T(c,t,716,y+56,F.b(36),CREAM,'left')});
 pill(c,688,264,568,348,false,PAL.rose,1,26);
 [['Pads 1 to 8 pick a dream.',CREAM],['The corner you strike changes it.',CREAM],['HIT  keeps it until the next pad.',SOFT],['SLIDE  follows your finger.',SOFT],['Double-tap a corner to swap its job.',SOFT]].forEach(([t,k],i)=>T(c,t,716,300+i*44,F.s(31),k,'left'));
 T(c,'The track needs MPE on too.',716,556,F.s(31),PAL.gold[0],'left')});
strip('pad',24,20,PW,PH,6,(c,st)=>{for(let k=0;k<4;k++){const [x,y]=cornerAt(k),p=CORNER[k],lit=st==k+2,m=6;c.save();c.beginPath();c.roundRect(x+m,y+m,QW-2*m,QH-2*m,34);c.clip();
  if(lit)wash(c,x,y,QW,QH,p,50+k);else{const g=c.createLinearGradient(0,y,0,y+QH);g.addColorStop(0,'#141e48');g.addColorStop(1,st?p[0]+'88':'#232d5c');c.fillStyle='#141e48';c.fillRect(x,y,QW,QH);c.fillStyle=g;c.fillRect(x,y,QW,QH);star(c,x+60+k*37,y+34,7,CREAM,.7);star(c,x+230-k*21,y+52,5,CREAM,.5)}
  c.restore();c.save();if(lit){c.shadowColor=p[0];c.shadowBlur=6}c.lineWidth=lit?7:2.5;c.strokeStyle=lit?LINE:st?p[0]:'rgba(255,241,218,.3)';c.beginPath();c.roundRect(x+m,y+m,QW-2*m,QH-2*m,34);c.stroke();c.restore();
  const sx=k%2?1:-1,sy=k<2?-1:1,ax=x+QW/2+sx*(QW/2-26),ay=y+QH/2+sy*(QH/2-26);c.save();c.strokeStyle=lit?INK:CREAM;c.globalAlpha=st?1:.4;c.lineWidth=5;c.lineCap=c.lineJoin='round';c.beginPath();c.moveTo(ax-sx*24,ay-sy*24);c.lineTo(ax,ay);c.moveTo(ax-sx*17,ay);c.lineTo(ax,ay);c.lineTo(ax,ay-sy*17);c.stroke();c.restore()}});
const FEEL=[['CLOSER',(c)=>{moon(c,75,48,34,.16,PAL.sky,3,true)}],['WILDER',(c)=>{moon(c,75,48,38,.9,PAL.rose,9,true);star(c,22,26,15);star(c,130,72,13)}],
 ['SPARSER',(c)=>{star(c,75,48,30)}],['BUSIER',(c)=>{[[20,28,16],[50,66,18],[75,26,22],[104,64,18],[130,30,16],[24,78,11],[128,82,10]].forEach(a=>star(c,...a))}],
 ['NO DRUMS',(c)=>{drum(c,75,48);c.lineWidth=9;c.lineCap='round';c.strokeStyle=INK;c.beginPath();c.moveTo(24,88);c.lineTo(126,8);c.stroke();c.lineWidth=5;c.strokeStyle='#fff6e6';c.stroke()}],['JUST DRUMS',(c)=>drum(c,75,48)]];
function drum(c,x,y){c.save();c.scale(.92,.92);ICON[2](c,x/.92,y/.92);c.restore()}
for(let k=0;k<4;k++){const [x,y]=cornerAt(k);strip('corner'+k,24+x+45,20+y+52,220,150,6,(c,i)=>{c.save();c.translate(35,2);FEEL[i][1](c);c.restore();
  const z=FEEL[i][0].length>7?28:34,w=(c.font=F.b(z),c.measureText(FEEL[i][0]).width+36);c.save();c.fillStyle='rgba(255,246,230,.94)';c.beginPath();c.roundRect(110-w/2,102,w,46,23);c.fill();c.restore();T(c,FEEL[i][0],110,126,F.b(z),INK)})}
[['pads_on',20,['OFF','ON'],PAL.sky],['padstyle',142,['HIT','SLIDE'],PAL.rose]].forEach(([k,y,o,p],r)=>o.forEach((t,j)=>choice(k+j,936+j*154,y+16,146,78,t,34,p,140+r*3+j,22)));

// ---- CABLES: the mod matrix as threads between a moon (what moves) and a cloud (what it moves)
const ROWX=[24,646],ROWY=[14,166,318],RW=610,RH=142,CW=344,CH=84,NF=41;
bg('bg_cables',c=>{sky(c,1280,628,131,'#47418a');for(const x of ROWX)for(const y of ROWY){pill(c,x,y,RW,RH,false,PAL.rose,1,28);for(let i=0;i<24;i++){c.fillStyle='rgba(255,241,218,.35)';c.beginPath();c.arc(x+(RW-CW)/2+12+i*(CW-24)/23,y+54,2.4,0,7);c.fill()}}
 ['LFO 1','LFO 1 SPEED','LFO 2','LFO 2 SPEED'].forEach((t,i)=>{pill(c,24+i*311,474,299,138,false,PAL.rose,1,26);T(c,t,24+i*311+149,506,F.b(28),SOFT)})});
const ln=(c,p,w=6,col=INK)=>{c.strokeStyle=col;c.lineWidth=w;c.lineCap=c.lineJoin='round';c.beginPath();p.forEach(([x,y],i)=>c[i?'lineTo':'moveTo'](x,y));c.stroke()};
const fn=(c,f)=>ln(c,[...Array(49)].map((_,i)=>[24+i,48-16*f(i/48)]));
const plus=c=>{ln(c,[[34,48],[62,48]],6,SOFT);ln(c,[[48,34],[48,62]],6,SOFT)};
const arrows=(c,v)=>{for(const s of[-1,1]){const q=(a,b)=>v?[48+b,48+s*a]:[48+s*a,48+b];ln(c,[q(4,0),q(24,0)]);ln(c,[q(15,-9),q(25,0),q(15,9)])}};
const note=(c,x,y,h=30)=>{c.fillStyle=INK;c.beginPath();c.ellipse(x,y,8,6,-.3,0,7);c.fill();ln(c,[[x+7,y-1],[x+7,y-h]],4)};
const kick=c=>{c.save();c.translate(48,48);c.scale(.5,.5);ICON[2](c,0,0);c.restore()};
const SRCS=[plus,c=>fn(c,t=>Math.sin(t*9.42)),c=>ln(c,[[24,60],[34,60],[34,36],[46,36],[46,52],[58,52],[58,30],[72,30]]),c=>{ln(c,[[26,64],[70,32]]);ln(c,[[70,32],[70,64]],4)},c=>{for(const [x,h] of[[28,14],[41,34],[54,22],[67,40]])ln(c,[[x,66],[x,66-h]],8)},kick,
 c=>{ln(c,[[48,24],[48,54]]);ln(c,[[37,44],[48,55],[59,44]]);ln(c,[[28,68],[68,68]],7)},c=>arrows(c,0),c=>arrows(c,1),c=>{c.strokeStyle=INK;c.lineWidth=5;c.beginPath();c.roundRect(36,24,24,48,12);c.stroke();ln(c,[[42,42],[54,42]],6)}];
strip('from',0,0,96,96,10,(c,i)=>{c.save();c.beginPath();c.arc(48,48,42,0,7);if(i){c.save();c.clip();wash(c,4,4,88,88,PAL.sky,200+i);c.restore();c.lineWidth=5;c.strokeStyle=LINE}else{c.fillStyle='#1b2752';c.fill();c.lineWidth=2.5;c.strokeStyle='rgba(255,241,218,.45)'}c.stroke();c.restore();SRCS[i](c)});
const DSTS=[plus,c=>moon(c,48,48,24,.35,PAL.gold,4,true,0),c=>{for(const y of[34,48,62])ln(c,[[30,y],[66,y]],7)},c=>fn(c,t=>1.1*Math.sin(t*6.28)),c=>{note(c,34,64);note(c,58,58);ln(c,[[41,34],[65,28]],6)},c=>[[28,64],[41,52],[54,40],[67,28]].forEach(([x,y])=>{c.fillStyle=INK;c.beginPath();c.arc(x,y,6,0,7);c.fill()}),kick,
 c=>{c.fillStyle=INK;c.beginPath();c.moveTo(24,40);c.lineTo(34,40);c.lineTo(48,28);c.lineTo(48,68);c.lineTo(34,56);c.lineTo(24,56);c.fill();for(const r of[11,21]){c.lineWidth=5;c.strokeStyle=INK;c.beginPath();c.arc(50,48,r,-.8,.8);c.stroke()}},
 c=>{c.fillStyle=INK;c.beginPath();c.arc(48,48,11,0,7);c.fill();for(let k=0;k<8;k++){const a=k*Math.PI/4;ln(c,[[48+17*Math.cos(a),48+17*Math.sin(a)],[48+25*Math.cos(a),48+25*Math.sin(a)]],5)}},c=>{note(c,36,64,32);ln(c,[[64,64],[64,32]]);ln(c,[[56,41],[64,31],[72,41]])},c=>{ln(c,[[26,48],[70,48]],10);ln(c,[[26,34],[26,62]],5);ln(c,[[70,34],[70,62]],5)}];
strip('to',0,0,96,96,11,(c,i)=>{c.save();c.beginPath();c.roundRect(6,6,84,84,24);if(i){c.save();c.clip();wash(c,4,4,88,88,PAL.rose,230+i);c.restore();c.lineWidth=5;c.strokeStyle=LINE}else{c.fillStyle='#1b2752';c.fill();c.lineWidth=2.5;c.strokeStyle='rgba(255,241,218,.45)'}c.stroke();c.restore();DSTS[i](c)});
strip('cable',0,0,CW,CH,NF,(c,i)=>{const a=(i-(NF-1)/2)/((NF-1)/2),m=Math.abs(a),p=m<.02?'#8f96c4':a>0?PAL.rose[0]:PAL.sky[0],Y=t=>CH/2-Math.sign(a)*m*20*Math.sin(Math.PI*t),X=t=>14+(CW-28)*t,pts=[...Array(61)].map((_,k)=>[X(k/60),Y(k/60)]);
 c.save();c.shadowColor=p;c.shadowBlur=m<.02?0:8;ln(c,pts,3+11*m,p);c.restore();ln(c,pts,1+3*m,'rgba(255,255,255,.6)');const n=m<.02?0:1+Math.round(m*4);for(let k=0;k<n;k++){const t=(k+1)/(n+1);star(c,X(t),Y(t),9+9*m,'#ffffff')}
 for(const t of[0,1]){c.fillStyle=p;c.beginPath();c.arc(X(t),Y(t),8,0,7);c.fill()}});

async function names(){await Promise.all(['900 20px Elsie','600 20px Tit','700 20px Tit'].map(f=>document.fonts.load(f)));return out.map(({name,x,y,w,h,frames})=>({name,x,y,w,h,frames:frames||1}))}
function render(name){const o=out.find(o=>o.name==name),k=document.createElement('canvas');k.width=o.w;k.height=o.h*(o.frames||1);o.draw(k.getContext('2d'));return k.toDataURL('image/png').split(',')[1]}
