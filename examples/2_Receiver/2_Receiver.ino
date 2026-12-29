#include <EasyLora_By_T2.h>

String msg;

void setup() {
  Serial.begin(9600);
}

void loop() {
  if (receive(msg)) Serial.println(msg);
}
