// ui_tiki.h – interfejs Tiki na ekranie dotykowym, jak ekran-figma/aplikacja (ui.js, sceny-ust.js):
// dom (stuknięcie = „bup”), orbita 8 ikon wokół stworka (przytrzymaj albo przeciągnij od góry),
// sceny dźwięk (pierścień-pokrętło), światło (przeciąganie w pionie, prawdziwe podświetlenie), leki.
// Stuknięcie w stworka cofa. Czysty C++ (test na hoście): dotyk wchodzi, wychodzą warstwa i polecenia.
#pragma once
#include <stdint.h>

#include "warstwa.h"

namespace ui {

enum class Tryb : uint8_t { dom, orbita, scena };
// leki = pierścień dnia (pory leków i zadania, 13.11, ui_dzien.cpp); tydzien, apteczka, napelnij = jego podsceny
enum class Scena : uint8_t { dzwiek, swiatlo, leki, nagrania, polaczenia, prywatnosc, ja, tydzien, apteczka, napelnij, BRAK };

// plan dnia (jak stan.js aplikacji): leki jako kształty, pory = komory 1–4, zadania na pierścieniu doby
enum class Ksztalt : uint8_t { okragla, podluzna, kapsulka };
enum class KolorLeku : uint8_t { bialy, lawenda, szary, piasek };
enum class Dawka : uint8_t { pozniej, czeka, przyjete, pominiete };
enum class Kom : uint8_t { brak, ok, pominiete, czeka, pelna, pusta };  // kropka tygodnia
struct Lek { char nazwa[16]; Ksztalt ksztalt; KolorLeku kolor; uint8_t ile; uint8_t pory; };  // pory: bit 0 rano … 3 noc
struct Zadanie { char ik[12]; char nazwa[16]; int16_t min; bool zrobione; };

// co interfejs każe zrobić reszcie urządzenia w tej klatce
struct Polecenia {
  float twarzX = 120, twarzY = 160, twarzK = 112.8f;  // położenie i skala twarzy
  bool stuk = false;            // „bup”: stuknięcie w stworka na ekranie głównym
  float stukX = 0, stukY = 0;   // 0..1
  int jasnosc = 3;              // 1..5 (podświetlenie)
  bool zmianaJasnosci = false;
  bool dotknieto = false;       // jakikolwiek dotyk w tej klatce (zatrzymuje pętlę demo)
  bool zmienSiec = false;       // „zmień sieć”: uruchomić punkt dostępu Tiki ze stroną do wpisania sieci
  int glosnosc = 6;             // 0..10 (głośnik pieska)
  bool zmianaGlosnosci = false; // palec przestawił pokrętło: wysłać do pieska
  int komora = 0;               // światło komory na pasku pieska: 1..4, 0 = zgaś
  bool zmianaKomory = false;    // wysłać {"t":"komora","n":…} do pieska
  bool mow = false;             // mikrofon na ekranie: impuls PTT do pieska (prawdziwa rozmowa)
  bool przypomnij = false;      // właśnie wybiła pora leku albo zadania: piesek ma to powiedzieć
  char przypomnienie[48] = {0}; // co powiedzieć (np. „czas na lek: magnez”)
};

// plan zapisywany w pamięci płytki (Preferences w .ino); wersja albo rozmiar inny = wartości domyślne
constexpr int MAKS_LEKOW = 5, MAKS_ZADAN = 5;
struct PlanZapis {
  uint16_t wersja = 0, rozmiar = 0;
  int32_t dzien = -1;           // dzień daty (rok*400 + dzień roku), -1 = nieznany
  Lek leki[MAKS_LEKOW];
  uint8_t ileLekow = 0;
  Zadanie zad[MAKS_ZADAN];
  uint8_t ileZad = 0;
  Dawka dawki[4];
  Kom tydz[7][4];
  int16_t odlozone[4];          // „później”: minuta ponownego przypomnienia, -1 = brak
  int8_t dzis = 0;
};
constexpr uint16_t WERSJA_PLANU = 1;

// odpowiedź na polecenie planu z głosu (piesek): tekst wraca do pieska jako wynik narzędzia
enum class WynikPlanu : uint8_t { ok, juzJest, pelno, brak, zle };

enum class TrybSieci : uint8_t { brak, laczy, polaczona, punktDostepu };
enum class StanPieska : uint8_t { nieznany, polaczony, brak };  // piesek z Xiaozhi = głos i słuch Tiki

class Tiki {
 public:
  Tiki();
  // stan palca z kontrolera dotyku (w pikselach ekranu 240x320), wywoływać przy każdym odczycie
  void dotyk(bool palec, int x, int y, uint32_t ms);
  // klatka: przelicza animacje, zwraca warstwę do narysowania i polecenia
  const warstwa::Warstwa& klatka(uint32_t ms, Polecenia& p);
  Tryb tryb() const { return tryb_; }
  // stan Wi-Fi do sceny „łączność” (wywoływać co sekundę)
  void ustawSiec(const char* nazwa, int rssi, const char* adres, TrybSieci tryb);
  // czy piesek (głos i słuch) się odzywa: dymek w rogu otwartego interfejsu (orbity)
  void ustawPiesek(StanPieska s) { pies_ = s; }
  // głośność zgłoszona przez pieska (0..10), np. po „ciszej”; nie rusza pokrętła, gdy palec właśnie je kręci
  void ustawGlosnosc(int v, uint32_t ms);
  // pokaż scenę „łączność” (np. gdy ekran sam otworzył sieć Tiki do ustawienia Wi-Fi)
  void pokazLacznosc(uint32_t ms) { otworzScene(Scena::polaczenia, ms); }
  StanPieska piesek() const { return pies_; }
  // bieżąca godzina w minutach od północy (z sieci); bez niej pierścień pokazuje 11:40 jak w prototypie
  // dzien: 0 = poniedziałek; dzienDaty: rosnący numer dnia (rok*400 + dzień roku) – jego zmiana = nowy dzień planu
  void ustawCzas(int minuty, uint32_t ms, int dzienTygodnia = -1, int dzienDaty = -1);
  uint32_t ostatniDotyk() const { return ostatniDotyk_; }
  // plan: zapis i odczyt z pamięci płytki; wczytaj zwraca false, gdy zapis nie pasuje (zostają domyślne)
  void zapiszPlan(PlanZapis& z) const;
  bool wczytajPlan(const PlanZapis& z);
  // polecenia z głosu (narzędzia pieska); pory: bit 0 rano … 3 noc; min: minuty od północy; ik: nazwa ikony
  WynikPlanu dodajLek(const char* nazwa, int pory, int ile, uint32_t ms);
  WynikPlanu dodajZadanie(const char* nazwa, int min, const char* ik, uint32_t ms);
  WynikPlanu usun(const char* nazwa, uint32_t ms);
  WynikPlanu przyjete(int pora, uint32_t ms);  // pora -1 = ta, która teraz czeka (albo najbliższa minionej)
  WynikPlanu nieprzyjete(int pora, uint32_t ms);  // pomyłka: dawka wraca do „jeszcze nie”
  // krótki opis planu dla pieska („co mam dziś”), UTF-8, mieści się w n bajtach
  void opisPlanu(char* b, int n) const;

 private:
  void otworzOrbite(uint32_t ms);
  void zamknij(uint32_t ms);
  void otworzScene(Scena s, uint32_t ms);
  void slowo(const char* t, uint32_t ms, uint32_t naMs = 1400);
  int planetaPod(int x, int y) const;
  bool naStworku(int x, int y) const;
  int przyciskPod(int x, int y) const;
  void puscWScenie(int x, int y, uint32_t ms);
  void zbuduj(uint32_t ms);
  // klocki warstwy
  void kolo(float x, float y, float r, float grubosc, warstwa::Kolor k, float a);
  void luk(float x, float y, float r, float grubosc, float k0, float k1, warstwa::Kolor k, float a);
  void ikona(const char* nazwa, float cx, float cy, warstwa::Kolor k, float a);
  void napis(const char* t, float cx, float cy, bool duzy, warstwa::Kolor k, float a);
  void przycisk(const char* ik, float x, float y, bool wl, float a);
  // sceny dnia (ui_dzien.cpp)
  void zbudujDzien(uint32_t ms, float a);
  bool puscDzien(int x, int y, uint32_t ms);   // true = obsłużone
  bool wsteczDzien(uint32_t ms);               // true = cofnięcie wewnątrz sceny (skupienie, dodawanie)
  void klatkaDzien(uint32_t ms);               // przypomnienia o godzinie, kroki głosu (symulacja)
  void tabletka(const Lek& l, float cx, float cy, float s, float a);
  void elementDnia(float x, float y, float r, bool wybrany, bool tlo, int stan, float a);
  void zapalKomore(int n) { komora_ = n; zmKomora_ = true; }
  int godzinaPory(int j) const;

  warstwa::Warstwa w_;
  Tryb tryb_ = Tryb::dom;
  Scena scena_ = Scena::BRAK;
  uint32_t zmiana_ = 0;        // kiedy zmienił się tryb (animacje wejścia)
  // twarz: bieżąca i docelowa
  float tx_ = 120, ty_ = 160, tk_ = 112.8f;
  uint32_t ostatniaKlatka_ = 0;
  // gest
  bool palec_ = false;
  int x0_ = 0, y0_ = 0, x_ = 0, y_ = 0;
  uint32_t t0_ = 0, ostatniDotyk_ = 0;
  bool ruch_ = false, zuzyty_ = false, ciagnie_ = false;
  int cel_ = -1;               // planeta pod palcem
  int jasnoscStart_ = 3;
  // słowo pod stworkiem
  char slowo_[24] = {0};
  uint32_t slowoDo_ = 0;
  // ustawienia (pokazowe, poza jasnością)
  int glosnosc_ = 6, jasnosc_ = 3;
  bool cisza_ = false;
  bool przelaczniki_[3][4] = {{true, true, true, false}, {false, false, false, false}, {false, false, true, false}};  // dźwięk, światło, leki
  // zgłoszenia na następną klatkę
  bool stuk_ = false, zmJasn_ = false, dotknieto_ = false, zmGlos_ = false;
  uint32_t glosRecznieMs_ = 0;  // kiedy palec ostatnio zmienił głośność
  float stukX_ = 0, stukY_ = 0;
  uint32_t wersjaTresci_ = 1;  // zmiana treści warstwy (nie animacji)
  // Wi-Fi
  char siecNazwa_[33] = {0}, siecAdres_[16] = {0};
  int siecRssi_ = 0;
  TrybSieci siecTryb_ = TrybSieci::brak;
  bool zmienSiec_ = false;
  StanPieska pies_ = StanPieska::nieznany;
  // plan dnia
  Lek leki_[5] = {{"witamina D", Ksztalt::okragla, KolorLeku::bialy, 1, 0b0001},
                  {"metformina", Ksztalt::podluzna, KolorLeku::lawenda, 1, 0b0110},
                  {"magnez", Ksztalt::kapsulka, KolorLeku::szary, 1, 0b1000}};
  int ileLekow_ = 3;
  Zadanie zad_[5] = {{"kalendarz", "dentysta", 600, true}, {"lista", "zakupy", 990, false}};
  int ileZad_ = 2;
  Dawka dawki_[4] = {Dawka::przyjete, Dawka::czeka, Dawka::pozniej, Dawka::pozniej};
  Kom tydz_[7][4] = {{Kom::ok, Kom::ok, Kom::ok, Kom::pominiete}, {}, {Kom::pelna, Kom::pelna, Kom::pelna, Kom::pelna},
                     {Kom::pelna, Kom::pelna, Kom::pelna, Kom::pelna}, {Kom::pusta, Kom::pusta, Kom::pusta, Kom::pusta},
                     {Kom::pusta, Kom::pusta, Kom::pusta, Kom::pusta}, {Kom::pusta, Kom::pusta, Kom::pusta, Kom::pusta}};
  int teraz_ = 700, dzis_ = 1;     // 11:40, wtorek
  int dzienDaty_ = -1;             // dzień daty, którego dotyczą dawki_ (zmiana = nowy dzień)
  bool zPamieci_ = false;          // plan wczytany z pamięci: nie nadpisywać tygodnia pokazowym
  int16_t odlozone_[4] = {-1, -1, -1, -1};
  bool przypomnij_ = false;
  char przypomnienie_[48] = {0};
  void nowyDzien(int dzienDaty, int dzienTygodnia);
  bool poraMaLek(int j) const;
  void przypomnienie(const char* fmt, const char* co);
  bool czasZSieci_ = false;
  int ostatniaMinuta_ = -1;
  // dzień: 0 zwykły, 1 skupienie, 2 dodaj, 3 czas
  int trybDnia_ = 0, wybrany_ = -1;  // 0..3 pora, 10+i zadanie, 99 nowe zadanie
  int noweIk_ = 0, noweMin_ = 810;
  bool wiecejDnia_ = false;
  uint32_t wpadaOd_ = 0; int wpada_ = -1;   // animacja: nowy element wpada na pierścień
  // głos (symulacja jak w prototypie): 1 = zadanie, 2 = lek; faza słucha → myśli → gotowe
  int glosCo_ = 0; uint32_t glosOd_ = 0;
  int lekWybrany_ = 0;
  // napełnianie: dni do napełnienia, bieżący dzień, komora, faza 0 komora, 1 kapsuła, 2 koniec
  int napDni_[7] = {0}, napIle_ = 0, napI_ = 0, napKomora_ = 1, napFaza_ = 0;
  uint32_t napZmiana_ = 0;
  int komora_ = 0; bool zmKomora_ = false, mow_ = false;
};

}  // namespace ui
