// maszyna.cpp – obsługa zdarzeń, 1:1 z OBSLUGA w maszyna.js. Porządki i widok: maszyna_widok.cpp.
#include "maszyna.h"

#include <math.h>
#include <string.h>

#include "maszyna_pomoc.h"
#include "utf8.h"

namespace maszyna {

using stany::WyrazId;
namespace U = stany::ustawienia;
namespace P = stany::priorytet;

namespace {

constexpr double CZAS_ZAPISANE_LOKALNIE = 4;
constexpr double CZAS_ZDJECIE_OFFLINE = 4;
constexpr double CZAS_CIEKAWOSCI_OFFLINE = 1.2;
constexpr double CZAS_ANALIZY = 30;
constexpr double CZAS_ZDJECIA = 7;
constexpr double CZAS_NAGRYWANIA = 3.5;
constexpr double CZAS_KOMORY = 4;
constexpr double CZAS_LEKU_OK = 3;
constexpr double CZAS_PAMIECI = 6;
constexpr double CZAS_OFFLINE = 6;
constexpr double CZAS_ONLINE = 3;
constexpr double CZAS_SPAROWANO = 3;
constexpr double CZAS_DZISIAJ = 8;
constexpr double ODLOZ_BATERIE = 300;

Karta kartaZ(RodzajKarty r, const char* tekst = nullptr, const char* nazwa = nullptr) {
  Karta k = nowaKarta(r);
  kopiujTekst(k.tekst, sizeof(k.tekst), tekst);
  kopiujTekst(k.nazwa, sizeof(k.nazwa), nazwa);
  return k;
}

Wynik potwierdzLek(const Stan& stan, const Alert& alert, bool przyjety, double teraz) {
  const Stan bez = usunAlert(stan, alert.id);
  Efekty ef{{}, 0};
  dodaj(ef, efLed(alert.dane.komora, "zgas"));
  Efekt e = efWyslijId(Wiadomosc::lek_potwierdzenie, alert.id);
  e.wl = przyjety;
  e.czas = teraz;
  dodaj(ef, e);
  if (przyjety) {
    const Stan s = zPrzejsciowym(bez, WyrazId::sukces, teraz, U::czasSukcesu);
    return wynik(zKomunikatem(s, kartaZ(RodzajKarty::lek_ok, nullptr, alert.dane.nazwa), teraz, CZAS_LEKU_OK), ef);
  }
  return wynik(zKomunikatem(bez, kartaZ(RodzajKarty::lek_pominiety, nullptr, alert.dane.nazwa), teraz, CZAS_LEKU_OK), ef);
}

Wynik akcjaAlertu(const Stan& stan, int i, double teraz) {
  const Alert& alert = stan.alerty[i];
  if (alert.rodzaj == RodzajAlertu::lek) {
    if (alert.dane.etap == Etap::otwarta) return potwierdzLek(stan, alert, true, teraz);
    Stan s = stan;
    s.alerty[i].dane.podpowiedz = true;
    Efekty ef{{}, 0};
    dodaj(ef, efWibracja("krotka"));
    return wynik(s, ef);
  }
  if (alert.rodzaj == RodzajAlertu::bateria_krytyczna) {
    Stan s = stan;
    s.alerty[i].od = teraz + ODLOZ_BATERIE;
    return wynik(s);
  }
  Efekty ef{{}, 0};
  dodaj(ef, efWyslijId(Wiadomosc::zamkniete, alert.id));
  return wynik(usunAlert(stan, alert.id), ef);
}

Wynik pttGora(const Stan& stan, double teraz) {
  if (stan.aktywnosc != Aktywnosc::sluchanie) return wynik(stan);
  Efekty ef{{}, 0};
  dodaj(ef, efMikrofon(false));
  if (stan.flagi.offline) {
    // bez sieci notatka głosowa zostaje na urządzeniu (wyśle się po połączeniu)
    Stan s = zPrzejsciowym(bezNapisow(ustawAktywnosc(stan, Aktywnosc::spokoj, teraz)), WyrazId::sukces, teraz, U::czasSukcesu);
    dodaj(ef, efekt(Fx::zapisz_lokalnie));
    return wynik(zKomunikatem(s, nowaKarta(RodzajKarty::zapisane_lokalnie), teraz, CZAS_ZAPISANE_LOKALNIE), ef);
  }
  Efekt e = efWyslij(Wiadomosc::ptt);
  e.slowo = "gora";
  dodaj(ef, e);
  return wynik(bezNapisow(ustawAktywnosc(stan, Aktywnosc::myslenie, teraz)), ef);
}

Wynik ptt(const Stan& stan, const Zdarzenie& zd, double teraz) {
  if (zd.a && !strcmp(zd.a, "gora")) return pttGora(stan, teraz);
  const Stan s = ruch(stan, teraz);
  const int alert = widocznyAlert(s, teraz);
  if (alert >= 0 && !zablokowany(s)) return akcjaAlertu(s, alert, teraz);
  Efekty ef{{}, 0};
  if (s.aktywnosc == Aktywnosc::mowienie) dodaj(ef, efekt(Fx::przerwij_mowe));
  dodaj(ef, efMikrofon(true));
  Efekt e = efWyslij(Wiadomosc::ptt);
  e.slowo = "dol";
  dodaj(ef, e);
  return wynik(bezKomunikatu(bezNapisow(ustawAktywnosc(s, Aktywnosc::sluchanie, teraz))), ef);
}

Wynik aparat(const Stan& stan, double teraz) {
  const Stan s = ruch(stan, teraz);
  if (zablokowany(s)) return wynik(s);
  Efekty ef{{}, 0};
  dodaj(ef, efekt(Fx::migawka));
  dodaj(ef, efekt(Fx::zdjecie));
  if (s.flagi.offline) {
    const Stan p = zPrzejsciowym(s, WyrazId::ciekawosc, teraz, CZAS_CIEKAWOSCI_OFFLINE);
    return wynik(zKomunikatem(p, nowaKarta(RodzajKarty::zdjecie_offline), teraz, CZAS_ZDJECIE_OFFLINE), ef);
  }
  dodaj(ef, efWyslij(Wiadomosc::zdjecie));
  const Stan a = ustawAktywnosc(s, Aktywnosc::ciekawosc, teraz);
  return wynik(zKomunikatem(a, nowaKarta(RodzajKarty::zdjecie_analiza), teraz, CZAS_ANALIZY), ef);
}

Wynik zdjecieWynik(const Stan& stan, const Zdarzenie& zd, double teraz) {
  Karta k = kartaZ(RodzajKarty::zdjecie, zd.tekst);
  k.liczba = zd.niepewne;
  const Stan s = zPrzejsciowym(ustawAktywnosc(stan, Aktywnosc::spokoj, teraz), WyrazId::sukces, teraz, U::czasSukcesu);
  return wynik(zKomunikatem(s, k, teraz, CZAS_ZDJECIA));
}

Wynik nagrywanie(const Stan& stan, const Zdarzenie& zd, double teraz) {
  Stan s = ruch(stan, teraz);
  const bool wl = zd.wl;
  if (wl == s.flagi.nagrywanie) return wynik(s);
  Karta k = nowaKarta(wl ? RodzajKarty::nagrywanie_start : RodzajKarty::nagrywanie_stop);
  k.sekundy = wl ? 0 : teraz - s.flagi.nagrywanieOd;
  s.flagi.nagrywanie = wl;
  s.flagi.nagrywanieOd = wl ? teraz : 0;
  Efekty ef{{}, 0};
  Efekt led = efekt(Fx::led_nagrywania);
  led.wl = wl;
  dodaj(ef, led);
  dodaj(ef, efWibracja("krotka"));
  Efekt w = efWyslij(Wiadomosc::nagrywanie);
  w.wl = wl;
  dodaj(ef, w);
  return wynik(zKomunikatem(s, k, teraz, CZAS_NAGRYWANIA), ef);
}

int pierwszyLek(const Stan& s, double teraz) {
  int naj = -1;
  for (int i = 0; i < s.liczbaAlertow; i++) {
    const Alert& a = s.alerty[i];
    if (a.rodzaj != RodzajAlertu::lek || !aktywny(a, teraz)) continue;
    if (naj < 0 || a.utworzony < s.alerty[naj].utworzony) naj = i;
  }
  return naj;
}

Wynik komora(const Stan& stan, const Zdarzenie& zd, double teraz) {
  Stan s = ruch(stan, teraz);
  const int n = zd.n;
  Efekty ef{{}, 0};
  Efekt e = efWyslij(Wiadomosc::komora);
  e.komora = n;
  e.wl = zd.otwarta;
  dodaj(ef, e);
  const int i = pierwszyLek(s, teraz);
  if (i < 0) {
    if (!zd.otwarta) return wynik(s, ef);
    Karta k = nowaKarta(RodzajKarty::komora_poza_planem);
    k.komora = n;
    return wynik(zKomunikatem(s, k, teraz, CZAS_KOMORY), ef);
  }
  Karta& lek = s.alerty[i].dane;
  if (zd.otwarta && n == lek.komora) {
    lek.etap = Etap::otwarta;
    lek.podpowiedz = false;
    dodaj(ef, efLed(n, "swiec"));
  } else if (zd.otwarta) {
    lek.etap = Etap::pomylka;
    lek.otwartaKomora = n;
    dodaj(ef, efLed(lek.komora, "pulsuj"));
    dodaj(ef, efWibracja("pomylka"));
  } else if (lek.etap == Etap::pomylka && n == lek.otwartaKomora) {
    lek.etap = Etap::czeka;
  }
  return wynik(s, ef);
}

Wynik lek(const Stan& stan, const Zdarzenie& zd, double teraz) {
  const Stan s = stan.aktywnosc == Aktywnosc::sen ? ustawAktywnosc(stan, Aktywnosc::spokoj, teraz) : stan;
  Alert a = nowyAlert(zd.id, RodzajAlertu::lek, P::lek, teraz);
  a.dane.rodzaj = RodzajKarty::lek;
  kopiujTekst(a.dane.nazwa, sizeof(a.dane.nazwa), zd.nazwa);
  kopiujTekst(a.dane.dawka, sizeof(a.dane.dawka), zd.dawka);
  kopiujTekst(a.dane.godzina, sizeof(a.dane.godzina), zd.godzina);
  a.dane.komora = zd.komora;
  Efekty ef{{}, 0};
  dodaj(ef, efLed(zd.komora, "pulsuj"));
  return wynik(dodajAlert(s, a), ef);
}

Wynik lekPotwierdz(const Stan& stan, const Zdarzenie& zd, double teraz) {
  const int i = znajdzAlert(stan, zd.id);
  if (i < 0) return wynik(stan);
  const Alert alert = stan.alerty[i];
  return potwierdzLek(ruch(stan, teraz), alert, zd.przyjety, teraz);
}

Wynik lekPozniej(const Stan& stan, const Zdarzenie& zd, double teraz) {
  const int i = znajdzAlert(stan, zd.id);
  if (i < 0) return wynik(stan);
  const double odstep = zd.za > 0 ? zd.za : U::drzemkaLeku;
  Stan s = ruch(stan, teraz);
  Alert& a = s.alerty[i];
  a.od = teraz + odstep;
  a.dane.etap = Etap::czeka;
  a.dane.poziom = 1;
  a.pokazany = false;
  a.dane.podpowiedz = false;
  Karta k = nowaKarta(RodzajKarty::lek_pozniej);
  k.liczba = (int)floor(odstep / 60 + 0.5);
  Efekty ef{{}, 0};
  dodaj(ef, efLed(a.dane.komora, "zgas"));
  dodaj(ef, efWyslijId(Wiadomosc::lek_pozniej, a.id));
  return wynik(zKomunikatem(s, k, teraz, CZAS_LEKU_OK), ef);
}

Wynik przypomnienie(const Stan& stan, const Zdarzenie& zd, double teraz) {
  const Stan s = stan.aktywnosc == Aktywnosc::sen ? ustawAktywnosc(stan, Aktywnosc::spokoj, teraz) : stan;
  Alert a = nowyAlert(zd.id, RodzajAlertu::przypomnienie, P::przypomnienie, teraz);
  a.dane = kartaZ(RodzajKarty::przypomnienie, zd.tekst);
  kopiujTekst(a.dane.godzina, sizeof(a.dane.godzina), zd.godzina);
  return wynik(dodajAlert(s, a));
}

Wynik siec(const Stan& stan, const Zdarzenie& zd, double teraz) {
  const bool offline = !zd.ok;
  if (offline == stan.flagi.offline) return wynik(stan);
  const bool przerwana = offline && przerywalna(stan);
  Stan s = przerwana ? ustawAktywnosc(stan, Aktywnosc::spokoj, teraz) : stan;
  s.flagi.offline = offline;
  const RodzajKarty r = przerwana ? RodzajKarty::zapisane_lokalnie : offline ? RodzajKarty::offline : RodzajKarty::online;
  return wynik(zKomunikatem(s, nowaKarta(r), teraz, offline ? CZAS_OFFLINE : CZAS_ONLINE));
}

Wynik sparowano(const Stan& stan, const Zdarzenie& zd, double teraz) {
  Stan s = zPrzejsciowym(ustawAktywnosc(stan, Aktywnosc::spokoj, teraz), WyrazId::sukces, teraz, U::czasSukcesu);
  s.maParowanie = false;
  return wynik(zKomunikatem(s, kartaZ(RodzajKarty::sparowano, nullptr, zd.nazwa ? zd.nazwa : "telefon"), teraz, CZAS_SPAROWANO));
}

Wynik mow(const Stan& stan, const Zdarzenie& zd, double teraz) {
  Stan s = bezKomunikatu(ustawAktywnosc(stan, Aktywnosc::mowienie, teraz));
  s.maNapisy = true;
  s.trybNapisow = zd.tryb && !strcmp(zd.tryb, "pamiec") ? TrybNapisow::pamiec : TrybNapisow::odpowiedz;
  kopiujTekst(s.napisy, sizeof(s.napisy), zd.tekst);
  return wynik(s);
}

Wynik mowKoniec(const Stan& stan, double teraz) {
  if (stan.aktywnosc != Aktywnosc::mowienie) return wynik(stan);
  const bool pamiec = stan.maNapisy && stan.trybNapisow == TrybNapisow::pamiec;
  const Stan s = bezNapisow(ustawAktywnosc(stan, Aktywnosc::spokoj, teraz));
  return wynik(pamiec ? zPrzejsciowym(s, WyrazId::sukces, teraz, U::czasSukcesu) : s);
}

Wynik transkrypcja(const Stan& stan, const Zdarzenie& zd) {
  if (stan.aktywnosc != Aktywnosc::sluchanie) return wynik(stan);
  Stan s = stan;
  s.maNapisy = true;
  s.trybNapisow = TrybNapisow::transkrypcja;
  kopiujTekst(s.napisy, sizeof(s.napisy), zd.tekst);
  return wynik(s);
}

Wynik zapisane(const Stan& stan, const Zdarzenie& zd, double teraz) {
  const Stan s = zPrzejsciowym(ustawAktywnosc(stan, Aktywnosc::spokoj, teraz), WyrazId::sukces, teraz, U::czasSukcesu);
  const Karta k = kartaZ(RodzajKarty::pamiec, zd.tekst, zd.zrodlo ? zd.zrodlo : "notatka głosowa");
  return wynik(zKomunikatem(s, k, teraz, CZAS_PAMIECI));
}

Wynik dotyk(const Stan& stan, const Zdarzenie& zd, double teraz) {
  const Stan s = ruch(stan, teraz);
  Efekty ef{{}, 0};
  Efekt e = efekt(Fx::dotyk);
  e.x = zd.x;
  e.y = zd.y;
  e.slowo = zd.gest;
  dodaj(ef, e);
  const char* g = zd.gest ? zd.gest : "";
  if (!strcmp(g, "podwojny") && widocznyAlert(s, teraz) < 0) {
    return wynik(zPrzejsciowym(s, WyrazId::radosc, teraz, U::czasRadosci), ef);
  }
  if (!strcmp(g, "przesun_gora")) return wynik(zKomunikatem(s, nowaKarta(RodzajKarty::dzisiaj), teraz, CZAS_DZISIAJ), ef);
  if (!strcmp(g, "przesun_dol")) return wynik(bezKomunikatu(s), ef);
  return wynik(s, ef);
}

Wynik stanReczny(const Stan& stan, const Zdarzenie& zd) {
  Stan s = stan;
  s.maReczny = zd.wyraz >= 0 && zd.wyraz < stany::LICZBA_WYRAZOW;
  s.reczny = s.maReczny ? (WyrazId)zd.wyraz : WyrazId::spokoj;
  return wynik(s);
}

}  // namespace

// zdarzenia z dłuższą logiką dzielone z porządkami (maszyna_widok.cpp)
Wynik obsluzBlad(const Stan& stan, const char* kod, const char* tekst, double teraz);
Wynik obsluzBaterie(const Stan& stan, const Zdarzenie& zd, double teraz);

Wynik obsluz(const Stan& s, const Zdarzenie& zd, double teraz) {
  using T = TypZdarzenia;
  switch (zd.t) {
    case T::ptt: return ptt(s, zd, teraz);
    case T::aparat: return aparat(s, teraz);
    case T::zdjecie_wynik: return zdjecieWynik(s, zd, teraz);
    case T::nagrywanie: return nagrywanie(s, zd, teraz);
    case T::komora: return komora(s, zd, teraz);
    case T::lek: return lek(s, zd, teraz);
    case T::lek_potwierdz: return lekPotwierdz(s, zd, teraz);
    case T::lek_pozniej: return lekPozniej(s, zd, teraz);
    case T::przypomnienie: return przypomnienie(s, zd, teraz);
    case T::zamknij: return wynik(usunAlert(s, zd.id));
    case T::blad: return obsluzBlad(s, zd.kod, zd.tekst, teraz);
    case T::siec: return siec(s, zd, teraz);
    case T::bateria: return obsluzBaterie(s, zd, teraz);
    case T::parowanie: {
      Stan p = ustawAktywnosc(ruch(s, teraz), Aktywnosc::parowanie, teraz);
      p.maParowanie = true;
      kopiujTekst(p.kodParowania, sizeof(p.kodParowania), zd.kod);
      return wynik(p);
    }
    case T::sparowano: return sparowano(s, zd, teraz);
    case T::myslenie: return wynik(ustawAktywnosc(s, Aktywnosc::myslenie, teraz));
    case T::transkrypcja: return transkrypcja(s, zd);
    case T::mow: return mow(s, zd, teraz);
    case T::mow_koniec: return mowKoniec(s, teraz);
    case T::zapamietuje: return wynik(ustawAktywnosc(s, Aktywnosc::zapamietywanie, teraz));
    case T::zapisane: return zapisane(s, zd, teraz);
    case T::dotyk: return dotyk(s, zd, teraz);
    case T::radosc: return wynik(zPrzejsciowym(s, WyrazId::radosc, teraz, U::czasRadosci));
    case T::stan: return stanReczny(s, zd);
    case T::sen: return wynik(bezKomunikatu(ustawAktywnosc(s, Aktywnosc::sen, teraz)));
    case T::pobudka: return wynik(ruch(s, teraz));
    case T::tik: return wynik(s);
    default: return wynik(s);  // karta, poziom: poza maszyną
  }
}

}  // namespace maszyna
