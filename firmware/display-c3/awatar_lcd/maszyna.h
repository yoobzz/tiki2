// maszyna.h – port src/core/maszyna.js: czysta maszyna stanów awatara.
// krok(stan, zdarzenie, teraz) zwraca NOWY stan i efekty (wejście się nie zmienia), więc
// zachowuje się tak samo na urządzeniu i w testach. Stan ma stałe rozmiary (bez sterty).
//
//  aktywnosc  – jedna bieżąca czynność
//  flagi      – nagrywanie, offline, bateria (nakładają się na wszystko)
//  alerty     – kolejka z priorytetami (bateria_krytyczna > blad > lek > przypomnienie)
//  przejsciowy– krótka reakcja (sukces, radość) wracająca sama do aktywności
//  komunikat  – karta informacyjna z czasem życia
// Rozmowy użytkownika (słuchanie..mówienie) nic nie przerywa: alerty czekają w kolejce.
#pragma once
#include <stdint.h>

#include "stany.h"

namespace maszyna {

constexpr int DL_ID = 41;       // protokol.js: id tekst(40)
constexpr int DL_NAZWA = 61;    // nazwa leku tekst(60); w karcie "pamiec" tu jest źródło
constexpr int DL_DAWKA = 31;
constexpr int DL_GODZINA = 6;
constexpr int DL_KOD = 13;
constexpr int DL_TEKST = 97;    // dłuższe teksty przechowujemy ucięte: ekran mieści 4 wiersze
constexpr int DL_NAPISY = 65;   // napisy nie są rysowane na OLED, zostaje tylko początek
constexpr int MAKS_ALERTOW = 6;
constexpr int MAKS_EFEKTOW = 8;

enum class Aktywnosc : uint8_t { spokoj, sen, sluchanie, myslenie, mowienie, zapamietywanie, ciekawosc, parowanie };
enum class RodzajAlertu : uint8_t { bateria_krytyczna, blad, lek, przypomnienie, karta };
enum class Etap : uint8_t { czeka, otwarta, pomylka };
enum class TrybNapisow : uint8_t { odpowiedz, pamiec, transkrypcja };
enum class RodzajKarty : uint8_t {
  lek, przypomnienie, blad, bateria_krytyczna, wlasna, lek_ok, lek_pominiety, lek_pozniej,
  komora_poza_planem, bateria, parowanie, sparowano, pamiec, zdjecie_analiza, zdjecie,
  zdjecie_offline, offline, online, zapisane_lokalnie, nagrywanie_start, nagrywanie_stop, dzisiaj
};

struct Karta {
  RodzajKarty rodzaj;
  char nazwa[DL_NAZWA];
  char dawka[DL_DAWKA];
  char godzina[DL_GODZINA];
  char tekst[DL_TEKST];
  char kod[DL_KOD];
  int komora;
  int otwartaKomora;  // 0 = brak
  int liczba;         // poziom baterii, minuty, niepewne
  double sekundy;     // długość nagrania
  Etap etap;
  int poziom;
  bool podpowiedz;
};

struct Alert {
  char id[DL_ID];
  RodzajAlertu rodzaj;
  int prio;
  Karta dane;
  double utworzony, od;
  bool pokazany;  // pokazanyOd !== null
  double pokazanyOd;
  bool maDo;
  double doCzasu;
};

struct Flagi {
  bool nagrywanie;
  double nagrywanieOd;
  bool offline;
  int bateria;
  bool ladowanie;
};

struct Stan {
  Aktywnosc aktywnosc;
  double aktywnaOd;
  bool maPrzejsciowy;
  stany::WyrazId przejsciowy;
  double przejsciowyDo;
  bool maKomunikat;
  Karta komunikat;
  double komunikatDo;
  Alert alerty[MAKS_ALERTOW];
  int liczbaAlertow;
  Flagi flagi;
  bool maBlad;
  char kodBledu[DL_KOD];
  bool maNapisy;
  TrybNapisow trybNapisow;
  char napisy[DL_NAPISY];
  bool maParowanie;
  char kodParowania[DL_KOD];
  double ostatniRuch;
  bool maReczny;
  stany::WyrazId reczny;
};

enum class TypZdarzenia : uint8_t {
  ptt, aparat, nagrywanie, komora, dotyk, bateria, siec, poziom, lek, lek_potwierdz, lek_pozniej,
  myslenie, transkrypcja, mow, mow_koniec, zapamietuje, zapisane, zdjecie_wynik, przypomnienie,
  zamknij, blad, blad_koniec, parowanie, sparowano, karta, radosc, stan, sen, pobudka, tik, LICZBA
};

// Zdarzenie po walidacji (protokol.cpp). Teksty wskazują na bufor linii wejściowej.
struct Zdarzenie {
  TypZdarzenia t = TypZdarzenia::tik;
  const char* a = nullptr;  // ptt: "dol" / "gora"
  const char* id = nullptr;
  const char* nazwa = nullptr;
  const char* dawka = nullptr;
  const char* godzina = nullptr;
  const char* tekst = nullptr;
  const char* kod = nullptr;
  const char* zrodlo = nullptr;
  const char* tryb = nullptr;
  const char* gest = nullptr;
  int komora = 0, n = 0, niepewne = 0;
  int wyraz = -1;  // stan: indeks WyrazId, -1 = zdejmij ręczny wyraz
  double poziom = 0, v = 0, za = 0, x = 0, y = 0;
  bool otwarta = false, przyjety = false, wl = false, ok = false, ladowanie = false;
};

enum class Fx : uint8_t {
  wyslij, led, wibracja, mikrofon, przerwij_mowe, migawka, zdjecie, dzwiek, led_nagrywania, zapisz_lokalnie, dotyk
};
enum class Wiadomosc : uint8_t { brak, ptt, lek_potwierdzenie, lek_pozniej, zamkniete, nagrywanie, komora, zdjecie };

struct Efekt {
  Fx fx;
  Wiadomosc msg;
  const char* slowo;  // tryb diody, wzór wibracji, nazwa dźwięku, ptt "a", gest
  int komora;         // dioda, komora n
  bool wl;            // mikrofon, nagrywanie, przyjety, otwarta
  double czas;        // lek_potwierdzenie
  double x, y;        // dotyk
  char id[DL_ID];
};

struct Efekty {
  Efekt e[MAKS_EFEKTOW];
  int ile;
};

struct Wynik {
  Stan stan;
  Efekty efekty;
};

struct Status {
  bool nagrywanie;
  double sekundyNagrania;
  bool offline;
  int bateria;
  bool ladowanie;
  bool slabaBateria;
  bool blad;
  char kodBledu[DL_KOD];
  int czeka;
};

struct Widok {
  stany::WyrazId wyraz;
  Aktywnosc aktywnosc;
  bool maKarte;
  Karta karta;
  bool maAlert;
  RodzajAlertu rodzajAlertu;
  int poziomAlertu;
  char idAlertu[DL_ID];
  bool maNapisy;
  char napisy[DL_NAPISY];
  Status status;
};

Stan stanPoczatkowy(double teraz);
Wynik krok(const Stan& stan, const Zdarzenie& zd, double teraz);
Widok widok(const Stan& stan, double teraz);

// pomocnicze, wspólne dla maszyna.cpp i maszyna_widok.cpp
bool zablokowany(const Stan& s);
int widocznyAlert(const Stan& s, double teraz);  // indeks albo -1
int liczbaAktywnych(const Stan& s, double teraz);
bool aktywny(const Alert& a, double teraz);

}  // namespace maszyna
