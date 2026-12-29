// Runs the library against two simulated SX1278 radios. No hardware needed:
//   cd extras/test && g++ -std=c++11 -I. test.cpp -o test && ./test
#include <cassert>
#include <cmath>
#include "../../src/EasyLora_By_T2.cpp"
uint32_t now = 0;
void (*hook)() = nullptr;
bool inHook = false;
SPIClass SPI;
struct Chip {
  int nss, rst;
  uint8_t r[128], fifo[256];
  uint8_t rxw = 0;
  bool sel = false, first = true;
  uint8_t addr = 0;
  bool present = true, stuck = false, corrupt = false;
  Chip(int n, int t) : nss(n), rst(t) { reset(); }
  void reset() {
    memset(r, 0, 128);
    r[1] = 0x09;
    r[0x42] = 0x12;
  }
  uint8_t xfer(uint8_t b);
};
Chip A(10, 9), B(20, 21);
Chip* chips[] = {&A, &B};
bool match(Chip& a, Chip& b) {
  for (int k : {6, 7, 8, 0x1D, 0x39})
    if (a.r[k] != b.r[k]) return false;
  return (a.r[0x1E] >> 4) == (b.r[0x1E] >> 4);
}
int dropNext = 0;
void air(Chip& t) {
  if (dropNext > 0) {
    dropNext--;
    return;
  }
  for (Chip* c : chips)
    if (c != &t && c->r[1] == 0x85 && match(t, *c)) {
      c->r[0x10] = c->rxw;
      for (int i = 0; i < t.r[0x22]; i++) c->fifo[c->rxw++] = t.fifo[(uint8_t)(t.r[0x0E] + i)];
      c->r[0x13] = t.r[0x22];
      c->r[0x12] |= 0x40 | (t.corrupt ? 0x20 : 0);
      c->r[0x19] = (uint8_t)-20;
      c->r[0x1A] = 100;
    }
}
uint8_t Chip::xfer(uint8_t b) {
  if (!present) return 0xFF;
  if (first) {
    addr = b;
    first = false;
    return 0;
  }
  uint8_t g = addr & 0x7F;
  if (addr & 0x80) {
    if (g == 0) {
      fifo[r[0x0D]++] = b;
      return 0;
    }
    if (g == 0x12) {
      r[g] &= ~b;
      return 0;
    }
    if (g == 1) {
      if ((b & 0x80) != (r[1] & 0x80) &&
          (r[1] & 7) !=
              0) { /* LoRa bit only changes in sleep; model the write of mode bits then the flag */
        if ((b & 7) != 0) return 0;
      }
      r[1] = b;
      if (b == 0x85) rxw = r[0x0F];
      if (b == 0x83 && !stuck) {
        air(*this);
        r[0x12] |= 8;
        r[1] = 0x81;
      }
      return 0;
    }
    r[g] = b;
    return 0;
  }
  if (g == 0x2C) return rand();
  return g == 0 ? fifo[r[0x0D]++] : r[g];
}
void digitalWrite(int p, int v) {
  for (Chip* c : chips) {
    if (p == c->nss) {
      c->sel = !v;
      c->first = true;
    }
    if (p == c->rst && !v) c->reset();
  }
}
uint8_t SPIClass::transfer(uint8_t b) {
  uint8_t o = 0xFF;
  int n = 0;
  for (Chip* c : chips)
    if (c->sel) {
      o = c->xfer(b);
      n++;
    }
  assert(n == 1);
  return o;
}
#define CHECK(x)                                  \
  do {                                            \
    if (!(x)) {                                   \
      printf("FAIL line %d: %s\n", __LINE__, #x); \
      return 1;                                   \
    }                                             \
    n++;                                          \
  } while (0)
EasyLora g;
std::string log_;
int got = 0;
bool dropAck = false;
void pump() {
  String m;
  if (dropAck && (B.r[0x12] & 0x40)) {
    dropNext = 1;
    dropAck = false;
  }
  if (g.receive(m)) {
    log_ += m.s + ";";
    got++;
  }
}
int main() {
  int n = 0;
  g.pins(20, 21);
  String m;
  CHECK(!g.receive(m));
  CHECK(receive().s == "");
  CHECK(A.r[6] == 0x6C && A.r[7] == 0x40 && A.r[8] == 0);  // 433.000 MHz
  CHECK(send("Hello"));
  CHECK(g.receive(m) && m.s == "Hello");
  CHECK(!g.receive(m));
  CHECK(g.snr() == -5 && g.rssi() == -69);
  CHECK(send(1, 24.5f, -3.14159, 'x', String("s"), 7UL));
  CHECK(g.receive(m) && m.s == "1,24.50,-3.14,x,s,7");
  CHECK(g.send("ack"));
  CHECK(receive(m) && m.s == "ack");  // both directions
  std::string big(255, 'z');
  CHECK(send(big.c_str()));
  CHECK(g.receive(m) && m.s == big);
  for (int i = 0; i < 300; i++) {
    CHECK(send("n", i));
    CHECK(g.receive(m) && m.s == "n," + std::to_string(i));
  }  // FIFO wrap
  big += "z";
  CHECK(!send(big.c_str()));
  big += std::string(70000, 'q');
  CHECK(!send(big.c_str()));
  CHECK(!g.receive(m));
  CHECK(!send(""));
  CHECK(send("after"));
  CHECK(g.receive(m) && m.s == "after");
  A.corrupt = true;
  CHECK(send("bad"));
  CHECK(!g.receive(m));
  A.corrupt = false;
  B.reset();
  CHECK(!g.receive(m));
  CHECK(send("healed"));
  CHECK(g.receive(m) && m.s == "healed");  // brown-out recovery
  RA02.range(12);
  CHECK(A.r[0x1E] == 0xC4 && A.r[0x26] == 0x0C);
  CHECK(send("sf"));
  CHECK(!g.receive(m));
  g.range(12);
  CHECK(send("sf"));
  CHECK(g.receive(m) && m.s == "sf");
  RA02.network(0x34);
  CHECK(send("x"));
  CHECK(!g.receive(m));
  RA02.network(0x12);
  RA02.power(99);
  CHECK(A.r[9] == 0x8F);
  RA02.power(-5);
  CHECK(A.r[9] == 0x80);
  A.stuck = true;
  uint32_t t = now;
  CHECK(!send("t"));
  CHECK(now - t < 17000);
  A.stuck = false;
  CHECK(send("t2"));
  CHECK(g.receive(m) && m.s == "t2");
  A.present = false;
  CHECK(!RA02.begin());
  CHECK(!send("q"));
  A.present = true;
  CHECK(send("q"));
  // ---- v1.1
  RA02.range(7);
  g.range(7);
  while (g.receive(m));
  while (receive(m));
  hook = pump;
  CHECK(sendSure("sure", 7));
  CHECK(log_ == "sure,7;");
  CHECK(g.from() == 0);
  log_ = "";
  got = 0;
  dropNext = 2;
  CHECK(sendSure("retry"));
  CHECK(log_ == "retry;");  // data lost twice
  log_ = "";
  got = 0;
  dropAck = true;
  CHECK(sendSure("ackloss"));
  CHECK(log_ == "ackloss;");  // ack lost: delivered once
  log_ = "";
  CHECK(sendSure("same"));
  CHECK(sendSure("same"));
  CHECK(log_ == "same;same;");
  for (int i = 0; i < 200; i++) {
    log_ = "";
    dropNext = rand() % 3;
    dropAck = rand() % 2;
    if (dropNext) dropAck = false;
    CHECK(sendSure("r", i));
    CHECK(log_ == "r," + std::to_string(i) + ";");
  }
  log_ = "";
  for (int i = 0; i < 200; i++) {
    EasyLora fresh;
    CHECK(fresh.sendSure("boot"));
  }
  CHECK(log_.size() >= 199 * 5);  // rebooting sender
  RA02.address(1);
  g.address(2);
  log_ = "";
  CHECK(sendTo(2, "two", 3.5f));
  CHECK(log_ == "two,3.50;" && g.from() == 1);
  log_ = "";
  uint32_t t0 = now;
  CHECK(!sendTo(3, "three"));
  CHECK(log_ == "");
  printf("no-answer give-up: %u ms\n", now - t0);
  std::string p(249, 'p');
  log_ = "";
  CHECK(sendSure(p.c_str()));
  CHECK(log_ == p + ";");
  p += "p";
  CHECK(!sendSure(p.c_str()));
  CHECK(!sendSure(""));
  CHECK(send("plain"));
  hook = nullptr;
  CHECK(g.receive(m) && m.s == "plain" && g.from() == -1);
  hook = nullptr;
  CHECK(!sendSure("nobody"));
  while (g.receive(m));
  while (receive(m));
  t0 = now;
  CHECK(!receive(m, 500));
  CHECK(now - t0 >= 500 && now - t0 < 520);
  CHECK(g.send("w"));
  CHECK(receive(m, 500) && m.s == "w");
  CHECK(send("\x01"));
  CHECK(g.receive(m) && m.s == "\x01");
  CHECK(EasyLora::number("1.5,-2.25,3", 1) == -2.25f && EasyLora::part("a,,c", 1).s == "" &&
        EasyLora::part("a,,c", 2).s == "c" && EasyLora::part("a", 1).s == "" &&
        EasyLora::part("a", 0).s == "a");
  RA02.sleep();
  CHECK(A.r[1] == 0x80);
  CHECK(send("awake"));
  CHECK(g.receive(m) && m.s == "awake");
  CHECK(g.send("yo") && receive(m) && m.s == "yo");
  printf("PASS %d checks\n", n);
}
