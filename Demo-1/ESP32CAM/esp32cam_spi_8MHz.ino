// ESP32-CAM -> STM32N6 over SPI (ESP32 = master). Real JPEG frames, 12 KB SPI frame, WiFi removed.
// Wiring: GPIO14 = SCK, GPIO13 = MOSI, GPIO15 = CS, GND-GND.
// SPI_FRAME_SZ must be the SAME number in the N6 main.c.
#include "esp_camera.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"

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

#define SPI_FRAME_SZ 12288   // was 24576; JPEGs are about 5-6 KB
static spi_device_handle_t spi;
static uint8_t *spi_buf;

static uint16_t crc16(const uint8_t *d, size_t n) {
  uint16_t c = 0xFFFF;
  while (n--) {
    c ^= (uint16_t)(*d++) << 8;
    for (int i = 0; i < 8; i++) c = (c & 0x8000) ? (c << 1) ^ 0x1021 : (c << 1);
  }
  return c;
}

void setup() {
  Serial.begin(921600);
  delay(500);
  Serial.println("start");
  spi_bus_config_t bus = {};
  bus.mosi_io_num = 13; bus.miso_io_num = -1; bus.sclk_io_num = 14;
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
  Serial.printf("spi_buf=%p\n", spi_buf);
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
  spi_transaction_t t = {};
  t.length = SPI_FRAME_SZ * 8;
  t.tx_buffer = spi_buf;
  uint32_t t0 = micros();
  spi_device_transmit(spi, &t);
  uint32_t spi_ms = (micros() - t0) / 1000;
  esp_camera_fb_return(fb);
  if (id % 20 == 0) Serial.printf("sent id=%lu len=%lu spi_ms=%lu\n", (unsigned long)id, (unsigned long)len, (unsigned long)spi_ms);
  id++;
}
