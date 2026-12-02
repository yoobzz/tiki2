#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

// Płytka robota-pieska ZZPET (Spotpear "ESP32-S3-AI-Dog", pcb_version 2) jako głos i słuch Tiki.
// Piny odczytane 6.11.2026 z macierzy GPIO działającego fabrycznego firmware 1.9.2 (JTAG, re/piny_z_jtag.txt).

#include <driver/gpio.h>

#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000

// mikrofon: zwykły I2S (I2S1 RX), nie PDM
#define AUDIO_I2S_MIC_GPIO_WS   GPIO_NUM_4
#define AUDIO_I2S_MIC_GPIO_SCK  GPIO_NUM_5
#define AUDIO_I2S_MIC_GPIO_DIN  GPIO_NUM_6
// głośnik: I2S0 TX
#define AUDIO_I2S_SPK_GPIO_DOUT GPIO_NUM_7
#define AUDIO_I2S_SPK_GPIO_BCLK GPIO_NUM_15
#define AUDIO_I2S_SPK_GPIO_LRCK GPIO_NUM_16

// lampka: łańcuch WS2812 (w fabrycznym firmware RMT0, led_num 4), sterowana głosem (self.lamp.*)
#define LED_STRIP_GPIO          GPIO_NUM_8
#define LED_STRIP_COUNT         4
// dioda stanu: pojedyncza WS2812 po drugiej stronie płytki (w fabryce RMT1, SingleLed)
#define STATUS_LED_GPIO         GPIO_NUM_48

#define BOOT_BUTTON_GPIO        GPIO_NUM_0
// czujnik dotyku (wyjście cyfrowe, aktywne wysokim stanem, w fabryce pull-down)
#define TOUCH_GPIO              GPIO_NUM_10

// złącza serw (w fabryce LEDC, 5 serw: 4 nogi i ogon)
#define SERVO_PINS { GPIO_NUM_12, GPIO_NUM_13, GPIO_NUM_14, GPIO_NUM_17, GPIO_NUM_18 }
// 1: złącza sterują serwami (porty 1-5, tiki_serwa.cc); 0: złącza są wejściami przycisku MÓW (do GND)
#ifndef TIKI_SERWA
#define TIKI_SERWA              1
#endif
// świecąca linia na przodzie obudowy: pasek WS2812 96 diod/m, 5 sztuk, wpięty w złącze serwa nr 4 (GPIO17);
// to złącze przestaje wtedy sterować serwem. 0 = bez paska (GPIO17 znów jest portem serwa 4).
#ifndef TIKI_PASEK
#define TIKI_PASEK              1
#endif
#define PASEK_GPIO              GPIO_NUM_17
#define PASEK_ILE               5
// robot „Tiki na nogach” (robot/ w repo): polecenia tekstowe do Arduino Nano po UART, tylko TX,
// na złączu serwa 5 (GPIO18). To złącze przestaje wtedy być portem serwa. 0 = bez robota.
#ifndef TIKI_ROBOT
#define TIKI_ROBOT              1
#endif
#define ROBOT_TX_GPIO           GPIO_NUM_18
#define ROBOT_BAUD              38400
// polecenia z sieci (UDP, linie JSON): serwa itp., do testów z Maca i dla ekranu Tiki
#define TIKI_POLECENIA_PORT     4211
// muzyka ze Spotify z Maca: ramki Opus 24 kHz / 60 ms, każda w osobnym pakiecie UDP
#define TIKI_MUZYKA_PORT        4212

// ekran Tiki (ESP32-C3, firmware awatar_lcd)
#define TIKI_HOST               "tiki.local"
#define TIKI_PORT               4210
// prawdziwy poziom głośnika do ust Tiki ({"t":"poziom",...} co 50 ms).
// Domyślnie wyłączone: ekran przy STATE: speaking liczy usta sam i oba strumienie by się biły.
#ifndef TIKI_POZIOM
#define TIKI_POZIOM             1   // prawdziwy poziom głośnika -> usta Tiki (ekran pomija wtedy własny rytm)
#endif

#endif // _BOARD_CONFIG_H_
