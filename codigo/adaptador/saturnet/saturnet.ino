// SATURNET - Copyright (C) 2026 shurBAYO
// SPDX-License-Identifier: GPL-3.0-only
// SATURNET 0.7.8. Juegos online de Saturn por el puerto 2 de mandos.
// Con SAROO y el ssfirm.bin de SATURNET, el WiFi se elige desde la tele: START > Wi-Fi. Sin SAROO, desde el movil (portal.h).
// Montaje. El numero es el pin del puerto de mando de la consola, contando desde el +5V. Los colores son los de MI cable: en otro hay que medir. Dibujo: guia/conector_es.png
//   1 +5V azul: HV del conversor y VIN.  9 GND blanco: masa de todo.  3V3 del ESP32: solo a LV.
//   Por el conversor, de la Saturn al ESP32:  4 TH naranja D22,  5 TR rojo VP (36),  6 TL marron RX2 (16),  7 D3 amarillo D25.
//   Por el conversor, del ESP32 a la Saturn (colector abierto):  2 D1 verde D19,  3 D0 negro D21.  8 D2 gris: sin usar.
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>
#include <algorithm>
#include "soc/soc.h"
#include "soc/gpio_reg.h"
#include "textos_es.h"
#include "registro.h"
extern "C" {
#include "qrcodegen.h"
}

#define VERSION_SATURNET "SATURNET 0.7.8"
#define MENU_TV 1
#define P_CLK   22                                     // enlace del menu y de los discos anteriores
#define P_DAT   16
#define P_TRAMA 25
#define P_TH  22                                       // enlace nuevo (enlace2.h): cable naranja y cable rojo
#define P_TR  36
#define P_RET   19
#define P_ACK   21

// ---------------------------------------------------------------- el cable (menu/src/puerto2.h)
// ESP:    5A orden id pos pos n crc crc | escribir: n bytes, crc, crc, -      leer: -
// Saturn: A5 -                          | escribir: -, id si lo ha hecho      leer: id, n bytes, crc, crc
enum { NADA, LEE, ESCRIBE };
const int CAB = 8, DATOS = 32, LARGO = CAB + DATOS + 3;

#if MENU_TV
static uint8_t baja[LARGO], sube[LARGO];       // hacia la Saturn, desde la Saturn
static uint8_t oOrden, oN, oId, oDatos[DATOS]; // la orden en curso
static uint16_t oPos;
static volatile bool pendiente = false, hecha = false;
#endif
static volatile uint32_t tramasOk = 0, tramasMal = 0, ultimaOk = 0;

static inline uint32_t leer() { return REG_READ(GPIO_IN_REG); }
static inline int nivel(int p) { return p < 32 ? (REG_READ(GPIO_IN_REG) >> p) & 1 : (REG_READ(GPIO_IN1_REG) >> (p - 32)) & 1; }
static inline void poner(int p, int v) {
  if (v) REG_WRITE(GPIO_OUT_W1TS_REG, 1UL << p);
  else   REG_WRITE(GPIO_OUT_W1TC_REG, 1UL << p);
}

static uint16_t crc16(const uint8_t* p, int n) {
  uint16_t c = 0xFFFF;
  while (n--) { c ^= (uint16_t)(*p++ << 8); for (int k = 0; k < 8; k++) c = (c & 0x8000) ? (uint16_t)((c << 1) ^ 0x1021) : (uint16_t)(c << 1); }
  return c;
}

#if MENU_TV
static void preparar() {
  memset(baja, 0, LARGO);
  baja[0] = 0x5A;
  if (pendiente && !hecha) {
    baja[1] = oOrden; baja[2] = oId; baja[3] = oPos >> 8; baja[4] = oPos; baja[5] = oN;
    if (oOrden == ESCRIBE) {
      memcpy(baja + CAB, oDatos, oN);
      uint16_t d = crc16(oDatos, oN);
      baja[CAB + oN] = d >> 8; baja[CAB + oN + 1] = d;
    }
  }
  uint16_t c = crc16(baja, 6);
  baja[6] = c >> 8; baja[7] = c;
}

// La trama ha terminado con n bytes: ver si es buena y, si trae la respuesta a la orden, recogerla.
static void cierra(int n) {
  int o = baja[1], k = baja[5];
  bool bien = n >= CAB && sube[0] == 0xA5;
  if (o == NADA) bien = bien && n == CAB;
  else bien = bien && n == CAB + k + 3;
  if (bien && o == LEE) bien = sube[8] == baja[2] && crc16(sube + 8, k + 1) == (uint16_t)(sube[9 + k] << 8 | sube[10 + k]);
  if (bien && o == ESCRIBE) bien = sube[CAB + k + 2] == baja[2];
  if (!bien) { tramasMal++; return; }
  tramasOk++;
  ultimaOk = millis();
  if (o != NADA && pendiente && !hecha && baja[2] == oId) {
    if (o == LEE) memcpy(oDatos, sube + 9, k);
    __sync_synchronize();
    hecha = true;
  }
}

#endif
static volatile bool menuVivo = false;                 // la Saturn esta en el menu
#include "modem.h"
#include "red.h"
#include "enlace2.h"
#if MENU_TV

// Se acaba de recibir entero el octeto n-1: que toca mandar en el n. La marca de la Saturn dice quien llama.
static uint8_t cruce(int n, uint8_t b) {
  if (n <= LARGO) sube[n - 1] = b;
  if (sube[0] != 0xC3) return n < LARGO ? baja[n] : 0;
  if (n <= M_MAX + 6) mSube[n - 1] = b;
  if (n == 4 && (mSube[2] > M_MAX || (uint8_t)~(mSube[1] ^ mSube[2]) != mSube[3])) mSube[2] = 0;   // cabecera rota
  return mSale(n);
}
static void termina(int n) { if (n && sube[0] == 0xC3) mCierra(n); else cierra(n); }
static void prepara() { preparar(); mPrepara(); }

static void atender() {
  int n = 0, bits = 0, reloj = 1;
  uint8_t dentro = 0, fuera = baja[0];
  uint32_t t0 = millis();
  while (true) {
    uint32_t e = leer();
    if (e & (1UL << P_TRAMA)) break;                 // la Saturn ha cerrado la trama
    int c = (e >> P_CLK) & 1;
    if (c == reloj) { if (millis() - t0 > 300) break; continue; }
    reloj = c;
    dentro = (dentro << 1) | ((leer() >> P_DAT) & 1);
    poner(P_RET, (fuera >> 7) & 1); fuera <<= 1;
    delayMicroseconds(4);                            // el dato, estable antes de confirmar
    poner(P_ACK, c);
    if (++bits == 8) {
      bits = 0; t0 = millis();
      fuera = cruce(++n, dentro);
    }
  }
  poner(P_RET, 1); poner(P_ACK, 1);
  termina(n);
}


// Una orden y su respuesta. La llama solo la tarea del menu.
static bool cruza(uint8_t orden, uint16_t pos, uint8_t* datos, int n) {
  oOrden = orden; oPos = pos; oN = n;
  if (++oId == 0) oId = 1;
  if (orden == ESCRIBE) memcpy(oDatos, datos, n);
  hecha = false;
  __sync_synchronize();
  pendiente = true;
  uint32_t t = millis();
  while (!hecha && millis() - t < 1500) vTaskDelay(1);
  bool ok = hecha;
  if (ok && orden == LEE) memcpy(datos, oDatos, n);
  pendiente = false;
  if (!ok) vTaskDelay(pdMS_TO_TICKS(20));            // que la trama en curso termine sin esta orden
  return ok;
}
static bool rd(uint32_t pos, void* d, int n) {
  for (int i = 0; i < n; i += DATOS) if (!cruza(LEE, pos + i, (uint8_t*)d + i, min(DATOS, n - i))) return false;
  return true;
}
static bool wr(uint32_t pos, const void* s, int n) {
  uint8_t b[DATOS];
  for (int i = 0; i < n; i += DATOS) {
    int k = min(DATOS, n - i);
    memcpy(b, (const uint8_t*)s + i, k);
    if (!cruza(ESCRIBE, pos + i, b, k)) return false;
  }
  return true;
}

// ---------------------------------------------------------------- el buzon del menu (menu/src/link_mail.h), big-endian
const uint32_t MAGIA = 0x534C4D4E;
enum { B_MAGIA = 0, B_FRAMES = 4, B_REQ_SEQ = 12, B_REQ = 16, B_REQ_ARG = 20, B_TEXTO = 24, B_LANG = 0x9C, B_SD = 0xA0, B_NOMBRE = 0xB0, B_FICHA = 0x3480, B_SOBRE = 0x9000,
       B_BEAT = 0x100, B_ACK_SEQ = 0x104, B_ACK_RES = 0x108, B_ACK_TEXT = 0x118, B_ESTADO = 0x200, B_REDES = 0x400,
       B_QR = 0x1800, B_DISCORD = 0x2B00, B_DISCORD_QR = 0x3800, B_TEXTOS = 0x4000 };
enum { R_NADA, R_BUSCAR, R_UNIRSE, R_RA, R_RA_FUERA, R_PARTIDAS, R_IDIOMA, R_FICHA = 9, R_SOBRE = 13, R_DISCORD = 14, R_JUEGO = 100 };

static uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void put32(uint8_t* p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static bool wr32(uint32_t pos, uint32_t v) { uint8_t b[4]; put32(b, v); return wr(pos, b, 4); }

#endif
static WebServer web(80);
static uint32_t idioma = 8, latido = 0, sd = 0;

static String red, clave;
#include "portal.h"
#if MENU_TV
#include "discord.h"
#include "juegos.h"
#endif
#if MENU_TV

static const char* T(const char* es, const char* en) { return idioma == 8 ? es : en; }
static void late() { wr32(B_BEAT, ++latido); }
static void espera(uint32_t ms) { for (uint32_t t = millis(); millis() - t < ms;) { late(); vTaskDelay(pdMS_TO_TICKS(200)); } }

static uint8_t estado[0x9C], qr[4 + 41 * 41];

static void ponQR(uint32_t donde, const String& url, String& puesta) {
  if (url == puesta) return;
  static uint8_t mod[qrcodegen_BUFFER_LEN_FOR_VERSION(6)], tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(6)];
  int n = 0;
  if (url.length() && qrcodegen_encodeText(url.c_str(), tmp, mod, qrcodegen_Ecc_LOW, 1, 6, qrcodegen_Mask_AUTO, true)) n = qrcodegen_getSize(mod);
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) qr[4 + y * n + x] = qrcodegen_getModule(mod, x, y);
  put32(qr, n);
  // primero sin QR, luego el dibujo y al final su tamano: la tele nunca pinta uno a medias
  if (wr32(donde, 0) && (!n || (wr(donde + 4, qr + 4, n * n) && wr32(donde, n)))) puesta = url;
}

// Solo viajan los trozos que cambian.
static void ponEstado(bool todo) {
  static uint8_t s[0x9C];
  static String urlPuesta = "-";
  memset(s, 0, sizeof s);
  bool con = WiFi.status() == WL_CONNECTED;
  String ip = con ? WiFi.localIP().toString() : String("");
  put32(s, con ? 1 : 0);
  put32(s + 4, con ? (uint32_t)(int32_t)WiFi.RSSI() : 0);
  char v[16] = VERSION_SATURNET;                      // en la tele, donde la version: el ping, si lo hay
  if (con && pInternet.medio >= 0) snprintf(v, sizeof v, "0.7.8 %d ms", (int)min((int)pInternet.medio, 999));
  strlcpy((char*)s + 0x14, v, 16);
  if (con) strlcpy((char*)s + 0x24, WiFi.SSID().c_str(), 36);
  strlcpy((char*)s + 0x48, ip.c_str(), 16);
  time_t t = time(nullptr);
  if (t > 1700000000) {
    struct tm h; localtime_r(&t, &h);
    auto bcd = [](int v) { return (uint8_t)((v / 10) << 4 | v % 10); };
    int a = h.tm_year + 1900;
    uint8_t ahora[8] = {bcd(a / 100), bcd(a % 100), (uint8_t)(h.tm_wday << 4 | (h.tm_mon + 1)), bcd(h.tm_mday), bcd(h.tm_hour), bcd(h.tm_min), bcd(h.tm_sec), 1};
    memcpy(s + 0x94, ahora, 8);
    strftime((char*)s + 0x58, 8, "%H:%M", &h);
  }
  for (int i = 0; i < (int)sizeof s; i += DATOS) {
    int k = min(DATOS, (int)sizeof s - i);
    if ((todo || memcmp(s + i, estado + i, k)) && wr(B_ESTADO + i, s + i, k)) memcpy(estado + i, s + i, k);
  }
  static String dUrlPuesta = "-";
  if (todo) urlPuesta = dUrlPuesta = "-";
  ponQR(B_QR, ip.length() ? "http://" + ip + "/" : String(""), urlPuesta);
  static uint8_t d[132], dAntes[132];                 // struct mail_discord: estado, codigo[16], cuenta[48], error[64]
  DVista v2 = dMira();
  memset(d, 0, sizeof d);
  put32(d, v2.estado);
  strlcpy((char*)d + 4, v2.codigo.c_str(), 16); strlcpy((char*)d + 20, v2.cuenta.c_str(), 48); strlcpy((char*)d + 68, v2.error.c_str(), 64);
  for (int i = sizeof d - DATOS; i > -DATOS; i -= DATOS) {   // el estado, lo ultimo
    int p = max(i, 0), k = min(DATOS, i + DATOS);
    if ((todo || memcmp(d + p, dAntes + p, k)) && wr(B_DISCORD + p, d + p, k)) memcpy(dAntes + p, d + p, k);
  }
  ponQR(B_DISCORD_QR, v2.estado == D_CODIGO ? (v2.enlace.length() ? v2.enlace : String("https://discord.com/activate")) : String(""), dUrlPuesta);
}

static void ponTextos(uint32_t lang, bool todo) {
  static uint32_t puesto = ~0u;
  if (todo) puesto = ~0u;
  if (lang == puesto || lang != 8) return;
  if (!wr32(B_TEXTOS + 4, ~0u) || !wr(B_TEXTOS, textos_es, 4) || !wr(B_TEXTOS + 8, textos_es + 8, sizeof textos_es - 8)) return;
  if (wr32(B_TEXTOS + 4, lang)) { puesto = lang; Log.println("menu: textos en espanol enviados"); }
}

static void contesta(uint32_t seq, uint32_t res, const String& texto) {
  static char t[160];
  memset(t, 0, sizeof t);
  strlcpy(t, texto.c_str(), sizeof t);
  int n = (strlen(t) + 1 + DATOS - 1) / DATOS * DATOS;
  wr(B_ACK_TEXT, t, min(n, 160));
  wr32(B_ACK_RES, res);
  wr32(B_ACK_SEQ, seq);                               // lo ultimo: el menu lee el resto cuando esto cambia
}

static String buscaRedes() {
  WiFi.scanNetworks(true);
  int n = WIFI_SCAN_RUNNING;
  for (uint32_t t = millis(); millis() - t < 15000 && (n = WiFi.scanComplete()) == WIFI_SCAN_RUNNING;) espera(250);
  if (n < 0) return T("La busqueda ha fallado.", "The scan failed.");
  static uint8_t b[4 + 8 * 36];
  memset(b, 0, sizeof b);
  bool usada[64] = {};
  int k = 0;
  while (k < 8) {                                     // de mas a menos senal, sin repetir nombre
    int mejor = -1;
    for (int i = 0; i < n && i < 64; i++) if (!usada[i] && WiFi.SSID(i).length() && (mejor < 0 || WiFi.RSSI(i) > WiFi.RSSI(mejor))) mejor = i;
    if (mejor < 0) break;
    String s = WiFi.SSID(mejor);
    for (int i = 0; i < n && i < 64; i++) if (WiFi.SSID(i) == s) usada[i] = true;
    uint8_t* r = b + 4 + 36 * k++;
    strlcpy((char*)r, s.c_str(), 33);
    int db = WiFi.RSSI(mejor);
    r[33] = db > -55 ? 4 : db > -65 ? 3 : db > -75 ? 2 : 1;
    r[34] = WiFi.encryptionType(mejor) != WIFI_AUTH_OPEN;
  }
  WiFi.scanDelete();
  put32(b, k);
  wr32(B_REDES, 0);
  wr(B_REDES + 4, b + 4, 36 * 8);
  wr32(B_REDES, k);
  return String(k) + T(" redes", " networks");
}

static bool conecta(const String& r, const String& c, uint32_t ms) {
  WiFi.disconnect();
  vTaskDelay(pdMS_TO_TICKS(100));
  WiFi.begin(r.c_str(), c.c_str());
  for (uint32_t t = millis(); millis() - t < ms;) {
    if (WiFi.status() == WL_CONNECTED) return true;
    espera(200);
  }
  return WiFi.status() == WL_CONNECTED;
}

static void unirse(uint32_t seq, const String& r, const String& c) {
  if (conecta(r, c, 15000)) {
    red = r; clave = c;
    Preferences p;
    p.begin("saturnet"); p.putString("red", red); p.putString("clave", clave); p.end();
    ponEstado(false);
    contesta(seq, 0, String(T("Conectado a ", "Connected to ")) + r);
  } else {
    WiFi.disconnect();
    if (red.length()) WiFi.begin(red.c_str(), clave.c_str());   // vuelve a la de antes
    contesta(seq, 1, T("No conecta: revisa la clave.", "Could not connect: check the password."));
  }
}

static void mira(bool) {
  static uint32_t frames = 0, quieto = 99, vueltas = 0;
  uint8_t c[24], l[8];
  if (!rd(0, c, sizeof c) || !rd(B_LANG, l, sizeof l)) { menuVivo = false; return; }
  if (be32(c + B_MAGIA) != MAGIA) { menuVivo = false; return; }
  uint32_t f = be32(c + B_FRAMES);
  quieto = f != frames ? 0 : quieto + 1;
  frames = f;
  bool antes = menuVivo;
  menuVivo = quieto < 4;
  if (!menuVivo) return;
  bool nuevo = !antes;
  sd = be32(l + 4);
  idioma = be32(l);
  late();
  // el menu otra vez, o sigue ahi 10 s despues de lanzar: el juego se acabo, o no arranco
  if (nuevo || (tClave[0] && millis() - tDesde > 10000) || (jHay && millis() - jMs > 10000)) { jHay = false; tVuelta(true); }
  if (nuevo) Log.printf("menu: conectado con la Saturn. SD: %s (%lx)\n", sd == 1 ? "lee y escribe bien" : "la prueba no ha ido bien", (unsigned long)sd);
  if (nuevo || vueltas % 4 == 0) ponEstado(nuevo);
  vueltas++;
  uint8_t a[4];
  if (!rd(B_ACK_SEQ, a, 4)) return;
  uint32_t seq = be32(c + B_REQ_SEQ);
  static uint32_t wSeq = 0;                           // la peticion que espera a Wikipedia
  if (seq != be32(a) && wFase && wSeq == seq) {
    if (wFase == 2) {
      static uint8_t s[72 + W_TEXTO + 1];
      memset(s, 0, sizeof s);
      strlcpy((char*)s + 8, wTitulo.c_str(), 64); strlcpy((char*)s + 72, wTexto.c_str(), W_TEXTO + 1);
      uint32_t donde = wIndice; int e = wEstado; wFase = 0;
      if (wr(B_SOBRE + 8, s + 8, (64 + strlen((char*)s + 72) + 1 + 3) & ~3) && wr32(B_SOBRE + 4, e) && wr32(B_SOBRE, donde)) contesta(seq, 0, "");
    }
    return;
  }
  if (seq != be32(a)) {
    static char t[128];
    if (!rd(B_TEXTO, t, 128)) return;
    t[63] = t[127] = 0;
    uint32_t que = be32(c + B_REQ);
    if (t[64] && que == R_UNIRSE) { uint8_t cero[64] = {}; wr(B_TEXTO + 64, cero, 64); }   // la clave no se queda en la memoria del cartucho
    Log.printf("menu: peticion %lu desde la tele\n", (unsigned long)que);
    if (que == R_BUSCAR) contesta(seq, 0, buscaRedes());
    else if (que == R_UNIRSE) unirse(seq, String(t), String(t + 64));
    else if (que == R_JUEGO) {                          // la Saturn lanza un juego y se va: que no espere
      contesta(seq, 0, "");
      dJuego(String(t[64] ? t + 64 : t)); tEmpieza(t);   // en Discord, su nombre de verdad si el menu lo sabe
      Log.printf("menu: juego lanzado: %s\n", t);
    }
    else if (que == R_FICHA) {                          // el resto de la ficha lo pone la Saturn, que tiene la SD
      char n[64], k[12]; uint8_t f[4];
      if (!rd(B_NOMBRE, n, 64)) return;
      n[63] = 0; tNombre(n, k); Jugado j = tLee(k);
      char u[16] = {}; strlcpy(u, tCuando(j.ultima).c_str(), 16);
      wr(B_FICHA + 116, u, 16); put32(f, j.segundos); wr(B_FICHA + 104, f, 4);
      contesta(seq, 0, "");
    }
    else if (que == R_SOBRE) {
      if (wFase == 1) return;                           // aun con el juego de antes: en cuanto acabe
      if (!rd(B_NOMBRE, wJuego, 64)) return;
      wJuego[63] = 0; wIndice = strtoul(t, nullptr, 10); wIdioma = idioma; wSeq = seq;
      __sync_synchronize(); wFase = 1;
      return;
    }
    else if (que == R_DISCORD) {
      bool si = !strcmp(t, "connect");
      if (si) dEntrar = true; else dSalir = true;
      contesta(seq, 0, "");   // lo que pasa se ve en la pestana; un texto aqui taparia los botones
    }
    else if (que == R_IDIOMA) contesta(seq, 1, T("El idioma aun no se guarda en la SD.", "The language is not saved yet."));
    else contesta(seq, 1, T("Todavia no esta en SATURNET.", "Not in SATURNET yet."));
    memset(t, 0, sizeof t);
    return;
  }
  ponTextos(idioma, nuevo);
}

#endif
// El movil la pide cada segundo
static void datosPing() {
  char b[320];
  snprintf(b, sizeof b, "{\"i\":[%d,%d,%d,%d],\"r\":[%d,%d,%d,%d],\"f\":\"%s\"}", pInternet.ultimo, pInternet.medio, pInternet.peor, pInternet.perdidos,
           pRival.ultimo, pRival.medio, pRival.peor, pRival.perdidos, (const char*)fase);
  web.send(200, "application/json", b);
}

static void paginaPing() {
  web.send(200, "text/html", "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'><title>SATURNET ping</title>"
    "<style>body{font:18px system-ui;background:#0b1030;color:#fff;margin:1.5em;max-width:30em}h2{margin:1.2em 0 0;font-size:1em;color:#aab4e0}.n{font-size:4em;font-weight:700;color:#ffd23f;line-height:1.1}a{color:#8ab4ff}</style>"
    "<h1>Ping</h1><h2>Con el rival</h2><div class=n id=r>-</div><div id=r2></div><h2>Con internet</h2><div class=n id=i>-</div><div id=i2></div><h2>Llamada</h2><div id=f></div><p><a href='/'>Estado del aparato</a>"
    "<script>function p(k,a){document.getElementById(k).textContent=a[0]<0?'-':a[0]+' ms';document.getElementById(k+'2').textContent=a[1]<0?'sin datos':'medio '+a[1]+' ms, peor '+a[2]+' ms, perdidos '+a[3]+' %'}"
    "async function t(){try{let d=await(await fetch('/ping.json')).json();p('r',d.r);p('i',d.i);document.getElementById('f').textContent=d.f}catch(e){document.getElementById('f').textContent='el aparato no contesta'}setTimeout(t,1000)}t()</script>");
}

// El registro. /log.txt?desde=N da solo lo nuevo; en X-Fin va por donde seguir.
static void logTexto() {
  uint32_t fin = rFin, ini = fin > R_TAM ? fin - R_TAM : 0, i = strtoul(web.arg("desde").c_str(), nullptr, 10);
  if (i < ini || i > fin) i = ini;
  web.sendHeader("X-Fin", String((unsigned long)fin));
  web.sendHeader("Cache-Control", "no-store");
  web.setContentLength(fin - i);
  web.send(200, "text/plain; charset=utf-8", "");
  char b[512];
  while (i < fin) { uint32_t k = rLee(i, b, fin - i > sizeof b ? sizeof b : fin - i); web.sendContent(b, k); i += k; }
}

static void paginaLog() {
  web.send(200, "text/html", "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'><title>SATURNET log</title>"
    "<style>body{font:16px system-ui;background:#0b1030;color:#fff;margin:1em}button{font:inherit;font-weight:700;padding:.5em 1em;margin:0 .5em .5em 0;border:0;border-radius:.4em;background:#ffd23f}"
    "pre{white-space:pre-wrap;word-break:break-all;font-size:12px;background:#060a20;padding:.6em;height:70vh;overflow:auto}</style>"
    "<h1>SATURNET log</h1><button onclick=guarda()>Save / Guardar</button><button onclick=copia()>Copy / Copiar</button><div id=e></div><pre id=l></pre>"
    "<script>var n=0,x='',l=document.getElementById('l'),e=document.getElementById('e');"
    "async function t(){try{let r=await fetch('/log.txt?desde='+n),f=+r.headers.get('X-Fin'),d=await r.text();if(f<n)d='\\n--- restarted / reiniciado ---\\n'+d;n=f;"
    "if(d){let a=l.scrollTop+l.clientHeight>l.scrollHeight-40;x+=d;l.textContent=x;if(a)l.scrollTop=l.scrollHeight}e.textContent='live / en directo'}"
    "catch(q){e.textContent='no answer: adapter off? the text below is kept / no contesta: el texto se conserva'}setTimeout(t,2000)}"
    "function guarda(){let a=document.createElement('a');a.href=URL.createObjectURL(new Blob([x],{type:'text/plain'}));a.download='saturnet_log.txt';a.click()}"
    "function copia(){let s=getSelection(),r=document.createRange();r.selectNodeContents(l);s.removeAllRanges();s.addRange(r);document.execCommand('copy')}t()</script>");
}

static void paginaDirecta() {
  String mal = "";
  if (web.method() == HTTP_POST) {
    IPAddress d;
    if (web.arg("que") == "no") fija = false;
    else if (d.fromString(web.arg("ip"))) { fija = false; fijaIP = d; fija = true; }
    else mal = "<p>Esa direccion no vale.";
    Log.printf("[directa] %s %s\n", fija ? "las llamadas van a" : "quitada", fija ? fijaIP.toString().c_str() : "");
  }
  web.send(200, "text/html", String("<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'><title>SATURNET directa</title>"
    "<style>body{font:18px system-ui;background:#0b1030;color:#fff;margin:1.5em;max-width:32em}button,input{font:inherit;font-weight:700;padding:.6em 1em;margin:0 .6em .6em 0;border:0;border-radius:.4em}button{background:#ffd23f}a{color:#8ab4ff}</style>"
    "<h1>Llamar a una direccion</h1><p>") + (fija ? "Las llamadas van a <b>" + fijaIP.toString() + "</b>." : String("Las llamadas van al servidor, como siempre.")) + mal +
    "<form method=post><input name=ip value='" + (fija ? fijaIP : web.client().remoteIP()).toString() + "'><br><button name=que value=si>Llamar aqui</button><button name=que value=no>Usar el servidor</button></form>"
    "<p>Sale puesta la direccion del aparato con el que ves esta pagina. El rival tiene que estar esperando. Al apagar se borra.<p><a href=/>Estado</a> &middot; <a href=/log>Log</a>");
}

static void pagina() {
  if (portal) { portalPagina(); return; }
  char h[24] = "-";
  time_t t = time(nullptr);
  if (t > 1700000000) { struct tm x; localtime_r(&t, &x); strftime(h, sizeof h, "%d/%m/%Y %H:%M:%S", &x); }
  String p = "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'><meta http-equiv=refresh content=5>"
             "<title>SATURNET</title><style>body{font:18px system-ui;background:#0b1030;color:#fff;margin:2em}td{padding:.3em 1em .3em 0}b{color:#ffd23f}</style><h1>SATURNET</h1><table>";
  auto fila = [&](const char* a, const String& b) { p += String("<tr><td>") + a + "<td><b>" + b + "</b>"; };
  fila("Saturn", menuVivo ? "en el menu" : "sin respuesta");
  fila("Hora", h);
  fila("Senal WiFi", String((int)WiFi.RSSI()) + " dBm");
  fila("Tramas del menu, buenas y malas", String((unsigned long)tramasOk) + " / " + String((unsigned long)tramasMal));
  fila("Tramas de los juegos, buenas y malas", String((unsigned long)mTramas) + " / " + String((unsigned long)mMalas));
  fila("Lectura y escritura en la SD", sd == 1 ? "bien" : sd ? "fallo" : "-");
  fila("RAM libre", String((unsigned long)(ESP.getFreeHeap() / 1024)) + " KB");
  web.send(200, "text/html", p + "</table><p><a style=color:#8ab4ff href=/ping>Ver el ping en directo</a><p><a style=color:#8ab4ff href=/discord>Discord</a><p><a style=color:#8ab4ff href=/log>Log / registro</a><p><a style=color:#8ab4ff href=/directa>Llamar a una direccion</a>" + (fija ? " <b>(puesta)</b>" : ""));
}

static void tareaMenu(void*) {
  bool sirviendo = false;
  uint32_t tLog = 0, tMira = 0;
  while (true) {
    portalMira();
    if ((WiFi.status() == WL_CONNECTED || portal) && !sirviendo) {
      web.on("/", pagina); web.on("/ping", paginaPing); web.on("/ping.json", datosPing); web.on("/log", paginaLog); web.on("/log.txt", logTexto); web.on("/directa", paginaDirecta);
#if MENU_TV
      web.on("/discord", paginaDiscord);
#endif
     
      web.on("/ip", []() { web.send(200, "text/plain", WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String("")); });
      web.on("/wifi", HTTP_POST, []() { if (portal) portalGuarda(); else web.send(403, "text/plain", "no"); });
      web.on("/buscar", []() { if (portal) WiFi.scanNetworks(true); web.sendHeader("Location", "/"); web.send(303, "text/plain", ""); });
      web.onNotFound([]() { if (!portal) { web.send(404, "text/plain", "no"); return; } web.sendHeader("Location", "http://192.168.4.1/"); web.send(302, "text/plain", ""); });   // el movil abre la pagina solo
      web.begin(); sirviendo = true;
    }
    static bool dicho = false;
    if (WiFi.status() == WL_CONNECTED && !dicho) {
      dicho = true;
      String ip = WiFi.localIP().toString();
      bool nombre = MDNS.begin("saturnet");
      Log.printf("web: http://%s/   ping: http://%s/ping   log: http://%s/log%s\n", ip.c_str(), ip.c_str(), ip.c_str(), nombre ? "   (o http://saturnet.local/log)" : "");
    }
    if (sirviendo) web.handleClient();
#if MENU_TV
    if (millis() - tMira >= 250) {
      tMira = millis();
      tVigila();
      if (millis() - ultimaOk < 1000 && tramasOk) mira(false);
      else menuVivo = false;
    }
#endif
    if (millis() - tLog >= 5000) {
      tLog = millis();
      Log.printf("[%lu s] tramas bien=%lu mal=%lu | menu=%s | WiFi=%s | SD=%lx | modem=%lu/%lu | cable TH=%lu TR=%lu inicios=%lu | RAM=%lu KB\n", (unsigned long)(millis() / 1000), (unsigned long)tramasOk,
        (unsigned long)tramasMal, menuVivo ? "si" : "no", WiFi.status() == WL_CONNECTED ? "OK" : "no", (unsigned long)sd, (unsigned long)mTramas, (unsigned long)mMalas, (unsigned long)e2CambiosTH, (unsigned long)e2CambiosTR, (unsigned long)e2Inicios, (unsigned long)(ESP.getFreeHeap() / 1024));
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void setup() {
  Serial.setTxBufferSize(1024);
  Serial.begin(115200);
  pinMode(0, INPUT_PULLUP);
  pinMode(P_TH, INPUT); pinMode(P_TR, INPUT);
  pinMode(33, INPUT); pinMode(P_DAT, INPUT); pinMode(P_TRAMA, INPUT);
  pinMode(P_RET, OUTPUT_OPEN_DRAIN); pinMode(P_ACK, OUTPUT_OPEN_DRAIN);
  poner(P_RET, 1); poner(P_ACK, 1);
#if MENU_TV
  oId = (uint8_t)(esp_random() & 0x7F);
#endif
  Preferences p;
  p.begin("saturnet"); red = p.getString("red", ""); clave = p.getString("clave", ""); p.end();
  WiFi.setHostname("saturnet");                        // asi sale en la lista del router
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  if (red.length()) WiFi.begin(red.c_str(), clave.c_str());
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
#if MENU_TV
  prepara();
#endif
  mPrepara();
  xTaskCreatePinnedToCore(tareaMenu, "menu", 10240, nullptr, 1, nullptr, 0);
#if MENU_TV
  dEmpieza();
#endif
  xTaskCreatePinnedToCore(tareaRed, "red", 12288, nullptr, 1, nullptr, 0);
  xTaskCreatePinnedToCore(tareaPing, "ping", 4096, nullptr, 1, nullptr, 0);
  Log.printf(VERSION_SATURNET " lista (motivo del arranque: %d)\n", (int)esp_reset_reason());   // 1 corriente, 9 le ha faltado tension
}

// Este nucleo solo atiende el cable.
void loop() {
  uint32_t t = millis();
  while (millis() - t < 1000) {
#if MENU_TV
    if (!e2Abierto) {
      if (!(leer() & (1UL << P_TRAMA))) { atender(); prepara(); }
      else if (pendiente && !hecha && baja[2] != oId) prepara();
    }
#endif
    int c = nivel(P_TH);                               // primero el reloj: si ha cambiado, el dato ya esta quieto
    e2Mira(c, nivel(P_TR));
  }
}
