// SATURNET - Copyright (C) 2026 shurBAYO
// SPDX-License-Identifier: GPL-3.0-only
// SATURNET: un modem telefonico de mentira para los juegos NetLink. Codigo propio.
// Trama con la Saturn: marca ctl n ~(ctl^n) | max(n,n') datos | crc16 de marca..n propios   (ver xb.c)
#ifndef SIN_RIVAL
#define SIN_RIVAL 40000                                                // a los cuantos ms se dice que no hay conexion (el doble si se espera)
#endif
const int M_MAX = 16;
static uint8_t mBaja[M_MAX + 6], mSube[M_MAX + 6];
static uint8_t mPend[M_MAX], mPendN = 0, mSeq = 0x80, mVisto = 0x80;   // trozo sin confirmar, su turno, ultimo turno suyo
static bool mSigue = false, mNuevo = true, mPortadora = false, mEco = true;
static uint8_t mCola[1024]; static int mE = 0, mL = 0;                  // hacia la Saturn
static String mLinea; static uint32_t mUltimo = 0;
static volatile bool mMarcado = false;                                  // hay una llamada
static volatile bool mCorta = false;                                    // red.h: ya no hay nada que esperar
static uint32_t mCuando = 0;                                            // desde cuando
static volatile uint32_t mLlamada = 0;                                  // sube con cada numero marcado; la atiende red.h
static char mNumero[32];
static volatile uint32_t mTramas = 0, mMalas = 0;
static volatile uint32_t mVista = 0;                                    // la ultima visita buena de un juego


// Conexion con un servidor. Cada cola la llena un solo lado y la vacia el otro.
struct Cola {
  uint8_t b[4096]; volatile uint32_t e = 0, l = 0;
  int hay() const { return (int)(e - l); }
  int cabe() const { return (int)sizeof b - hay(); }
  void mete(uint8_t c) { b[e % sizeof b] = c; __sync_synchronize(); e = e + 1; }
  uint8_t saca() { uint8_t c = b[l % sizeof b]; __sync_synchronize(); l = l + 1; return c; }
};
static Cola aSaturn, aServidor;
enum { COLGADO, CONECTADO, CORTADO };
static volatile int mEnlace = COLGADO;                                  // lo pone red.h; CORTADO: el servidor ha cerrado
static volatile bool mCuelga = false;                                   // la Saturn quiere colgar
static bool mSuena = false;                                             // sonando: el juego tiene que descolgar con ATA
static bool mDatos = false; static int mMas = 0;                        // lo que llega son datos; signos + seguidos

static void mEscribe(const char* s) { while (*s) { mCola[mE] = *s++; mE = (mE + 1) % sizeof mCola; } }
static void mResultado(const char* s) { mEscribe("\r\n"); mEscribe(s); mEscribe("\r\n"); }

static bool esperoYo();                                                 // red.h: esta llamada es de las de esperar

static void mFin() { mPortadora = false; mSuena = false; mDatos = false; mMas = 0; if (mEnlace == CONECTADO) mCuelga = true; }

static void mOrden(const String& l) {                                  // l: en mayusculas, empieza por AT
  Log.printf("[modem] el juego dice: %s\n", l.c_str());
  int d = -1, n = l.length();                                           // marcar: D, DT o DP y un numero, #, * o coma (&D0 no)
  for (int i = 2; i + 1 < n && d < 0; i++) if (l[i] == 'D' && l[i - 1] != '&') {
    int k = i + 1; if (l[k] == 'T' || l[k] == 'P') k++;
    if (k < n && strchr("0123456789#*,", l[k])) d = k;
  }
  if (d > 0) {
    Log.printf("\n*** NUMERO MARCADO EN LA TELE: %s ***\n\n", l.c_str() + d);
    strlcpy(mNumero, l.c_str() + d, sizeof mNumero);
    mCuando = millis(); mCorta = false; mMarcado = true;
    __sync_synchronize();
    mLlamada = mLlamada + 1;                                            // la recoge tareaRed
    return;                                                             // el resultado llega luego
  }
  if (l.indexOf("ATA") == 0 && mSuena && mEnlace == CONECTADO) { mSuena = false; mDatos = mPortadora = true; mMas = 0; mResultado("CONNECT 14400"); Log.println("[modem] descolgado, CONNECT"); return; }
  if (l.indexOf("ATH") == 0 || l.indexOf("ATZ") == 0) mFin();
  if (l.indexOf("E0") > 0) mEco = false;
  if (l.indexOf("E1") > 0) mEco = true;
  mResultado("OK");
}

static void mRecibe(uint8_t c) {
  if (mDatos) {
    if (aServidor.cabe()) aServidor.mete(c);
    mMas = c == '+' ? mMas + 1 : 0;
    mUltimo = millis();
    return;
  }
  if (mMarcado) { mMarcado = false; mResultado("NO CARRIER"); }             // teclear durante la llamada la corta
  if (mEco) { char e[2] = {(char)c, 0}; mEscribe(e); }
  if (c == '\r') {
    mLinea.toUpperCase();
    int a = mLinea.indexOf("AT");
    if (a >= 0) mOrden(mLinea.substring(a));
    mLinea = "";
  } else if (c == 8) { if (mLinea.length()) mLinea.remove(mLinea.length() - 1); }
  else if (c > 31 && mLinea.length() < 80) mLinea += (char)c;
}

static void mPrepara() {
  if (mMarcado && mEnlace == CONECTADO && esperoYo()) { mMarcado = false; mSuena = true; mResultado("RING"); Log.println("[modem] RING"); }
  if (mSuena && mEnlace != CONECTADO) { mSuena = false; mResultado("NO CARRIER"); }
  if (mMarcado && mEnlace == CONECTADO) { mMarcado = false; mDatos = mPortadora = true; mMas = 0; mResultado("CONNECT 14400"); Log.println("[modem] CONNECT"); }
  if (mPortadora && mEnlace != CONECTADO && !aSaturn.hay()) { mFin(); mResultado("NO CARRIER"); Log.println("[modem] el servidor ha cortado"); }
  if (mDatos && mMas == 3 && millis() - mUltimo > 800) { mDatos = false; mMas = 0; mResultado("OK"); }   // +++ y silencio: vuelve a las ordenes
  if (mMarcado && (mCorta || millis() - mCuando > (esperoYo() ? 2 : 1) * (uint32_t)SIN_RIVAL)) { mMarcado = false; mResultado("NO CARRIER"); }   // aun no hay carrera
  if (!mPendN && mL != mE) {
    while (mPendN < M_MAX && mL != mE) { mPend[mPendN++] = mCola[mL]; mL = (mL + 1) % sizeof mCola; }
    mSeq ^= 0x80;
  } else if (!mPendN && mDatos && aSaturn.hay()) {
    while (mPendN < M_MAX && aSaturn.hay()) mPend[mPendN++] = aSaturn.saca();
    mSeq ^= 0x80;
  }
  mBaja[0] = 0x5A; mBaja[1] = mSeq | mVisto >> 1 | (mNuevo ? 2 : 0) | (mPortadora ? 1 : 0);
  mBaja[2] = mPendN; mBaja[3] = ~(mBaja[1] ^ mBaja[2]);
  memcpy(mBaja + 4, mPend, mPendN);
  uint16_t c = crc16(mBaja, 4 + mPendN);
  mBaja[M_MAX + 4] = c >> 8; mBaja[M_MAX + 5] = c;
}

// Lo que toca mandar en la posicion i, ya recibidos los i primeros
static uint8_t mSale(int i) {
  if (i < 4) return mBaja[i];
  int L = max((int)mBaja[2], (int)mSube[2]);
  if (i < 4 + L) return i - 4 < mBaja[2] ? mBaja[i] : 0;
  return i < L + 6 ? mBaja[M_MAX + i - L] : 0;
}

static void mCierra(int n) {
  int k = mSube[2], L = max((int)mBaja[2], k);
  if (n != L + 6 || k > M_MAX || (uint8_t)~(mSube[1] ^ k) != mSube[3] ||
      crc16(mSube, 4 + k) != (uint16_t)(mSube[L + 4] << 8 | mSube[L + 5])) { mMalas++; return; }
  mTramas++;
  mVista = millis();
  if (mSube[1] & 2) {                                                   // la Saturn acaba de cargar el programa
    if (!mNuevo || mTramas == 1) Log.println("[modem] el juego ha abierto el modem");
    mPendN = 0; mSeq = 0; mVisto = 0x80; mNuevo = true; mPortadora = false; mEco = true;
    mE = mL = 0; mLinea = ""; mMarcado = false; mFin();
    return;
  }
  if (mSube[1] & 4) {                                                   // otro programa del mismo disco sigue la llamada: turnos a cero, sin colgar
    if (!mSigue) Log.println("[modem] la partida sigue la llamada");
    if (mPendN) mSeq = 0x80; else mSeq = 0;
    mVisto = 0x80; mSigue = mNuevo = true;
    return;
  }
  mNuevo = mSigue = false;
  if (!(mSube[1] & 1) && mPortadora && !(k == 16 && mSube[4] == 'P')) { mFin(); Log.printf("[modem] la Saturn ha colgado (%lu ms)\n", (unsigned long)millis()); }
  if (mPendN && ((mSube[1] << 1) & 0x80) == mSeq) mPendN = 0;           // recibido
  if (k && (mSube[1] & 0x80) != mVisto) {
    mVisto ^= 0x80;
    if (!(mSube[1] & 1) && k == 16 && (mSube[4] == 'B' || mSube[4] == 'X' || mSube[4] == 'P')) {   // chivato del disco: quien cuelga (B) o donde ha petado (X)
      Log.printf("[%s %02d]", mSube[4] == 'X' ? "FALLO" : mSube[4] == 'P' ? "PARADO" : "cuelga", mSube[5]);
      for (int i = 6; i < 18; i += 4) Log.printf(" %02X%02X%02X%02X", mSube[i], mSube[i + 1], mSube[i + 2], mSube[i + 3]);
      Log.printf(" | %02X %02X\n", mSube[18], mSube[19]);
    } else for (int i = 0; i < k; i++) mRecibe(mSube[4 + i]);
  }
}
