// Arduino Mega + 3.2" 16-bit Mega TFT shield (MCUFRIEND_kbv): shows N6 detections (boxes + stats), no camera picture.
// Setup (verified 2026-11-08): in MCUFRIEND_kbv/utility enable BOTH
//   mcufriend_shield.h  line 1:  #define USE_SPECIAL
//   mcufriend_special.h        :  #define USE_MEGA_16BIT_SHIELD   (all other USE_ lines stay commented)
// Link from the N6: N6 USART3 TX (Arduino D1, PD8) -> Mega RX1 (pin 19), GND-GND, 115200 8N1.
// NEVER connect Mega TX1 (5 V) to an N6 pin. Receive-only.
// Data from the N6:  "F,<id>,<ms>,<W>,<H>,<n>[,x,y,w,h,score_pct]*\n"   W,H = 320,240; up to 6 boxes
// Test with no N6: type an F line into the Arduino Serial Monitor (115200, "Newline"), e.g.
//   F,1,49,320,240,2,17,48,28,40,80,64,53,19,49,78
#include <MCUFRIEND_kbv.h>
MCUFRIEND_kbv tft;

#define BLACK 0x0000
#define GREEN 0x07E0
#define WHITE 0xFFFF
#define GREY  0x7BEF
const int VIEW_W = 320, VIEW_H = 240;     // drawing area on the 480x320 landscape screen
const int MAXB = 6;

char line[200];
uint8_t len = 0;

// Parse the next comma-separated integer; returns false when the line ends early.
static bool nextInt(char *&p, long &v) {
  if (!*p) return false;
  char *e;
  v = strtol(p, &e, 10);
  if (e == p) return false;
  p = (*e == ',') ? e + 1 : e;
  return true;
}

static void drawBox(int x, int y, int w, int h, uint16_t c) {
  tft.drawRect(x, y, w, h, c);
  tft.drawRect(x + 1, y + 1, w - 2, h - 2, c);
}

static void drawStats(long id, long ms, long n) {
  tft.fillRect(VIEW_W + 12, 0, 480 - VIEW_W - 12, VIEW_H, BLACK);
  tft.setTextColor(WHITE); tft.setTextSize(2);
  tft.setCursor(VIEW_W + 14, 10);  tft.print("STM32N6");
  tft.setCursor(VIEW_W + 14, 50);  tft.print("infer");
  tft.setCursor(VIEW_W + 14, 72);  tft.print(ms); tft.print(" ms");
  tft.setCursor(VIEW_W + 14, 112); tft.print("people");
  tft.setCursor(VIEW_W + 14, 134); tft.print(n);
  tft.setCursor(VIEW_W + 14, 174); tft.print("frame");
  tft.setCursor(VIEW_W + 14, 196); tft.print(id);
}

void handleLine(char *s) {
  if (s[0] != 'F' || s[1] != ',') return;
  char *p = s + 2;
  long id, ms, W, H, n;
  if (!nextInt(p, id) || !nextInt(p, ms) || !nextInt(p, W) || !nextInt(p, H) || !nextInt(p, n)) return;
  if (W <= 0 || H <= 0 || n < 0) return;
  if (n > MAXB) n = MAXB;

  tft.fillRect(1, 1, VIEW_W - 2, VIEW_H - 2, BLACK);   // clear old boxes

  for (int i = 0; i < n; i++) {
    long x, y, w, h, sc;
    if (!nextInt(p, x) || !nextInt(p, y) || !nextInt(p, w) || !nextInt(p, h) || !nextInt(p, sc)) break;
    int sx = (int)(x * VIEW_W / W), sy = (int)(y * VIEW_H / H);
    int sw = (int)(w * VIEW_W / W), sh = (int)(h * VIEW_H / H);
    if (sw < 4) sw = 4;
    if (sh < 4) sh = 4;
    if (sx < 0) sx = 0;
    if (sy < 0) sy = 0;
    if (sx + sw > VIEW_W) sw = VIEW_W - sx;
    if (sy + sh > VIEW_H) sh = VIEW_H - sy;
    drawBox(sx, sy, sw, sh, GREEN);
    tft.setTextColor(GREEN); tft.setTextSize(1);
    tft.setCursor(sx + 3, sy > 10 ? sy - 10 : sy + sh + 2);
    tft.print(sc); tft.print("%");
  }
  tft.drawRect(0, 0, VIEW_W, VIEW_H, GREY);
  drawStats(id, ms, n);
}

static void feed(char c) {
  if (c == '\n') { line[len] = 0; if (len) handleLine(line); len = 0; }
  else if (c == '\r') { }
  else if (len < sizeof(line) - 1) line[len++] = c;
  else len = 0;                           // overflow: drop this line, resync on the next newline
}

void setup() {
  Serial.begin(115200);                   // USB: type test lines here
  Serial1.begin(115200);                  // N6 on RX1 (pin 19)
  uint16_t id = tft.readID();
  if (id == 0xD3D3) id = 0x9481;
  tft.begin(id);
  tft.setRotation(1);                     // landscape 480x320; use 3 if upside down
  tft.fillScreen(BLACK);
  tft.drawRect(0, 0, VIEW_W, VIEW_H, GREY);
  tft.setTextColor(WHITE); tft.setTextSize(2);
  tft.setCursor(VIEW_W + 14, 10); tft.print("waiting");
  tft.setCursor(VIEW_W + 14, 32); tft.print("for N6");
}

void loop() {
  while (Serial1.available()) feed(Serial1.read());
  while (Serial.available()) feed(Serial.read());
}
