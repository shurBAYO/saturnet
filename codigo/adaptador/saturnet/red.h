// SATURNET - Copyright (C) 2026 shurBAYO
// SPDX-License-Identifier: GPL-3.0-only
// SATURNET: el ping, el emparejamiento y las llamadas directas. Codigo propio.
// Los datos del servidor de emparejamiento no son nuestros y no se publican: van en servidor_privado.h (JUEGO_ID, SERVIDOR_URL,
// SERVIDOR_LLAVE y SERVIDORES_JUEGO). Sin ese archivo se compila sin el, y solo quedan las llamadas directas a una direccion.
#include <WiFiUdp.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

#if __has_include("servidor_privado.h")
#include "servidor_privado.h"
#define EMPAREJAR 1
#else
#define EMPAREJAR 0
#define JUEGO_ID ""
#define SERVIDOR_URL ""
#define SERVIDOR_LLAVE ""
#define SERVIDORES_JUEGO {"-", "", "", 0}              // ninguno: un numero marcado nunca es un guion
#endif
const uint32_t CADA = 3000, ESPERA_MAX = 90000;

struct Ping {                                          // los 20 ultimos: -1, perdido
  int16_t v[20]; int n = 0, i = 0;
  volatile int ultimo = -1, medio = -1, peor = -1, perdidos = 0;   // milisegundos y tanto por ciento
  void borra() { n = i = 0; ultimo = medio = peor = -1; perdidos = 0; }
  void mete(int ms) {
    v[i] = ms; i = (i + 1) % 20; if (n < 20) n++;
    int s = 0, k = 0, p = -1;
    for (int j = 0; j < n; j++) if (v[j] >= 0) { s += v[j]; k++; if (v[j] > p) p = v[j]; }
    ultimo = ms; medio = k ? s / k : -1; peor = p; perdidos = (n - k) * 100 / n;
  }
};
static Ping pInternet, pRival, pServidor;
static const char* volatile fase = "sin llamada";      // lo que ensena la pagina

static WiFiUDP uPing, uJuego;
static IPAddress stunIP; static bool stunListo = false;
static String miIP; static uint16_t miPuerto = 0;      // los de fuera, segun STUN; miIP va con ceros: 012034056078

static String relleno(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
  char t[13]; snprintf(t, sizeof t, "%03u%03u%03u%03u", (unsigned)(a & 255), (unsigned)(b & 255), (unsigned)(c & 255), (unsigned)(d & 255));
  return String(t);
}

// Una pregunta STUN: el tiempo de ida y vuelta en ms, o -1. De paso, nuestra direccion de fuera.
static int stun(WiFiUDP& u, String* ip, uint16_t* puerto) {
  if (!stunListo) { if (!WiFi.hostByName("stun.l.google.com", stunIP)) return -1; stunListo = true; }
  uint8_t q[20] = {0, 1, 0, 0, 0x21, 0x12, 0xA4, 0x42}, r[256];
  for (int i = 8; i < 20; i += 4) { uint32_t x = esp_random(); memcpy(q + i, &x, 4); }
  while (u.parsePacket() > 0) u.read(r, sizeof r);     // restos de antes
  if (!u.beginPacket(stunIP, 19302)) return -1;
  u.write(q, 20);
  uint32_t t = millis();
  if (!u.endPacket()) return -1;
  while (millis() - t < 1000) {
    int n = u.parsePacket();
    if (n <= 0) { vTaskDelay(1); continue; }
    int ms = millis() - t;
    n = u.read(r, sizeof r);
    if (n < 20 || r[0] != 1 || r[1] != 1 || memcmp(r + 4, q + 4, 16)) continue;
    for (int i = 20; i + 4 <= n;) {
      int tipo = r[i] << 8 | r[i + 1], l = r[i + 2] << 8 | r[i + 3];
      if ((tipo == 0x20 || tipo == 1) && l >= 8 && i + 12 <= n && r[i + 5] == 1) {
        uint8_t* p = r + i + 6; bool x = tipo == 0x20;
        if (puerto) *puerto = (p[0] << 8 | p[1]) ^ (x ? 0x2112 : 0);
        if (ip) *ip = relleno(p[2] ^ (x ? 0x21 : 0), p[3] ^ (x ? 0x12 : 0), p[4] ^ (x ? 0xA4 : 0), p[5] ^ (x ? 0x42 : 0));
        if (x) break;
      }
      i += 4 + ((l + 3) & ~3);
    }
    return ms;
  }
  return -1;
}

// Una pregunta al servidor. Aqui se cumple lo de los 3 segundos, se llame desde donde se llame. yaMismo: solo para darse de baja al empezar una partida.
static int servidor(const char* accion, const String& extra, String& cuerpo, bool yaMismo = false) {
  if (!EMPAREJAR) return -1;
  static uint32_t ultima = 0; static bool otra = false;
  while (otra && !yaMismo && millis() - ultima < CADA) vTaskDelay(pdMS_TO_TICKS(20));
  WiFiClientSecure c; c.setInsecure();
  HTTPClient h; h.setTimeout(8000); h.setReuse(false); h.setUserAgent("SATURNET/0.7.8 (ESP32, shurBAYO)");
  int r = -1;
  if (h.begin(c, String(SERVIDOR_URL "?action=") + accion + "&gameID=" JUEGO_ID "&client_ip=" + miIP + extra + "&key=" SERVIDOR_LLAVE)) {
    r = h.GET();
    cuerpo = r > 0 ? h.getString() : String("");
    h.end();
  }
  ultima = millis(); otra = true;
  Log.printf("[servidor] %s: %d %s\n", accion, r, cuerpo.substring(0, 60).c_str());
  return r;
}

// "opponent ip_address": ["012034056078", "20002"]
static bool sacaRival(const String& s, IPAddress& ip, uint16_t& puerto) {
  int i = s.indexOf("opponent ip_address"); if (i < 0) return false;
  i += 19;
  String a[2];
  for (int k = 0; k < 2; k++) {
    while (i < (int)s.length() && !isdigit((unsigned char)s[i])) i++;
    while (i < (int)s.length() && isdigit((unsigned char)s[i])) a[k] += s[i++];
  }
  if (a[0].length() != 12 || !a[1].length()) return false;
  int o[4];
  for (int k = 0; k < 4; k++) { o[k] = atoi(a[0].substring(k * 3, k * 3 + 3).c_str()); if (o[k] > 255) return false; }
  ip = IPAddress(o[0], o[1], o[2], o[3]); puerto = atoi(a[1].c_str());
  return puerto != 0;
}

// Numeros que llevan a un servidor: los bytes pasan tal cual.
struct Servidor { const char* numero; const char* nombre; const char* maquina; uint16_t puerto; };
static const Servidor SERVIDORES[] = {SERVIDORES_JUEGO};
static const Servidor* busca() {
  char n[32]; int k = 0;
  for (const char* p = mNumero; *p && k < 31; p++) if (isdigit((unsigned char)*p)) n[k++] = *p;
  n[k] = 0;
  for (auto& s : SERVIDORES) if (!strcmp(n, s.numero)) return &s;
  return nullptr;
}

static const char* conServidor(const Servidor& s) {
  static WiFiClient c;
  fase = "llamando al servidor";
  Log.printf("[servidor] llamando a %s (%s:%u)\n", s.nombre, s.maquina, s.puerto);
  IPAddress ip; uint32_t tDns = millis();
  if (!WiFi.hostByName(s.maquina, ip)) return "no encuentro el servidor (DNS)";
  tDns = millis() - tDns;                             // aparte, para que no ensucie la medida
  uint32_t tIda = millis();
  if (!c.connect(ip, s.puerto, 8000)) return "el servidor no contesta";
  tIda = millis() - tIda;                             // abrir la conexion TCP es una ida y vuelta: no manda nada de mas al servidor
  c.setNoDelay(true);
  pServidor.mete(tIda);
  Log.printf("[latencia] %s: %lu ms (DNS aparte: %lu ms) | llamadas medidas: %d, media %d, peor %d\n", s.nombre, (unsigned long)tIda, (unsigned long)tDns, pServidor.n, pServidor.medio, pServidor.peor);
  aSaturn.l = aSaturn.e; aServidor.l = aServidor.e; mCuelga = false;
  __sync_synchronize();
  mEnlace = CONECTADO;
  fase = s.nombre;
  Log.printf("[servidor] CONECTADO con %s\n", s.nombre);
  uint32_t baja = 0, sube = 0, tLog = millis(), t0 = tLog;
  uint8_t b[256];
  while (!mCuelga && (c.connected() || c.available())) {
    int n = min(min((int)c.available(), aSaturn.cabe()), (int)sizeof b);
    if (n > 0 && (n = c.read(b, n)) > 0) { for (int i = 0; i < n; i++) aSaturn.mete(b[i]);
      if (baja < 6000) {                               // diagnostico: solo lo que manda el servidor, nunca lo que escribe la Saturn
        static char h[2 * 64 + 1];
        for (int i = 0; i < n; i += 64) {
          int k = min(64, n - i);
          for (int j = 0; j < k; j++) sprintf(h + 2 * j, "%02X", b[i + j]);
          Log.printf("[rx %lu %lu] %s\n", (unsigned long)sube, (unsigned long)(millis() - t0), h);
        }
      }
      baja += n; }
    int k = 0;
    while (k < (int)sizeof b && aServidor.hay()) b[k++] = aServidor.saca();
    if (k) { if ((int)c.write(b, k) != k) break; sube += k; }
    if (millis() - tLog > 5000) { tLog = millis(); Log.printf("[servidor] recibidos %lu, enviados %lu\n", (unsigned long)baja, (unsigned long)sube); }
    if (n <= 0 && !k) vTaskDelay(1);
  }
  bool mia = mCuelga;
  c.stop();
  mEnlace = CORTADO;
  Log.printf("[servidor] fin: recibidos %lu, enviados %lu\n", (unsigned long)baja, (unsigned long)sube);
  return mia ? "la Saturn ha colgado" : "el servidor ha cortado";
}

// 0, 00, 000 o #0xx# esperan; lo demas llama. xx es el juego.
static bool esperoYo() { return !strcmp(mNumero, "0") || !strcmp(mNumero, "00") || !strcmp(mNumero, "000") || (mNumero[0] == '#' && mNumero[1] == '0' && strlen(mNumero) == 5); }
// El juego aguanta unos 45 segundos (medido en emulador) y vuelve a marcar solo una vez. La busqueda sigue por su cuenta; solo la corta marcar lo contrario.
// Tambien se deja de esperar si la Saturn ha vuelto al menu (reset), o si lleva 15 segundos sin mirar el modem: se ha reiniciado, ha salido al menu o esta apagada.
static bool sigue(bool soyYo) { return WiFi.status() == WL_CONNECTED && esperoYo() == soyYo && !menuVivo && (int32_t)(millis() - mVista) < 15000; }

// La partida, con los mensajes de NetBand Tunnel: cada paquete lleva los 5 ultimos trozos, el nuevo delante, y sale dos veces.
//   datos <dataSplit> numero <packetSplit> datos <dataSplit> numero ...
static const char DS[] = "<dataSplit>", PS[] = "<packetSplit>";
static int busca(const uint8_t* b, int n, const char* s, int l) { for (int i = 0; i + l <= n; i++) if (b[i] == s[0] && !memcmp(b + i, s, l)) return i; return -1; }

// aviso: en las llamadas directas, si el juego del otro no ha dicho nada en 2,5 segundos es que nadie le ha avisado de que suena
// (Kronos no lo hace, el tunel de Joe si), y le mandamos lo mismo que manda el tunel de Joe.
static const char AVISO[] = "RING\r\nCONNECT\r\n";
static const char* partida(IPAddress ip, uint16_t puerto, bool aviso = false) {
  static struct { uint8_t b[64]; uint8_t n; uint32_t num; } hist[5];
  static uint8_t p[1024];
  int nh = 0, abierto = 0; uint32_t num = 0, toca = 0, t0 = millis(), tPing = t0 - 1000, oido = t0, tLog = t0, baja = 0, sube = 0, rescates = 0, huecos = 0, envio = 0;
  auto manda = [&](const uint8_t* d, int n) { if (uJuego.beginPacket(ip, puerto)) { uJuego.write(d, n); uJuego.endPacket(); } };
  aSaturn.l = aSaturn.e; aServidor.l = aServidor.e; mCuelga = false; pRival.borra();
  __sync_synchronize();
  mEnlace = CONECTADO; fase = "en partida";
  Log.println("[partida] CONECTADO con el rival");
  manda((const uint8_t*)"OPEN_SHIRO", 10);
  const char* fin = "la Saturn ha colgado";
  while (!mCuelga) {
    if (menuVivo) { fin = "la Saturn ha vuelto al menu"; break; }
    uint32_t t = millis(); bool algo = false;
    if (t - oido > 10000) { fin = "el rival ha dejado de contestar"; break; }
    if (t - tPing >= 1000) { if (abierto) pRival.mete(-1); manda((const uint8_t*)"PING_SHIRO", 10); envio = tPing = t; abierto = 1; }
    int k = 0;
    if (baja) aviso = false;
    bool avisa = aviso && t - t0 > 2500;
    if (avisa || aServidor.hay()) {
      for (int i = 4; i > 0; i--) hist[i] = hist[i - 1];
      if (avisa) { aviso = false; k = sizeof AVISO - 1; memcpy(hist[0].b, AVISO, k); Log.println("[partida] el juego del rival no sabe que le llaman: se lo digo"); }
      else while (k < 64 && aServidor.hay()) hist[0].b[k++] = aServidor.saca();
      hist[0].n = k; hist[0].num = num++; if (nh < 5) nh++;
      int n = 0;
      for (int i = 0; i < nh; i++) {
        if (i) { memcpy(p + n, PS, 13); n += 13; }
        memcpy(p + n, hist[i].b, hist[i].n); n += hist[i].n;
        n += snprintf((char*)p + n, 24, "%s%lu", DS, (unsigned long)hist[i].num);
      }
      manda(p, n); manda(p, n); sube += k; algo = true;
    }
    int n = uJuego.parsePacket();
    if (n > 0) {
      n = uJuego.read(p, sizeof p - 1); algo = true; if (n < 0) n = 0; p[n] = 0;
      if (n) oido = t;
      if (n == 10 && !memcmp(p, "PING_SHIRO", 10)) manda((const uint8_t*)"PONG_SHIRO", 10);
      else if (n == 10 && !memcmp(p, "PONG_SHIRO", 10)) { if (abierto) { pRival.mete(millis() - envio); abierto = 0; } }
      else if (n == 10 && !memcmp(p, "OPEN_SHIRO", 10)) {}
      else {
        struct { int i, n; uint32_t num; } tr[8]; int nt = 0;
        for (int i = 0; i < n && nt < 8;) {
          int f = busca(p + i, n - i, PS, 13); if (f < 0) f = n - i;
          int d = busca(p + i, f, DS, 11);
          if (d >= 0) { char v[12] = {0}; int l = min(f - d - 11, 11); if (l > 0) { memcpy(v, p + i + d + 11, l); tr[nt].i = i; tr[nt].n = d; tr[nt++].num = strtoul(v, nullptr, 10); } }
          i += f + 13;
        }
        if (nt && tr[0].num + 1 > toca) {                  // del mas viejo que falte al mas nuevo
          if (tr[nt - 1].num > toca) huecos++;
          for (int i = nt - 1; i >= 0; i--) if (tr[i].num >= toca) {
            if (i) rescates++;
            for (int j = 0; j < tr[i].n && aSaturn.cabe(); j++) aSaturn.mete(p[tr[i].i + j]);
            baja += tr[i].n; toca = tr[i].num + 1;
          }
        }
      }
    }
    if (t - tLog > 5000) {
      tLog = t;
      Log.printf("[partida] ping %d ms (medio %d, peor %d, perdidos %d %%) | recibidos %lu, enviados %lu | rescatados %lu, huecos %lu\n", pRival.ultimo, pRival.medio, pRival.peor, pRival.perdidos,
        (unsigned long)baja, (unsigned long)sube, (unsigned long)rescates, (unsigned long)huecos);
    }
    if (!algo) vTaskDelay(1);
  }
  mEnlace = CORTADO;
  Log.printf("[partida] fin: recibidos %lu, enviados %lu, rescatados %lu, huecos %lu\n", (unsigned long)baja, (unsigned long)sube, (unsigned long)rescates, (unsigned long)huecos);
  return fin;
}

// #192168001050#: llamar a una direccion, sin pasar por el servidor. El tunel del otro escucha en TCP 65432 y juega por UDP 20001.
static bool directa(IPAddress& ip) {
  char d[13]; int k = 0;
  for (const char* c = mNumero; *c; c++) if (isdigit((unsigned char)*c)) { if (k == 12) return false; d[k++] = *c; }
  if (k != 12 || mNumero[0] != '#') return false;
  int o[4]; for (int i = 0; i < 4; i++) { o[i] = (d[i * 3] - 48) * 100 + (d[i * 3 + 1] - 48) * 10 + d[i * 3 + 2] - 48; if (o[i] > 255) return false; }
  ip = IPAddress(o[0], o[1], o[2], o[3]); return true;
}
static const char* llamaDirecta(IPAddress ip) {
  fase = "llamando a una direccion";
  WiFiClient c; uint8_t r[8]; int n = 0;
  if (!c.connect(ip, 65432, 5000)) return "en esa direccion no contesta nadie";
  c.write((const uint8_t*)"readyip", 7);
  for (uint32_t t = millis(); n < 5 && millis() - t < 3000;) { if (c.available()) n += c.read(r + n, 5 - n); else vTaskDelay(5); }
  c.stop();
  if (n < 5 || memcmp(r, "g2gip", 5)) return "el tunel del otro no contesta bien";
  return partida(ip, 20001, true);
}

// Direccion a la que van todas las llamadas, para los juegos que no dejan marcarla. Se pone en la pagina web y se borra al apagar.
static IPAddress fijaIP; static volatile bool fija = false;

// Mientras se espera, tambien se admite que llamen directamente a esta direccion, como en el tunel de Joe: "readyip", "g2gip".
static WiFiServer puerta(65432);
static bool llaman(IPAddress& ip) {
  WiFiClient c = puerta.accept(); if (!c) return false;
  char r[8] = {0}; int n = 0;
  for (uint32_t t = millis(); n < 7 && millis() - t < 1000;) { if (c.available()) n += c.read((uint8_t*)r + n, 7 - n); else vTaskDelay(5); }
  bool bien = n == 7 && !memcmp(r, "readyip", 7);
  if (bien) { ip = c.remoteIP(); c.write((const uint8_t*)"g2gip", 5); Log.printf("[directa] llaman desde %s\n", ip.toString().c_str()); vTaskDelay(20); }
  c.stop();
  return bien;
}

static volatile bool enLlamada = false;
static const char* llamada() {
  if (const Servidor* s = busca()) return conServidor(*s);
  bool soyYo = esperoYo();
  uJuego.stop(); uJuego.begin(soyYo ? 20001 : 20002);
  IPAddress d; if (directa(d)) return llamaDirecta(d);
  if (fija && !soyYo) { Log.printf("[directa] llamo a %s\n", fijaIP.toString().c_str()); return llamaDirecta(fijaIP); }
  if (!EMPAREJAR && !soyYo) return "esta version solo llama a direcciones: ponla en /directa";
  fase = "preguntando mi direccion";
  uint16_t p = 0; String ip, r;
  if (stun(uJuego, &ip, &p) < 0 && stun(uJuego, &ip, &p) < 0) return "sin respuesta de internet";
  if (ip.length() != 12) return "no se mi direccion de fuera";
  miIP = ip; miPuerto = p;
  IPAddress rival; uint16_t rPuerto;
  String extra = String("&port=") + String((int)miPuerto);
  if (!soyYo) {
    fase = "buscando a alguien que este esperando";
    if (servidor("match", extra, r) != 200) return "el servidor no contesta bien";
    if (!sacaRival(r, rival, rPuerto)) return "no hay nadie esperando";
    return partida(rival, rPuerto);
  }
  if (EMPAREJAR && servidor("wait", extra, r) != 200) return "el servidor no contesta bien";
  fase = EMPAREJAR ? "apuntado en el servidor, esperando rival" : "esperando una llamada directa";
  Log.println(EMPAREJAR ? "[servidor] APUNTADO. Esperando rival..." : "[directa] esperando a que llamen...");
  uint32_t t0 = millis(), tStun = t0;
  bool hay = false, directo = false;
  puerta.begin();
  while (sigue(soyYo) && millis() - t0 < ESPERA_MAX) {
    for (uint32_t t = millis(); !directo && millis() - t < CADA;) { directo = llaman(rival); vTaskDelay(pdMS_TO_TICKS(20)); }
    if (directo) break;
    if (servidor("status", "", r) == 200 && sacaRival(r, rival, rPuerto)) { hay = true; break; }
    if (millis() - tStun > 5000) { tStun = millis(); stun(uJuego, nullptr, nullptr); }   // que el router no cierre el puerto
  }
  puerta.end();
  if (directo) { servidor("timeout", "", r, true); return partida(rival, 20002); }
  if (hay) return partida(rival, rPuerto);
  servidor("timeout", "", r);                          // darse de baja siempre
  return "no ha venido nadie";
}

static void tareaRed(void*) {
  uint32_t hecha = 0;
  while (true) {
    vTaskDelay(pdMS_TO_TICKS(20));
    if (mLlamada != hecha) {
      hecha = mLlamada;
      bool yo = esperoYo();
      enLlamada = true;
      const char* fin = WiFi.status() == WL_CONNECTED ? llamada() : "sin WiFi";
      enLlamada = false;
      uJuego.stop();
      fase = fin;
      mCorta = true;
      Log.printf("[llamada] termina: %s\n", fin);
      if (esperoYo() == yo) hecha = mLlamada;          // lo que el juego haya vuelto a marcar era la misma llamada
    }
  }
}

// Aparte, para que se vea siempre, tambien durante una llamada
static void tareaPing(void*) {
  uint32_t tPing = 0, tLog = millis();
  bool abierto = false;
  while (true) {
    vTaskDelay(pdMS_TO_TICKS(50));
    if (WiFi.status() != WL_CONNECTED) { abierto = false; pInternet.borra(); continue; }
    if (!abierto) { uPing.stop(); abierto = uPing.begin(20003); continue; }
    if (millis() - tPing > 2000) { tPing = millis(); pInternet.mete(stun(uPing, nullptr, nullptr)); }
    if (millis() - tLog > 10000) {
      tLog = millis();
      Log.printf("[ping] internet: %d ms (medio %d, peor %d, perdidos %d %%)\n", pInternet.ultimo, pInternet.medio, pInternet.peor, pInternet.perdidos);
    }
  }
}
