// ESP32-CAM -> STM32N6 over SPI (ESP32 = master), N6 boxes back on MISO, person frames to PC over WiFi.
// Wiring: GPIO14 = SCK, GPIO13 = MOSI, GPIO15 = CS, GPIO12 = MISO (from N6 D12), GND-GND.
// SPI_FRAME_SZ must be the SAME number in the N6 main.c.
// NOT YET COMPILED OR TESTED (written 2026-11-18). Build on the SPI+MISO sketch that worked.
#include "esp_camera.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include <WiFi.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

#define AP_SSID "ESP32CAM"
#define AP_PASS "12345678"
#define PC_IP   "192.168.4.2"   // the PC's address on the ESP32 network (check with ipconfig)
#define PC_PORT 5005
#define RING_N  8               // last 8 JPEGs are kept until their boxes come back
//#define MIN_SEND_MS 200         // at most 5 person frames per second to the PC
#define MIN_SEND_MS 1000

#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27
#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

#define SPI_FRAME_SZ 12288
static spi_device_handle_t spi;
static uint8_t *spi_buf;
static uint8_t *rx_buf;
static uint32_t last_reply_id = 0xFFFFFFFF;

// ---- ring of recent JPEGs + one pending frame for the WiFi task ----
struct Slot { uint32_t id; uint32_t len; uint8_t *buf; };
static Slot ring[RING_N];
static uint8_t *pend_jpeg;
static uint32_t pend_len, pend_id, last_send_ms = 0;
static char pend_box[256];
static int pend_box_len;
static volatile bool pend_ready = false;

static void sender_task(void *arg) {
  for (;;) {
    if (!pend_ready) { vTaskDelay(5 / portTICK_PERIOD_MS); continue; }
    WiFiClient c;
    if (c.connect(PC_IP, PC_PORT, 300)) {
      c.setNoDelay(true);
      c.printf("PERSON,%lu,%lu,%d\n", (unsigned long)pend_id, (unsigned long)pend_len, pend_box_len);
      c.write((const uint8_t *)pend_box, pend_box_len);
      c.write(pend_jpeg, pend_len);
      c.flush();
      c.stop();
      Serial.printf("SENT id=%lu bytes=%lu\n", (unsigned long)pend_id, (unsigned long)pend_len);
    } else {
      Serial.println("PC not reachable");
    }
    pend_ready = false;
  }
}

static uint16_t crc16(const uint8_t *d, size_t n) {
  uint16_t c = 0xFFFF;
  while (n--) {
    c ^= (uint16_t)(*d++) << 8;
    for (int i = 0; i < 8; i++) c = (c & 0x8000) ? (c << 1) ^ 0x1021 : (c << 1);
  }
  return c;
}

void setup() {
  setCpuFrequencyMhz(160);   // less current than 240 MHz
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);   // switch off brownout reset
  Serial.begin(115200);
  delay(500);
  Serial.println("start");
  spi_bus_config_t bus = {};
  bus.mosi_io_num = 13;
  bus.miso_io_num = 12;
  bus.sclk_io_num = 14;
  bus.quadwp_io_num = -1; bus.quadhd_io_num = -1; bus.max_transfer_sz = SPI_FRAME_SZ;
  esp_err_t r1 = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
  spi_device_interface_config_t dev = {};
  dev.clock_speed_hz = 8000000;   // 8 MHz for SPI
  dev.mode = 0; dev.spics_io_num = 15; dev.queue_size = 1;
  esp_err_t r2 = spi_bus_add_device(SPI2_HOST, &dev, &spi);
  // soften the edges, otherwise the data gets corrupted
  gpio_set_drive_capability((gpio_num_t)14, GPIO_DRIVE_CAP_0);
  gpio_set_drive_capability((gpio_num_t)13, GPIO_DRIVE_CAP_0);
  gpio_set_drive_capability((gpio_num_t)15, GPIO_DRIVE_CAP_0);
  Serial.printf("spi init: %d %d\n", (int)r1, (int)r2);
  spi_buf = (uint8_t *)heap_caps_malloc(SPI_FRAME_SZ, MALLOC_CAP_DMA);
  rx_buf = (uint8_t *)heap_caps_malloc(SPI_FRAME_SZ, MALLOC_CAP_DMA);
  Serial.printf("spi_buf=%p\n", spi_buf);

  // ring buffers in PSRAM
  for (int i = 0; i < RING_N; i++) {
    ring[i].id = 0xFFFFFFFF; ring[i].len = 0;
    ring[i].buf = (uint8_t *)heap_caps_malloc(SPI_FRAME_SZ, MALLOC_CAP_SPIRAM);
  }
  pend_jpeg = (uint8_t *)heap_caps_malloc(SPI_FRAME_SZ, MALLOC_CAP_SPIRAM);
  Serial.printf("ring buf0=%p pend=%p\n", ring[0].buf, pend_jpeg);   // must NOT be 0x0


  // WiFi access point (same settings as the working WiFi sketch)
  WiFi.mode(WIFI_AP);
  WiFi.setTxPower(WIFI_POWER_2dBm);
  WiFi.softAP(AP_SSID, AP_PASS);
  delay(1000);
  Serial.print("Access Point IP: "); Serial.println(WiFi.softAPIP());
  xTaskCreatePinnedToCore(sender_task, "sender", 8192, NULL, 1, NULL, 0);

  camera_config_t cfg = {};
  cfg.ledc_channel = LEDC_CHANNEL_0;
  cfg.ledc_timer = LEDC_TIMER_0;
  cfg.pin_d0 = Y2_GPIO_NUM; cfg.pin_d1 = Y3_GPIO_NUM; cfg.pin_d2 = Y4_GPIO_NUM; cfg.pin_d3 = Y5_GPIO_NUM;
  cfg.pin_d4 = Y6_GPIO_NUM; cfg.pin_d5 = Y7_GPIO_NUM; cfg.pin_d6 = Y8_GPIO_NUM; cfg.pin_d7 = Y9_GPIO_NUM;
  cfg.pin_xclk = XCLK_GPIO_NUM; cfg.pin_pclk = PCLK_GPIO_NUM; cfg.pin_vsync = VSYNC_GPIO_NUM;
  cfg.pin_href = HREF_GPIO_NUM; cfg.pin_sccb_sda = SIOD_GPIO_NUM; cfg.pin_sccb_scl = SIOC_GPIO_NUM;
  cfg.pin_pwdn = PWDN_GPIO_NUM; cfg.pin_reset = RESET_GPIO_NUM;
  cfg.xclk_freq_hz = 20000000;
  cfg.pixel_format = PIXFORMAT_JPEG;
  cfg.frame_size = FRAMESIZE_QVGA;
  cfg.jpeg_quality = 12;
  cfg.fb_count = 2;
  cfg.grab_mode = CAMERA_GRAB_LATEST;
  esp_err_t e = esp_camera_init(&cfg);
  Serial.printf("camera init: 0x%x\n", (unsigned)e);
  if (e != ESP_OK) { while (true) delay(1000); }
}

void loop() {
  static uint32_t id = 0;
  static uint32_t nt = 0, nz = 0;
  static uint8_t last_nz[16];
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) { Serial.println("no frame from camera"); return; }
  if (fb->len + 14 > SPI_FRAME_SZ) { Serial.println("frame too big, skipped"); esp_camera_fb_return(fb); return; }
  uint32_t len = fb->len;
  uint16_t crc = crc16(fb->buf, fb->len);
  memcpy(spi_buf, "ZAIN", 4);
  memcpy(spi_buf + 4, &len, 4);
  memcpy(spi_buf + 8, &id, 4);
  memcpy(spi_buf + 12, fb->buf, fb->len);
  memcpy(spi_buf + 12 + fb->len, &crc, 2);

  // keep this JPEG until the N6 boxes for it come back
  Slot &s = ring[id % RING_N];
  if (s.buf) { memcpy(s.buf, fb->buf, fb->len); s.len = fb->len; s.id = id; }

  spi_transaction_t t = {};
  t.length = SPI_FRAME_SZ * 8;
  t.tx_buffer = spi_buf;
  t.rx_buffer = rx_buf;
  uint32_t t0 = micros();
  spi_device_transmit(spi, &t);
  uint32_t spi_ms = (micros() - t0) / 1000;

  // look for the N6 reply "BOXR" in the first 16 bytes
  for (int j = 0; j < 16; j++) {
    if (memcmp(rx_buf + j, "BOXR", 4) == 0) {
      uint8_t k = rx_buf[j + 4];
      uint16_t rc = rx_buf[j + 5] | (rx_buf[j + 6] << 8);
      if (k > 0 && crc16(rx_buf + j + 7, k) == rc) {
        uint32_t rid = 0;
        sscanf((char *)rx_buf + j + 9, "%lu", (unsigned long *)&rid);  // line starts "F,<id>,"
        if (rid != last_reply_id) {
          last_reply_id = rid;
          Serial.printf("REPLY (offset %d, now id=%lu): %.*s", j, (unsigned long)id, (int)k, rx_buf + j + 7);
          // person found: queue that exact JPEG + its box line for the WiFi task
          int n = 0, w = 0, h = 0; unsigned long ms = 0, rid2 = 0;
          if (sscanf((char *)rx_buf + j + 7, "F,%lu,%lu,%d,%d,%d", &rid2, &ms, &w, &h, &n) == 5 && n >= 1) {
            Slot &q = ring[rid % RING_N];
            if (!pend_ready && millis() - last_send_ms >= MIN_SEND_MS && q.buf && q.id == rid && pend_jpeg) {
              memcpy(pend_jpeg, q.buf, q.len);
              pend_len = q.len; pend_id = rid;
              pend_box_len = k; memcpy(pend_box, rx_buf + j + 7, k);
              pend_ready = true; last_send_ms = millis();
            }
          }
        }
      }
      break;
    }
  }
  esp_camera_fb_return(fb);

  nt++;
  for (int j = 0; j < 16; j++) if (rx_buf[j]) { nz++; memcpy(last_nz, rx_buf, 16); break; }
  if (id % 20 == 0) {
    Serial.printf("sent id=%lu spi_ms=%lu | rx nonzero: %lu of %lu | last: ", (unsigned long)id, (unsigned long)spi_ms, (unsigned long)nz, (unsigned long)nt);
    for (int j = 0; j < 16; j++) Serial.printf("%02X ", last_nz[j]);
    Serial.println();
  }
  id++;
}
