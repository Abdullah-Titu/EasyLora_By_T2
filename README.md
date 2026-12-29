# EasyLora_By_T2: easy LoRa library for RA-02 / SX1278 (Arduino, STM32, ESP32)

[![Check](https://github.com/Abdullah-Titu/EasyLora_By_T2/actions/workflows/check.yml/badge.svg)](https://github.com/Abdullah-Titu/EasyLora_By_T2/actions/workflows/check.yml)

A beginner-friendly Arduino library for the **Ai-Thinker RA-02 LoRa module (SX1278, 433 MHz)**. Send and receive wireless data with one line of code on an Arduino Uno or Nano, STM32 Black Pill or ESP32. It suits sensor telemetry, remote monitoring, robots and student CubeSat projects.

[Install](#install) · [Wiring](#wiring) · [Functions](#functions) · [Examples](#examples) · [Troubleshooting](#troubleshooting) · [FAQ](#faq)

**Sender**

```cpp
#include <EasyLora_By_T2.h>

void setup() {}

void loop() {
  send("Hello");
  delay(1000);
}
```

**Receiver**

```cpp
#include <EasyLora_By_T2.h>

String msg;

void setup() { Serial.begin(9600); }

void loop() {
  if (receive(msg)) Serial.println(msg);
}
```

The radio starts itself the first time you use it. No other library is needed.

> **Status:** version 1.1.0 passes its tests on simulated radios, but it has not been confirmed on real modules yet. If you try it, please [open an issue](https://github.com/Abdullah-Titu/EasyLora_By_T2/issues) and say which board you used and whether it worked.

## Install

1. On the [GitHub page](https://github.com/Abdullah-Titu/EasyLora_By_T2), press **Code > Download ZIP**.
2. In the Arduino IDE, choose **Sketch > Include Library > Add .ZIP Library** and pick that file.
3. Open **File > Examples > EasyLora_By_T2**.

Start with `4_CheckAndSettings`. It prints `RA-02 found` when the wiring is right.

## Wiring

How to connect the RA-02 to an Arduino Uno, Nano, STM32 or ESP32:

| RA-02 | Uno / Nano | STM32 Black Pill / Blue Pill | ESP32 |
|-------|-----------|------------------------------|-------|
| 3.3V  | 3.3V      | 3.3V                         | 3.3V  |
| GND   | GND       | GND                          | GND   |
| NSS   | 10        | PA4                          | 5     |
| RST   | 9         | PB1                          | 14    |
| SCK   | 13        | PA5                          | 18    |
| MISO  | 12        | PA6                          | 19    |
| MOSI  | 11        | PA7                          | 23    |

DIO0 is not needed. Other pins: `RA02.pins(nss, rst);` at the top of `setup()`.

- **The RA-02 is a 3.3 V part.** Never power it from 5 V. On a 5 V board (Uno, Nano), put a level shifter on NSS, RST, SCK and MOSI.
- **Attach the antenna before powering on.** Transmitting without one can damage the module.
- Put a 10 to 100 uF capacitor across the module's 3.3V and GND. If it resets while sending, use a separate 3.3 V regulator.

## Functions

| Code | What it does |
|------|--------------|
| `send("Hello")` | Sends text. Returns `true` when transmitted. |
| `send(temp, hum, volts)` | Sends values as `24.50,61.00,3.71`. |
| `sendSure("Hello")` | Sends, waits for confirmation and retries if lost. `true` means the other radio got it. |
| `sendTo(2, "Hello")` | The same, but only for the radio with address 2. |
| `receive(msg)` | `true` if a message arrived; puts it in the String `msg`. |
| `receive()` | Returns the message, or `""` if there is none. |
| `receive(msg, 2000)` | Waits up to 2000 ms for a message. |
| `RA02.part(msg, 1)` | Second value of a CSV message, as a String. |
| `RA02.number(msg, 1)` | The same, as a float. |
| `RA02.from()` | Address of the last sender, or -1 if it used plain `send()`. |
| `RA02.sleep()` | Turns the radio off to save battery. The next send or receive wakes it. |
| `RA02.rssi()`, `RA02.snr()` | Signal quality of the last message. |
| `RA02.begin()` | Optional check: `true` if the module answers. |

## Optional settings

| Code | Default | Same on both sides? |
|------|---------|---------------------|
| `RA02.frequency(433.0)` | 433 MHz | yes |
| `RA02.range(7)` | 7 (fast); 12 is farthest and slowest | yes |
| `RA02.network(0x12)` | 0x12 | yes |
| `RA02.power(13)` | 13 dBm (2 to 17) | no |
| `RA02.address(0)` | 0 (0 to 254) | no, each radio needs its own |
| `RA02.retries(3)` | 3 extra tries | no |
| `RA02.decimals(2)` | 2 decimals for floats | no |

Check which frequencies and power levels are allowed where you live.

## Good to know

- One message can hold up to 255 characters. A longer one is not sent, and `send()` returns `false`.
- `send()` waits until the packet has gone: well under half a second at range 7, up to about 9 seconds for a full packet at range 12.
- `true` from `send()` means transmitted, not received. Use `sendSure()` or `sendTo()` when you need to know it arrived.
- `sendSure()` and `sendTo()` need this library on both sides, and the receiver must call `receive()` often (at least every 100 ms). They allow 249 characters. If nobody answers they give up after about 1 to 3 seconds at range 7, and much longer at higher ranges.
- `false` from them means "not confirmed". The message may still have arrived if only the confirmation was lost.
- With three or more radios, give each one an address and use `sendTo()`, not `sendSure()`.
- Call `receive()` often and avoid long `delay()`s on the receiver. Only the newest waiting message is kept, and sending discards an unread one.
- Damaged packets are dropped automatically. Messages are not encrypted.
- For plain `send()`, the radio settings match the defaults of the popular `LoRa` library by Sandeep Mistry, so the two should be able to talk to each other at 433 MHz.
- For two or more modules on one board, create more objects: `EasyLora second; second.pins(8, 7); second.send("Hi");`

## Examples

| Example | Shows |
|---------|-------|
| `1_Sender`, `2_Receiver` | The smallest possible link |
| `3_Telemetry` | Several sensor values in one message |
| `4_CheckAndSettings` | Wiring check, signal strength and all settings |
| `5_SureDelivery` | Confirmed delivery |
| `6_ManyRadios` | One radio asking several others for readings |

## Troubleshooting

| Problem | Try |
|---------|-----|
| `RA-02 NOT found` | Check NSS, RST, SCK, MISO, MOSI, GND and the 3.3 V supply |
| Found, but nothing arrives | Use the same frequency, range and network on both sides, and check both antennas |
| Stops or resets while sending | The supply is too weak: add a capacitor or a separate 3.3 V regulator |
| `sendSure()` always returns `false` | The other board must run this library and call `receive()` often |
| No Serial output on a Black Pill | Set **Tools > USB support** to **CDC (generic 'Serial' supersede U(S)ART)** |

## FAQ

**How do I send sensor data over LoRa with an Arduino?**
Read your sensors, then call `send(temperature, humidity, pressure)`. It arrives as one CSV line such as `24.50,61.00,1008.32`. See `3_Telemetry`.

**Can I use the RA-02 with a 5 V Arduino Uno?**
Yes, but power it from 3.3 V and put a level shifter on NSS, RST, SCK and MOSI. The module is not 5 V tolerant.

**Do I need to connect DIO0?**
No. Only the SPI pins, NSS and RST are used.

**How do I know a LoRa message was received?**
Use `sendSure()` instead of `send()`. It waits for a confirmation and retries if the message is lost.

**Can more than two radios talk to each other?**
Yes. Give each one a number with `RA02.address()` and use `sendTo()`. See `6_ManyRadios`.

**How do I get more range?**
Use a good antenna placed high up, then raise `RA02.range()` towards 12 on both sides. Higher levels reach farther but send more slowly.

**Is this LoRaWAN?**
No. It is direct radio-to-radio LoRa, so it needs no gateway, internet or account.

## Contributing

Bug reports, test results from real boards and pull requests are welcome. The tests need only `g++`:

```sh
cd extras/test && g++ -std=c++11 -I. test.cpp -o test && ./test
```

## License

[MIT](LICENSE). Made by Abdullah Titu.
