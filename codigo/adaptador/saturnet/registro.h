// SATURNET - Copyright (C) 2026 shurBAYO
// SPDX-License-Identifier: GPL-3.0-only
// SATURNET: el registro, por el cable serie como siempre y ademas por WiFi: http://saturnet.local/log
// Se guardan los ultimos 24 KB en memoria. Al quitar la corriente se pierden; la pagina abierta conserva lo que ya haya recibido.
#include <ESPmDNS.h>
const uint32_t R_TAM = 24576;
static char rMem[R_TAM];
static volatile uint32_t rFin = 0;                     // octetos escritos desde que arranco
static portMUX_TYPE rMux = portMUX_INITIALIZER_UNLOCKED;

class Registro : public Print {
 public:
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t* b, size_t n) override {
    for (size_t i = 0; i < n;) {                       // a trozos: con las interrupciones paradas, lo minimo
      size_t k = n - i > 64 ? 64 : n - i;
      portENTER_CRITICAL(&rMux);
      uint32_t f = rFin;
      for (size_t j = 0; j < k; j++) rMem[(f + j) % R_TAM] = b[i + j];
      rFin = f + k;
      portEXIT_CRITICAL(&rMux);
      i += k;
    }
    return Serial.write(b, n);
  }
};
static Registro Log;

static uint32_t rLee(uint32_t desde, char* b, uint32_t n) {
  portENTER_CRITICAL(&rMux);
  for (uint32_t j = 0; j < n; j++) b[j] = rMem[(desde + j) % R_TAM];
  portEXIT_CRITICAL(&rMux);
  return n;
}
