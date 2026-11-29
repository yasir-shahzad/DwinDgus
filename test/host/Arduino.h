// Minimal Arduino API shim so the library core can be unit-tested on a PC.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <string>
#include <vector>
#include <deque>
#include <functional>
#include <initializer_list>

typedef uint8_t byte;

// Fake clock: every millis() call advances 1 ms so timeouts always terminate.
extern uint32_t g_fakeMillis;
inline uint32_t millis() { return g_fakeMillis++; }
inline void delay(uint32_t ms) { g_fakeMillis += ms; }
inline void yield() {}

class String {
public:
    String(const char* s = "") : _s(s) {}
    const char* c_str() const { return _s.c_str(); }
    size_t length() const { return _s.size(); }
private:
    std::string _s;
};

class Stream {
public:
    virtual ~Stream() {}
    virtual int available() = 0;
    virtual int read() = 0;
    virtual size_t write(uint8_t b) = 0;
    virtual size_t write(const uint8_t* buf, size_t n) {
        for (size_t i = 0; i < n; i++) write(buf[i]);
        return n;
    }
};

class MockStream : public Stream {
public:
    std::vector<uint8_t> tx;                 // everything the library wrote
    std::deque<uint8_t> rx;                  // bytes waiting for the library
    std::function<void(const std::vector<uint8_t>&)> onTx;   // called after each block write
    int available() override { return (int)rx.size(); }
    int read() override {
        if (rx.empty()) return -1;
        uint8_t b = rx.front();
        rx.pop_front();
        return b;
    }
    size_t write(uint8_t b) override { tx.push_back(b); return 1; }
    size_t write(const uint8_t* buf, size_t n) override {
        for (size_t i = 0; i < n; i++) tx.push_back(buf[i]);
        if (onTx) onTx(tx);
        return n;
    }
    void inject(std::initializer_list<uint8_t> bytes) { for (uint8_t b : bytes) rx.push_back(b); }
    void clearTx() { tx.clear(); }
};
