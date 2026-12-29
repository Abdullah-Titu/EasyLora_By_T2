#include <EasyLora_By_T2.h>

int count = 0;

void setup() {}

void loop() {
  send("Hello", count++);  // arrives as "Hello,0", "Hello,1", ...
  delay(1000);
}
