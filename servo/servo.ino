#include <Servo.h>
Servo servo1;

void setup() {
  servo1.attach(10);
  servo1.write(90);
  delay(2000);
}

void loop() {
  servo1.write(90);
  delay(1000);
  servo1.write(180);
  delay(1000);
  servo1.write(90);
  delay(1000);
  servo1.write(0);
  delay(1000);
}