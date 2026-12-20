// Classic 5 V Arduino Nano, ATmega328P. Dyoraa 16-channel single-channel test.
// Cin A0, S0 A1, S1 A2, S2 A3, S3 D4, sensor 5V and common GND.
// OLED 3V3, GND, SDA A4, SCL A5. Install SSD1306Ascii via Library Manager.
// For Serial only, set USE_OLED to 0. No buttons, EEPROM or line detection.
// Serial 115200: n next, p previous, 0..15 select, w sample white, b sample
// black, s summary. Hold the target still until the sample is printed.
// A number is accepted after a newline or 250 ms without another digit.
#include <Arduino.h>
#ifndef USE_OLED
#define USE_OLED 1
#endif
#if USE_OLED
#include <Wire.h>
#include <SSD1306Ascii.h>
#include <SSD1306AsciiWire.h>
SSD1306AsciiWire oled;
bool present = false;
#endif

const byte sel[] = {A1,A2,A3,4};
byte ch = 0;
uint16_t white[16], black[16], whitePP[16], blackPP[16];
bool gotW[16], gotB[16];
uint16_t avg, lowVal, highVal;
uint32_t lastFrame;
bool fresh = true;

void selectChannel(byte i) {
  ch = i;
  for(byte j=0;j<4;j++) digitalWrite(sel[j], (ch >> j) & 1);
  delay(3);
  analogRead(A0);
  analogRead(A0);
  fresh = true;
  Serial.print(F("Selected CH")); Serial.println(ch);
}

// The address pins stay fixed throughout the measurement and between frames.
void measure() {
  uint32_t sum=0;
  lowVal=1023; highVal=0;
  uint32_t start=micros();
  for(byte i=0;i<100;i++){
    while((uint32_t)(micros()-start) < 1000UL*i) {}
    uint16_t v=analogRead(A0);
    sum+=v;
    if(v<lowVal) lowVal=v;
    if(v>highVal) highVal=v;
  }
  avg=(sum+50)/100;
}
void field(bool valid, uint16_t value){
  if(valid) Serial.print(value); else Serial.print(F("--"));
  Serial.print(',');
}
void summary(){
  Serial.println(F("CH,white,whitePP,black,blackPP,black-white"));
  for(byte i=0;i<16;i++){
    Serial.print(i); Serial.print(',');
    field(gotW[i],white[i]); field(gotW[i],whitePP[i]);
    field(gotB[i],black[i]); field(gotB[i],blackPP[i]);
    if(gotW[i] && gotB[i]) Serial.println((int)black[i]-(int)white[i]);
    else Serial.println(F("--"));
  }
}
#if USE_OLED
void row(byte y){oled.setCursor(0,y); oled.clearToEOL(); oled.setCursor(0,y);}
void displayFrame(){
  if(!present) return;
  row(0); oled.print(F("CH ")); oled.print(ch); oled.print(F(" / 15   RAW"));
  row(1); oled.print(F("Mean  ")); oled.print(avg);
  row(2); oled.print(F("Min ")); oled.print(lowVal); oled.print(F(" Max ")); oled.print(highVal);
  row(3); oled.print(F("Spread ")); oled.print(highVal-lowVal);
  row(4); oled.print(F("White ")); if(gotW[ch]) oled.print(white[ch]); else oled.print(F("--"));
  row(5); oled.print(F("Black ")); if(gotB[ch]) oled.print(black[ch]); else oled.print(F("--"));
  row(6); oled.print(F("B-W   "));
  if(gotW[ch] && gotB[ch]) oled.print((int)black[ch]-(int)white[ch]); else oled.print(F("--"));
  row(7); oled.print(F("n/p  w/b  s=summary"));
}
#endif
void frame(char cmd){
  measure();
  if(cmd=='w'){white[ch]=avg;whitePP[ch]=highVal-lowVal;gotW[ch]=true;Serial.print(F("WHITE "));}
  if(cmd=='b'){black[ch]=avg;blackPP[ch]=highVal-lowVal;gotB[ch]=true;Serial.print(F("BLACK "));}
  Serial.print(F("CH"));Serial.print(ch);
  Serial.print(F(" mean="));Serial.print(avg);
  Serial.print(F(" min="));Serial.print(lowVal);
  Serial.print(F(" max="));Serial.print(highVal);
  Serial.print(F(" spread="));Serial.print(highVal-lowVal);
  if(gotW[ch] && gotB[ch]){
    Serial.print(F(" B-W="));Serial.print((int)black[ch]-(int)white[ch]);
  }
  Serial.println();
#if USE_OLED
  displayFrame();
#endif
  fresh=false; lastFrame=millis();
}
void setup(){
  Serial.begin(115200);
  pinMode(A0,INPUT);
  for(byte j=0;j<4;j++) pinMode(sel[j],OUTPUT);
#if USE_OLED
  Wire.begin();
  Wire.setClock(400000UL);
  Wire.setWireTimeout(25000UL,true);
  for(byte addr=0x3C;addr<=0x3D;addr++){
    Wire.beginTransmission(addr);
    if(Wire.endTransmission()!=0) continue;
    oled.begin(&Adafruit128x64,addr); // If shifted, try &SH1106_128x64
    oled.setFont(Adafruit5x7);
    oled.clear(); present=true; break;
  }
#endif
  Serial.println(F("0..15 select | n next | p previous | w white | b black | s summary"));
  selectChannel(0);
}
int pending=-1;
uint32_t digitTime;
void finishNumber(){
  if(pending<0) return;
  if(pending<=15) selectChannel(pending);
  else Serial.println(F("Use channel 0 to 15"));
  pending=-1;
}
void loop(){
  while(Serial.available()){
    char c=Serial.read();
    if(c>='0' && c<='9'){
      if(pending<0) pending=0;
      if(pending<=15) pending=pending*10+(c-'0');
      digitTime=millis(); continue;
    }
    finishNumber();
    switch(c){
      case 'n': selectChannel((ch+1)%16); break;
      case 'p': selectChannel((ch+15)%16); break;
      case 'w': case 'b': frame(c); break;
      case 's': summary(); lastFrame=millis(); break;
    }
  }
  if(pending>=0 && millis()-digitTime>=250) finishNumber();
  if(fresh || millis()-lastFrame>=400) frame(0);
}
