// twarz.h – port silnika animacji z src/core/silnik.js (czysty C++, bez Arduino i U8g2).
// Kształty się przelewają (morfing punktów z mapowaniem), ruch dają sprężyny: spojrzenie,
// przechył, zgniot i rozciąganie, podskok, układ, jasność. Wyjście co klatkę: Poza
// w jednostkach twarzy (x -1..1, y w dół). Ten sam układ współrzędnych i te same stałe co w JS.
// Czas i obliczenia w double (jak JS), punkty w float (jak Float32Array).
#pragma once
#include <stdint.h>

#include "stany.h"
#include "twarz_dodatki.h"
#include "twarz_ksztalty.h"

namespace twarz {

constexpr int MAKS_DODATKOW = 6;
constexpr int MAKS_ZDARZEN = 8;

struct Cecha {
  float pkt[N * 2];
  float szer;
  float wyp;
  float a;
  bool akcent;
};

struct Poza {
  Cecha oczy[2];
  Cecha usta;
  Cecha dodatki[MAKS_DODATKOW];
  int liczbaDodatkow;
  float jasnosc;
  float blysk;
  float ukladS;
  float ukladY;
  stany::WyrazId wyraz;
};

struct Diagnostyka {
  stany::WyrazId wyraz;
  double t, morf, gx, gy, zgniot, bob, wysokoscOka, otwarcie, uklSkala, jasnosc;
  int dodatki;
  bool ograniczony;
};

enum class Uklad : uint8_t { pelny, napisy, karta };
// układy ekranu [skala, przesunięcie y] jak UKLADY w silnik.js (indeks = Uklad)
inline constexpr double UKLADY[3][2] = {{1, 0}, {0.8, -0.2}, {0.42, -0.72}};
enum class Zrodlo : uint8_t { mik, glosnik };
enum class Dotyk : uint8_t { mrug, spojrzenie };

struct Sprezyna {
  double x;
  double v;
};

struct Morf {
  float lok[N * 2];
  float od[N * 2];
  float cel[N * 2];
  double szer, szerOd, szerCel;
  double wyp, wypOd, wypCel;
  double u, czas;
  Mapowanie mapa;
  bool fala;  // dynamiczne usta "fala" (myślenie)
  bool mruga;
};

enum class RodzajZdarzenia : uint8_t { podskok, zgniot, mrugnijPodwojnie };

struct Zaplanowane {
  double kiedy;
  RodzajZdarzenia rodzaj;
  double wartosc;
};

struct Opcje {
  uint32_t ziarno = 7;
  double proporcje = 280.0 / 240.0;
  bool ograniczonyRuch = false;
  double zywosc = 1;
};

class Silnik {
 public:
  explicit Silnik(const Opcje& opcje = Opcje());

  void ustawWyraz(stany::WyrazId nowy);
  void ustawUklad(Uklad u) { uklad_ = u; }
  void ustawPoziom(Zrodlo zrodlo, double v);
  void ustawPoziomAlertu(int n) { poziomAlertu_ = n > 0 ? n : 1; }
  void ustawOgraniczony(bool o) { ogr_ = o; }
  void ustawZywosc(double z) { zyw_ = z; }
  // Przesunięcie dodatków pod ekran poziomy (0 = pozycje z JS, 1 = układ poziomy).
  void ustawKotwicePoziome(double waga) { kotwice_ = waga; }
  void migawka();
  void mrugnij() { mrugnijOko(false, -1, false); }
  Dotyk dotknij(double x, double y);
  const Poza& krok(double dtWe);
  Diagnostyka diagnostyka() const;
  bool ograniczony() const { return ogr_; }
  stany::WyrazId wyraz() const { return klucz_; }

 private:
  struct Cele {
    double gx, gy, przechyl, bob;
  };

  double los();
  void startMorf(Morf& f, const stany::Ksztalt& probka, double czas, bool fala);
  void krokMorf(Morf& f, double dt);
  void zaplanuj(double za, RodzajZdarzenia r, double wartosc);
  void wykonaj(const Zaplanowane& z);
  void krokZdarzen();
  void podskok(double sila);
  void impuls(stany::TypWejscia typ, double zgniot);
  void mrugnijOko(bool podwojne, int oko, bool szybko);
  double wartoscMrug();
  void planujMrug();
  Cele cele();
  void krokSprezyn(double dt, const Cele& c);
  void krokPoziomow(double dt);
  void ustawRzut(double bobDod);
  void rzut(double x, double y, float* out, int i) const;
  void zlozOko(int i, double mrugniecie, double sluch);
  void zlozUsta();
  void zlozDodatki();
  const stany::Wyraz& w() const { return stany::WYRAZY[(int)klucz_]; }

  uint32_t ziarno_;
  double H_;
  bool ogr_;
  double zyw_;
  double t_ = 0;
  stany::WyrazId klucz_ = stany::WyrazId::spokoj;
  int poziomAlertu_ = 1;
  Uklad uklad_ = Uklad::pelny;
  double kotwice_ = 0;

  Morf oczy_[2];
  Morf usta_;
  Sprezyna gx_{0, 0}, gy_{0, 0}, przechyl_{0, 0}, zgniot_{0, 0}, bob_{0, 0};
  Sprezyna sx_[2] = {{1, 0}, {1, 0}}, sy_[2] = {{1, 0}, {1, 0}};
  Sprezyna dy_{0, 0}, ustaSx_{1, 0}, jasnosc_{1, 0}, ukladS_{1, 0}, ukladY_{0, 0}, dodAlfa_{1, 0};

  double lvMik_ = 0, lvGlosnik_ = 0, lvMikG_ = 0, lvSzybki_ = 0, lvWolny_ = 0, lvMowa_ = 0;
  double mrugNast_ = 1.2, mrugStart_ = -1;
  double mrugDlug_[3] = {0.07, 0.04, 0.13};
  bool mrugPodwojne_ = false;
  int mrugOko_ = -1;
  double sakadaNast_ = 1, sakadaX_ = 0, sakadaY_ = 0;
  double dotykDo_ = -1, dotykX_ = 0, dotykY_ = 0;
  Zaplanowane zdarzenia_[MAKS_ZDARZEN];
  int liczbaZdarzen_ = 0;
  double wejscieT_ = 0;
  double wstrzas_ = -10;
  double blysk_ = 0;
  double nastPodskok_ = 0;
  double otwarcie_ = 0;

  // bieżące przekształcenie twarzy (ustawRzut)
  double rSx_ = 1, rSy_ = 1, rCos_ = 1, rSin_ = 0, rTx_ = 0, rTy_ = 0, rL_ = 1, rLY_ = 0;

  Poza poza_;
};

}  // namespace twarz
