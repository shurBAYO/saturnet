// SATURNET - Copyright (C) 2026 shurBAYO
// SPDX-License-Identifier: GPL-3.0-only
// SATURNET: el enlace nuevo con los juegos. De la Saturn solo salen TH (reloj) y TR (dato), asi vale tambien para los
// adaptadores de tienda, que no pueden recibir por mas lineas. Vuelven D1 (dato) y D0 (confirmacion).
// No hay linea de trama: empieza cuando TR baja 3 veces seguidas con TH alto y quieto (en un dato baja una como mucho),
// y el final lo dicen las longitudes de la cabecera. Lo que viaja dentro es lo de siempre (modem.h).
static bool e2Abierto = false, e2Suelta = false;
static int e2Reloj = 1, e2Dato = 1, e2Bajadas = 0, e2Bits = 0, e2N = 0;
static uint8_t e2Dentro = 0, e2Fuera = 0;
static uint32_t e2T = 0;
static volatile uint32_t e2Inicios = 0, e2CambiosTH = 0, e2CambiosTR = 0;

static void e2Cierra() { e2Abierto = false; e2Suelta = true; e2T = millis(); }   // las lineas se sueltan luego: la Saturn puede no haber leido aun

static void e2Bit(int c, int d) {
  e2Dentro = (e2Dentro << 1) | d;
  poner(P_RET, e2Fuera >> 7); e2Fuera <<= 1;
  delayMicroseconds(4);                                // el dato, estable antes de confirmar
  poner(P_ACK, c);
  if (++e2Bits < 8) return;
  e2Bits = 0;
  e2T = millis();
  mSube[e2N++] = e2Dentro;
  if (e2N == 1 && e2Dentro != 0xC3) { mMalas++; e2Cierra(); return; }
  if (e2N == 4 && (mSube[2] > M_MAX || (uint8_t)~(mSube[1] ^ mSube[2]) != mSube[3])) { mMalas++; e2Cierra(); return; }
  if (e2N >= 4 && e2N == max((int)mBaja[2], (int)mSube[2]) + 6) { int n = e2N; e2N = 0; e2Cierra(); mCierra(n); return; }
  e2Fuera = mSale(e2N);
}

// Una mirada al cable: niveles de TH y TR
static void e2Mira(int c, int d) {
  if (c != e2Reloj) {
    e2Reloj = c; e2Dato = d; e2Bajadas = 0; e2CambiosTH++;
    if (e2Abierto) e2Bit(c, d);
    return;
  }
  if (d != e2Dato) {
    e2Dato = d; e2CambiosTR++;
    if (!d && c && ++e2Bajadas == 3) {
      if (e2Abierto && (e2N || e2Bits)) mMalas++;       // la anterior se ha quedado a medias
      e2Inicios++;
      mPrepara();
      e2N = e2Bits = 0; e2Fuera = mBaja[0];
      poner(P_RET, 1); poner(P_ACK, 1);
      e2Abierto = true; e2Suelta = false; e2T = millis();
    }
    return;
  }
  if (e2Abierto) { if (millis() - e2T > 300) { if (e2N || e2Bits) mMalas++; e2Cierra(); } }
  else if (e2Suelta && millis() - e2T > 5) { e2Suelta = false; poner(P_RET, 1); poner(P_ACK, 1); }
}
