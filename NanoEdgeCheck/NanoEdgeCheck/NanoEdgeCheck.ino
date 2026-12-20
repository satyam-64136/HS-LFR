// Nano ATmega328P, Dyoraa 5V, Cin=A0, S0..3=A1,A2,A3,D4. Common GND.
// OLED SDA=A4 SCL=A5. SSD1306Ascii 1.3.5. Serial 115200. No buttons.
// Butt short ends of plates together. Slide array sideways across seam.
// Start fully white, go fully black, then return on cue without rotating.
// Thresholds derived from this user's plates at 3 mm. Diagnostic only.
#include <Arduino.h>
#ifndef USE_OLED
#define USE_OLED 1
#endif
#if USE_OLED
#include <Wire.h>
#include <SSD1306Ascii.h>
#include <SSD1306AsciiWire.h>
SSD1306AsciiWire oled;
bool present=false;
#endif
const byte pins[]={A1,A2,A3,4};
const int LIGHT=300,DARK=650;
const byte STABLE=5;
const uint16_t WINDOW=20000;
const uint16_t MIN_GAP=30; // ms; require clearly different crossing times
byte state[16],run[16],changes[2][16];
uint16_t stamp[2][16],separate[2][16];
uint16_t startOK[2],endOK[2];
bool valid[16];
uint16_t bitFor(byte i){return (uint16_t)1U<<i;}
void message(const __FlashStringHelper* a,const __FlashStringHelper* b){
  Serial.println(a);Serial.println(b);Serial.flush();
#if USE_OLED
  if(present){
    oled.clear();oled.setCursor(0,1);oled.print(a);
    oled.setCursor(0,4);oled.print(b);
  }
#endif
}
void scanFrame(bool reverse){
  for(byte n=0;n<16;n++){
    byte i=reverse?15-n:n;
    for(byte b=0;b<4;b++)digitalWrite(pins[b],(i>>b)&1);
    delayMicroseconds(40);
    analogRead(A0);
    int v=(analogRead(A0)+analogRead(A0))/2;
    byte target=v<=LIGHT?1:(v>=DARK?2:0);
    if(!target || target==state[i])run[i]=0;
    else {
      // state 0 only occurs during initialization. Keep candidate direction.
      if((run[i]>>6)!=target)run[i]=target<<6;
      run[i]++;
      if((run[i]&63)>=STABLE){state[i]=target;run[i]=0;}
    }
  }
}
// Verify sustained readings at each endpoint, independently of hysteresis.
uint16_t endpoint(byte expected){
  byte hits[16]={};
  for(byte j=0;j<40;j++){
    for(byte i=0;i<16;i++){
      for(byte b=0;b<4;b++)digitalWrite(pins[b],(i>>b)&1);
      delayMicroseconds(40);analogRead(A0);
      int v=analogRead(A0);
      if(expected==1?v<=LIGHT:v>=DARK)hits[i]++;
    }
  }
  uint16_t mask=0;
  for(byte i=0;i<16;i++){
    if(hits[i]>=36)mask|=bitFor(i);
    state[i]=expected;run[i]=0;
  }
  return mask;
}
void updateEvidence(byte pass,byte* oldState,uint16_t elapsed){
  uint16_t white=0,black=0;
  for(byte i=0;i<16;i++){
    if(state[i]==1)white|=bitFor(i);
    if(state[i]==2)black|=bitFor(i);
    if(state[i]!=oldState[i]){
      if(changes[pass][i]==0)stamp[pass][i]=elapsed;
      if(changes[pass][i]<255)changes[pass][i]++;
    }
  }
  for(byte i=0;i<16;i++)separate[pass][i]|=state[i]==1?black:white;
}
void sweep(byte p){
  startOK[p]=endpoint(p?2:1);
  if(p==0)message(F("GO WHITE -> BLACK"),F("20s  Slide then hold"));
  else message(F("GO BLACK -> WHITE"),F("20s  Slide then hold"));
  uint32_t start=millis();
  while(millis()-start<WINDOW){
    byte prev[16];memcpy(prev,state,16);
    scanFrame(p!=0);
    updateEvidence(p,prev,(uint16_t)(millis()-start));
  }
  message(F("STOP - HOLD STILL"),F("Checking endpoint"));
  endOK[p]=endpoint(p?1:2);
}
bool distinctPair(byte i,byte j){
  if(!valid[i]||!valid[j])return false;
  long a=(long)stamp[0][i]-stamp[0][j];
  long b=(long)stamp[1][i]-stamp[1][j];
  return (separate[0][i]&separate[1][i]&bitFor(j)) &&
    ((a>=MIN_GAP && b<=-long(MIN_GAP))||(b>=MIN_GAP && a<=-long(MIN_GAP)));
}
void report(){
  Serial.println(F("=== EDGE REPORT ==="));
  Serial.println(F("CH,endsOK,forwardChanges,returnChanges,forwardMs,returnMs"));
  uint16_t ends=startOK[0]&endOK[0]&startOK[1]&endOK[1];
  byte count=0;
  for(byte i=0;i<16;i++){
    bool ok=ends&bitFor(i);
    valid[i]=ok && changes[0][i]==1 && changes[1][i]==1;
    count+=valid[i];
    Serial.print(i);Serial.print(',');Serial.print(ok);Serial.print(',');
    Serial.print(changes[0][i]);Serial.print(',');Serial.print(changes[1][i]);Serial.print(',');
    Serial.print(stamp[0][i]);Serial.print(',');Serial.println(stamp[1][i]);
  }
  byte pairs=0,s3=0,checked=0;
  for(byte i=0;i<16;i++)for(byte j=i+1;j<16;j++){
    bool ok=distinctPair(i,j);
    pairs+=ok;
    bool special=(i^j)==8;
    if(special){s3+=ok;checked+=valid[i]&&valid[j];}
    if(special || (!ok && valid[i] && valid[j])){
      Serial.print(special?F("S3 "):F("Pair "));Serial.print(i);Serial.print('/');
      Serial.print(j);
      if(!valid[i]||!valid[j])Serial.println(F(" INCOMPLETE"));
      else if(ok) Serial.println(F(" DISTINCT"));
      else Serial.println(F(" UNRESOLVED"));
    }
  }
  Serial.print(F("Clean channels "));Serial.print(count);Serial.println(F("/16"));
  Serial.print(F("Distinct pairs "));Serial.print(pairs);Serial.println(F("/120"));
  Serial.print(F("S3 distinct "));Serial.print(s3);Serial.println(F("/8"));
  if(checked==8 && s3==0 && pairs==112) Serial.println(F("Check D4 to S3. Repeat sweep slowly."));
  Serial.println(F("=== END ==="));
  if(pairs==120)message(F("16/16 DISTINCT"),F("S3 8/8 PASS"));
  else if(checked==8 && s3==0 && pairs==112)message(F("CHECK D4 -> S3"),F("See Serial report"));
  else if(s3==8)message(F("S3 8/8 PASS"),F("Other pairs: retest"));
  else message(F("INCONCLUSIVE"),F("See Serial report"));
}
void setup(){
  Serial.begin(115200);pinMode(A0,INPUT);
  for(byte i=0;i<4;i++)pinMode(pins[i],OUTPUT);
#if USE_OLED
  Wire.begin();Wire.setClock(400000UL);Wire.setWireTimeout(25000UL,true);
  for(byte a=0x3C;a<=0x3D;a++){
    Wire.beginTransmission(a);if(Wire.endTransmission())continue;
    oled.begin(&Adafruit128x64,a); // use &SH1106_128x64 for SH1106
    oled.setFont(Adafruit5x7);oled.clear();present=true;break;
  }
#endif
  message(F("START ALL WHITE"),F("15s  Wait for GO"));delay(15000);
  sweep(0);
  message(F("HOLD ALL BLACK"),F("5s  Wait for GO"));delay(5000);
  sweep(1);report();
}
void loop(){}
