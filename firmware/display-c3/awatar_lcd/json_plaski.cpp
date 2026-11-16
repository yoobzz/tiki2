// json_plaski.cpp – zob. json_plaski.h. Gramatyka jak w JSON.parse (RFC 8259).
#include "json_plaski.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

namespace json {

namespace {

constexpr int MAKS_GLEBOKOSC = 16;

struct Czytnik {
  char* p;
  bool blad = false;
};

void spacje(Czytnik& c) {
  while (*c.p == ' ' || *c.p == '\t' || *c.p == '\n' || *c.p == '\r') c.p++;
}

int hex(char z) {
  if (z >= '0' && z <= '9') return z - '0';
  if (z >= 'a' && z <= 'f') return z - 'a' + 10;
  if (z >= 'A' && z <= 'F') return z - 'A' + 10;
  return -1;
}

bool czytajHex4(const char* s, uint32_t& kod) {
  kod = 0;
  for (int i = 0; i < 4; i++) {
    const int h = hex(s[i]);
    if (h < 0) return false;
    kod = kod * 16 + (uint32_t)h;
  }
  return true;
}

char* zapiszUtf8(char* w, uint32_t kod) {
  if (kod < 0x80) {
    *w++ = (char)kod;
  } else if (kod < 0x800) {
    *w++ = (char)(0xc0 | (kod >> 6));
    *w++ = (char)(0x80 | (kod & 0x3f));
  } else if (kod < 0x10000) {
    *w++ = (char)(0xe0 | (kod >> 12));
    *w++ = (char)(0x80 | ((kod >> 6) & 0x3f));
    *w++ = (char)(0x80 | (kod & 0x3f));
  } else {
    *w++ = (char)(0xf0 | (kod >> 18));
    *w++ = (char)(0x80 | ((kod >> 12) & 0x3f));
    *w++ = (char)(0x80 | ((kod >> 6) & 0x3f));
    *w++ = (char)(0x80 | (kod & 0x3f));
  }
  return w;
}

// \uXXXX, także para surogatów; r wskazuje na 'u'
bool unicode(char*& r, char*& w) {
  uint32_t kod;
  if (!czytajHex4(r + 1, kod)) return false;
  r += 5;
  if (kod >= 0xd800 && kod <= 0xdbff && r[0] == '\\' && r[1] == 'u') {
    uint32_t nizszy;
    if (czytajHex4(r + 2, nizszy) && nizszy >= 0xdc00 && nizszy <= 0xdfff) {
      kod = 0x10000 + ((kod - 0xd800) << 10) + (nizszy - 0xdc00);
      r += 6;
    }
  }
  if (kod == 0) return false;  // znak zerowy uciąłby tekst w C
  if (kod >= 0xd800 && kod <= 0xdfff) kod = 0xfffd;  // samotny surogat
  w = zapiszUtf8(w, kod);
  return true;
}

bool ucieczka(char*& r, char*& w) {
  const char z = *r;
  const char* zwykle = "\"\\/bfnrt";
  const char* na = "\"\\/\b\f\n\r\t";
  const char* gdzie = strchr(zwykle, z);
  if (z == 'u') return unicode(r, w);
  if (!gdzie || !z) return false;
  *w++ = na[gdzie - zwykle];
  r++;
  return true;
}

// tekst dekodowany w miejscu; c.p na otwierającym cudzysłowie
const char* tekst(Czytnik& c) {
  char* r = c.p + 1;
  char* w = r;
  char* poczatek = r;
  while (*r != '"') {
    if ((uint8_t)*r < 0x20) {  // koniec linii albo znak sterujący bez ucieczki
      c.blad = true;
      return nullptr;
    }
    if (*r == '\\') {
      r++;
      if (!ucieczka(r, w)) {
        c.blad = true;
        return nullptr;
      }
    } else {
      *w++ = *r++;
    }
  }
  c.p = r + 1;
  *w = 0;
  return poczatek;
}

bool cyfra(char z) { return z >= '0' && z <= '9'; }

// liczba w składni JSON: -?(0|[1-9]\d*)(\.\d+)?([eE][+-]?\d+)?
bool liczba(Czytnik& c, double& v) {
  char* s = c.p;
  char* q = s;
  if (*q == '-') q++;
  if (*q == '0') q++;
  else if (cyfra(*q)) while (cyfra(*q)) q++;
  else return false;
  if (*q == '.') {
    q++;
    if (!cyfra(*q)) return false;
    while (cyfra(*q)) q++;
  }
  if (*q == 'e' || *q == 'E') {
    q++;
    if (*q == '+' || *q == '-') q++;
    if (!cyfra(*q)) return false;
    while (cyfra(*q)) q++;
  }
  v = strtod(s, nullptr);
  c.p = q;
  return true;
}

bool slowo(Czytnik& c, const char* s) {
  const size_t n = strlen(s);
  if (strncmp(c.p, s, n) != 0) return false;
  c.p += n;
  return true;
}

// zagnieżdżony obiekt/tablica: sprawdzamy nawiasy i teksty, treść pomijamy
bool pominZagniezdzone(Czytnik& c) {
  char stos[MAKS_GLEBOKOSC];
  int g = 0;
  while (*c.p) {
    const char z = *c.p;
    if (z == '"') {
      if (!tekst(c)) return false;
      continue;
    }
    if (z == '{' || z == '[') {
      if (g >= MAKS_GLEBOKOSC) return false;
      stos[g++] = z == '{' ? '}' : ']';
    } else if (z == '}' || z == ']') {
      if (g == 0 || stos[--g] != z) return false;
      if (g == 0) {
        c.p++;
        return true;
      }
    }
    c.p++;
  }
  return false;
}

bool wartosc(Czytnik& c, Wartosc& w) {
  const char z = *c.p;
  if (z == '"') {
    w.typ = Typ::tekst;
    w.tekst = tekst(c);
    return w.tekst != nullptr;
  }
  if (z == '-' || cyfra(z)) {
    w.typ = Typ::liczba;
    return liczba(c, w.liczba);
  }
  if (z == '{' || z == '[') {
    w.typ = Typ::inne;
    return pominZagniezdzone(c);
  }
  if (slowo(c, "true")) w = Wartosc{Typ::logiczna, nullptr, 0, true};
  else if (slowo(c, "false")) w = Wartosc{Typ::logiczna, nullptr, 0, false};
  else if (slowo(c, "null")) w = Wartosc{Typ::nul, nullptr, 0, false};
  else return false;
  return true;
}

bool para(Czytnik& c, Obiekt& o) {
  spacje(c);
  if (*c.p != '"') return false;
  const char* klucz = tekst(c);
  if (!klucz) return false;
  spacje(c);
  if (*c.p++ != ':') return false;
  spacje(c);
  Wartosc w;
  if (!wartosc(c, w)) return false;
  if (o.ile < MAKS_POL) o.pola[o.ile++] = Pole{klucz, w};
  spacje(c);
  return true;
}

}  // namespace

Wartosc Obiekt::pobierz(const char* klucz) const {
  for (int i = ile - 1; i >= 0; i--)
    if (!strcmp(pola[i].klucz, klucz)) return pola[i].w;
  return Wartosc{};
}

Wynik parsuj(char* s, Obiekt& o) {
  o.ile = 0;
  Czytnik c{s};
  spacje(c);
  if (*c.p != '{') {
    Wartosc w;  // poprawny JSON, ale nie obiekt (liczba, tekst, tablica...)
    if (!wartosc(c, w) || c.blad) return Wynik::nieJson;
    spacje(c);
    return *c.p == 0 ? Wynik::nieObiekt : Wynik::nieJson;
  }
  c.p++;
  spacje(c);
  if (*c.p == '}') {
    c.p++;
  } else {
    for (;;) {
      if (!para(c, o)) return Wynik::nieJson;
      if (*c.p == ',') {
        c.p++;
        continue;
      }
      if (*c.p++ != '}') return Wynik::nieJson;
      break;
    }
  }
  spacje(c);
  return *c.p == 0 && !c.blad ? Wynik::ok : Wynik::nieJson;
}

}  // namespace json
