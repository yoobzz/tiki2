/**
 * Awatar na kolorowym ekranie: ESP32-S3 (N16R8) + ST7789 2,0" 240×320 przez SPI 40 MHz z DMA.
 * Etap 1: żywa twarz jak tryb "ekran" w src/web/rysuj.js (wygładzanie, krycie, kolory, wskaźniki).
 * Rdzeń (silnik, maszyna, protokół, teksty, stany.h) jest wspólny z awatar_oled (dowiązania w tym katalogu).
 *
 * Piny i przełączniki ekranu: config_lcd.h (DO POTWIERDZENIA na kupionym module).
 * Port szeregowy (115200): jedna wiadomość JSON na linię (jak protokol.js); efekty wychodzą jako linie JSON.
 * Komendy testowe jednym znakiem: 0-9 a-f wyraz, x zdejmij, m migawka, r ograniczony ruch, D pętla demo.
 * Co 5 s: {"t":"pomiar",...} – kl/s i czasy silnika, rysowania i wysyłki (średnio i najdłuższa klatka).
 *
 * arduino-cli compile --fqbn esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M firmware/awatar_lcd
 */
#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <U8g2lib.h>  // tylko czcionki (glify napisów), bez sterownika OLED
#include <WiFi.h>
#include <WiFiUdp.h>
#include <Wire.h>
#if __has_include("sekrety.h")
#include "sekrety.h"
#define MA_SEKRETY 1
#endif
#include <esp_random.h>
#include <esp_timer.h>
#include <time.h>

#include <new>

#include "awatar.h"
#include "config_lcd.h"
#include "ekran_rgb.h"
#include "emocje.h"
#include "json_plaski.h"
#include "lcd_esp.h"
#include "protokol.h"
#include "przycisk.h"
#include "ui_tiki.h"

SET_LOOP_TASK_STACK_SIZE(lcd::STOS_PETLI);

static constexpr size_t LINIA_BAJTOW = 4096 * 2 + 1;  // polskie znaki: 2 bajty
static constexpr size_t WYJSCIE_BAJTOW = 320;
static constexpr const char* KOMENDY = "0123456789abcdefxmrD";
static constexpr double PROPORCJE = (double)lcd::H / lcd::W;

static Przycisk mow(lcd::PTT_DRGANIA_MS);
static ui::Tiki tikiUi;
static bool demoWl = false;
static uint32_t ostatniaWiadomosc = 0;
static uint32_t poziomZSieci = 0;  // kiedy przyszedł prawdziwy poziom głośnika (piesek z TIKI_POZIOM 1)  // ostatnia linia JSON z portu (np. most do Xiaozhi)
static constexpr uint32_t DEMO_PO_BEZCZYNNOSCI_MS = 20000;
static constexpr uint8_t JASNOSC_PWM[6] = {0, 50, 110, 200, 230, 255};  // poziom 1..5 z interfejsu
alignas(Awatar) static uint8_t pamiecAwatara[sizeof(Awatar)];
static Awatar* awatar = nullptr;
static ekran_rgb::Ekran ekranRgb({lcd::W / lcd::SKALA, lcd::H / lcd::SKALA, lcd::ZAMIEN_BAJTY, lcd::PELNA_KLATKA});
static char linia[LINIA_BAJTOW];
static size_t dlugosc = 0;
static bool zaDluga = false;
static uint32_t ostatniaKlatka = 0;
static bool ekranDziala = false;

// pomiar w oknie POMIAR_CO_MS
struct Pomiar {
  uint32_t klatki = 0;
  uint64_t silnikUs = 0, rysowanieUs = 0, wysylkaUs = 0, piksele = 0;
  uint32_t maksKlatkaUs = 0, maksSilnikUs = 0;
  uint32_t od = 0;
};
static Pomiar pomiar;

static double teraz() { return esp_timer_get_time() / 1e6; }

static void wypisz(const maszyna::Efekty& ef) {
  char b[WYJSCIE_BAJTOW];
  for (int i = 0; i < ef.ile; i++) {
    if (protokol::efektJakoJson(ef.e[i], b, sizeof(b))) Serial.println(b);
  }
}

static void odrzuc(const char* blad) {
  char b[WYJSCIE_BAJTOW];
  protokol::bladJakoJson(blad, b, sizeof(b));
  Serial.println(b);
}

static void obsluzJson(char* json) {
  const protokol::Odczyt o = protokol::odczytaj(json);
  if (!o.ok) {
    odrzuc(o.blad);
    return;
  }
  ostatniaWiadomosc = millis();
  if (o.zd.t == maszyna::TypZdarzenia::poziom && o.zd.zrodlo && o.zd.zrodlo[0] == 'g') poziomZSieci = ostatniaWiadomosc;
  if (demoWl) {  // rozmowa z zewnątrz ma pierwszeństwo przed pętlą min
    maszyna::Efekty e2;
    awatar->komenda('D', teraz(), e2);
    demoWl = false;
  }
  wypisz(awatar->zdarzenie(o.zd, teraz()));
}

static void xzObsluz(char* l);

static void obsluzLinie() {
  linia[dlugosc] = 0;
  if (dlugosc == 0) return;
  if (!strncmp(linia, "xz ", 3)) {  // test bez drugiej płytki: linia logu Xiaozhi przez USB
    xzObsluz(linia + 3);
    return;
  }
  obsluzJson(linia);
}

// ---- Xiaozhi przez UART: log drugiej płytki ("Application: STATE: listening", ">> usłyszane", "<< mówione") ----
static char xzLinia[512];
static size_t xzDl = 0;
static bool xzSlucha = false, xzMowi = false, xzMysli = false;
static int xzEmocja = -1;     // prawdziwa emocja z Xiaozhi (jeśli płytka ją poda) na najbliższe zdanie
static bool xzWesolo = false;  // po wypowiedzi krótka radość
static bool xzGlos = false;  // piesek wydaje dźwięk (STATE: speaking): usta Tiki ruszają się w rytmie sylab

static void xzWyslij(const char* typ, const char* tekst = nullptr) {
  static char json[700];
  if (!tekst) {
    snprintf(json, sizeof(json), "{\"t\":\"%s\"}", typ);
  } else {
    char esc[600];
    size_t j = 0;
    for (const char* c = tekst; *c && j < sizeof(esc) - 2; c++) {
      if (*c == '"' || *c == '\\') esc[j++] = '\\';
      if ((unsigned char)*c >= 0x20) esc[j++] = *c;
    }
    esc[j] = 0;
    snprintf(json, sizeof(json), "{\"t\":\"%s\",\"tekst\":\"%s\"}", typ, esc);
  }
  obsluzJson(json);
}

static void xzMina(int wyraz) {  // -1 = zdejmij ręczną minę; protokół chce klucza miny (np. "radosc") albo null
  static char json[64];
  if (wyraz < 0 || wyraz >= stany::LICZBA_WYRAZOW) snprintf(json, sizeof(json), "{\"t\":\"stan\",\"wyraz\":null}");
  else snprintf(json, sizeof(json), "{\"t\":\"stan\",\"wyraz\":\"%s\"}", stany::WYRAZY[wyraz].klucz);
  obsluzJson(json);
}

static void xzPtt(bool dol) {
  static char json[40];
  snprintf(json, sizeof(json), "{\"t\":\"ptt\",\"a\":\"%s\"}", dol ? "dol" : "gora");
  obsluzJson(json);
}

static void xzObsluz(char* l) {
  // kolory ANSI i prefiks logu "I (1234) Tag: " nie przeszkadzają: szukamy znaczników w treści
  const char* st = strstr(l, "STATE: ");
  if (st) {
    st += 7;
    if (!strncmp(st, "listening", 9)) {
      if (xzMowi) {  // po odpowiedzi piesek od razu słucha dalej: zdjąć minę zdania
        xzWyslij("mow_koniec");
        xzMina(-1);
        if (xzWesolo) xzWyslij("radosc");
        xzMowi = false;
        xzWesolo = false;
      }
      if (!xzSlucha) { xzPtt(true); xzSlucha = true; }
    } else if (!strncmp(st, "idle", 4)) {
      // koniec rozmowy: Tiki ma wrócić do spokoju, nie zostać w „myśli” (po 15 s byłby błąd E-CZAS)
      if (xzSlucha) { xzPtt(false); xzSlucha = false; xzMysli = true; }
      if (xzMysli && !xzMowi) { xzWyslij("mow", " "); xzMowi = true; }
      if (xzMowi) {
        xzWyslij("mow_koniec");
        xzMina(-1);
        if (xzWesolo) xzWyslij("radosc");
        xzMowi = false;
      }
      xzMysli = false;
      xzWesolo = false;
    } else if (!strncmp(st, "speaking", 8)) {
      if (xzSlucha) { xzPtt(false); xzSlucha = false; }
    }
    xzGlos = !strncmp(st, "speaking", 8);
    return;
  }
  const char* em = strstr(l, "emotion");
  if (em) {
    char n[20] = {0};
    const char* p = em + 7;
    while (*p && !isalpha((unsigned char)*p)) p++;
    int i = 0;
    while (isalpha((unsigned char)p[i]) && i < 19) { n[i] = p[i]; i++; }
    const int w = emocje::zNazwy(n);
    if (w >= 0) {
      if (xzMowi) {  // zdanie już trwa: mina od razu
        xzMina(w == (int)stany::WyrazId::mowienie ? -1 : w);
        xzWesolo = xzWesolo || emocje::wesola((stany::WyrazId)w);
      } else {
        xzEmocja = w;  // na najbliższe zdanie
      }
    }
    return;
  }
  const char* tx = strstr(l, ">> ");
  if (tx) {
    char t[300];
    snprintf(t, sizeof(t), "%s", tx + 3);
    for (char* c = t; *c; c++) if (*c == 0x1b) *c = 0;  // ucinamy kod koloru na końcu
    if (xzSlucha) {  // tekst trafia na ekran jeszcze w słuchaniu, potem myślenie
      xzWyslij("transkrypcja", t);
      xzPtt(false);
      xzSlucha = false;
    } else {
      xzWyslij("myslenie");
    }
    xzMysli = true;
    return;
  }
  tx = strstr(l, "<< ");
  if (tx) {
    char t[600];
    snprintf(t, sizeof(t), "%s", tx + 3);
    for (char* c = t; *c; c++) if (*c == 0x1b) *c = 0;
    xzWyslij("mow", t);
    // mina na czas zdania: prawdziwa emocja z Xiaozhi, a bez niej z treści
    const int w = xzEmocja >= 0 ? xzEmocja : (int)emocje::zTekstu(t);
    xzEmocja = -1;
    xzMina(w == (int)stany::WyrazId::mowienie ? -1 : w);
    xzWesolo = xzWesolo || emocje::wesola((stany::WyrazId)w);
    xzMowi = true;
    xzMysli = false;
  }
}

// ---- ten sam log przez Wi-Fi: most na Macu wysyła linie "xz ..." (albo JSON) pakietami UDP na tiki.local:4210 ----
static WiFiUDP udp;
static bool siecGotowa = false;

static Preferences ustawieniaSieci;
static WebServer* portal = nullptr;  // strona do wpisania sieci (tylko w trybie punktu dostępu „Tiki”)
static bool trybPortalu = false;

// zapisana sieć (z portalu) ma pierwszeństwo przed sekrety.h
static String siecSsid, siecHaslo;  // do ponawiania łączenia
static uint32_t odBezSieci = 0;

// Router potrafi odmówić skojarzenia („Association refused”), a wtedy rdzeń Arduino przestaje próbować.
// Co 8 s bez połączenia: rozłącz i połącz od nowa (piesek z Xiaozhi robi to samo i dlatego u niego działa).
static void pilnujSieci(uint32_t ms) {
  if (!lcd::WIFI_MOST || trybPortalu || !siecSsid.length()) return;
  if (WiFi.status() == WL_CONNECTED) { odBezSieci = 0; return; }
  if (!odBezSieci) { odBezSieci = ms; return; }
  if (ms - odBezSieci < 8000) return;
  odBezSieci = ms;
  WiFi.disconnect(false, false);
  WiFi.begin(siecSsid.c_str(), siecHaslo.c_str());
}

static void startSieci() {
  if (!lcd::WIFI_MOST) return;
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);          // bez usypiania radia: pakiety od pieska przychodzą od razu
  WiFi.setAutoReconnect(true);
  ustawieniaSieci.begin("siec", true);
  const String ssid = ustawieniaSieci.getString("ssid", ""), haslo = ustawieniaSieci.getString("haslo", "");
  ustawieniaSieci.end();
  if (ssid.length()) {
    siecSsid = ssid;
    siecHaslo = haslo;
  }
#ifdef MA_SEKRETY
  else {
    siecSsid = sekrety::WIFI_SSID;
    siecHaslo = sekrety::WIFI_HASLO;
  }
#endif
  if (siecSsid.length()) WiFi.begin(siecSsid.c_str(), siecHaslo.c_str());
}

static String escHtml(const String& t) {
  String o;
  for (char c : t) {
    if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '&') o += "&amp;";
    else if (c == '"') o += "&quot;";
    else o += c;
  }
  return o;
}

static void stronaPortalu() {
  String h = F("<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
               "<title>Tiki: Wi-Fi</title><style>body{font:16px Helvetica,Arial;margin:24px;max-width:420px;background:#fff;color:#1a1a1a}"
               "h1{font-weight:400;font-size:22px}label{display:block;margin:14px 0 4px}select,input,button{width:100%;font-size:16px;padding:10px;box-sizing:border-box}"
               "button{margin-top:18px;background:#7b5ea7;color:#fff;border:0;border-radius:8px}</style>"
               "<h1>tiki ~ wi-fi</h1><form method=post action=/zapisz><label>sieć</label><select name=s>");
  const int n = WiFi.scanComplete() > 0 ? WiFi.scanComplete() : 0;
  for (int i = 0; i < n; i++) {
    const String e = escHtml(WiFi.SSID(i));
    if (e.length()) h += "<option value=\"" + e + "\">" + e + " (" + String(WiFi.RSSI(i)) + " dBm)</option>";
  }
  h += F("</select><label>albo wpisz nazwę</label><input name=r placeholder='nazwa sieci'>"
         "<label>hasło</label><input name=p type=password><button>zapisz</button></form>");
  portal->send(200, "text/html; charset=utf-8", h);
}

static void zapiszPortal() {
  String ssid = portal->arg("r");
  if (!ssid.length()) ssid = portal->arg("s");
  const String haslo = portal->arg("p");
  if (!ssid.length() || ssid.length() > 32 || haslo.length() > 63) {
    portal->send(400, "text/plain; charset=utf-8", "zła nazwa albo hasło");
    return;
  }
  ustawieniaSieci.begin("siec", false);
  ustawieniaSieci.putString("ssid", ssid);
  ustawieniaSieci.putString("haslo", haslo);
  ustawieniaSieci.end();
  portal->send(200, "text/html; charset=utf-8", "<meta charset=utf-8><p style='font:18px Helvetica'>zapisane, tiki łączy się z siecią " + escHtml(ssid) + "</p>");
  delay(300);
  portal->stop();
  WiFi.softAPdisconnect(true);
  trybPortalu = false;
  WiFi.mode(WIFI_STA);
  siecSsid = ssid;
  siecHaslo = haslo;
  WiFi.begin(ssid.c_str(), haslo.c_str());
}

static void otworzPortal() {
  if (!lcd::WIFI_MOST || trybPortalu) return;
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP("Tiki");
  WiFi.scanNetworks(true);  // w tle: lista sieci na stronie
  if (!portal) {
    portal = new WebServer(80);
    portal->on("/", stronaPortalu);
    portal->on("/zapisz", HTTP_POST, zapiszPortal);
    portal->onNotFound(stronaPortalu);
  }
  portal->begin();
  trybPortalu = true;
}

// piesek (głos i słuch) wysyła co 2 s "jestem", a w rozmowie stany i poziomy; cisza dłużej niż 7 s = brak pieska
static uint32_t ostatniPiesek = 0;
static constexpr uint32_t PIESEK_CISZA_MS = 7000, PIESEK_START_MS = 10000;
static IPAddress adresPieska;                      // skąd przyszedł ostatni pakiet od pieska
static constexpr uint16_t PIESEK_POLECENIA = 4211;  // port poleceń pieska (UDP)

// polecenie do pieska (linia JSON na jego port UDP 4211); bez pieska w sieci nic nie robi
static void wyslijDoPieska(const char* fmt, int v) {
  if (!siecGotowa || !ostatniPiesek || (uint32_t)adresPieska == 0) return;
  char b[96];
  const int n = snprintf(b, sizeof(b), fmt, v);
  udp.beginPacket(adresPieska, PIESEK_POLECENIA);
  udp.write(reinterpret_cast<const uint8_t*>(b), n);
  udp.write('\n');
  udp.endPacket();
}

// gotowa linia (JSON) do pieska; bez pieska w sieci nic nie robi
static void wyslijLinieDoPieska(const char* linia) {
  if (!siecGotowa || !ostatniPiesek || (uint32_t)adresPieska == 0) return;
  udp.beginPacket(adresPieska, PIESEK_POLECENIA);
  udp.write(reinterpret_cast<const uint8_t*>(linia), strlen(linia));
  udp.write('\n');
  udp.endPacket();
}

static bool piesekWSieci(uint32_t ms) { return ostatniPiesek && ms - ostatniPiesek < PIESEK_CISZA_MS; }

// ---- plan (leki, zadania, dawki, tydzień) w pamięci płytki: przeżywa restart i odłączenie zasilania ----
// Zapis 3 s po ostatniej zmianie (nie przy każdej, żeby nie zużywać flasha). Piesek dostaje opis planu
// po każdej zmianie i co minutę: odpowiada z niego na „co mam dziś”.
static constexpr uint32_t PLAN_ZAPIS_PO_MS = 3000, PLAN_DO_PIESKA_CO_MS = 60000;
static constexpr int OPIS_PLANU = 420;  // piesek czyta pakiety do 512 B
static uint32_t skrotPlanu = 0, zmianaPlanuMs = 0, planDoPieskaMs = 0;
static bool planDoZapisu = false, planDoPieska = true;

static uint32_t skrot(const void* d, size_t n) {
  uint32_t h = 2166136261u;
  const uint8_t* b = static_cast<const uint8_t*>(d);
  for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u;
  return h;
}

static void wczytajPlan() {
  Preferences p;
  ui::PlanZapis z;
  if (!p.begin("plan", true)) return;  // pierwszy start: przestrzeni jeszcze nie ma
  const size_t n = p.getBytes("plan", &z, sizeof(z));
  p.end();
  const bool ok = n == sizeof(z) && tikiUi.wczytajPlan(z);
  Serial.printf("{\"t\":\"plan\",\"z_pamieci\":%s,\"bajtow\":%u}\n", ok ? "true" : "false", (unsigned)n);
  tikiUi.zapiszPlan(z);
  skrotPlanu = skrot(&z, sizeof(z));
}

static void wyslijPlanDoPieska(const char* typ, int id, const char* wynik) {
  static char opis[OPIS_PLANU];
  static char linia[OPIS_PLANU + 96];
  tikiUi.opisPlanu(opis, sizeof(opis));
  if (id >= 0) snprintf(linia, sizeof(linia), "{\"t\":\"%s\",\"id\":%d,\"wynik\":\"%s\",\"opis\":\"%s\"}", typ, id, wynik, opis);
  else snprintf(linia, sizeof(linia), "{\"t\":\"%s\",\"opis\":\"%s\"}", typ, opis);
  wyslijLinieDoPieska(linia);
}

static void pilnujPlanu(uint32_t ms) {
  static uint32_t ostatni = 0;
  if (ms - ostatni < 1000) return;
  ostatni = ms;
  ui::PlanZapis z;
  tikiUi.zapiszPlan(z);
  const uint32_t h = skrot(&z, sizeof(z));
  if (h != skrotPlanu) {
    skrotPlanu = h;
    zmianaPlanuMs = ms;
    planDoZapisu = planDoPieska = true;
  }
  if (planDoZapisu && ms - zmianaPlanuMs > PLAN_ZAPIS_PO_MS) {
    Preferences p;
    if (p.begin("plan", false)) {
      const size_t n = p.putBytes("plan", &z, sizeof(z));
      p.end();
      Serial.printf("{\"t\":\"plan_zapisany\",\"bajtow\":%u}\n", (unsigned)n);
    }
    planDoZapisu = false;
  }
  if (piesekWSieci(ms) && (planDoPieska || ms - planDoPieskaMs > PLAN_DO_PIESKA_CO_MS)) {
    wyslijPlanDoPieska("plan", -1, "");
    planDoPieska = false;
    planDoPieskaMs = ms;
  }
}

// polecenia planu z głosu: narzędzia pieska wysyłają {"t":"plan_lek"|"plan_zadanie"|"plan_usun"|"plan_wziete"|
// "plan_pokaz","id":N,...}; odpowiedź {"t":"plan_wynik","id":N,"wynik":…,"opis":…} wraca na port pieska
static void obsluzPlan(char* l) {
  json::Obiekt o;
  if (json::parsuj(l, o) != json::Wynik::ok) return;
  const json::Wartosc t = o.pobierz("t"), id = o.pobierz("id");
  if (t.typ != json::Typ::tekst) return;
  auto tekst = [&](const char* k) { const json::Wartosc w = o.pobierz(k); return w.typ == json::Typ::tekst ? w.tekst : ""; };
  auto liczba = [&](const char* k, int dom) { const json::Wartosc w = o.pobierz(k); return w.typ == json::Typ::liczba ? (int)w.liczba : dom; };
  const uint32_t ms = millis();
  ui::WynikPlanu w = ui::WynikPlanu::ok;
  if (!strcmp(t.tekst, "plan_lek")) w = tikiUi.dodajLek(tekst("nazwa"), liczba("pory", 0), liczba("ile", 1), ms);
  else if (!strcmp(t.tekst, "plan_zadanie")) w = tikiUi.dodajZadanie(tekst("nazwa"), liczba("min", -1), tekst("ik"), ms);
  else if (!strcmp(t.tekst, "plan_usun")) w = tikiUi.usun(tekst("nazwa"), ms);
  else if (!strcmp(t.tekst, "plan_wziete")) w = tikiUi.przyjete(liczba("pora", -1), ms);
  else if (!strcmp(t.tekst, "plan_niewziete")) w = tikiUi.nieprzyjete(liczba("pora", -1), ms);
  else if (strcmp(t.tekst, "plan_pokaz")) return;
  static const char* const WYNIK[5] = {"ok", "juz_jest", "pelno", "brak", "zle"};
  Serial.printf("{\"t\":\"plan_glos\",\"co\":\"%s\",\"wynik\":\"%s\"}\n", t.tekst, WYNIK[(int)w]);
  wyslijPlanDoPieska("plan_wynik", id.typ == json::Typ::liczba ? (int)id.liczba : 0, WYNIK[(int)w]);
  planDoPieska = false;
  planDoPieskaMs = ms;
}

static void stanSieciDoUi(uint32_t ms) {
  static uint32_t ostatni = 0;
  if (!lcd::WIFI_MOST || ms - ostatni < 1000) return;
  ostatni = ms;
  tikiUi.ustawPiesek(ostatniPiesek && ms - ostatniPiesek < PIESEK_CISZA_MS ? ui::StanPieska::polaczony
                     : !ostatniPiesek && ms < PIESEK_START_MS            ? ui::StanPieska::nieznany
                                                                         : ui::StanPieska::brak);
  if (trybPortalu) {
    tikiUi.ustawSiec("Tiki", 0, "192.168.4.1", ui::TrybSieci::punktDostepu);
    return;
  }
  const bool ok = WiFi.status() == WL_CONNECTED;
  struct tm t;
  if (ok && getLocalTime(&t, 0) && t.tm_year > 120) tikiUi.ustawCzas(t.tm_hour * 60 + t.tm_min, ms, (t.tm_wday + 6) % 7, t.tm_year * 400 + t.tm_yday);
  tikiUi.ustawSiec(WiFi.SSID().c_str(), ok ? WiFi.RSSI() : 0, ok ? WiFi.localIP().toString().c_str() : "",
                   ok ? ui::TrybSieci::polaczona : ui::TrybSieci::laczy);
}

// Nowe miejsce albo nowa sieć: jeśli od startu ekran ani razu się nie połączył (albo nie zna żadnej sieci),
// po minucie sam otwiera sieć „Tiki” ze stroną 192.168.4.1 do wybrania sieci i wpisania hasła.
// Po wcześniejszym połączeniu tego nie robi: chwilowa przerwa routera nie wyrzuca do ustawień.
static constexpr uint32_t AUTO_PORTAL_MS = 60000;

static void autoPortal(uint32_t ms) {
  if (!lcd::WIFI_MOST || trybPortalu || siecGotowa || WiFi.status() == WL_CONNECTED) return;
  if (!siecSsid.length() || ms > AUTO_PORTAL_MS) {
    otworzPortal();
    tikiUi.pokazLacznosc(ms);  // od razu instrukcja: połącz telefon z siecią Tiki
  }
}

static void czytajSiec() {
  if (!lcd::WIFI_MOST) return;
  autoPortal(millis());
  if (trybPortalu && portal) portal->handleClient();
  pilnujSieci(millis());
  if (siecGotowa) ArduinoOTA.handle();
  stanSieciDoUi(millis());
  if (!siecGotowa) {
    if (WiFi.status() != WL_CONNECTED) return;
    udp.begin(lcd::MOST_PORT);
    MDNS.begin("tiki");
#ifdef MA_SEKRETY
    // wgrywanie przez Wi-Fi: arduino-cli upload -p tiki.local --protocol network (hasło z sekrety.h)
    ArduinoOTA.setHostname("tiki");
    ArduinoOTA.setPassword(sekrety::OTA_HASLO);
    ArduinoOTA.setMdnsEnabled(false);  // nazwa tiki.local jest już ogłoszona wyżej
    ArduinoOTA.begin();
    MDNS.enableArduino(3232, true);
#endif
    siecGotowa = true;
    configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");  // godzina dla przypomnień
    Serial.printf("{\"t\":\"siec\",\"ip\":\"%s\",\"port\":%u}\n", WiFi.localIP().toString().c_str(), lcd::MOST_PORT);
  }
  static char pakiet[1024];
  for (int n = udp.parsePacket(); n > 0; n = udp.parsePacket()) {
    const int dl = udp.read(pakiet, sizeof(pakiet) - 1);
    if (dl <= 0) continue;
    ostatniPiesek = millis();
    adresPieska = udp.remoteIP();
    pakiet[dl] = 0;
    for (char* l = strtok(pakiet, "\n"); l; l = strtok(nullptr, "\n")) {
      const char* g = strstr(l, "TikiMost: jestem");
      if (g && (g = strstr(g, "glosnosc="))) {  // piesek co 2 s podaje głośność (np. po „ciszej”)
        tikiUi.ustawGlosnosc((atoi(g + 9) + 5) / 10, millis());
        continue;
      }
      if (l[0] == '{' && strstr(l, "\"plan_")) obsluzPlan(l);  // przed protokołem: on nie zna tych typów
      else if (!strncmp(l, "xz ", 3)) xzObsluz(l + 3);
      else obsluzJson(l);
    }
  }
}

// Log nie podaje głośności, więc poziom głośnika (usta) i mikrofonu (|| przy słuchaniu) liczony tu, co 50 ms
// (poziom z zewnątrz jest ważny 200 ms). Sylaby ok. 4,5 na sekundę, przerwy między słowami z wolniejszej fali.
static void poziomyXiaozhi() {
  static uint32_t ostatni = 0;
  static bool byl = false;
  const uint32_t ms = millis();
  if (ms - ostatni < 50) return;
  ostatni = ms;
  // piesek wysyła prawdziwy poziom w rytmie odtwarzania, a w ciszy (myślenie, pauzy) nic.
  // Odkąd raz przyszedł, własnego rytmu ust już nie ma: inaczej usta kłapałyby, zanim padnie pierwsze słowo.
  const bool prawdziwy = poziomZSieci != 0;
  const bool aktywny = (xzGlos && !prawdziwy) || xzSlucha;
  if (!aktywny && !byl) return;
  byl = aktywny;
  const double t = ms / 1000.0;
  double v = 0;
  if (xzGlos && !prawdziwy) {
    // sylaba: dodatnia połówka sinusa do kwadratu (usta naprawdę się domykają); szczyt 0,35-0,55,
    // bo silnik wygładza poziom i otwiera usta do końca już przy ok. 0,45
    double syl = sin(t * 6.2831853 * 4.2 + 0.8 * sin(t * 1.7));
    syl = syl > 0 ? syl * syl : 0;
    const double slowo = sin(t * 6.2831853 * 0.55 + 1.3 * sin(t * 0.8));  // przerwy między słowami
    static double szczyt = 0.45;
    if (syl < 0.01) szczyt = 0.35 + 0.2 * (esp_random() % 100) / 100.0;
    v = slowo > -0.5 ? szczyt * syl : 0;
  } else if (xzSlucha) {
    v = 0.25 + 0.5 * fabs(sin(t * 9)) * fabs(sin(t * 2.3));
  }
  maszyna::Zdarzenie zd;
  zd.t = maszyna::TypZdarzenia::poziom;
  zd.zrodlo = xzSlucha && !xzGlos ? "mik" : "glosnik";
  zd.v = v > 1 ? 1 : v;
  awatar->zdarzenie(zd, teraz());
}

static void czytajXiaozhi() {
  if (lcd::XIAOZHI_RX < 0) return;
  while (Serial0.available() > 0) {
    const int z = Serial0.read();
    if (z < 0) break;
    if (z == '\r') continue;
    if (z == '\n') {
      xzLinia[xzDl] = 0;
      if (xzDl) xzObsluz(xzLinia);
      xzDl = 0;
      continue;
    }
    if (xzDl < sizeof(xzLinia) - 1) xzLinia[xzDl++] = (char)z;
  }
}

static void czytajPort() {
  while (Serial.available() > 0) {
    const int z = Serial.read();
    if (z < 0) break;
    if (dlugosc == 0 && !zaDluga && z != 0 && strchr(KOMENDY, z)) {
      maszyna::Efekty ef;
      awatar->komenda((char)z, teraz(), ef);
      wypisz(ef);
      continue;
    }
    if (z == '\r') continue;
    if (z == '\n') {
      if (zaDluga) odrzuc("wiadomość za długa");
      else obsluzLinie();
      dlugosc = 0;
      zaDluga = false;
      continue;
    }
    if (dlugosc < LINIA_BAJTOW - 1) linia[dlugosc++] = (char)z;
    else zaDluga = true;
  }
}

// MÓW na płytce Tiki "naciska" przycisk BOOT pieska z Xiaozhi: krótki stan niski na otwartym drenie
// (jak kliknięcie; piesek sam przełącza słuchanie, a jego log przez most pokazuje stan na twarzy Tiki)
static uint32_t pttImpulsDo = 0;

static void pttPiesek(uint32_t ms) {
  if (lcd::PTT_PIESEK < 0) return;
  if (pttImpulsDo && (int32_t)(ms - pttImpulsDo) >= 0) {
    pinMode(lcd::PTT_PIESEK, INPUT);  // puszczenie: linia wraca do stanu wysokiego przez podciągnięcie pieska
    pttImpulsDo = 0;
  }
}

static void czytajPrzycisk() {
  const int zmiana = mow.krok(digitalRead(lcd::PIN_MOW) == LOW, millis());
  if (!zmiana) return;
  if (lcd::PTT_PIESEK >= 0) {
    if (zmiana > 0) {
      pinMode(lcd::PTT_PIESEK, OUTPUT_OPEN_DRAIN);
      digitalWrite(lcd::PTT_PIESEK, LOW);
      pttImpulsDo = millis() + lcd::PTT_IMPULS_MS;
      Serial.println("{\"t\":\"ptt_piesek\"}");
    }
    return;  // stan słuchania przyjdzie z logu pieska
  }
  maszyna::Zdarzenie zd;
  zd.t = maszyna::TypZdarzenia::ptt;
  zd.a = zmiana > 0 ? "dol" : "gora";
  wypisz(awatar->zdarzenie(zd, teraz()));
}

// dotyk CST816/836 (0x15): rejestr 0x02 = liczba palców, 0x03..0x06 = X i Y (12 bitów)
static bool dotykJest = false;
static bool palecBylo = false;
static uint32_t ostatniStuk = 0, ostatniOdczyt = 0;

static void startDotyku() {
  if (lcd::DOTYK_SDA < 0) return;
  pinMode(lcd::DOTYK_RST, OUTPUT);
  digitalWrite(lcd::DOTYK_RST, LOW); delay(10); digitalWrite(lcd::DOTYK_RST, HIGH); delay(60);
  Wire.begin(lcd::DOTYK_SDA, lcd::DOTYK_SCL, 400000);
  Wire.beginTransmission(0x15);
  dotykJest = Wire.endTransmission() == 0;
}

static void czytajDotyk(uint32_t ms) {
  if (!dotykJest || ms - ostatniOdczyt < lcd::DOTYK_CO_MS) return;
  ostatniOdczyt = ms;
  Wire.beginTransmission(0x15); Wire.write(0x02);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(0x15, 5) != 5) return;
  const uint8_t palce = Wire.read();
  const uint8_t xh = Wire.read(), xl = Wire.read(), yh = Wire.read(), yl = Wire.read();
  const int px = ((xh & 0x0F) << 8) | xl, py = ((yh & 0x0F) << 8) | yl;
  if (palce > 2 || px >= lcd::W || py >= lcd::H) return;  // śmieci z magistrali (np. 0xFF): pomiń odczyt
  const bool palec = palce > 0;
  tikiUi.dotyk(palec, px, py, ms);
  palecBylo = palec;
}

static void wypiszPomiar(uint32_t ms) {
  if (ms - pomiar.od < lcd::POMIAR_CO_MS || pomiar.klatki == 0) return;
  const double n = pomiar.klatki;
  const double sek = (ms - pomiar.od) / 1000.0;
  Serial.printf("{\"t\":\"pomiar\",\"kl_s\":%.1f,\"silnik_us\":%.0f,\"silnik_maks_us\":%u,\"rysowanie_us\":%.0f,\"wysylka_us\":%.0f,"
                "\"klatka_maks_us\":%u,\"ekran_proc\":%.1f,\"wolny_ram_dma\":%u,\"wifi\":%d,\"ip\":\"%s\",\"rssi\":%d}\n",
                n / sek, pomiar.silnikUs / n, (unsigned)pomiar.maksSilnikUs, pomiar.rysowanieUs / n, pomiar.wysylkaUs / n,
                (unsigned)pomiar.maksKlatkaUs, 100.0 * pomiar.piksele / (n * lcd::W * lcd::H),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL), (int)WiFi.status(),
                WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
  pomiar = Pomiar{};
  pomiar.od = ms;
}

static void klatka() {
  const int64_t t0 = esp_timer_get_time();
  maszyna::Widok w;
  maszyna::Efekty ef;
  if (dotykJest) {
    ui::Polecenia pol;
    const uint32_t ms = millis();
    ekranRgb.ustawWarstwe(tikiUi.klatka(ms, pol));
    ekranRgb.ustawTwarz(pol.twarzX / lcd::SKALA, pol.twarzY / lcd::SKALA, pol.twarzK / lcd::SKALA);
    if (pol.zmianaJasnosci) ledcWrite(lcd::PIN_PODSWIETLENIE, JASNOSC_PWM[pol.jasnosc]);
    if (pol.zmienSiec) otworzPortal();
    if (pol.zmianaGlosnosci) wyslijDoPieska("{\"t\":\"glosnosc\",\"v\":%d}", pol.glosnosc * 10);
    if (pol.zmianaKomory) wyslijDoPieska("{\"t\":\"komora\",\"n\":%d}", pol.komora);  // pasek LED pieska nad komorą
    if (pol.przypomnij) {  // pora leku albo zadania: piesek mówi (albo przynajmniej dzwoni i świeci)
      char b[96];
      snprintf(b, sizeof(b), "{\"t\":\"przypomnij\",\"tekst\":\"%s\"}", pol.przypomnienie);
      wyslijLinieDoPieska(b);
      Serial.println(b);
    }
    if (pol.mow && piesekWSieci(ms)) {  // mikrofon na ekranie: piesek zaczyna słuchać (przez Wi-Fi)
      wyslijLinieDoPieska("{\"t\":\"sluchaj\"}");
    } else if (pol.mow && lcd::PTT_PIESEK >= 0) {  // bez Wi-Fi: impuls na kabelku do BOOT pieska
      pinMode(lcd::PTT_PIESEK, OUTPUT_OPEN_DRAIN);
      digitalWrite(lcd::PTT_PIESEK, LOW);
      pttImpulsDo = millis() + lcd::PTT_IMPULS_MS;
    }
    const bool doZmiany = (pol.dotknieto && demoWl) ||
                          (!demoWl && lcd::AUTO_DEMO && tikiUi.tryb() == ui::Tryb::dom && ms - tikiUi.ostatniDotyk() > DEMO_PO_BEZCZYNNOSCI_MS &&
                           (ostatniaWiadomosc == 0 || ms - ostatniaWiadomosc > DEMO_PO_BEZCZYNNOSCI_MS * 3));
    if (doZmiany) {  // dotyk zatrzymuje pętlę min, bezczynność na ekranie głównym ją wznawia
      maszyna::Efekty e2;
      awatar->komenda('D', teraz(), e2);
      demoWl = !demoWl;
      wypisz(e2);
    }
    if (pol.stuk) {
      maszyna::Zdarzenie zd;
      zd.t = maszyna::TypZdarzenia::dotyk;
      zd.x = pol.stukX;
      zd.y = pol.stukY;
      zd.gest = (ms - ostatniStuk < lcd::PODWOJNY_MS) ? "podwojny" : "stuk";
      ostatniStuk = ms;
      wypisz(awatar->zdarzenie(zd, teraz()));
    }
  }
  const twarz::Poza& poza = awatar->klatkaEkranu(teraz(), w, ef);
  wypisz(ef);
  const int64_t t1 = esp_timer_get_time();
  const ekran_rgb::Prostokat r = ekranRgb.przygotuj(poza, w, teraz(), awatar->ograniczony());
  const uint32_t przygotowanieUs = (uint32_t)(esp_timer_get_time() - t1);
  const lcd::CzasyKlatki c = ekranDziala ? lcd::wyslij(ekranRgb, r) : lcd::CzasyKlatki{0, 0, 0};
  const uint32_t silnikUs = (uint32_t)(t1 - t0);
  const uint32_t calaUs = (uint32_t)(esp_timer_get_time() - t0);
  pomiar.klatki++;
  pomiar.silnikUs += silnikUs;
  pomiar.rysowanieUs += c.rysowanieUs + przygotowanieUs;
  pomiar.wysylkaUs += c.wysylkaUs;
  pomiar.piksele += c.piksele;
  if (silnikUs > pomiar.maksSilnikUs) pomiar.maksSilnikUs = silnikUs;
  if (calaUs > pomiar.maksKlatkaUs) pomiar.maksKlatkaUs = calaUs;
}

void setup() {
  Serial.setRxBufferSize(lcd::SERIAL_BUFOR_RX);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);  // tylko natywne USB; przez CH340 (UART0) Serial nie ma tej funkcji
#endif
  Serial.begin(lcd::SERIAL_BAUD);
  pinMode(lcd::PIN_MOW, INPUT_PULLUP);
  ekranDziala = lcd::start();
  awatar = new (pamiecAwatara) Awatar(teraz(), esp_random() | 1u, PROPORCJE);
  startDotyku();
  if (lcd::XIAOZHI_RX >= 0) Serial0.begin(lcd::XIAOZHI_BAUD, SERIAL_8N1, lcd::XIAOZHI_RX, -1);
  wczytajPlan();
  startSieci();
  if (lcd::PTT_PIESEK >= 0) pinMode(lcd::PTT_PIESEK, INPUT);  // bez ciągnięcia BOOT pieska przy starcie
  if (lcd::AUTO_DEMO) {
    maszyna::Efekty ef;
    awatar->komenda('D', teraz(), ef);
    demoWl = true;
  }
  pomiar.od = millis();
  Serial.printf("{\"t\":\"gotowy\",\"ekran\":\"ST7789 %dx%d\",\"ekran_dziala\":%s,\"blad\":\"%s\",\"psram\":%u}\n", lcd::W, lcd::H,
                ekranDziala ? "true" : "false", ekranDziala ? "" : lcd::bladLcd(), (unsigned)ESP.getPsramSize());
}

// Sen: po SEN_PO_MS bez rozmowy i dotyku Tiki zasypia (mina „sen”). Budzi go każda rozmowa
// (stany od pieska idą przez obsluzJson) albo dotyk. Sygnał „jestem” pieska nie budzi.
static constexpr uint32_t SEN_PO_MS = 2 * 60 * 1000;

static void pilnujSnu(uint32_t ms) {
  static bool spi = false;
  static uint32_t start = 0;
  if (!start) start = ms;
  uint32_t ostatnio = ostatniaWiadomosc ? ostatniaWiadomosc : start;
  if (tikiUi.ostatniDotyk() && (int32_t)(tikiUi.ostatniDotyk() - ostatnio) > 0) ostatnio = tikiUi.ostatniDotyk();
  const bool senny = ms - ostatnio > SEN_PO_MS && !xzSlucha && !xzMowi && !xzGlos;
  if (senny == spi) return;
  spi = senny;
  const uint32_t zachowaj = ostatniaWiadomosc;  // własna mina nie jest rozmową: nie przesuwa licznika
  xzMina(senny ? (int)stany::WyrazId::sen : -1);
  ostatniaWiadomosc = zachowaj;
}

void loop() {
  czytajPort();
  czytajXiaozhi();
  czytajSiec();
  poziomyXiaozhi();
  czytajPrzycisk();
  const uint32_t ms = millis();
  pttPiesek(ms);
  czytajDotyk(ms);
  if (ms - ostatniaKlatka < lcd::KLATKA_MS) {
    delay(1);
    return;
  }
  ostatniaKlatka = ms;
  pilnujSnu(ms);
  pilnujPlanu(ms);
  klatka();
  wypiszPomiar(ms);
}
