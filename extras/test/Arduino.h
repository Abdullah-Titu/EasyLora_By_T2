// Host mock: enough of Arduino to run the library against simulated SX1278 chips
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#include <cstring>
#include <algorithm>
#define OUTPUT 1
#define HIGH 1
#define LOW 0
#define constrain(x, a, b) ((x) < (a) ? (a) : ((x) > (b) ? (b) : (x)))
struct String {
  std::string s;
  String(const char* c = "") : s(c) {}
  String(double v, int d) {
    char b[40];
    snprintf(b, 40, "%.*f", d, v);
    s = b;
  }
  void reserve(int) {}
  String& operator+=(char c) {
    s += c;
    return *this;
  }
  size_t length() const { return s.size(); }
  int indexOf(char c, int f) const {
    auto p = s.find(c, f);
    return p == std::string::npos ? -1 : (int)p;
  }
  String substring(int a) const { return String(s.substr(a).c_str()); }
  String substring(int a, int b) const { return String(s.substr(a, b - a).c_str()); }
  float toFloat() const { return atof(s.c_str()); }
};
struct Print {
  virtual ~Print() {}
  virtual size_t write(uint8_t) = 0;
  size_t write(const char* c) {
    size_t n = 0;
    while (*c) n += write((uint8_t)*c++);
    return n;
  }
  void print(const char* c) { write(c); }
  void print(const String& x) { write(x.s.c_str()); }
  void print(char c) { write((uint8_t)c); }
  void print(int v) { write(std::to_string(v).c_str()); }
  void print(unsigned long v) { write(std::to_string(v).c_str()); }
  void print(double v, int d = 2) { print(String(v, d)); }
};
extern uint32_t now;
inline uint32_t millis() { return now; }
inline void delay(uint32_t d) { now += d; }
extern void (*hook)();
extern bool inHook;
inline void yield() {
  now++;
  if (hook && !inHook) {
    inHook = true;
    hook();
    inHook = false;
  }
}
inline void pinMode(int, int) {}
void digitalWrite(int pin, int v);
