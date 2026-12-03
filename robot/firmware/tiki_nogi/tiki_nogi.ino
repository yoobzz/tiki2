// Tiki na nogach: balans na Arduino Uno + Sensor Shield v5.0 (ATmega328P; działa też na Nano).
// MPU-6050 (GY-521) -> filtr komplementarny -> PID na kącie -> L298N -> dwa silniki TT.
// Dwa MG996R w biodrach ustawiają nogi (pozy), pasek WS2812 pod pokrywą świeci stanem.
// Polecenia tekstowe (linie) przychodzą z Tiki po UART (pin D0, 38400) albo z monitora portu szeregowego.
// Z nakładką Sensor Shield v5.0: serwa wprost we wtyki D9/D10, MPU w złącze IIC, Tiki w COM (RX i -);
// zworka SEL założona, a do niebieskiego zacisku przetwornica 5,0 V (zasila wtyki V, IIC i samo Uno).
//
// Biblioteki: Wire, Servo, EEPROM (wbudowane) i Adafruit NeoPixel (Menedżer bibliotek).
// Przy wgrywaniu przez USB odłącz przewód od Tiki (D0, na shieldzie: RX w COM), inaczej wgrywanie się nie uda.
//
// Pierwsze uruchomienie (szczegóły w robot/README.md):
//   1. Trzymaj robota pionowo (koła w powietrzu) i wpisz "KALIB". Potem "?" i przechyl go ręką
//      do przodu: kąt ma rosnąć. Jeśli maleje: "ODWROC". Na koniec "ZAPISZ".
//   2. "TEST": każde koło kręci się po kolei do przodu. Jeśli któreś kręci się do tyłu: "SL" albo "SP".
//   3. "NOGI 0" ustawia serwa na środek: udo ma wtedy stać poziomo, kolanem do tyłu. Załóż uda tak,
//      a resztę popraw "NL x" / "NP x" (stopnie).
//   4. Trzymaj robota pionowo i puść delikatnie. Strojenie: "KP", "KD", "KI", "KV", "OFS".

#include <Wire.h>
#include <Servo.h>
#include <EEPROM.h>
#include <Adafruit_NeoPixel.h>

// ---------------------------------------------------------------- piny
const uint8_t PIN_ENA = 5, PIN_IN1 = 7, PIN_IN2 = 8;      // lewy silnik: L298N OUT1/OUT2
const uint8_t PIN_ENB = 6, PIN_IN3 = 11, PIN_IN4 = 12;    // prawy silnik: L298N OUT3/OUT4
const uint8_t PIN_SERWO_L = 9, PIN_SERWO_P = 10;           // Servo używa Timera1, więc PWM silników na D5/D6
const uint8_t PIN_LED = 4;
const uint8_t PIN_BAT = A0;                                // opcjonalnie: dzielnik 10k/10k z baterii
const uint8_t ILE_LED = 8;
const uint8_t MPU = 0x68;

// ---------------------------------------------------------------- ustawienia (EEPROM)
struct Ustawienia {
  uint16_t magia;
  float kp, ki, kd;     // PID na kącie (stopnie -> PWM)
  float kv;             // ile stopni przechylenia na jednostkę „prędkości” (bez enkoderów: średnia wyjścia)
  float ks;             // siła skrętu (PWM przy skręcie 100)
  float ofs;            // kąt równowagi (środek ciężkości nie jest idealnie nad osią)
  float jazda;          // przechylenie przy jeździe 100 (stopnie)
  uint8_t martwa;       // PWM, przy którym TT ruszają
  int8_t odwroc;        // znak kąta
  int8_t silL, silP;    // kierunek silników
  int8_t nogaL, nogaP;  // poprawka serw (stopnie)
  int8_t kierL, kierP;  // kierunek serw
  uint8_t bat;          // 1 = podłączony dzielnik na A0
  int8_t osPion;        // oś akcelerometru skierowana w górę, gdy robot stoi: 0 = X, 1 = Y (polecenie KALIB)
  int8_t znakPion;
};
const uint16_t MAGIA = 0x7A13;
Ustawienia U;

void domyslne() {
  U = {MAGIA, 22.0f, 0.6f, 0.9f, 0.012f, 70.0f, 0.0f, 3.0f, 45, 1, 1, 1, 0, 0, 1, -1, 0, 1, 1};
}

// ---------------------------------------------------------------- stan
Servo serwoL, serwoP;
Adafruit_NeoPixel pasek(ILE_LED, PIN_LED, NEO_GRB + NEO_KHZ800);

enum Stan : uint8_t { CZEKA, BALANS, UPADL };
Stan stan = CZEKA;
float kat = 0, katAcc = 0, predkoscKatowa = 0;
float biasG = 0;
float calka = 0, vEst = 0, wyjscie = 0;
float jazdaCel = 0, skretCel = 0, jazda = 0, skret = 0;
uint32_t jazdaDo = 0;
uint32_t pionOd = 0;
bool telemetria = false;

// nogi: czworobok (robot/cad/robot.py, N4_*). Kąt nogi = kąt uda od poziomu w stopniach:
// 0 = udo poziomo do tyłu (środek serwa), ujemny = kucanie. Koło chodzi pionowo pod biodrem,
// więc poza nóg nie przesuwa punktu równowagi (różnica między pozami poniżej 1,5°).
// --- pozy: wygenerowane z robot/cad/robot.py (pozy_nog), oś koła tyle mm pod biodrem ---
const float N_WYSOKO = 24.8, N_STOJ = 14.3, N_UKLON = -4.4, N_KUCNIJ = -12.5, N_PARKING = -20.4;
const float NOGA_MIN = -22.2, NOGA_MAX = 25.8;      // granice mechanizmu (z zapasem 2°)
// --- koniec pozy ---
enum Poza : uint8_t { STOJ, WYSOKO, KUCNIJ, PARKING, TANIEC, UKLON };
void ustawPoze(Poza p, uint16_t ms);
Poza poza = PARKING;
float nogaLcel = N_PARKING, nogaPcel = N_PARKING, nogaL = N_PARKING, nogaP = N_PARKING;
uint32_t pozaOd = 0, pozaDo = 0;

// światła
enum Swiatlo : uint8_t { L_STAN, L_WYL, L_KOLOR, L_TECZA, L_MOWA, L_SLUCH, L_MYSLI };
Swiatlo swiatlo = L_STAN;
uint8_t kolR = 0, kolG = 120, kolB = 255;
uint32_t emocjaDo = 0;
float napiecie = 0;

// ---------------------------------------------------------------- MPU-6050 (bez biblioteki)
void mpuPisz(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(MPU);
  Wire.write(reg);
  Wire.write(v);
  Wire.endTransmission();
}

bool mpuCzytaj(int16_t* a, int16_t* g) {
  Wire.beginTransmission(MPU);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(MPU, (uint8_t)14) != 14) return false;
  for (uint8_t i = 0; i < 3; i++) a[i] = (Wire.read() << 8) | Wire.read();
  Wire.read(); Wire.read();   // temperatura
  for (uint8_t i = 0; i < 3; i++) g[i] = (Wire.read() << 8) | Wire.read();
  return true;
}

bool mpuStart() {
  Wire.begin();
  Wire.setClock(400000);
  Wire.setWireTimeout(3000, true);
  mpuPisz(0x6B, 0x01);   // wybudź, zegar z żyroskopu X
  delay(50);
  mpuPisz(0x19, 4);      // 1 kHz / 5 = 200 Hz
  mpuPisz(0x1A, 3);      // filtr 44 Hz
  mpuPisz(0x1B, 0x08);   // ±500 °/s (65,5 LSB na °/s)
  mpuPisz(0x1C, 0x08);   // ±4 g (8192 LSB na g)
  int16_t a[3], g[3];
  return mpuCzytaj(a, g);
}

// Płytka stoi pionowo na przedniej ściance, scalakiem do środka (do tyłu robota).
// Oś Z scalaka patrzy więc do tyłu; z osi X i Y ta, która przy stojącym robocie czuje grawitację, jest pionem
// (ustawia ją raz polecenie KALIB). Kąt > 0 = robot pochylony do przodu.
// Uśrednia ok. 1,2 s; pion = true: zapamiętaj też oś pionu (robot trzymany pionowo).
void mpuKalibruj(bool pion) {
  long sa[3] = {0, 0, 0};
  long sg[3] = {0, 0, 0};
  const int N = 300;
  int16_t a[3], g[3];
  for (int i = 0; i < N; i++) {
    if (mpuCzytaj(a, g)) {
      for (uint8_t k = 0; k < 3; k++) { sa[k] += a[k]; sg[k] += g[k]; }
    }
    delay(4);
  }
  if (pion) {
    U.osPion = labs(sa[1]) >= labs(sa[0]) ? 1 : 0;
    U.znakPion = sa[U.osPion] >= 0 ? 1 : -1;
  }
  // oś obrotu przy pochyleniu: e_h = e_pion × Z; przy pionie Y to ±X, przy pionie X to ∓Y
  const uint8_t osH = U.osPion == 1 ? 0 : 1;
  biasG = (float)sg[osH] / N;
}

void mpuKrok(float dt) {
  int16_t a[3], g[3];
  if (!mpuCzytaj(a, g)) return;
  const float av = U.znakPion * (float)a[U.osPion];
  const float an = a[2];
  katAcc = U.odwroc * atan2(an, av) * 57.2958f;
  const uint8_t osH = U.osPion == 1 ? 0 : 1;
  const float sH = U.osPion == 1 ? U.znakPion : -U.znakPion;
  // e_h = s * oś H; obrót o +θ wokół e_h przechyla górę do tyłu, więc „do przodu” to minus
  predkoscKatowa = -U.odwroc * sH * ((float)g[osH] - biasG) / 65.5f;
  kat = 0.985f * (kat + predkoscKatowa * dt) + 0.015f * katAcc;
}

// ---------------------------------------------------------------- silniki
void silnik(uint8_t en, uint8_t in1, uint8_t in2, int8_t znak, float u) {
  u *= znak;
  int pwm = 0;
  if (u > 0.5f) pwm = U.martwa + (int)u;
  else if (u < -0.5f) pwm = -(U.martwa + (int)(-u));
  pwm = constrain(pwm, -255, 255);
  digitalWrite(in1, pwm > 0);
  digitalWrite(in2, pwm < 0);
  analogWrite(en, abs(pwm));
}

void silnikiStop() {
  analogWrite(PIN_ENA, 0);
  analogWrite(PIN_ENB, 0);
  digitalWrite(PIN_IN1, LOW); digitalWrite(PIN_IN2, LOW);
  digitalWrite(PIN_IN3, LOW); digitalWrite(PIN_IN4, LOW);
}

void silniki(float uL, float uP) {
  silnik(PIN_ENA, PIN_IN1, PIN_IN2, U.silL, uL);
  silnik(PIN_ENB, PIN_IN3, PIN_IN4, U.silP, uP);
}

// ---------------------------------------------------------------- balans
void balansKrok(float dt) {
  // jazda i skręt dochodzą płynnie (TT mają luz w przekładni, szarpnięcie przewraca robota)
  const uint32_t t = millis();
  if (jazdaDo && (int32_t)(t - jazdaDo) > 0) { jazdaCel = 0; skretCel = 0; jazdaDo = 0; }
  jazda += constrain(jazdaCel - jazda, -60.0f * dt, 60.0f * dt);
  skret += constrain(skretCel - skret, -250.0f * dt, 250.0f * dt);

  vEst += (wyjscie - vEst) * 0.03f;
  const float cel = U.ofs + jazda * U.jazda / 100.0f - U.kv * vEst;
  const float e = kat - cel;
  calka = constrain(calka + e * dt, -40.0f, 40.0f);
  wyjscie = constrain(U.kp * e + U.ki * calka + U.kd * predkoscKatowa, -255.0f, 255.0f);
  const float s = skret * U.ks / 100.0f;
  silniki(wyjscie + s, wyjscie - s);
}

void zmienStan(Stan s) {
  stan = s;
  calka = 0; vEst = 0; wyjscie = 0; jazda = 0; skret = 0;
  if (s != BALANS) silnikiStop();
  if (s == BALANS && poza == PARKING) ustawPoze(STOJ, 0);
  if (s == UPADL) ustawPoze(PARKING, 0);
}

// ---------------------------------------------------------------- nogi
void ustawPoze(Poza p, uint16_t ms) {
  poza = p;
  pozaOd = millis();
  pozaDo = ms ? pozaOd + ms : 0;
  switch (p) {
    case STOJ:    nogaLcel = nogaPcel = N_STOJ;    break;
    case WYSOKO:  nogaLcel = nogaPcel = N_WYSOKO;  break;
    case KUCNIJ:  nogaLcel = nogaPcel = N_KUCNIJ;  break;
    case PARKING: nogaLcel = nogaPcel = N_PARKING; break;
    case TANIEC:  break;
    case UKLON:   nogaLcel = nogaPcel = N_UKLON;   break;
  }
}

void serwo(Servo& s, float katNogi, int8_t popr, int8_t kier) {
  const float k = 90.0f + popr + kier * katNogi;
  s.writeMicroseconds(1500 + (int)((k - 90.0f) * 10.3f));
}

void nogiKrok(float dt) {
  const uint32_t t = millis();
  if (pozaDo && (int32_t)(t - pozaDo) > 0) ustawPoze(STOJ, 0);
  float cL = nogaLcel, cP = nogaPcel;
  if (poza == TANIEC) {
    const float f = sin((t - pozaOd) * 0.0063f);   // ok. 1 Hz: na zmianę jedna noga wyżej, druga niżej (kołysanie)
    const float sr = (N_STOJ + N_KUCNIJ) / 2, amp = (N_STOJ - N_KUCNIJ) / 2;
    cL = sr + amp * f;
    cP = sr - amp * f;
  }
  cL = constrain(cL, NOGA_MIN, NOGA_MAX);
  cP = constrain(cP, NOGA_MIN, NOGA_MAX);
  const float v = 70.0f * dt;                       // stopni na sekundę
  nogaL += constrain(cL - nogaL, -v, v);
  nogaP += constrain(cP - nogaP, -v, v);
  serwo(serwoL, nogaL, U.nogaL, U.kierL);
  serwo(serwoP, nogaP, U.nogaP, U.kierP);
}

// ---------------------------------------------------------------- światła
uint32_t kolor(uint8_t r, uint8_t g, uint8_t b, float jasnosc) {
  jasnosc = constrain(jasnosc, 0.0f, 1.0f) * 0.35f;   // limit prądu: zasilanie z 5 V Arduino
  return pasek.Color(r * jasnosc, g * jasnosc, b * jasnosc);
}

uint32_t tecza(uint8_t poz, float j) {
  poz = 255 - poz;
  if (poz < 85) return kolor(255 - poz * 3, 0, poz * 3, j);
  if (poz < 170) { poz -= 85; return kolor(0, poz * 3, 255 - poz * 3, j); }
  poz -= 170;
  return kolor(poz * 3, 255 - poz * 3, 0, j);
}

void swiatlaKrok() {
  const uint32_t t = millis();
  const float oddech = 0.55f + 0.45f * sin(t * 0.003f);
  Swiatlo tryb = swiatlo;
  if (emocjaDo && (int32_t)(t - emocjaDo) > 0) { emocjaDo = 0; swiatlo = L_STAN; tryb = L_STAN; }
  for (uint8_t i = 0; i < ILE_LED; i++) {
    uint32_t c = 0;
    switch (tryb) {
      case L_WYL: c = 0; break;
      case L_KOLOR: c = kolor(kolR, kolG, kolB, 1.0f); break;
      case L_TECZA: c = tecza((i * 32 + t / 8) & 255, 1.0f); break;
      case L_MOWA: c = kolor(140, 230, 255, 0.35f + 0.65f * fabs(sin(t * 0.012f + i * 0.4f))); break;
      case L_SLUCH: c = kolor(30, 90, 255, oddech); break;
      case L_MYSLI: c = kolor(120, 60, 255, ((t / 90 + i) % ILE_LED) < 2 ? 1.0f : 0.15f); break;
      case L_STAN:
        if (napiecie > 0 && napiecie < 6.6f) c = kolor(255, 40, 0, (t / 300) % 2 ? 1.0f : 0.0f);
        else if (stan == BALANS) c = (fabs(jazda) > 5 || fabs(skret) > 5) ? kolor(40, 220, 255, ((t / 60 + i) % 4) == 0 ? 1.0f : 0.3f)
                                                                         : kolor(40, 220, 255, oddech);
        else if (stan == CZEKA) c = kolor(255, 140, 0, oddech);
        else c = kolor(255, 0, 0, (t / 250) % 2 ? 1.0f : 0.2f);
        break;
    }
    pasek.setPixelColor(i, c);
  }
  pasek.show();
}

// ---------------------------------------------------------------- polecenia
char linia[48];
uint8_t dl = 0;

void zapisz() { EEPROM.put(0, U); }

void status(Stream& s) {
  s.print(F("kat=")); s.print(kat, 1);
  s.print(F(" acc=")); s.print(katAcc, 1);
  s.print(F(" stan=")); s.print(stan == BALANS ? F("balans") : stan == CZEKA ? F("czeka") : F("upadl"));
  s.print(F(" pion=")); s.print(U.osPion ? 'Y' : 'X'); s.print(U.znakPion > 0 ? '+' : '-');
  s.print(F(" kp=")); s.print(U.kp); s.print(F(" ki=")); s.print(U.ki); s.print(F(" kd=")); s.print(U.kd);
  s.print(F(" kv=")); s.print(U.kv, 4); s.print(F(" ofs=")); s.print(U.ofs);
  s.print(F(" martwa=")); s.print(U.martwa);
  if (U.bat) { s.print(F(" bat=")); s.print(napiecie, 2); }
  s.println();
}

Poza pozaZNazwy(const char* n, bool* ok) {
  *ok = true;
  if (!strcmp(n, "stoj")) return STOJ;
  if (!strcmp(n, "wysoko")) return WYSOKO;
  if (!strcmp(n, "kucnij")) return KUCNIJ;
  if (!strcmp(n, "parking")) return PARKING;
  if (!strcmp(n, "taniec")) return TANIEC;
  if (!strcmp(n, "uklon")) return UKLON;
  *ok = false;
  return STOJ;
}

// reakcja na emocję z Tiki (llm emotion): kolor na chwilę i mały ruch nogami
void emocja(const char* e) {
  uint8_t r = 40, g = 220, b = 255;
  Poza p = STOJ;
  uint16_t ms = 0;
  if (!strcmp(e, "happy") || !strcmp(e, "laughing") || !strcmp(e, "funny") || !strcmp(e, "loving")) { r = 255; g = 180; b = 0; p = TANIEC; ms = 2500; }
  else if (!strcmp(e, "sad") || !strcmp(e, "crying")) { r = 30; g = 60; b = 255; p = KUCNIJ; ms = 2500; }
  else if (!strcmp(e, "surprised") || !strcmp(e, "shocked") || !strcmp(e, "amazed")) { r = 255; g = 255; b = 255; p = WYSOKO; ms = 1200; }
  else if (!strcmp(e, "angry")) { r = 255; g = 0; b = 0; }
  else if (!strcmp(e, "thinking")) { r = 120; g = 60; b = 255; }
  else if (!strcmp(e, "sleepy")) { r = 60; g = 40; b = 120; p = KUCNIJ; ms = 4000; }
  kolR = r; kolG = g; kolB = b;
  swiatlo = L_KOLOR;
  emocjaDo = millis() + 3000;
  if (ms && stan == BALANS) ustawPoze(p, ms);
}

void wykonaj(char* l, Stream& odp) {
  char* cmd = strtok(l, " ");
  if (!cmd) return;
  char* a1 = strtok(nullptr, " ");
  char* a2 = strtok(nullptr, " ");
  char* a3 = strtok(nullptr, " ");
  const float f1 = a1 ? atof(a1) : 0;

  if (!strcmp(cmd, "J")) {                       // J <jazda -100..100> <skręt -100..100> [ms]
    jazdaCel = constrain(f1, -100, 100);
    skretCel = a2 ? constrain(atof(a2), -100, 100) : 0;
    jazdaDo = millis() + (a3 ? constrain(atol(a3), 50L, 10000L) : 700L);
  } else if (!strcmp(cmd, "S")) {
    jazdaCel = skretCel = 0; jazdaDo = 0;
  } else if (!strcmp(cmd, "P") && a1) {
    bool ok;
    Poza p = pozaZNazwy(a1, &ok);
    if (ok) ustawPoze(p, a2 ? atoi(a2) : (p == TANIEC || p == UKLON ? 3000 : 0));
  } else if (!strcmp(cmd, "L") && a1) {
    emocjaDo = 0;
    if (!strcmp(a1, "stan")) swiatlo = L_STAN;
    else if (!strcmp(a1, "wyl")) swiatlo = L_WYL;
    else if (!strcmp(a1, "tecza")) swiatlo = L_TECZA;
    else if (!strcmp(a1, "mowa")) swiatlo = L_MOWA;
    else if (!strcmp(a1, "sluch")) swiatlo = L_SLUCH;
    else if (!strcmp(a1, "mysli")) swiatlo = L_MYSLI;
    else if (!strcmp(a1, "kolor") && a3) {
      char* a4 = strtok(nullptr, " ");
      kolR = atoi(a2); kolG = atoi(a3); kolB = a4 ? atoi(a4) : 0;
      swiatlo = L_KOLOR;
    }
  } else if (!strcmp(cmd, "E") && a1) {
    emocja(a1);
  } else if (!strcmp(cmd, "?")) {
    status(odp);
  } else if (!strcmp(cmd, "T")) {
    telemetria = f1 != 0;
  } else if (!strcmp(cmd, "KP")) U.kp = f1;
  else if (!strcmp(cmd, "KI")) U.ki = f1;
  else if (!strcmp(cmd, "KD")) U.kd = f1;
  else if (!strcmp(cmd, "KV")) U.kv = f1;
  else if (!strcmp(cmd, "KS")) U.ks = f1;
  else if (!strcmp(cmd, "OFS")) U.ofs = f1;
  else if (!strcmp(cmd, "JAZDA")) U.jazda = f1;
  else if (!strcmp(cmd, "MARTWA")) U.martwa = constrain((int)f1, 0, 200);
  else if (!strcmp(cmd, "NL")) U.nogaL = constrain((int)f1, -45, 45);
  else if (!strcmp(cmd, "NP")) U.nogaP = constrain((int)f1, -45, 45);
  else if (!strcmp(cmd, "ODWROC")) U.odwroc = -U.odwroc;
  else if (!strcmp(cmd, "SL")) U.silL = -U.silL;
  else if (!strcmp(cmd, "SP")) U.silP = -U.silP;
  else if (!strcmp(cmd, "KL")) U.kierL = -U.kierL;
  else if (!strcmp(cmd, "KN")) U.kierP = -U.kierP;
  else if (!strcmp(cmd, "BAT")) U.bat = f1 != 0;
  else if (!strcmp(cmd, "ZAPISZ")) { zapisz(); odp.println(F("zapisane")); }
  else if (!strcmp(cmd, "DOMYSLNE")) { domyslne(); odp.println(F("domyslne (bez zapisu)")); }
  else if (!strcmp(cmd, "NOGI")) { nogaLcel = nogaPcel = constrain(f1, NOGA_MIN, NOGA_MAX); poza = STOJ; pozaDo = 0; }
  else if (!strcmp(cmd, "KALIB")) {
    if (stan == BALANS) { odp.println(F("najpierw poloz robota")); return; }
    odp.println(F("trzymaj robota pionowo i nieruchomo..."));
    mpuKalibruj(true);
    kat = 0;
    status(odp);
    odp.println(F("ZAPISZ, jesli pion sie zgadza"));
  }
  else if (!strcmp(cmd, "TEST")) {
    if (stan == BALANS) { odp.println(F("najpierw poloz robota")); return; }
    odp.println(F("lewe kolo do przodu"));
    silniki(80, 0); delay(800); silnikiStop(); delay(400);
    odp.println(F("prawe kolo do przodu"));
    silniki(0, 80); delay(800); silnikiStop();
  } else {
    odp.print(F("? ")); odp.println(cmd);
  }
}

void czytajPolecenia() {
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (dl) { linia[dl] = 0; wykonaj(linia, Serial); dl = 0; }
    } else if (dl < sizeof(linia) - 1) {
      linia[dl++] = c;
    }
  }
}

// ---------------------------------------------------------------- start i pętla
void setup() {
  Serial.begin(38400);
  pinMode(PIN_IN1, OUTPUT); pinMode(PIN_IN2, OUTPUT); pinMode(PIN_IN3, OUTPUT); pinMode(PIN_IN4, OUTPUT);
  pinMode(PIN_ENA, OUTPUT); pinMode(PIN_ENB, OUTPUT);
  silnikiStop();
  EEPROM.get(0, U);
  if (U.magia != MAGIA) domyslne();
  pasek.begin();
  pasek.clear();
  pasek.show();
  if (!mpuStart()) Serial.println(F("MPU-6050 nie odpowiada: sprawdz SDA (A4), SCL (A5), zasilanie"));
  mpuKalibruj(false);   // zero żyroskopu: robot ma leżeć albo stać nieruchomo ok. 1,2 s
  serwoL.attach(PIN_SERWO_L);
  serwoP.attach(PIN_SERWO_P);
  ustawPoze(PARKING, 0);
  Serial.println(F("Tiki na nogach: gotowy. '?' = stan"));
}

void loop() {
  static uint32_t poprzedni = micros();
  static uint32_t swiatlaT = 0, telT = 0, batT = 0;
  const uint32_t teraz = micros();
  if (teraz - poprzedni < 5000) {             // 200 Hz
    czytajPolecenia();
    return;
  }
  const float dt = (teraz - poprzedni) * 1e-6f;
  poprzedni = teraz;

  mpuKrok(dt);
  const uint32_t t = millis();
  switch (stan) {
    case CZEKA:
    case UPADL:
      // start, gdy ktoś postawi robota pionowo i potrzyma chwilę
      if (fabs(kat - U.ofs) < 4.0f) {
        if (!pionOd) pionOd = t;
        if (t - pionOd > 600) zmienStan(BALANS);
      } else {
        pionOd = 0;
      }
      break;
    case BALANS:
      if (fabs(kat) > 40.0f) { zmienStan(UPADL); pionOd = 0; break; }
      balansKrok(dt);
      break;
  }
  nogiKrok(dt);

  if (t - swiatlaT > 40) { swiatlaT = t; swiatlaKrok(); }
  if (U.bat && t - batT > 500) {
    batT = t;
    napiecie = analogRead(PIN_BAT) * (5.0f / 1023.0f) * 2.0f;   // dzielnik 10k/10k
  }
  if (telemetria && t - telT > 50) {
    telT = t;
    Serial.print(kat, 2); Serial.print(' '); Serial.print(katAcc, 2); Serial.print(' '); Serial.println(wyjscie, 1);
  }
}
