// Classic Nano + TB6612FNG, B-Flow R6. NO MOTORS.
// Remove battery and buck entirely. For isolated USB-only testing,
// jumper Nano 5V to VCC and VM, common GND. Remove VM jumper
// BEFORE reconnecting battery. Serial Monitor: 9600 baud.
const char *const label[]={"STBY","AIN1","AIN2","BIN2","BIN1","PWMA","PWMB"};
void standby(){
  for(int p=4;p<=10;p++){ digitalWrite(p,LOW); pinMode(p,OUTPUT); }
  digitalWrite(LED_BUILTIN,LOW);
}
void test(char cmd){
  standby();
  delay(10);
  if(cmd>='1' && cmd<='7'){
    int i=cmd-'1';
    digitalWrite(i+4,HIGH);
    Serial.print("Only D"); Serial.print(i+4); Serial.print(" / ");
    Serial.print(label[i]); Serial.println(" HIGH. Other six LOW. Probe against GND.");
  } else if(cmd>='a' && cmd<='d'){
    bool channelA=cmd<'c';
    int dir=cmd=='a'?5:cmd=='b'?6:cmd=='c'?8:7;
    digitalWrite(dir,HIGH);
    digitalWrite(channelA?9:10,HIGH);
    digitalWrite(4,HIGH);
    Serial.print(channelA?"Red AO1, black AO2: ":"Red BO1, black BO2: ");
    Serial.println((cmd=='a'||cmd=='c')?"+VM":"-VM");
  } else {
    Serial.println("Standby. 1-7: individual wires. a,b: A +/-. c,d: B +/-. 0: stop.");
    return;
  }
  digitalWrite(LED_BUILTIN,HIGH);
}
void setup(){
  pinMode(LED_BUILTIN,OUTPUT);
  standby();
  Serial.begin(9600);
  test('0');
}
void loop(){
  if(Serial.available()){
    char cmd=Serial.read();
    if(cmd!='\r' && cmd!='\n' && cmd!=' ') test(cmd);
  }
}
