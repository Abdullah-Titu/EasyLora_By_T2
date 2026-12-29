// Sends several values as one CSV line, ready for a Serial dashboard.
// Replace the fake values with your own sensor readings.
#include <EasyLora_By_T2.h>

void setup() {}

void loop() {
  float temperature = 24.5;
  float pressure = 1008.32;
  float voltage = 3.71;
  double latitude = 24.747149;

  // Floats use 2 decimals. String(value, 6) gives one value more.
  send(millis(), temperature, pressure, voltage, String(latitude, 6));
  delay(1000);
}
