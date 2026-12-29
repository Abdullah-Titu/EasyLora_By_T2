// Three or more radios. Give every board a different MY_ADDRESS.
// Radio 1 asks radios 2 and 3 for a reading, one after the other.
#include <EasyLora_By_T2.h>

const int MY_ADDRESS = 1;

String msg;

void setup() {
  Serial.begin(9600);
  RA02.address(MY_ADDRESS);
}

void ask(int id) {
  if (sendTo(id, "READ") && receive(msg, 2000)) {
    Serial.print("Radio ");
    Serial.print(RA02.from());
    Serial.print(" says ");
    Serial.println(RA02.number(msg, 0));
  } else {
    Serial.print("No answer from radio ");
    Serial.println(id);
  }
}

void loop() {
  if (MY_ADDRESS == 1) {
    ask(2);
    ask(3);
    delay(1000);
  } else if (receive(msg) && msg == "READ") {
    sendTo(RA02.from(), analogRead(A0));
  }
}
