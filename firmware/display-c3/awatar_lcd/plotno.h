// plotno.h – mały interfejs rysowania: linia, koło wypełnione, trójkąt, prostokąt, tekst.
// Implementacje: PlotnoU8g2 (urządzenie) i PlotnoBufor (host, test_host/). Kolorowy IPS
// przez TFT_eSPI to kolejna implementacja tego samego interfejsu.
//
// Figury zmiennoprzecinkowe (linia, koło, trójkąt) liczy wspólny kod w plotno.cpp: piksel
// zapala się, gdy jego środek (x + 0.5, y + 0.5) leży w figurze. Implementacja dostarcza
// tylko poziomy odcinek, prostokąt i tekst, więc host i urządzenie dają te same piksele.
// Implementacja z wygładzaniem (TFT) może nadpisać linia/kolo/trojkat.
#pragma once
#include <stdint.h>

enum class Kolor : uint8_t { czarny = 0, bialy = 1, odwroc = 2 };
enum class Czcionka : uint8_t { mala, karta, tytul };

class Plotno {
 public:
  virtual ~Plotno() = default;

  virtual int szerokosc() const = 0;
  virtual int wysokosc() const = 0;
  virtual void czysc() = 0;
  virtual void pokaz() {}
  virtual void jasnosc(float j) { (void)j; }  // 0..1 (OLED: kontrast)

  // podstawowe, w pikselach; odcinek i prostokąt przycinane do ekranu przez wywołującego
  virtual void odcinek(int x0, int x1, int y, Kolor k) = 0;  // poziomy, x0 <= x1
  virtual void prostokat(int x, int y, int w, int h, Kolor k);
  // tekst od lewego górnego rogu; zwraca szerokość w pikselach (UTF-8)
  virtual int tekst(int x, int y, const char* utf8, Czcionka c, Kolor k) = 0;
  virtual int szerokoscTekstu(const char* utf8, Czcionka c) = 0;
  virtual int wysokoscTekstu(Czcionka c) = 0;

  // zmiennoprzecinkowe, wspólne
  virtual void linia(float x0, float y0, float x1, float y1, Kolor k);
  virtual void kolo(float x, float y, float r, Kolor k);
  virtual void trojkat(float x0, float y0, float x1, float y1, float x2, float y2, Kolor k);
  void piksel(int x, int y, Kolor k);

 protected:
  void odcinekPrzyciety(int x0, int x1, int y, Kolor k);
};
