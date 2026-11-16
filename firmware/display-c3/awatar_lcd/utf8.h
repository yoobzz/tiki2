// utf8.h – drobne operacje na tekście UTF-8 (bez ucinania znaku w połowie).
#pragma once
#include <stddef.h>

// Kopiuje src do dst (pojemność cap z zerem na końcu), ucina na granicy znaku.
void kopiujTekst(char* dst, size_t cap, const char* src);

// Długość jak String.length w JS (jednostki UTF-16), do limitów z protokol.js.
size_t dlugoscZnakow(const char* s);

// Długość w bajtach pierwszego znaku zaczynającego się w s (1..4).
int bajtyZnaku(const char* s);
