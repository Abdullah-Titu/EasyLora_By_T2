// Upload this first if nothing works: it tells you whether the board can
// talk to the RA-02. It also shows every optional setting.
#include <EasyLora_By_T2.h>

String msg;

void setup() {
  Serial.begin(9600);

  // RA02.pins(10, 9);       // NSS, RST
  // RA02.frequency(433.0);  // MHz, same on both sides
  // RA02.power(17);         // 2 to 17 dBm, needs a strong 3.3 V supply
  // RA02.range(10);         // 7 fast ... 12 far, same on both sides
  // RA02.network(0x34);     // private channel id, same on both sides

  if (RA02.begin()) Serial.println("RA-02 found");
  else Serial.println("RA-02 NOT found: check wiring and 3.3 V");
}

void loop() {
  if (receive(msg)) {
    Serial.print(msg);
    Serial.print("   RSSI ");
    Serial.print(RA02.rssi());
    Serial.print(" dBm, SNR ");
    Serial.println(RA02.snr());
  }
}
