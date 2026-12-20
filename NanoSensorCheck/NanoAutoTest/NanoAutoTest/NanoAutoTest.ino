// Classic Nano ATmega328P, USB 115200. No buttons or Serial commands.
// Sensor 5V, common GND, Cin A0, S0..3 A1 A2 A3 D4. OLED SDA A4 SCL A5.
// SSD1306Ascii library. Open Serial Monitor. White -> black -> white.
// Keep the sensor face 3 mm above each plate. Lift only during countdown.
#include <Wire.h>
#include <SSD1306Ascii.h>
#include <SSD1306AsciiWire.h>
#if !defined(__AVR_ATmega328P__)
#error Select the classic Arduino Nano ATmega328P
#endif
SSD1306AsciiWire oled;
bool screen=false;
const byte sel[]={A1,A2,A3,4};
uint16_t meanVal[3][16],pp[3][16],groundMax[3],refMin[3],refMax[3];
byte rails[16]={};
const __FlashStringHelper* target(byte k){
  if(k==0) return F("1/3 WHITE");
  if(k==1) return F("2/3 BLACK");
  return F("3/3 WHITE AGAIN");
}
void prompt(byte k, byte secs){
  Serial.print(target(k));
  if(secs){ Serial.print(F("  Place now, seconds left: "));Serial.println(secs); }
  else Serial.println(F("  HOLD STILL - measuring"));
  if(!screen) return;
  oled.clear(); oled.setCursor(0,0);oled.print(target(k));
  oled.setCursor(0,2);
  if(secs){oled.print(F("Place now: "));oled.print(secs);oled.print(F(" s"));}
  else oled.print(F("HOLD STILL"));
  oled.setCursor(0,4);oled.print(F("Gap: 3 mm"));
  oled.setCursor(0,6);oled.print(secs?F("Cover all sensors"):F("Measuring..."));
}
uint16_t convertADC(){
  ADCSRA |= _BV(ADSC);
  while(ADCSRA & _BV(ADSC)) {}
  return ADC;
}
void internalCheck(byte k){
  // ADC internal ground and nominal bandgap; neither exercises the external A0 wire.
  ADMUX=_BV(REFS0)|15;
  delay(3);convertADC();
  for(byte j=0;j<64;j++){uint16_t v=convertADC();groundMax[k]=max(groundMax[k],v);}
  ADMUX=_BV(REFS0)|14;
  delay(5);convertADC();refMin[k]=1023;
  for(byte j=0;j<128;j++){
    uint16_t v=convertADC();refMin[k]=min(refMin[k],v);refMax[k]=max(refMax[k],v);
  }
  analogRead(A0);analogRead(A0);
}
void capture(byte k){
  for(byte secs=15;secs;secs--){prompt(k,secs);delay(1000);}
  prompt(k,0);Serial.flush();delay(300);
  internalCheck(k);
  // No serial or OLED traffic during acquisition. Sample one fixed channel
  // for ~120 ms, varying sample intervals to reduce synchronization with flicker.
  for(byte n=0;n<16;n++){
    byte i=k==2?15-n:n;
    for(byte b=0;b<4;b++) digitalWrite(sel[b],(i>>b)&1);
    delay(3);analogRead(A0);analogRead(A0);
    uint16_t lo=1023,hi=0;
    uint32_t sum=0;
    for(byte j=0;j<200;j++){
      uint16_t v=analogRead(A0);
      sum+=v;lo=min(lo,v);hi=max(hi,v);
      delayMicroseconds(350+(j*73)%281);
    }
    meanVal[k][i]=(sum+100)/200;
    pp[k][i]=hi-lo;
    if(lo==0 && hi==1023) rails[i]|=(1<<k);
  }
  Serial.println(F("Capture complete."));
}
void csv(int v){Serial.print(v);Serial.print(',');}
void report(){
  Serial.println(F("=== AUTO REPORT ==="));
  Serial.println(F("stage,internalGNDmax,bandgapMin,bandgapMax (ADC counts)"));
  for(byte k=0;k<3;k++){
    Serial.print(target(k));Serial.print(',');csv(groundMax[k]);csv(refMin[k]);Serial.println(refMax[k]);
  }
  Serial.println(F("CH,W1,B,W2,W1spread,Bspread,W2spread,B-W1,B-W2,result"));
  byte good=0,wide=0;
  for(byte i=0;i<16;i++){
    csv(i);
    for(byte k=0;k<3;k++)csv(meanVal[k][i]);
    for(byte k=0;k<3;k++)csv(pp[k][i]);
    int d1=int(meanVal[1][i])-int(meanVal[0][i]);
    int d2=int(meanVal[1][i])-int(meanVal[2][i]);
    csv(d1);csv(d2);
    int gap=min(abs(d1),abs(d2));
    int noise=max(pp[0][i],max(pp[1][i],pp[2][i]));
    // Screening heuristics, not manufacturer limits. Either polarity allowed.
    if(rails[i]){Serial.println(F("FULL RANGE"));wide++;}
    else if((d1>0)!=(d2>0)||abs(d1-d2)>gap/2) Serial.println(F("DRIFT"));
    else if(gap<40)Serial.println(F("LOW CONTRAST"));
    else if(gap<=2*noise)Serial.println(F("NOISY"));
    else {Serial.println(F("OK"));good++;}
  }
  Serial.print(F("OK: "));Serial.print(good);Serial.print(F("/16  Full range: "));Serial.println(wide);
  Serial.println(F("=== END ==="));
  if(screen){
    oled.clear();oled.setCursor(0,0);oled.print(F("DONE"));
    oled.setCursor(0,2);oled.print(F("OK: "));oled.print(good);oled.print(F("/16"));
    oled.setCursor(0,4);oled.print(F("Full range: "));oled.print(wide);
    oled.setCursor(0,6);oled.print(F("See Serial Monitor"));
  }
}
void setup(){
  Serial.begin(115200); pinMode(A0,INPUT);
  for(byte b=0;b<4;b++){pinMode(sel[b],OUTPUT);digitalWrite(sel[b],LOW);}
  Wire.begin();Wire.setClock(400000UL);Wire.setWireTimeout(25000UL,true);
  for(byte a=0x3C;a<=0x3D;a++){
    Wire.beginTransmission(a);if(Wire.endTransmission())continue;
    oled.begin(&Adafruit128x64,a); // If screen shifted, try &SH1106_128x64
    oled.setFont(Adafruit5x7);screen=true;break;
  }
  for(byte k=0;k<3;k++)capture(k);
  report();
}
void loop(){}
