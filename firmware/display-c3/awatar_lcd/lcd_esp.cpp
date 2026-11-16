// lcd_esp.cpp – zob. lcd_esp.h.
#include "lcd_esp.h"

#include <Arduino.h>
#include <string.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "config_lcd.h"
#include "gc9a01_init.h"

#include "driver/spi_master.h"

namespace lcd {

namespace {

constexpr spi_host_device_t MAGISTRALA = SPI2_HOST;
constexpr int BUFOROW = 2;
constexpr int GLEBOKOSC_KOLEJKI = 4;
constexpr TickType_t LIMIT_CZEKANIA = pdMS_TO_TICKS(200);

esp_lcd_panel_handle_t panel = nullptr;
uint16_t* bufory[BUFOROW] = {nullptr, nullptr};
SemaphoreHandle_t wolne = nullptr;  // ile buforów jest wolnych (DMA skończyło)
const char* blad = "";

// wywoływane z przerwania po wysłaniu pasa: bufor znowu wolny
bool IRAM_ATTR koniecWysylki(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t*, void*) {
  BaseType_t obudzone = pdFALSE;
  xSemaphoreGiveFromISR(wolne, &obudzone);
  return obudzone == pdTRUE;
}

bool sprawdz(esp_err_t e, const char* opis) {
  if (e == ESP_OK) return true;
  blad = opis;
  return false;
}

bool magistrala() {
  spi_bus_config_t bus = {};
  bus.mosi_io_num = PIN_MOSI;
  bus.miso_io_num = -1;
  bus.sclk_io_num = PIN_SCLK;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = W * PASEK * (int)sizeof(uint16_t);
  return sprawdz(spi_bus_initialize(MAGISTRALA, &bus, SPI_DMA_CH_AUTO), "spi_bus_initialize");
}

bool inicjujGc9a01(esp_lcd_panel_io_handle_t io) {
  for (const auto& k : gc9a01::INIT) {
    if (!sprawdz(esp_lcd_panel_io_tx_param(io, k.cmd, k.ile ? k.dane : nullptr, k.ile), "gc9a01 init")) return false;
    if (k.czekajMs) delay(k.czekajMs);
  }
  return true;
}

bool ekran() {
  esp_lcd_panel_io_handle_t io = nullptr;
  esp_lcd_panel_io_spi_config_t ioCfg = {};
  ioCfg.cs_gpio_num = PIN_CS;
  ioCfg.dc_gpio_num = PIN_DC;
  ioCfg.spi_mode = SPI_TRYB;
  ioCfg.pclk_hz = SPI_HZ;
  ioCfg.trans_queue_depth = GLEBOKOSC_KOLEJKI;
  ioCfg.on_color_trans_done = koniecWysylki;
  ioCfg.lcd_cmd_bits = 8;
  ioCfg.lcd_param_bits = 8;
  if (!sprawdz(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)MAGISTRALA, &ioCfg, &io), "esp_lcd_new_panel_io_spi")) return false;
  esp_lcd_panel_dev_config_t pCfg = {};
  pCfg.reset_gpio_num = PIN_RST;
  pCfg.rgb_ele_order = KOLEJNOSC_BGR ? LCD_RGB_ELEMENT_ORDER_BGR : LCD_RGB_ELEMENT_ORDER_RGB;
  pCfg.bits_per_pixel = 16;
  if (!sprawdz(esp_lcd_new_panel_st7789(io, &pCfg, &panel), "esp_lcd_new_panel_st7789")) return false;
  if (!sprawdz(esp_lcd_panel_reset(panel), "reset")) return false;
  // GC9A01: własna sekwencja startowa; dalej rysowanie tymi samymi komendami DCS co ST7789
  const bool init = GC9A01 ? inicjujGc9a01(io) : sprawdz(esp_lcd_panel_init(panel), "init");
  return init
      && sprawdz(esp_lcd_panel_invert_color(panel, ODWROC_KOLORY), "invert") && sprawdz(esp_lcd_panel_mirror(panel, LUSTRO_X, LUSTRO_Y), "mirror")
      && sprawdz(esp_lcd_panel_set_gap(panel, PRZESUNIECIE_X, PRZESUNIECIE_Y), "gap") && sprawdz(esp_lcd_panel_disp_on_off(panel, true), "on");
}

bool pamiec() {
  for (auto& b : bufory) {
    b = (uint16_t*)heap_caps_malloc((size_t)W * PASEK * sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!b) {
      blad = "brak wewnętrznej pamięci DMA na bufory pasów";
      return false;
    }
  }
  wolne = xSemaphoreCreateCounting(BUFOROW, BUFOROW);
  if (!wolne) blad = "xSemaphoreCreateCounting";
  return wolne != nullptr;
}

// cały ekran jednym kolorem RGB565 (test przy starcie: widać od razu, czy panel dostaje obraz i czy kolory się zgadzają)
void wypelnij(uint16_t kolor) {
  const uint16_t px = ZAMIEN_BAJTY ? (uint16_t)((kolor >> 8) | (kolor << 8)) : kolor;
  for (int i = 0; i < W * PASEK; i++) bufory[0][i] = px;
  for (int y0 = 0; y0 < H; y0 += PASEK) {
    xSemaphoreTake(wolne, LIMIT_CZEKANIA);
    esp_lcd_panel_draw_bitmap(panel, 0, y0, W, y0 + PASEK < H ? y0 + PASEK : H, bufory[0]);
  }
  xSemaphoreTake(wolne, LIMIT_CZEKANIA);
  xSemaphoreGive(wolne);
}

}  // namespace

bool start() {
  if (!pamiec() || !magistrala() || !ekran()) return false;
  ledcAttach(PIN_PODSWIETLENIE, PODSWIETLENIE_HZ, PODSWIETLENIE_BITY);
  ledcWrite(PIN_PODSWIETLENIE, PODSWIETLENIE);
  for (uint16_t k : {0xF800, 0x07E0, 0x001F, 0x0000}) {  // czerwony, zielony, niebieski, czarny
    wypelnij(k);
    delay(TEST_KOLOROW_MS);
  }
  return true;
}

const char* bladLcd() { return blad; }

CzasyKlatki wyslij(const ekran_rgb::Ekran& e, const ekran_rgb::Prostokat& r) {
  CzasyKlatki c{0, 0, 0};
  if (r.pusty() || !panel) return c;
  constexpr int PAS = PASEK / SKALA;  // wierszy klatki (w jej skali) na jeden pas ekranu
  static uint16_t maly[(W / SKALA) * PAS];
  int ktory = 0;
  for (int y0 = r.y0; y0 < r.y1; y0 += PAS) {
    const int y1 = y0 + PAS < r.y1 ? y0 + PAS : r.y1;
    int64_t t = esp_timer_get_time();
    xSemaphoreTake(wolne, LIMIT_CZEKANIA);
    c.wysylkaUs += (uint32_t)(esp_timer_get_time() - t);
    t = esp_timer_get_time();
    const ekran_rgb::Prostokat pas{r.x0, y0, r.x1, y1};
    const int szer = r.x1 - r.x0, wys = y1 - y0;
    if (SKALA == 1) {
      e.rysuj(bufory[ktory], pas);
    } else {
      e.rysuj(maly, pas);
      uint16_t* d = bufory[ktory];
      for (int y = 0; y < wys; y++) {
        const uint16_t* z = maly + y * szer;
        uint16_t* w0 = d + (size_t)y * SKALA * szer * SKALA;
        for (int x = 0; x < szer; x++)
          for (int k = 0; k < SKALA; k++) w0[x * SKALA + k] = z[x];
        for (int k = 1; k < SKALA; k++) memcpy(w0 + (size_t)k * szer * SKALA, w0, (size_t)szer * SKALA * 2);
      }
    }
    c.rysowanieUs += (uint32_t)(esp_timer_get_time() - t);
    esp_lcd_panel_draw_bitmap(panel, r.x0 * SKALA, y0 * SKALA, r.x1 * SKALA, y1 * SKALA, bufory[ktory]);
    c.piksele += (uint32_t)(szer * wys * SKALA * SKALA);
    ktory = (ktory + 1) % BUFOROW;
  }
  // koniec klatki: oba bufory muszą wrócić, zanim następna klatka zacznie w nich rysować
  const int64_t t = esp_timer_get_time();
  for (int i = 0; i < BUFOROW; i++) xSemaphoreTake(wolne, LIMIT_CZEKANIA);
  for (int i = 0; i < BUFOROW; i++) xSemaphoreGive(wolne);
  c.wysylkaUs += (uint32_t)(esp_timer_get_time() - t);
  return c;
}

}  // namespace lcd
