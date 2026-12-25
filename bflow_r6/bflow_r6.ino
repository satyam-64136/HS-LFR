// B-Flow R6 | classic Nano, 128x64 SH1106 | Wire only
//
// Display memory: ONE 128-byte page buffer (was a 1,024-byte frame buffer, 87.5% less RAM).
// Each frame is drawn and sent page by page: 8 pages of 8 rows x 128 columns.
// Artwork (font, B-FLOW badge, sine table, display init commands) is stored in flash (PROGMEM).
// The intro always lasts 5 seconds, whatever the frame rate.
#include <Wire.h>
#include <avr/pgmspace.h>

// Pick the intro: 0 LINE RUN, 1 ROBO EYES, 2 WARP, 3 RADAR, 4 GLITCH, 5 BOOT
#ifndef INTRO_STYLE
#define INTRO_STYLE 0
#endif
#define INTRO_MS 5000UL

#ifndef STAT
#define STAT(x)
#endif

const byte muxPins[]={A0,A1,A2,A3}; // S0 S1 S2 S3
const byte address=0x3C;
byte pg[128];                       // the page being drawn
byte curPage=0;
int clipX0=0,clipX1=127,clipY0=0,clipY1=63;
int raw[16];
bool online=false;
unsigned long retryAt, lastPrint, lastDisplay;

// ---------- artwork in flash ----------
const byte BADGE[29] PROGMEM={127,73,73,54,0,8,8,8,0,127,9,9,1,0,127,64,64,64,0,62,65,65,62,0,63,64,48,64,63}; // B-FLOW, 29x7
const byte FONT[] PROGMEM={ // 5x7 font, characters 32..90 (space to Z)
 0x00,0x00,0x00,0x00,0x00, 0x00,0x00,0x5F,0x00,0x00, 0x00,0x07,0x00,0x07,0x00, 0x14,0x7F,0x14,0x7F,0x14,
 0x24,0x2A,0x7F,0x2A,0x12, 0x23,0x13,0x08,0x64,0x62, 0x36,0x49,0x56,0x20,0x50, 0x00,0x08,0x07,0x03,0x00,
 0x00,0x1C,0x22,0x41,0x00, 0x00,0x41,0x22,0x1C,0x00, 0x2A,0x1C,0x7F,0x1C,0x2A, 0x08,0x08,0x3E,0x08,0x08,
 0x00,0x80,0x70,0x30,0x00, 0x08,0x08,0x08,0x08,0x08, 0x00,0x00,0x60,0x60,0x00, 0x20,0x10,0x08,0x04,0x02,
 0x3E,0x51,0x49,0x45,0x3E, 0x00,0x42,0x7F,0x40,0x00, 0x72,0x49,0x49,0x49,0x46, 0x21,0x41,0x49,0x4D,0x33,
 0x18,0x14,0x12,0x7F,0x10, 0x27,0x45,0x45,0x45,0x39, 0x3C,0x4A,0x49,0x49,0x31, 0x41,0x21,0x11,0x09,0x07,
 0x36,0x49,0x49,0x49,0x36, 0x46,0x49,0x49,0x29,0x1E, 0x00,0x00,0x14,0x00,0x00, 0x00,0x40,0x34,0x00,0x00,
 0x00,0x08,0x14,0x22,0x41, 0x14,0x14,0x14,0x14,0x14, 0x00,0x41,0x22,0x14,0x08, 0x02,0x01,0x59,0x09,0x06,
 0x3E,0x41,0x5D,0x59,0x4E, 0x7C,0x12,0x11,0x12,0x7C, 0x7F,0x49,0x49,0x49,0x36, 0x3E,0x41,0x41,0x41,0x22,
 0x7F,0x41,0x41,0x41,0x3E, 0x7F,0x49,0x49,0x49,0x41, 0x7F,0x09,0x09,0x09,0x01, 0x3E,0x41,0x41,0x51,0x73,
 0x7F,0x08,0x08,0x08,0x7F, 0x00,0x41,0x7F,0x41,0x00, 0x20,0x40,0x41,0x3F,0x01, 0x7F,0x08,0x14,0x22,0x41,
 0x7F,0x40,0x40,0x40,0x40, 0x7F,0x02,0x1C,0x02,0x7F, 0x7F,0x04,0x08,0x10,0x7F, 0x3E,0x41,0x41,0x41,0x3E,
 0x7F,0x09,0x09,0x09,0x06, 0x3E,0x41,0x51,0x21,0x5E, 0x7F,0x09,0x19,0x29,0x46, 0x26,0x49,0x49,0x49,0x32,
 0x01,0x01,0x7F,0x01,0x01, 0x3F,0x40,0x40,0x40,0x3F, 0x1F,0x20,0x40,0x20,0x1F, 0x3F,0x40,0x38,0x40,0x3F,
 0x63,0x14,0x08,0x14,0x63, 0x03,0x04,0x78,0x04,0x03, 0x61,0x59,0x49,0x4D,0x43};
const byte SQ[65] PROGMEM={0,3,6,9,12,16,19,22,25,28,31,34,37,40,43,46,49,51,54,57,60,63,65,68,71,73,76,78,81,83,85,88,90,92,94,96,98,100,102,104,106,107,109,111,112,113,115,116,117,118,120,121,122,122,123,124,125,125,126,126,126,127,127,127,127};
const byte INIT_CMDS[22] PROGMEM={0xAE,0xD5,0x80,0xA8,63,0xD3,0,0x40,0xAD,0x8B,0xA1,0xC8,0xDA,0x12,0x81,0xAF,0xD9,0x22,0xDB,0x35,0xA4,0xA6};

// ---------- small helpers ----------
int isin(byte a){ // a: 0..255 is a full turn, result -127..127
 byte i=a&63,q=a>>6;
 int v=pgm_read_byte(&SQ[(q&1)?64-i:i]);
 return (q&2)?-v:v;
}
int icos(byte a){return isin(a+64);}
byte hsh(int a,int b){
 uint16_t h=(uint16_t)(a*0x9E37u+b*0x85EBu+0x1234u);
 h^=h>>7;h=(uint16_t)(h*0x2545u);h^=h>>9;
 return (byte)(h^(h>>8));
}
int isq(long v){int r=0;while((long)(r+1)*(r+1)<=v)r++;return r;}
int ease(int t,int start,int span){
 int u=constrain(t-start,0,span)*100L/span;
 return (long)u*u*(300-2*u)/10000; // smooth 0..100
}
int mixVal(int a,int b,int u){return a+((b-a)*u)/100;}

// ---------- drawing into the current page (everything outside the page is skipped) ----------
void rect(int x,int y,int w,int h,bool on=true){
 STAT(0);
 int pb=curPage<<3;
 int ya=max(max(y,pb),clipY0),yb=min(min(y+h-1,pb+7),clipY1);
 if(ya>yb)return;
 int xa=max(max(x,0),clipX0),xb=min(min(x+w-1,127),clipX1);
 if(xa>xb)return;
 STAT(xb-xa+1);
 byte m=(byte)(0xFF<<(ya&7))&(byte)(0xFF>>(7-(yb&7)));
 if(on)for(;xa<=xb;xa++)pg[xa]|=m;else for(;xa<=xb;xa++)pg[xa]&=~m;
}
void px(int x,int y,bool on=true){
 if(x<clipX0||x>clipX1||y<clipY0||y>clipY1)return;
 if((unsigned)x>127||(unsigned)(y-(curPage<<3))>7)return;
 STAT(-1);
 byte m=1<<(y&7);
 if(on)pg[x]|=m;else pg[x]&=~m;
}
void hl(int x0,int x1,int y,bool on=true){rect(x0,y,x1-x0+1,1,on);}
void vl(int x,int y0,int y1,bool on=true){rect(x,y0,1,y1-y0+1,on);}
void box(int x,int y,int w,int h,bool on=true){ // outline
 hl(x,x+w-1,y,on);hl(x,x+w-1,y+h-1,on);vl(x,y,y+h-1,on);vl(x+w-1,y,y+h-1,on);
}
void oval(int cx,int cy,int rx,int ry,bool on=true){
 if(rx<1||ry<1)return;
 int pb=curPage<<3;
 int ya=max(cy-ry,pb),yb=min(cy+ry,pb+7);
 for(int y=ya;y<=yb;y++){
  long dy=y-cy;
  int w=isq((long)rx*rx*((long)ry*ry-dy*dy)/((long)ry*ry));
  rect(cx-w,y,2*w+1,1,on);
 }
}
void rrect(int x,int y,int w,int h,int r,bool on=true){ // rounded rectangle
 int pb=curPage<<3;
 int ya=max(y,pb),yb=min(y+h-1,pb+7);
 for(int yy=ya;yy<=yb;yy++){
  int d=-1;
  if(yy<y+r)d=y+r-1-yy;else if(yy>=y+h-r)d=yy-(y+h-r);
  int inset=d>=0?r-isq((long)r*r-(long)d*d):0;
  rect(x+inset,yy,w-2*inset,1,on);
 }
}
void circ(int cx,int cy,int r,bool on=true){
 int pb=curPage<<3;
 if(cy+r<pb||cy-r>pb+7)return;
 int x=r,y=0,e=1-r;
 while(x>=y){
  px(cx+x,cy+y,on);px(cx-x,cy+y,on);px(cx+x,cy-y,on);px(cx-x,cy-y,on);
  px(cx+y,cy+x,on);px(cx-y,cy+x,on);px(cx+y,cy-x,on);px(cx-y,cy-x,on);
  y++;
  if(e<0)e+=2*y+1;else{x--;e+=2*(y-x)+1;}
 }
}
void line(int x0,int y0,int x1,int y1,bool on=true){
 int pb=curPage<<3;
 if(max(y0,y1)<pb||min(y0,y1)>pb+7)return;
 int dx=abs(x1-x0),sx=x0<x1?1:-1,dy=-abs(y1-y0),sy=y0<y1?1:-1,err=dx+dy;
 for(;;){
  px(x0,y0,on);
  if(x0==x1&&y0==y1)break;
  int e2=2*err;
  if(e2>=dy){err+=dy;x0+=sx;}
  if(e2<=dx){err+=dx;y0+=sy;}
 }
}
void glyph(char c,int x,int y,byte s,bool on=true){
 if(c<32||c>90)return;
 int pb=curPage<<3;
 if(y+7*s<=pb||y>pb+7)return;
 const byte*p=FONT+(c-32)*5;
 for(byte col=0;col<5;col++){
  byte b=pgm_read_byte(p+col);
  for(byte row=0;row<7;row++)if(b&(1<<row))rect(x+col*s,y+row*s,s,s,on);
 }
}
void textP(const char*p,int x,int y,byte s,int n=99){ // text stored in flash, first n characters
 for(char c;n>0&&(c=pgm_read_byte(p++));n--,x+=6*s)glyph(c,x,y,s);
}
void percent(int v,int x,int y){
 char b[5];byte n=0;
 if(v>=100)b[n++]='1';
 if(v>=10)b[n++]='0'+(v/10)%10;
 b[n++]='0'+v%10;b[n++]='%';
 for(byte i=0;i<n;i++)glyph(b[i],x+6*i,y,1);
}
void badge(int x,int y,byte s,int amp=0,int seed=0){ // B-FLOW, optional glitch shift per row
 int pb=curPage<<3;
 if(y+7*s<=pb||y>pb+7)return;
 int off[7];
 for(byte r=0;r<7;r++)off[r]=amp?(int)(hsh(r,seed)%(2*amp+1))-amp:0;
 for(byte col=0;col<29;col++){
  byte b=pgm_read_byte(BADGE+col);
  for(byte row=0;row<7;row++)if(b&(1<<row))rect(x+col*s+off[row],y+row*s,s,s);
 }
}
void clipAll(){clipX0=0;clipX1=127;clipY0=0;clipY1=63;}

// ---------- intro animations (each one is a pure function of the time t in ms, 0..5000) ----------
#if INTRO_STYLE==0 // LINE RUN: the robot follows a track, its sensor bar lights up, then the logo drops in
int trackY(int x){return 27+isin((x*3)&255)*12/127;}
void intro(int t){
 int e=ease(t,3300,700);
 for(int x=e*128/100;x<128;x++){int y=trackY(x);vl(x,y-1,y+1);}
 if(t<3500){
  int xr=(long)t*156/3300-14;
  int yb=trackY(constrain(xr,0,127));
  int ty=trackY(constrain(xr+3,0,127));
  rect(xr-13,yb-4,13,9,false);
  rect(xr-12,yb-8,6,3);rect(xr-12,yb+6,6,3);
  box(xr-14,yb-5,15,11);
  for(byte i=0;i<8;i++){int dy=yb-7+i*2;if(abs(dy-ty)<=1)rect(xr+2,dy,3,2);else px(xr+3,dy);}
 }
 if(t>3300){int ly=mixVal(-24,14,e);rect(18,ly-2,92,25,false);badge(20,ly,3);}
 if(t>4000)textP(PSTR("R6 READY"),40,48,1);
}
#elif INTRO_STYLE==1 // ROBO EYES: eyes open, look around, blink, smile, then move up for the logo
void eye(int cx,int cy,int w,int h,int hp){
 if(h<2)h=2;
 rrect(cx-w/2,cy-h/2,w,h,min(8,h/2));
 if(hp>0)oval(cx,cy+12+(100-hp)*14/100,18,12,false);
}
void intro(int t){
 int hE=2+ease(t,100,400)*24/100;
 int gaze=-8*ease(t,900,300)/100+16*ease(t,1700,400)/100-8*ease(t,2300,300)/100;
 int bl=ease(t,1450,100)-ease(t,1550,100)+ease(t,4500,80)-ease(t,4580,80);
 int hp=ease(t,2700,200)-ease(t,3500,200);
 int up=ease(t,3500,600);
 int h=mixVal(hE,14,up)*(100-bl)/100;
 int cy=mixVal(26,14,up);
 if(up>0)hp=0;
 eye(38+gaze,cy,30,h,hp);eye(90+gaze,cy,30,h,hp);
 if(t>3500){badge(35,mixVal(70,34,up),2);}
 if(t>4200)textP(PSTR("R6 READY"),40,54,1);
}
#elif INTRO_STYLE==2 // WARP: a starfield accelerates, then opens up to reveal the logo
void intro(int t){
 long s=t<3000?(long)t*t/3000:3000+(t-3000)/6;
 int n=t<3400?40:max(0,40-(t-3400)/20);
 int tail=t<3000?t/300:max(0,10-(t-3000)/100);
 for(byte i=0;i<n;i++){
  byte a=hsh(i,1);
  int r=(int)((hsh(i,2)*2L+s*(1+i%3)/8)%96);
  if(r<4)continue;
  int r0=max(2,r-tail);
  int x1=64+(long)r*icos(a)*3/254,y1=32+(long)r*isin(a)/127;
  int x0=64+(long)r0*icos(a)*3/254,y0=32+(long)r0*isin(a)/127;
  if(tail>1)line(x0,y0,x1,y1);else px(x1,y1);
 }
 if(t>2800&&t<3900){int w=ease(t,2800,400)*60/100;hl(64-w,64+w,32);}
 if(t>3000){
  int half=ease(t,3000,900)*11/100;
  clipY0=32-half;clipY1=32+half;
  rect(14,20,100,24,false);badge(20,22,3);
  clipAll();
 }
 if(t>3900)textP(PSTR("R6 READY"),40,50,1);
}
#elif INTRO_STYLE==3 // RADAR: a sweep finds blips, then a scan bar replaces the radar with the logo
void intro(int t){
 int scan=t<3000?-6:ease(t,3000,1000)*127/100;
 clipX0=scan+3;
 circ(64,31,30);circ(64,31,20);circ(64,31,10);hl(34,94,31);vl(64,1,61);
 if(t<3300){
  long A=(long)t*256/1500;byte a=(byte)A;
  for(byte k=0;k<3;k++){byte b=a-k*5;line(64,31,64+(long)30*icos(b)/127,31+(long)30*isin(b)/127);}
  for(byte i=0;i<5;i++){
   byte ba=hsh(i,3);int br=8+hsh(i,4)%22;byte since=(byte)(a-ba);
   if(A>=ba&&since<130){int sz=since<60?3:1;rect(64+(long)br*icos(ba)/127-sz/2,31+(long)br*isin(ba)/127-sz/2,sz,sz);}
  }
 }
 clipX0=0;
 if(t>=3000){
  clipX1=scan;badge(20,22,3);clipAll();
  if(t<4000)vl(scan+1,0,63);
 }
 if(t>4000)textP(PSTR("R6 READY"),40,50,1);
}
#elif INTRO_STYLE==4 // GLITCH: the logo tears and flickers, then locks in
void intro(int t){
 int amp=t<2800?(int)((long)12*(2800-t)/2500):0;
 if(amp>12)amp=12;
 if(t>=300&&(t>2800||hsh(t/50,9)>(t<1500?90:30)))badge(20,22,3,amp,t/70);
 if(t<2800){
  int n=(2800-t)/40;
  for(int i=0;i<n;i++)px(hsh(i,t/60)%128,hsh(i+50,t/60)%64);
  int y=(t/12)%64;
  for(int x=0;x<128;x+=2)px(x,y);
 }
 if(t>2800){int w=ease(t,2800,500)*50/100;hl(64-w,64+w,46);}
 if(t>3400)textP(PSTR("R6 READY"),40,50,1,(t-3400)/80);
}
#elif INTRO_STYLE==5 // BOOT: self-test lines and a progress bar, then the logo slides up
const char L0[] PROGMEM="SENSOR BAR";
const char L1[] PROGMEM="MOTORS";
const char L2[] PROGMEM="BATTERY";
const char L3[] PROGMEM="DISPLAY";
void intro(int t){
 int pct=ease(t,200,3300);
 int sh=t<3700?0:ease(t,3700,600)*64/100;
 textP(PSTR("B-FLOW R6 BOOT"),0,-sh,1);
 percent(pct,104,-sh);
 hl(0,127,9-sh);
 for(byte k=0;k<4;k++){
  int y=13+k*10-sh;
  if(pct>=6+k*22){
   textP(k==0?L0:k==1?L1:k==2?L2:L3,0,y,1);
   if(pct>=22+k*22)textP(PSTR("OK"),104,y,1);
   else if((t/150)&1)textP(PSTR("_"),104,y,1);
  }
 }
 box(0,54-sh,128,9);
 rect(2,56-sh,pct*124/100,5);
 if(t>3700){int ly=mixVal(70,22,ease(t,3700,600));badge(20,ly,3);if(t>4300)textP(PSTR("R6 READY"),40,ly+27,1);}
}
#endif

// ---------- live sensor graph (shown after the intro) ----------
void graphPage(){
 badge(4,3,1);
 for(byte j=0;j<16;j++){
  int h=(raw[j]*48L+511)/1023;
  rect(8*j+1,64-h,6,h);
  if(raw[j]>511)hl(44+5*j,46+5*j,7);
 }
 hl(0,127,13);
}

// ---------- display transfer ----------
bool sendBlock(byte prefix,const byte *data,byte count){
 Wire.beginTransmission(address);Wire.write(prefix);
 Wire.write(data,count);
 return Wire.endTransmission()==0;
}
bool sendPage(byte page){
 byte cmd[]={byte(0xB0+page),0x02,0x10};
 if(!sendBlock(0,cmd,3))return false;
 for(byte x=0;x<128;x+=30){
  if(!sendBlock(0x40,pg+x,x==120?8:30))return false;
 }
 return true;
}
void renderPage(byte mode,int t,byte page){ // mode 0 = graph, 1 = intro, 2 = blank
 curPage=page;clipAll();
 memset(pg,0,sizeof pg);
 if(mode==0)graphPage();
 else if(mode==1)intro(t);
}
bool showFrame(byte mode,int t){
 for(byte page=0;page<8;page++){
  renderPage(mode,t,page);
  if(!sendPage(page))return false;
 }
 return true;
}
bool initDisplay(){
 Wire.begin();Wire.setClock(400000UL);
 #if defined(WIRE_HAS_TIMEOUT)
 Wire.setWireTimeout(25000,true);
 Wire.clearWireTimeoutFlag();
 #endif
 byte commands[sizeof INIT_CMDS];
 memcpy_P(commands,INIT_CMDS,sizeof commands);
 if(!sendBlock(0,commands,sizeof commands))return false;
 if(!showFrame(2,0))return false;
 const byte on[]={0xAF};
 return sendBlock(0,on,1);
}
void setup(){
 digitalWrite(4,LOW);pinMode(4,OUTPUT); // R6 STBY
 Serial.begin(115200);
 for(byte i=0;i<4;i++)pinMode(muxPins[i],OUTPUT);
 delay(200);
 online=initDisplay();
 unsigned long start=millis();
 while(online && millis()-start<INTRO_MS){
  unsigned long tick=millis();
  online=showFrame(1,tick-start);
  while(millis()-tick<40)delay(1);
 }
 if(!online)Serial.println(F("OLED offline. Sensor reads continue."));
 retryAt=millis();
}
void loop(){
 for(byte i=0;i<16;i++){
  for(byte j=0;j<4;j++)digitalWrite(muxPins[j],(i>>j)&1);
  delayMicroseconds(1000);
  analogRead(A6);
  int sum=0;
  for(byte k=0;k<8;k++)sum+=analogRead(A6);
  raw[i]=sum/8;
 }
 unsigned long now=millis();
 if(now-lastPrint>=250){
  lastPrint=now;
  for(byte i=0;i<16;i++){if(i)Serial.print(',');Serial.print(raw[i]);}
  Serial.println();
 }
 if(!online && now-retryAt>=3000){retryAt=now;online=initDisplay();}
 if(online && now-lastDisplay>=150){
  lastDisplay=now;online=showFrame(0,0);
  if(!online)retryAt=now;
 }
}
