/*
  EasyLora_By_T2 - the simplest way to use an Ai-Thinker RA-02 (SX1278) LoRa module.

    send("Hello");                 // send text
    send(temp, humidity, volts);   // send values as "24.50,61.00,3.71"
    sendSure("Hello");             // send, wait for confirmation, retry if lost
    sendTo(2, "Hello");            // the same, but only to radio number 2
    if (receive(msg)) ...          // get a message, if one has arrived
    if (receive(msg, 2000)) ...    // wait up to 2 seconds for a message

  No setup code is needed: the radio starts itself the first time it is used.
*/
#ifndef EASYLORA_BY_T2_H
#define EASYLORA_BY_T2_H

#include <Arduino.h>
#include <SPI.h>

// Default wiring. Change it in a sketch with RA02.pins(nss, rst).
#if defined(ARDUINO_ARCH_STM32) || defined(ARDUINO_ARCH_STM32F1) || defined(ARDUINO_ARCH_STM32F4)
  #define EASYLORA_NSS PA4
  #define EASYLORA_RST PB1
#elif defined(ARDUINO_ARCH_ESP32)
  #define EASYLORA_NSS 5
  #define EASYLORA_RST 14
#else
  #define EASYLORA_NSS 10
  #define EASYLORA_RST 9
#endif

class EasyLora : private Print {
public:
  // ----- Everyday use -----

  // Sends one or more values, separated by commas. Returns true once the
  // packet has left the antenna (not proof that somebody received it).
  template <typename First, typename... Rest>
  bool send(const First &first, const Rest &...rest) {
    if (!startPacket()) return false;
    put(first);
    putRest(rest...);
    return finishPacket();
  }

  // Like send(), but returns true only if the other radio confirmed it.
  // Use this between two radios. With three or more, use sendTo().
  template <typename First, typename... Rest>
  bool sendSure(const First &first, const Rest &...rest) {
    return sendTo(EVERYONE, first, rest...);
  }

  // Sends to one radio only, and returns true only if that radio confirmed it.
  template <typename First, typename... Rest>
  bool sendTo(uint8_t to, const First &first, const Rest &...rest) {
    nextSequence();
    for (int attempt = 0; attempt <= _retries; attempt++) {
      if (attempt > 0) pauseBeforeRetry();
      if (!startPacket()) return false;
      writeHeader(to, TYPE_DATA, _sequence);
      put(first);
      putRest(rest...);
      if (!finishPacket()) return false;
      if (waitForConfirmation(to)) return true;
    }
    return false;
  }

  // If a message has arrived, puts it in msg and returns true. Does not wait
  // for messages unless you give it a time in milliseconds.
  bool receive(String &msg);
  bool receive(String &msg, uint32_t waitMs);

  // Reads one value out of a "24.50,61.00,3.71" message. The first is 0.
  static String part(const String &msg, int index);
  static float  number(const String &msg, int index) { return part(msg, index).toFloat(); }

  int   from() const { return _from; }  // who sent the last message, -1 if from send()

  int   rssi() const { return _rssi; }  // signal strength of last message, dBm
  float snr()  const { return _snr; }   // signal-to-noise of last message, dB

  // ----- Optional: check the module -----
  bool begin();  // true if the RA-02 answers over SPI

  // ----- Optional: save battery -----
  void sleep();  // radio off until the next send or receive, which wakes it

  // ----- Optional settings (use the same on both sides, except pins/power) -----
  void pins(int nss, int rst = -1);   // rst = -1 if RST is not connected
  void frequency(float mhz);          // 410 to 525, default 433
  void power(int dBm);                // 2 to 17, default 13
  void range(int level);              // 7 = fastest ... 12 = farthest, default 7
  void network(uint8_t id);           // only matching ids hear each other, default 0x12
  void address(uint8_t id) { _address = id; }     // this radio's number, 0 to 254, default 0
  void retries(uint8_t count) { _retries = count; }  // extra tries for sendSure/sendTo, default 3
  void decimals(uint8_t digits) { _decimals = digits; }  // for floats, default 2

private:
  // sendSure() and sendTo() put a 6-byte header in front of the message:
  // marker, to, from, type, sequence number (2 bytes). send() adds nothing.
  static const uint8_t HEADER_MARK = 0x01;
  static const uint8_t HEADER_SIZE = 6;
  static const uint8_t TYPE_DATA = 1;
  static const uint8_t TYPE_CONFIRM = 2;
  static const uint8_t EVERYONE = 255;
  static const uint8_t REMEMBERED = 8;

  size_t write(uint8_t c) override;  // Print sends its characters to the radio buffer
  using Print::write;

  template <typename T> void put(const T &v) { print(v); }
  void put(const float &v)  { print(v, _decimals); }
  void put(const double &v) { print(v, _decimals); }
  void putRest() {}
  template <typename First, typename... Rest>
  void putRest(const First &first, const Rest &...rest) {
    print(',');
    put(first);
    putRest(rest...);
  }

  bool ensureReady();
  bool startPacket();
  bool finishPacket();
  void writeHeader(uint8_t to, uint8_t type, uint16_t sequence);
  bool packetArrived(uint8_t &length);
  void nextSequence();
  void pauseBeforeRetry();
  bool waitForConfirmation(uint8_t to);
  bool alreadyReceived(uint8_t from, uint16_t sequence);
  uint8_t noise();
  void applySettings();
  void listen();
  uint8_t transfer(uint8_t address, uint8_t value);
  uint8_t readReg(uint8_t reg);
  void writeReg(uint8_t reg, uint8_t value);

  int      _nss = EASYLORA_NSS;
  int      _rst = EASYLORA_RST;
  float    _mhz = 433.0;
  int      _dBm = 13;
  uint8_t  _sf = 7;
  uint8_t  _network = 0x12;
  uint8_t  _decimals = 2;
  bool     _ready = false;
  uint16_t _length = 0;
  int      _rssi = 0;
  float    _snr = 0;

  uint8_t  _address = 0;
  uint8_t  _retries = 3;
  uint8_t  _headerLength = 0;
  uint16_t _sequence = 0;
  bool     _sequenceStarted = false;
  int      _from = -1;

  // The last message seen from each of the most recent senders, so that a
  // repeated message is confirmed again but only delivered once.
  uint8_t  _seenFrom[REMEMBERED] = {0};
  uint16_t _seenSequence[REMEMBERED] = {0};
  uint8_t  _seenCount = 0;
  uint8_t  _seenNext = 0;
};

extern EasyLora RA02;

// The one-line functions.
template <typename First, typename... Rest>
inline bool send(const First &first, const Rest &...rest) {
  return RA02.send(first, rest...);
}

template <typename First, typename... Rest>
inline bool sendSure(const First &first, const Rest &...rest) {
  return RA02.sendSure(first, rest...);
}

template <typename First, typename... Rest>
inline bool sendTo(uint8_t to, const First &first, const Rest &...rest) {
  return RA02.sendTo(to, first, rest...);
}

inline bool receive(String &msg) { return RA02.receive(msg); }
inline bool receive(String &msg, uint32_t waitMs) { return RA02.receive(msg, waitMs); }

inline String receive() {  // returns "" when nothing has arrived
  String msg;
  RA02.receive(msg);
  return msg;
}

#endif
