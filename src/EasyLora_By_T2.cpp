#include "EasyLora_By_T2.h"

// SX1278 registers used here (LoRa mode)
#define REG_FIFO            0x00
#define REG_OP_MODE         0x01
#define REG_FRF_MSB         0x06
#define REG_FRF_MID         0x07
#define REG_FRF_LSB         0x08
#define REG_PA_CONFIG       0x09
#define REG_LNA             0x0C
#define REG_FIFO_ADDR_PTR   0x0D
#define REG_FIFO_TX_BASE    0x0E
#define REG_FIFO_RX_BASE    0x0F
#define REG_FIFO_RX_CURRENT 0x10
#define REG_IRQ_FLAGS       0x12
#define REG_RX_BYTES        0x13
#define REG_PKT_SNR         0x19
#define REG_PKT_RSSI        0x1A
#define REG_MODEM_CONFIG_1  0x1D
#define REG_MODEM_CONFIG_2  0x1E
#define REG_PAYLOAD_LENGTH  0x22
#define REG_MODEM_CONFIG_3  0x26
#define REG_RSSI_WIDEBAND   0x2C
#define REG_SYNC_WORD       0x39
#define REG_VERSION         0x42

// Operating modes (0x80 = LoRa)
#define MODE_SLEEP   0x80
#define MODE_STANDBY 0x81
#define MODE_TX      0x83
#define MODE_RX      0x85

// Interrupt flags
#define IRQ_TX_DONE   0x08
#define IRQ_CRC_ERROR 0x20
#define IRQ_RX_DONE   0x40

#define MAX_PACKET 255

static const SPISettings radioSPI(4000000, MSBFIRST, SPI_MODE0);

EasyLora RA02;

// ---------------------------------------------------------------- start-up

bool EasyLora::begin() {
  _ready = false;

  pinMode(_nss, OUTPUT);
  digitalWrite(_nss, HIGH);
  SPI.begin();

  if (_rst >= 0) {
    pinMode(_rst, OUTPUT);
    digitalWrite(_rst, LOW);
    delay(1);
    digitalWrite(_rst, HIGH);
    delay(10);
  }

  if (readReg(REG_VERSION) != 0x12) return false;  // no SX1278 answered

  applySettings();
  _ready = true;
  return true;
}

bool EasyLora::ensureReady() {
  // The radio always rests in RX mode. If it is in any other mode it has
  // lost power or reset, so set it up again.
  if (_ready && readReg(REG_OP_MODE) == MODE_RX) return true;
  return begin();
}

void EasyLora::applySettings() {
  writeReg(REG_OP_MODE, MODE_SLEEP);  // LoRa mode can only be selected in sleep
  delay(10);

  uint32_t frf = (uint32_t)(_mhz * 16384.0 + 0.5);  // step = 32 MHz / 2^19
  writeReg(REG_FRF_MSB, frf >> 16);
  writeReg(REG_FRF_MID, frf >> 8);
  writeReg(REG_FRF_LSB, frf);

  writeReg(REG_FIFO_TX_BASE, 0);
  writeReg(REG_FIFO_RX_BASE, 0);
  writeReg(REG_LNA, 0x20);                       // maximum receive gain
  writeReg(REG_MODEM_CONFIG_1, 0x72);            // 125 kHz, coding 4/5, explicit header
  writeReg(REG_MODEM_CONFIG_2, (_sf << 4) | 0x04);         // spreading factor, CRC on
  writeReg(REG_MODEM_CONFIG_3, _sf >= 11 ? 0x0C : 0x04);   // auto gain; slow-symbol mode
  writeReg(REG_SYNC_WORD, _network);
  writeReg(REG_PA_CONFIG, 0x80 | (_dBm - 2));    // RA-02 antenna is on PA_BOOST

  listen();
}

void EasyLora::listen() {
  writeReg(REG_OP_MODE, MODE_STANDBY);
  writeReg(REG_IRQ_FLAGS, 0xFF);
  writeReg(REG_OP_MODE, MODE_RX);
}

void EasyLora::sleep() {
  if (ensureReady()) writeReg(REG_OP_MODE, MODE_SLEEP);
}

// ---------------------------------------------------------------- settings

void EasyLora::pins(int nss, int rst) {
  _nss = nss;
  _rst = rst;
  _ready = false;
}

void EasyLora::frequency(float mhz) {
  _mhz = constrain(mhz, 410.0f, 525.0f);
  if (_ready) applySettings();
}

void EasyLora::power(int dBm) {
  _dBm = constrain(dBm, 2, 17);
  if (_ready) applySettings();
}

void EasyLora::range(int level) {
  _sf = constrain(level, 7, 12);
  if (_ready) applySettings();
}

void EasyLora::network(uint8_t id) {
  _network = id;
  if (_ready) applySettings();
}

// ---------------------------------------------------------------- sending

bool EasyLora::startPacket() {
  if (!ensureReady()) return false;
  writeReg(REG_OP_MODE, MODE_STANDBY);
  writeReg(REG_FIFO_ADDR_PTR, 0);
  _length = 0;
  _headerLength = 0;
  return true;
}

size_t EasyLora::write(uint8_t c) {
  if (_length <= MAX_PACKET) _length++;    // stops at 256, meaning "too long"
  if (_length > MAX_PACKET) return 0;
  writeReg(REG_FIFO, c);
  return 1;
}

bool EasyLora::finishPacket() {
  if (_length == _headerLength || _length > MAX_PACKET) {
    listen();
    return false;
  }

  writeReg(REG_PAYLOAD_LENGTH, _length);
  writeReg(REG_IRQ_FLAGS, 0xFF);
  writeReg(REG_OP_MODE, MODE_TX);

  // Longer than a full 255-byte packet takes at each range level.
  uint32_t timeout = 500UL << (_sf - 7);
  uint32_t start = millis();
  while (!(readReg(REG_IRQ_FLAGS) & IRQ_TX_DONE)) {
    if (millis() - start > timeout) {
      _ready = false;  // forces a full restart on the next call
      return false;
    }
    yield();
  }

  listen();
  return true;
}

// ---------------------------------------------------------------- confirmed sending

void EasyLora::writeHeader(uint8_t to, uint8_t type, uint16_t sequence) {
  write(HEADER_MARK);
  write(to);
  write(_address);
  write(type);
  write((uint8_t)(sequence >> 8));
  write((uint8_t)sequence);
  // A confirmation is only a header, so it must not count as "empty".
  _headerLength = (type == TYPE_DATA) ? HEADER_SIZE : 0;
}

uint8_t EasyLora::noise() {
  uint8_t value = 0;
  for (uint8_t i = 0; i < 8; i++) {
    value = (value << 1) | (readReg(REG_RSSI_WIDEBAND) & 1);
    delay(1);
  }
  return value;
}

void EasyLora::nextSequence() {
  // Start at a random number. Starting at 0 after every reset could make a
  // new message look like a repeat of an old one.
  if (!_sequenceStarted && ensureReady()) {
    _sequence = ((uint16_t)noise() << 8) | noise();
    _sequenceStarted = true;
  }
  _sequence++;
}

void EasyLora::pauseBeforeRetry() {
  // A random pause, so two radios that sent together do not collide again.
  if (ensureReady()) delay((uint32_t)(noise() & 0x3F) << (_sf - 7));
}

bool EasyLora::waitForConfirmation(uint8_t to) {
  // Air time of a confirmation, plus time for the other sketch to react.
  uint32_t timeout = 200 + (60UL << (_sf - 7));
  uint32_t start = millis();

  while (millis() - start <= timeout) {
    uint8_t length;
    if (packetArrived(length) && length == HEADER_SIZE) {
      uint8_t h[HEADER_SIZE];
      for (uint8_t i = 0; i < HEADER_SIZE; i++) h[i] = readReg(REG_FIFO);
      uint16_t sequence = ((uint16_t)h[4] << 8) | h[5];
      if (h[0] == HEADER_MARK && h[1] == _address && h[3] == TYPE_CONFIRM &&
          sequence == _sequence && (to == EVERYONE || h[2] == to)) {
        return true;
      }
    }
    yield();
  }
  return false;
}

// ---------------------------------------------------------------- receiving

// True if an undamaged packet is waiting. Points the radio buffer at it.
bool EasyLora::packetArrived(uint8_t &length) {
  uint8_t irq = readReg(REG_IRQ_FLAGS);
  if (!(irq & IRQ_RX_DONE)) return false;
  writeReg(REG_IRQ_FLAGS, 0xFF);
  if (irq & IRQ_CRC_ERROR) return false;  // damaged in the air: drop it

  length = readReg(REG_RX_BYTES);
  writeReg(REG_FIFO_ADDR_PTR, readReg(REG_FIFO_RX_CURRENT));
  return true;
}

bool EasyLora::alreadyReceived(uint8_t from, uint16_t sequence) {
  for (uint8_t i = 0; i < _seenCount; i++) {
    if (_seenFrom[i] == from) {
      if (_seenSequence[i] == sequence) return true;
      _seenSequence[i] = sequence;
      return false;
    }
  }
  _seenFrom[_seenNext] = from;
  _seenSequence[_seenNext] = sequence;
  _seenNext = (_seenNext + 1) % REMEMBERED;
  if (_seenCount < REMEMBERED) _seenCount++;
  return false;
}

bool EasyLora::receive(String &msg) {
  uint8_t length;
  if (!ensureReady() || !packetArrived(length)) return false;

  float snr = (int8_t)readReg(REG_PKT_SNR) / 4.0;
  int rssi = -164 + readReg(REG_PKT_RSSI);
  if (snr < 0) rssi += (int)snr;

  int from = -1;
  bool confirm = false;
  uint16_t sequence = 0;
  uint8_t c = length ? readReg(REG_FIFO) : 0;

  if (length >= HEADER_SIZE && c == HEADER_MARK) {
    uint8_t to = readReg(REG_FIFO);
    from = readReg(REG_FIFO);
    uint8_t type = readReg(REG_FIFO);
    sequence = (uint16_t)readReg(REG_FIFO) << 8;
    sequence |= readReg(REG_FIFO);
    if (type != TYPE_DATA || (to != _address && to != EVERYONE)) return false;
    confirm = true;
    length -= HEADER_SIZE;
    if (length) c = readReg(REG_FIFO);
  }

  String text;
  text.reserve(length);
  for (uint8_t i = 0; i < length; i++) {
    text += (char)c;
    if (i + 1 < length) c = readReg(REG_FIFO);
  }

  if (confirm) {
    if (startPacket()) {
      writeHeader(from, TYPE_CONFIRM, sequence);
      finishPacket();
    }
    if (alreadyReceived(from, sequence)) return false;
  }

  msg = text;
  _snr = snr;
  _rssi = rssi;
  _from = from;
  return true;
}

bool EasyLora::receive(String &msg, uint32_t waitMs) {
  uint32_t start = millis();
  do {
    if (receive(msg)) return true;
    yield();
  } while (millis() - start < waitMs);
  return false;
}

String EasyLora::part(const String &msg, int index) {
  int start = 0;
  while (index-- > 0) {
    start = msg.indexOf(',', start) + 1;
    if (start == 0) return String("");  // the message has fewer values
  }
  int end = msg.indexOf(',', start);
  return end < 0 ? msg.substring(start) : msg.substring(start, end);
}

// ---------------------------------------------------------------- SPI

uint8_t EasyLora::transfer(uint8_t address, uint8_t value) {
  SPI.beginTransaction(radioSPI);
  digitalWrite(_nss, LOW);
  SPI.transfer(address);
  uint8_t result = SPI.transfer(value);
  digitalWrite(_nss, HIGH);
  SPI.endTransaction();
  return result;
}

uint8_t EasyLora::readReg(uint8_t reg) { return transfer(reg & 0x7F, 0); }
void EasyLora::writeReg(uint8_t reg, uint8_t value) { transfer(reg | 0x80, value); }
