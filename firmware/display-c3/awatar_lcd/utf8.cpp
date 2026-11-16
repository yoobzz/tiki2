// utf8.cpp – zob. utf8.h.
#include "utf8.h"

#include <stdint.h>

int bajtyZnaku(const char* s) {
  const uint8_t b = (uint8_t)s[0];
  if (b < 0x80) return 1;
  if ((b & 0xe0) == 0xc0) return 2;
  if ((b & 0xf0) == 0xe0) return 3;
  if ((b & 0xf8) == 0xf0) return 4;
  return 1;  // zły bajt liczymy jako jeden znak
}

void kopiujTekst(char* dst, size_t cap, const char* src) {
  if (cap == 0) return;
  size_t n = 0;
  if (src) {
    while (src[n]) {
      const int b = bajtyZnaku(src + n);
      if (n + (size_t)b >= cap) break;
      bool caly = true;
      for (int i = 1; i < b; i++) caly = caly && src[n + i] != 0;
      if (!caly) break;
      for (int i = 0; i < b; i++) dst[n + i] = src[n + i];
      n += (size_t)b;
    }
  }
  dst[n] = 0;
}

size_t dlugoscZnakow(const char* s) {
  size_t n = 0;
  // jak String.length w JS: znak spoza BMP (4 bajty) to dwie jednostki UTF-16
  for (const uint8_t* p = (const uint8_t*)s; *p; p++) n += ((*p & 0xc0) != 0x80) + ((*p & 0xf8) == 0xf0);
  return n;
}
