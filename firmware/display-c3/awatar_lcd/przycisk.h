// przycisk.h – eliminacja drgań styków (czysty C++): zmiana stanu liczy się dopiero,
// gdy odczyt jest stały przez czas drgań.
#pragma once
#include <stdint.h>

class Przycisk {
 public:
  explicit Przycisk(uint32_t drganiaMs) : drgania_(drganiaMs) {}

  // +1 = wciśnięty, -1 = puszczony, 0 = bez zmiany
  int krok(bool wcisniety, uint32_t ms) {
    if (wcisniety != ostatni_) {
      ostatni_ = wcisniety;
      zmiana_ = ms;
    }
    if (wcisniety == stabilny_ || ms - zmiana_ < drgania_) return 0;
    stabilny_ = wcisniety;
    return wcisniety ? 1 : -1;
  }

 private:
  uint32_t drgania_;
  bool stabilny_ = false;
  bool ostatni_ = false;
  uint32_t zmiana_ = 0;
};
