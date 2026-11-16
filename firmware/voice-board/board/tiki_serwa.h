// Serwa na złączach pieska (fabrycznie 5 serw: 4 nogi i ogon, LEDC 50 Hz).
// Porty 1..5 = kolejne piny z SERVO_PINS. Które złącze na płytce to który port, sprawdza test():
// port N macha N razy, po kolei.
// Po ruchu sygnał gaśnie (serwo puszcza), żeby nie brzęczało i nie ciągnęło prądu bez potrzeby.
#pragma once

#include <driver/gpio.h>

namespace tiki_serwa {

void Start(const gpio_num_t* piny, int ile);

// natychmiast; port 1..ile, kąt 0..180; false przy złym porcie
bool Ustaw(int port, int kat);
// w tle: machnięcia między 60 a 120 stopni
bool Machnij(int port, int razy);
// w tle: port N macha N razy, port po porcie
void Test();

// narzędzia MCP self.servo.* dla agenta
void DodajNarzedzia();

// polecenie z sieci (JSON), np. {"t":"serwo","port":1,"kat":90}, {"t":"machnij","port":2,"razy":3}, {"t":"serwo_test"}
// zwraca true, gdy to było polecenie serw
bool Polecenie(const char* json);

}  // namespace tiki_serwa
