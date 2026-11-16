// emocje.cpp – zob. emocje.h.
#include "emocje.h"

#include <ctype.h>
#include <string.h>

namespace emocje {

namespace {

using stany::WyrazId;

// małe litery (ASCII; polskie znaki zostają jako UTF-8, wzorce są w UTF-8)
void male(const char* z, char* d, size_t n) {
  size_t i = 0;
  for (; z[i] && i < n - 1; i++) d[i] = (char)tolower((unsigned char)z[i]);
  d[i] = 0;
}

int ile(const char* t, const char* const* slowa) {
  int n = 0;
  for (; *slowa; slowa++)
    if (strstr(t, *slowa)) n++;
  return n;
}

const char* const SMIECH[] = {"haha", "hehe", "hihi", "śmieszn", "żartuj", "dowcip", "\xF0\x9F\x98\x82", "\xF0\x9F\x98\x86", nullptr};
const char* const RADOSC[] = {"super", "świetn", "ekstra", "brawo", "cieszę", "ciesz", "fajn", "hura", "udało", "dzięki", "miło",
                              "kocham", "uwielbiam", "wspaniał", "pięknie", "jasne", "oczywiście", "zgoda", "gratul",
                              "\xF0\x9F\x98\x80", "\xF0\x9F\x98\x8A", "\xF0\x9F\x99\x82", nullptr};
const char* const CIEKAWOSC[] = {"ciekaw", "naprawdę", "serio", "opowiedz", "dlaczego", "jak to", "wow", "o rany", "ojej",
                                 "no proszę", "\xF0\x9F\x98\xAE", "\xF0\x9F\xA4\x94", nullptr};
const char* const NAMYSL[] = {"hmm", "zastanów", "zastanaw", "chyba", "pomyśl", "sprawdzę", "zobaczmy", "niech pomyślę", nullptr};
const char* const SMUTEK[] = {"przykro", "niestety", "przepraszam", "smut", "szkoda", "żal", "nie wiem", "nie dosłyszał", nullptr};

}  // namespace

WyrazId zTekstu(const char* tekst) {
  if (!tekst || !*tekst) return WyrazId::mowienie;
  char t[600];
  male(tekst, t, sizeof(t));
  const int wykrz = (int)(strchr(t, '!') != nullptr);
  const size_t dl = strlen(t);
  int k = (int)dl - 1;
  while (k >= 0 && (t[k] == ' ' || t[k] == '.')) k--;
  const int pytanie = k >= 0 && t[k] == '?';
  const int smiech = ile(t, SMIECH) * 3;
  const int radosc = ile(t, RADOSC) * 2 + wykrz;
  const int ciekawosc = ile(t, CIEKAWOSC) * 2 + pytanie * 2;
  const int namysl = ile(t, NAMYSL) * 2;
  const int smutek = ile(t, SMUTEK) * 2;
  // W trakcie mowy radość, smutek albo zwykłe mówienie (zdziwienie i strach tylko z emocji serwera): „ciekawość” to mina analizy zdjęcia (skaner przez twarz),
  // a „myślenie” ma ruchome usta, które gryzą się z mówieniem. Pozostałe sygnały liczone, by radość nie wygrywała z nimi.
  const int inne = smutek > namysl ? (smutek > ciekawosc ? smutek : ciekawosc) : (namysl > ciekawosc ? namysl : ciekawosc);
  if (smiech > 0) return WyrazId::radosc;
  if (radosc > 1 && radosc > inne) return WyrazId::radosc;
  if (smutek > 0 && smutek >= radosc && smutek >= namysl) return WyrazId::smutek;
  return WyrazId::mowienie;
}

int zNazwy(const char* n) {
  if (!n) return -1;
  static const struct { const char* n; WyrazId w; } M[] = {
      {"happy", WyrazId::radosc},     {"laughing", WyrazId::radosc},    {"funny", WyrazId::radosc},
      {"loving", WyrazId::radosc},    {"cool", WyrazId::radosc},        {"relaxed", WyrazId::spokoj},
      {"surprised", WyrazId::zdziwienie}, {"shocked", WyrazId::strach}, {"curious", WyrazId::zdziwienie},
      {"winking", WyrazId::radosc},      {"thinking", WyrazId::mowienie}, {"confused", WyrazId::mowienie},
      {"neutral", WyrazId::mowienie}, {"sad", WyrazId::smutek},         {"crying", WyrazId::smutek},
      {"angry", WyrazId::mowienie},   {"embarrassed", WyrazId::mowienie}, {"sleepy", WyrazId::sen},
      {"scared", WyrazId::strach},    {"afraid", WyrazId::strach},
  };
  for (const auto& m : M)
    if (!strcmp(n, m.n)) return (int)m.w;
  return -1;
}

bool wesola(WyrazId w) { return w == WyrazId::radosc; }

}  // namespace emocje
