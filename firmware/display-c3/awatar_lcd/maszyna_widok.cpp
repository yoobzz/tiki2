// maszyna_widok.cpp – kolejka alertów, porządki po kroku, krok() i widok() z maszyna.js.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "maszyna.h"
#include "maszyna_pomoc.h"
#include "utf8.h"

namespace maszyna {

using stany::WyrazId;
namespace U = stany::ustawienia;
namespace P = stany::priorytet;

constexpr double CZAS_BATERII = 4;

Wynik obsluz(const Stan& s, const Zdarzenie& zd, double teraz);

bool zablokowany(const Stan& s) {
  const Aktywnosc a = s.aktywnosc;
  return a == Aktywnosc::sluchanie || a == Aktywnosc::myslenie || a == Aktywnosc::mowienie || a == Aktywnosc::zapamietywanie;
}

bool aktywny(const Alert& a, double teraz) { return a.od <= teraz && (!a.maDo || a.doCzasu > teraz); }

namespace {

// czy a idzie w kolejce przed b (prio malejąco, potem starsze)
bool przed(const Alert& a, const Alert& b) { return a.prio > b.prio || (a.prio == b.prio && a.utworzony < b.utworzony); }

}  // namespace

int widocznyAlert(const Stan& s, double teraz) {
  const bool blok = zablokowany(s);
  int naj = -1;
  for (int i = 0; i < s.liczbaAlertow; i++) {
    const Alert& a = s.alerty[i];
    if (!aktywny(a, teraz) || (blok && a.prio < P::bateria_krytyczna)) continue;
    if (naj < 0 || przed(a, s.alerty[naj])) naj = i;
  }
  return naj;
}

int liczbaAktywnych(const Stan& s, double teraz) {
  int n = 0;
  for (int i = 0; i < s.liczbaAlertow; i++) n += aktywny(s.alerty[i], teraz);
  return n;
}

Wynik obsluzBlad(const Stan& stan, const char* kod, const char* tekst, double teraz) {
  const char* k = kod && kod[0] ? kod : "E";
  const Stan s = przerywalna(stan) ? bezKomunikatu(ustawAktywnosc(stan, Aktywnosc::spokoj, teraz)) : stan;
  char id[DL_ID];
  snprintf(id, sizeof(id), "blad-%s", k);
  Alert a = nowyAlert(id, RodzajAlertu::blad, P::blad, teraz);
  a.dane.rodzaj = RodzajKarty::blad;
  kopiujTekst(a.dane.kod, sizeof(a.dane.kod), k);
  kopiujTekst(a.dane.tekst, sizeof(a.dane.tekst), tekst);
  a.maDo = true;
  a.doCzasu = teraz + U::czasBledu;
  Stan z = s;
  z.maBlad = true;
  kopiujTekst(z.kodBledu, sizeof(z.kodBledu), k);
  return wynik(dodajAlert(z, a));
}

Wynik obsluzBaterie(const Stan& stan, const Zdarzenie& zd, double teraz) {
  const double p = zd.poziom < 0 ? 0 : zd.poziom > 100 ? 100 : zd.poziom;
  const int poziom = (int)floor(p + 0.5);
  const bool bylaSlaba = stan.flagi.bateria <= U::progBaterii && !stan.flagi.ladowanie;
  Stan s = stan;
  s.flagi.bateria = poziom;
  s.flagi.ladowanie = zd.ladowanie;
  const bool krytyczna = poziom <= U::progKrytyczny && !zd.ladowanie;
  const int i = znajdzAlert(s, "bateria");
  if (krytyczna && i < 0) {
    Alert a = nowyAlert("bateria", RodzajAlertu::bateria_krytyczna, P::bateria_krytyczna, teraz);
    a.dane.rodzaj = RodzajKarty::bateria_krytyczna;
    a.dane.liczba = poziom;
    s = dodajAlert(s, a);
  } else if (!krytyczna && i >= 0) {
    s = usunAlert(s, "bateria");
  } else if (krytyczna) {
    s.alerty[i].dane.liczba = poziom;
  }
  const bool slaba = poziom <= U::progBaterii && !zd.ladowanie;
  if (slaba && !bylaSlaba && !krytyczna) {
    Karta k = nowaKarta(RodzajKarty::bateria);
    k.liczba = poziom;
    s = zKomunikatem(s, k, teraz, CZAS_BATERII);
  }
  return wynik(s);
}

namespace {

Efekty sygnalAlertu(const Alert& a) {
  Efekty ef{{}, 0};
  switch (a.rodzaj) {
    case RodzajAlertu::lek:
      dodaj(ef, efWibracja("lek"));
      dodaj(ef, efLed(a.dane.komora, "pulsuj"));
      break;
    case RodzajAlertu::blad: dodaj(ef, efWibracja("blad")); break;
    case RodzajAlertu::bateria_krytyczna: dodaj(ef, efWibracja("dluga")); break;
    default: dodaj(ef, efWibracja("krotka")); break;
  }
  return ef;
}

Stan wygas(Stan s, double teraz) {
  if (s.maPrzejsciowy && s.przejsciowyDo <= teraz) s.maPrzejsciowy = false;
  if (s.maKomunikat && s.komunikatDo <= teraz) s.maKomunikat = false;
  int n = 0;
  for (int i = 0; i < s.liczbaAlertow; i++) {
    if (!(s.alerty[i].maDo && s.alerty[i].doCzasu <= teraz)) s.alerty[n++] = s.alerty[i];
  }
  s.liczbaAlertow = n;
  return s;
}

// Porządki po każdym kroku: wygasanie, limity, eskalacja, zasypianie, nowe alerty.
Wynik porzadki(const Stan& stan, double teraz) {
  Stan s = wygas(stan, teraz);
  Efekty ef{{}, 0};
  if (s.aktywnosc == Aktywnosc::myslenie && teraz - s.aktywnaOd > U::limitMyslenia) {
    const bool off = s.flagi.offline;
    s = obsluzBlad(s, off ? "E-SIEC" : "E-CZAS", off ? "brak sieci" : "brak odpowiedzi serwera", teraz).stan;
  }
  // alert pokazany pierwszy raz (albo znów po drzemce) daje sygnał: wibracja, dioda komory
  const int a = widocznyAlert(s, teraz);
  if (a >= 0 && !s.alerty[a].pokazany) {
    s.alerty[a].pokazany = true;
    s.alerty[a].pokazanyOd = teraz;
    dolacz(ef, sygnalAlertu(s.alerty[a]));
  }
  const int b = widocznyAlert(s, teraz);
  if (b >= 0) {
    Alert& x = s.alerty[b];
    if (x.rodzaj == RodzajAlertu::lek && x.dane.poziom == 1 && x.pokazany && teraz - x.pokazanyOd > U::eskalacjaLeku) {
      x.dane.poziom = 2;
      dodaj(ef, efWibracja("lek2"));
      Efekt d = efekt(Fx::dzwiek);
      d.slowo = "lek";
      dodaj(ef, d);
    }
  }
  const bool cisza = s.aktywnosc == Aktywnosc::spokoj && widocznyAlert(s, teraz) < 0 && !s.maPrzejsciowy &&
                     !s.maKomunikat && !s.flagi.nagrywanie && !s.maReczny;
  if (cisza && teraz - s.ostatniRuch > U::uspijPo) s = ustawAktywnosc(s, Aktywnosc::sen, teraz);
  return wynik(s, ef);
}

WyrazId wariantSpokoju(const Stan& s) {
  if (s.flagi.nagrywanie) return WyrazId::nagrywanie;
  if (s.flagi.bateria <= U::progBaterii && !s.flagi.ladowanie) return WyrazId::bateria;
  if (s.flagi.offline) return WyrazId::offline;
  return WyrazId::spokoj;
}

WyrazId wyrazAktywnosci(Aktywnosc a) {
  switch (a) {
    case Aktywnosc::sen: return WyrazId::sen;
    case Aktywnosc::sluchanie: return WyrazId::sluchanie;
    case Aktywnosc::myslenie: return WyrazId::myslenie;
    case Aktywnosc::mowienie: return WyrazId::mowienie;
    case Aktywnosc::zapamietywanie: return WyrazId::zapamietywanie;
    case Aktywnosc::ciekawosc: return WyrazId::ciekawosc;
    case Aktywnosc::parowanie: return WyrazId::parowanie;
    default: return WyrazId::spokoj;
  }
}

bool wyrazAlertu(RodzajAlertu r, WyrazId& w) {
  switch (r) {
    case RodzajAlertu::bateria_krytyczna: w = WyrazId::bateria; return true;
    case RodzajAlertu::blad: w = WyrazId::blad; return true;
    case RodzajAlertu::lek: w = WyrazId::lek; return true;
    case RodzajAlertu::przypomnienie: w = WyrazId::przypomnienie; return true;
    default: return false;
  }
}

Status status(const Stan& s, double teraz, int czeka) {
  Status st;
  memset(&st, 0, sizeof(st));
  const Flagi& f = s.flagi;
  st.nagrywanie = f.nagrywanie;
  st.sekundyNagrania = f.nagrywanie && teraz > f.nagrywanieOd ? teraz - f.nagrywanieOd : 0;
  st.offline = f.offline;
  st.bateria = f.bateria;
  st.ladowanie = f.ladowanie;
  st.slabaBateria = f.bateria <= U::progBaterii && !f.ladowanie;
  st.blad = s.maBlad;
  kopiujTekst(st.kodBledu, sizeof(st.kodBledu), s.kodBledu);
  st.czeka = czeka;
  return st;
}

}  // namespace

Stan stanPoczatkowy(double teraz) {
  Stan s;
  memset(&s, 0, sizeof(s));
  s.aktywnosc = Aktywnosc::spokoj;
  s.aktywnaOd = teraz;
  s.flagi.bateria = 100;
  s.ostatniRuch = teraz;
  return s;
}

Wynik krok(const Stan& stan, const Zdarzenie& zd, double teraz) {
  if (zd.t == TypZdarzenia::poziom || zd.t == TypZdarzenia::karta || zd.t >= TypZdarzenia::LICZBA) return wynik(stan);
  const Wynik r = obsluz(stan, zd, teraz);
  const Wynik p = porzadki(r.stan, teraz);
  Efekty ef = r.efekty;
  dolacz(ef, p.efekty);
  return wynik(p.stan, ef);
}

// Karta alertu: dane alertu + jego rodzaj (kartaAlertu w teksty.js).
Karta kartaAlertu(const Alert& a) {
  Karta k = a.dane;
  switch (a.rodzaj) {
    case RodzajAlertu::lek: k.rodzaj = RodzajKarty::lek; break;
    case RodzajAlertu::przypomnienie: k.rodzaj = RodzajKarty::przypomnienie; break;
    case RodzajAlertu::blad: k.rodzaj = RodzajKarty::blad; break;
    case RodzajAlertu::bateria_krytyczna: k.rodzaj = RodzajKarty::bateria_krytyczna; break;
    default: k.rodzaj = RodzajKarty::wlasna; break;
  }
  return k;
}

// Co pokazać: wyraz twarzy, karta, napisy i wskaźniki niezależne od mimiki.
Widok widok(const Stan& s, double teraz) {
  Widok w;
  memset(&w, 0, sizeof(w));
  const int a = widocznyAlert(s, teraz);
  const int czekajace = liczbaAktywnych(s, teraz) - (a >= 0 ? 1 : 0);
  const bool reakcja = s.maPrzejsciowy && s.przejsciowyDo > teraz;
  const bool kom = s.maKomunikat && s.komunikatDo > teraz;
  WyrazId wa = WyrazId::spokoj;
  if (s.maReczny) w.wyraz = s.reczny;
  else if (a >= 0 && wyrazAlertu(s.alerty[a].rodzaj, wa)) w.wyraz = wa;
  else if (reakcja) w.wyraz = s.przejsciowy;
  else w.wyraz = s.aktywnosc == Aktywnosc::spokoj ? wariantSpokoju(s) : wyrazAktywnosci(s.aktywnosc);
  w.aktywnosc = s.aktywnosc;
  if (a >= 0) {
    w.maKarte = true;
    w.karta = kartaAlertu(s.alerty[a]);
    w.maAlert = true;
    w.rodzajAlertu = s.alerty[a].rodzaj;
    w.poziomAlertu = s.alerty[a].dane.poziom > 0 ? s.alerty[a].dane.poziom : 1;
    kopiujTekst(w.idAlertu, sizeof(w.idAlertu), s.alerty[a].id);
  } else if (s.aktywnosc == Aktywnosc::parowanie && s.maParowanie) {
    w.maKarte = true;
    w.karta = nowaKarta(RodzajKarty::parowanie);
    kopiujTekst(w.karta.kod, sizeof(w.karta.kod), s.kodParowania);
  } else if (kom) {
    w.maKarte = true;
    w.karta = s.komunikat;
  }
  const bool rozmowa = s.aktywnosc == Aktywnosc::mowienie || s.aktywnosc == Aktywnosc::sluchanie;
  w.maNapisy = rozmowa && s.maNapisy;
  if (w.maNapisy) kopiujTekst(w.napisy, sizeof(w.napisy), s.napisy);
  w.status = status(s, teraz, zablokowany(s) ? czekajace : 0);
  return w;
}

}  // namespace maszyna
