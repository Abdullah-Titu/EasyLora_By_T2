// Confirmed delivery between two radios. Upload 2_Receiver to the other board.
#include <EasyLora_By_T2.h>

int count = 0;

void setup() {
  Serial.begin(9600);
}

void loop() {
  if (sendSure("Hello", count++)) Serial.println("Delivered");
  else Serial.println("No confirmation");
  delay(1000);
}
