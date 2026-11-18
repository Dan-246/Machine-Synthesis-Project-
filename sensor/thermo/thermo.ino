const int thermo = A0;

void setup(){
  Serial.begin(115200);
}

void loop(){
  Serial.println(analogRead(thermo));
  delay(100);
}