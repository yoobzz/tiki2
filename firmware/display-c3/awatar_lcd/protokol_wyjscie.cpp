// protokol_wyjscie.cpp – efekty maszyny jako linie JSON (doWyslania w protokol.js + {"fx":...}).
#include <stdio.h>
#include <string.h>

#include "protokol.h"

namespace protokol {

using maszyna::Efekt;
using maszyna::Fx;
using maszyna::Wiadomosc;

namespace {

struct Pisarz {
  char* p;
  size_t cap;
  size_t n = 0;
  void dopisz(const char* s) {
    for (; *s; s++)
      if (n + 1 < cap) p[n++] = *s;
    p[n] = 0;
  }
  void tekst(const char* s) {
    char b[256];
    tekstJson(s ? s : "", b, sizeof(b));
    dopisz(b);
  }
  void liczba(double v) {
    char b[32];
    snprintf(b, sizeof(b), "%.10g", v);
    dopisz(b);
  }
  void logiczna(bool v) { dopisz(v ? "true" : "false"); }
};

const char* nazwaFx(Fx fx) {
  switch (fx) {
    case Fx::led: return "led";
    case Fx::wibracja: return "wibracja";
    case Fx::mikrofon: return "mikrofon";
    case Fx::przerwij_mowe: return "przerwij_mowe";
    case Fx::migawka: return "migawka";
    case Fx::zdjecie: return "zdjecie";
    case Fx::dzwiek: return "dzwiek";
    case Fx::led_nagrywania: return "led_nagrywania";
    case Fx::zapisz_lokalnie: return "zapisz_lokalnie";
    case Fx::dotyk: return "dotyk";
    default: return "wyslij";
  }
}

void wiadomosc(const Efekt& e, Pisarz& w) {
  switch (e.msg) {
    case Wiadomosc::ptt: w.dopisz("{\"t\":\"ptt\",\"a\":"); w.tekst(e.slowo); break;
    case Wiadomosc::lek_potwierdzenie:
      w.dopisz("{\"t\":\"lek_potwierdzenie\",\"id\":"); w.tekst(e.id);
      w.dopisz(",\"przyjety\":"); w.logiczna(e.wl);
      w.dopisz(",\"czas\":"); w.liczba(e.czas);
      break;
    case Wiadomosc::lek_pozniej: w.dopisz("{\"t\":\"lek_pozniej\",\"id\":"); w.tekst(e.id); break;
    case Wiadomosc::zamkniete: w.dopisz("{\"t\":\"zamkniete\",\"id\":"); w.tekst(e.id); break;
    case Wiadomosc::nagrywanie: w.dopisz("{\"t\":\"nagrywanie\",\"wl\":"); w.logiczna(e.wl); break;
    case Wiadomosc::komora:
      w.dopisz("{\"t\":\"komora\",\"n\":"); w.liczba(e.komora);
      w.dopisz(",\"otwarta\":"); w.logiczna(e.wl);
      break;
    case Wiadomosc::zdjecie: w.dopisz("{\"t\":\"zdjecie\""); break;
    default: break;
  }
  w.dopisz("}");
}

void fx(const Efekt& e, Pisarz& w) {
  w.dopisz("{\"fx\":\"");
  w.dopisz(nazwaFx(e.fx));
  w.dopisz("\"");
  switch (e.fx) {
    case Fx::led:
      w.dopisz(",\"komora\":"); w.liczba(e.komora);
      w.dopisz(",\"tryb\":"); w.tekst(e.slowo);
      break;
    case Fx::wibracja: w.dopisz(",\"wzor\":"); w.tekst(e.slowo); break;
    case Fx::dzwiek: w.dopisz(",\"nazwa\":"); w.tekst(e.slowo); break;
    case Fx::mikrofon:
    case Fx::led_nagrywania: w.dopisz(",\"wl\":"); w.logiczna(e.wl); break;
    case Fx::dotyk:
      w.dopisz(",\"x\":"); w.liczba(e.x);
      w.dopisz(",\"y\":"); w.liczba(e.y);
      w.dopisz(",\"gest\":"); w.tekst(e.slowo);
      break;
    default: break;
  }
  w.dopisz("}");
}

}  // namespace

size_t tekstJson(const char* s, char* wyj, size_t cap) {
  if (cap == 0) return 0;
  size_t n = 0;
  auto zapisz = [&](const char* t) {
    const size_t m = strlen(t);
    if (n + m + 2 > cap) return false;  // miejsce na zamykający cudzysłów i zero
    memcpy(wyj + n, t, m);
    n += m;
    return true;
  };
  zapisz("\"");
  for (; *s; s++) {
    char b[8] = {*s, 0};
    const unsigned char z = (unsigned char)*s;
    if (z == '"') strcpy(b, "\\\"");
    else if (z == '\\') strcpy(b, "\\\\");
    else if (z == '\n') strcpy(b, "\\n");
    else if (z == '\r') strcpy(b, "\\r");
    else if (z == '\t') strcpy(b, "\\t");
    else if (z < 0x20) snprintf(b, sizeof(b), "\\u%04x", z);
    if (!zapisz(b)) break;
  }
  wyj[n++] = '"';
  wyj[n] = 0;
  return n;
}

size_t efektJakoJson(const Efekt& e, char* wyj, size_t cap) {
  Pisarz w{wyj, cap};
  if (cap) wyj[0] = 0;
  if (e.fx == Fx::wyslij) wiadomosc(e, w);
  else fx(e, w);
  return w.n;
}

size_t bladJakoJson(const char* blad, char* wyj, size_t cap) {
  Pisarz w{wyj, cap};
  w.dopisz("{\"t\":\"odrzucone\",\"blad\":");
  w.tekst(blad);
  w.dopisz("}");
  return w.n;
}

}  // namespace protokol
