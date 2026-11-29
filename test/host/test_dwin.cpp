// Host-side unit tests for DwinDgus (no hardware needed).
//
// Build and run:
//   g++ -std=c++11 -Wall -Wextra -I. -I../../src test_dwin.cpp ../../src/DwinDgus.cpp -o test_dwin
//   ./test_dwin
//
// Expected frames are the ones the CR-10S Pro V2 firmware (LCD_RTS.cpp) puts on the wire.
#include "Arduino.h"
#include "DwinDgus.h"
#include <stdio.h>

uint32_t g_fakeMillis = 0;
static int g_fail = 0, g_pass = 0;

#define CHECK(cond) do { if (cond) g_pass++; else { g_fail++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

typedef std::vector<uint8_t> Bytes;

static void expectTx(MockStream& s, const Bytes& want, int line) {
    if (s.tx == want) {
        g_pass++;
    } else {
        g_fail++;
        printf("FAIL line %d: tx mismatch\n  got :", line);
        for (size_t i = 0; i < s.tx.size(); i++) printf(" %02X", s.tx[i]);
        printf("\n  want:");
        for (size_t i = 0; i < want.size(); i++) printf(" %02X", want[i]);
        printf("\n");
    }
    s.clearTx();
}
#define EXPECT_TX(s, ...) expectTx(s, Bytes(__VA_ARGS__), __LINE__)

static int g_events;
static uint16_t g_evAddr, g_evVal;
static int g_userTag;
static void onVar(uint16_t addr, const uint16_t* w, uint8_t n, void* user) {
    g_events++;
    g_evAddr = addr;
    g_evVal = n ? w[0] : 0;
    g_userTag = user ? *(int*)user : -1;
}

int main() {
    MockStream s;
    DwinDgus d(s);
    d.begin();

    // ---- frame encoding ----
    d.writeWord(0x1000, 0x1234);       EXPECT_TX(s, {0x5A,0xA5,0x05,0x82,0x10,0x00,0x12,0x34});
    d.writeInt16(0x1000, -2);          EXPECT_TX(s, {0x5A,0xA5,0x05,0x82,0x10,0x00,0xFF,0xFE});
    d.writeDWord(0x1000, 0x12345678);  EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x10,0x00,0x12,0x34,0x56,0x78});
    d.setPage(2);                      EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x00,0x84,0x5A,0x01,0x00,0x02});
    d.reset();                         EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x00,0x04,0x55,0xAA,0x5A,0xA5});
    d.reset(true);                     EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x00,0x04,0x55,0xAA,0x5A,0x5A});
    d.setBrightness(100);              EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x00,0x82,0x64,0x64,0x0B,0xB8});
    d.setBacklight(80, 10, 5);         EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x00,0x82,0x50,0x0A,0x01,0xF4});
    d.sleep();                         EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x00,0x82,0x00,0x00,0x0B,0xB8});
    d.wake();                          EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x00,0x82,0x64,0x64,0x0B,0xB8});
    d.playSound(6, 4, 0x80);           EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x00,0xA0,0x06,0x04,0x80,0xA0});
    d.setVolume(0x80);                 EXPECT_TX(s, {0x5A,0xA5,0x05,0x82,0x00,0xA1,0x80,0x00});
    d.writeRegister(0x02, 5);          EXPECT_TX(s, {0x5A,0xA5,0x03,0x80,0x02,0x05});
    d.writeBytes(0x3000, (const uint8_t*)"AB", 2);
                                       EXPECT_TX(s, {0x5A,0xA5,0x05,0x82,0x30,0x00,'A','B'});
    uint16_t ws[3] = {1, 2, 3};
    d.writeWords(0x4000, ws, 3);       EXPECT_TX(s, {0x5A,0xA5,0x09,0x82,0x40,0x00,0,1,0,2,0,3});

    // ---- text ----
    d.writeText(0x2000, "Hi", 6);      EXPECT_TX(s, {0x5A,0xA5,0x09,0x82,0x20,0x00,'H','i',0,0,0,0});
    d.writeText(0x2000, "Hello", 4);   EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x20,0x00,'H','e','l','l'});
    d.writeText(0x2000, "abc", 5);     EXPECT_TX(s, {0x5A,0xA5,0x09,0x82,0x20,0x00,'a','b','c',0,0,0});
    d.writeText(0x2000, "Hi", 0, DWIN_TEXT_FFFF);
                                       EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x20,0x00,'H','i',0xFF,0xFF});
    d.writeText(0x2000, "Hi");         EXPECT_TX(s, {0x5A,0xA5,0x05,0x82,0x20,0x00,'H','i'});
    d.clearText(0x2000, 4);            EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x20,0x00,0,0,0,0});
    d.writeTextf(0x2000, 0, "T=%d", 25);
                                       EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x20,0x00,'T','=','2','5'});
    d.writeTextFloat(0x2000, 3.14159f, 2);
                                       EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x20,0x00,'3','.','1','4'});
    d.writeTextFloat(0x2000, -1.5f, 1);
                                       EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x20,0x00,'-','1','.','5'});
    d.writeTextFloat(0x2000, -0.004f, 2);
                                       EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x20,0x00,'0','.','0','0'});
    d.writeTextFloat(0x2000, 7.0f, 0); EXPECT_TX(s, {0x5A,0xA5,0x04,0x82,0x20,0x00,'7'});
    const char* items[] = {"a.gcode", "b.gcode"};
    d.writeTextList(0x200A, 10, items, 2, 4);
    EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x20,0x0A,'a','.','g','c',
                  0x5A,0xA5,0x07,0x82,0x20,0x14,'b','.','g','c'});
    CHECK(d.writeText(0x2000, nullptr) == DWIN_BAD_ARG);
    s.clearTx();

    // ---- fixed point ----
    d.writeFixed(0x1026, 0.25f, 2);    EXPECT_TX(s, {0x5A,0xA5,0x05,0x82,0x10,0x26,0x00,0x19});
    d.writeFixed(0x1026, -1.5f, 1);    EXPECT_TX(s, {0x5A,0xA5,0x05,0x82,0x10,0x26,0xFF,0xF1});
    d.writeFixed(0x1026, 100000.0f, 2);EXPECT_TX(s, {0x5A,0xA5,0x05,0x82,0x10,0x26,0x7F,0xFF});
    d.writeFixed(0x1100, 1.234f, 3, true);
                                       EXPECT_TX(s, {0x5A,0xA5,0x07,0x82,0x11,0x00,0x00,0x00,0x04,0xD2});

    // ---- clear words: 20 words go out as 16 + 4 ----
    d.clearWords(0x5000, 20);
    {
        Bytes want;
        const uint8_t h1[] = {0x5A,0xA5,0x23,0x82,0x50,0x00};
        want.insert(want.end(), h1, h1 + 6);
        want.insert(want.end(), 32, 0);
        const uint8_t h2[] = {0x5A,0xA5,0x0B,0x82,0x50,0x10};
        want.insert(want.end(), h2, h2 + 6);
        want.insert(want.end(), 8, 0);
        expectTx(s, want, __LINE__);
    }

    // ---- reading: request + reply ----
    s.onTx = [&](const Bytes& tx) {
        if (tx.size() == 7 && tx[3] == 0x83 && tx[4] == 0x10 && tx[5] == 0x36)
            s.inject({0x5A,0xA5,0x06,0x83,0x10,0x36,0x01,0x00,0xD7});
        if (tx.size() == 6 && tx[3] == 0x81 && tx[4] == 0x14)
            s.inject({0x5A,0xA5,0x05,0x81,0x14,0x02,0x00,0x07});
    };
    uint16_t v = 0;
    CHECK(d.readWord(0x1036, v) == DWIN_OK);
    CHECK(v == 215);
    EXPECT_TX(s, {0x5A,0xA5,0x04,0x83,0x10,0x36,0x01});
    uint16_t page = 0;
    CHECK(d.getPage(page) == DWIN_OK);
    CHECK(page == 7);
    EXPECT_TX(s, {0x5A,0xA5,0x03,0x81,0x14,0x02});

    // ---- no reply -> timeout ----
    s.onTx = nullptr;
    CHECK(d.readWord(0x1111, v) == DWIN_TIMEOUT);
    CHECK(d.ping() == false);
    s.clearTx();
    CHECK(d.readWords(0x1000, nullptr, 1) == DWIN_BAD_ARG);

    // ---- touch events: handler table, default callback, resync ----
    int tagA = 11;
    g_events = 0;
    CHECK(d.attachHandler(0x1004, onVar, &tagA));
    s.inject({0x00,0x13,0x5A,0x5A,0xA5,0x06,0x83,0x10,0x04,0x01,0x00,0x01});   // noise + frame
    CHECK(d.poll());
    CHECK(g_events == 1);
    CHECK(g_evAddr == 0x1004);
    CHECK(g_evVal == 1);
    CHECK(g_userTag == 11);

    g_events = 0;
    s.inject({0x5A,0xA5,0x06,0x83,0x20,0x0A,0x01,0x00,0x05});                  // no handler, no default
    d.poll();
    CHECK(g_events == 0);
    d.setCallback(onVar, nullptr);
    s.inject({0x5A,0xA5,0x06,0x83,0x20,0x0A,0x01,0x00,0x05});
    d.poll();
    CHECK(g_events == 1 && g_evAddr == 0x200A && g_evVal == 5 && g_userTag == -1);

    // frame split over two poll() calls
    g_events = 0;
    s.inject({0x5A,0xA5,0x06,0x83,0x10});
    CHECK(!d.poll());
    s.inject({0x04,0x01,0x00,0x02});
    CHECK(d.poll());
    CHECK(g_events == 1 && g_evVal == 2);

    // stalled half frame is dropped, next frame still parses
    uint32_t bad0 = d.framesDropped();
    s.inject({0x5A,0xA5,0x06,0x83,0x10});
    d.poll();
    g_fakeMillis += 200;
    d.poll();
    CHECK(d.framesDropped() == bad0 + 1);
    g_events = 0;
    s.inject({0x5A,0xA5,0x06,0x83,0x10,0x04,0x01,0x00,0x09});
    d.poll();
    CHECK(g_events == 1 && g_evVal == 9);

    // oversize frame is skipped without losing sync
    uint32_t bad1 = d.framesDropped();
    s.inject({0x5A,0xA5,0xF0});
    for (int i = 0; i < 0xF0; i++) s.rx.push_back(0x11);
    s.inject({0x5A,0xA5,0x06,0x83,0x10,0x04,0x01,0x00,0x0A});
    g_events = 0;
    d.poll();
    CHECK(d.framesDropped() == bad1 + 1);
    CHECK(g_events == 1 && g_evVal == 10);

    // ---- touch event arriving while a blocking read waits: both are handled ----
    g_events = 0;
    s.onTx = [&](const Bytes& tx) {
        if (tx.size() == 7 && tx[3] == 0x83 && tx[4] == 0x10 && tx[5] == 0x36) {
            s.inject({0x5A,0xA5,0x06,0x83,0x10,0x04,0x01,0x00,0x07});          // touch first
            s.inject({0x5A,0xA5,0x06,0x83,0x10,0x36,0x01,0x00,0x64});          // then the reply
        }
    };
    CHECK(d.readWord(0x1036, v) == DWIN_OK);
    CHECK(v == 100);
    CHECK(g_events == 1 && g_evAddr == 0x1004 && g_evVal == 7);
    s.onTx = nullptr;
    s.clearTx();

    // ---- 32-bit and text reads ----
    s.onTx = [&](const Bytes& tx) {
        if (tx.size() == 7 && tx[3] == 0x83 && tx[4] == 0x20)
            s.inject({0x5A,0xA5,0x0C,0x83,0x20,0x00,0x04,'A','B','C','D',0xFF,0xFF,0x00,0x00});
        if (tx.size() == 7 && tx[3] == 0x83 && tx[4] == 0x30)
            s.inject({0x5A,0xA5,0x08,0x83,0x30,0x00,0x02,0x12,0x34,0x56,0x78});
    };
    char text[8] = {0};
    CHECK(d.readText(0x2000, text, sizeof(text)) == DWIN_OK);
    CHECK(strcmp(text, "ABCD") == 0);
    s.clearTx();
    uint32_t dw = 0;
    CHECK(d.readDWord(0x3000, dw) == DWIN_OK);
    CHECK(dw == 0x12345678);
    s.onTx = nullptr;
    s.clearTx();

    // ---- acknowledgement mode ----
    d.setAckMode(true);
    s.onTx = [&](const Bytes& tx) {
        if (tx.size() == 8 && tx[3] == 0x82) s.inject({0x5A,0xA5,0x03,0x82,0x4F,0x4B});
    };
    CHECK(d.writeWord(0x1000, 1) == DWIN_OK);
    s.onTx = nullptr;
    CHECK(d.writeWord(0x1000, 1) == DWIN_NO_ACK);
    d.setAckMode(false);
    s.clearTx();

    // ---- handler table ----
    DwinDgus d2(s);
    for (int i = 0; i < DWIN_MAX_HANDLERS; i++) CHECK(d2.attachHandler(0x100 + i, onVar));
    CHECK(!d2.attachHandler(0x999, onVar));
    CHECK(d2.detachHandler(0x100));
    CHECK(d2.attachHandler(0x999, onVar));
    CHECK(!d2.attachHandler(0x1, nullptr));

    // ---- limits ----
    uint8_t big[260] = {0};
    CHECK(d.writeBytes(0x1000, big, 253) == DWIN_TOO_LARGE);
    CHECK(d.writeBytes(0x1000, big, 252) == DWIN_OK);
    CHECK(d.writeBytes(0x1000, big, 0) == DWIN_BAD_ARG);

    printf("%d checks passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
