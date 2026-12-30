// SATURNET - Copyright (C) 2026 shurBAYO
// SPDX-License-Identifier: GPL-3.0-only
// SATURNET: a que juega la Saturn, en el perfil de Discord de su dueno. Codigo propio.
// Entrar: el metodo de Discord para aparatos sin teclado (un codigo que se escribe en discord.com/activate desde el movil).
// El estado: una "headless session" de Discord. No esta en su documentacion publica: la usan otros aparatos (Switch, SAROO Link)
// y Discord la puede cambiar o cortar. Solo se pide el permiso de presencia. Aqui no hay contrasenas: Discord da una llave,
// se guarda en el ESP32, no sale en el registro y se anula al desvincular.
// Hace falta el numero (publico, no es un secreto) de una aplicacion de discord.com/developers: DISCORD_APP o la pagina /discord.
#include <freertos/semphr.h>
#ifndef DISCORD_APP
#define DISCORD_APP "1587474803470635153"             // la de SATURNET: es publico
#endif
#define D_API "https://discord.com/api/v10"
enum { D_NO, D_PIDIENDO, D_CODIGO, D_SI, D_MAL };      // como el menu: DISCORD_* de link_mail.h
const uint32_t D_RENUEVA = 15 * 60000, D_CAMBIO = 3000, D_JUEGO_MAX = 6 * 3600000;

struct DVista { int estado; String codigo, enlace, cuenta, error; };
static DVista dV = {D_NO};                             // lo que ven la tele y la pagina, con cerrojo
static SemaphoreHandle_t dCerrojo;
static volatile bool dEntrar = false, dSalir = false;
static String dApp, dRefresco, dLlave, dSesion, dAparato, dPuesto;
static uint32_t dLlaveHasta = 0, dCodigoHasta = 0, dCada = 5000, dPuestoEn = 0, dFalloEn = 0;
static bool dFallo = false, dNombre = false; static uint8_t dFallos = 0;

// Lo que hace la Saturn. Lo dice el menu (mira, peticion R_JUEGO); vacio y sin menu: no se sabe, no se ensena nada.
static String jNombre, dAppNueva; static uint32_t jDesde = 0, jMs = 0; static volatile bool jHay = false;   // los textos, con el cerrojo

static DVista dMira() { xSemaphoreTake(dCerrojo, portMAX_DELAY); DVista v = dV; xSemaphoreGive(dCerrojo); return v; }
static void dPon(int estado, const String& error = "", const String& codigo = "", const String& enlace = "") {
  xSemaphoreTake(dCerrojo, portMAX_DELAY);
  dV.estado = estado; dV.error = error; dV.codigo = codigo; dV.enlace = enlace;
  xSemaphoreGive(dCerrojo);
}
static void dCuenta(const String& s) { xSemaphoreTake(dCerrojo, portMAX_DELAY); dV.cuenta = s; xSemaphoreGive(dCerrojo); }

static void dJuego(const String& s) {                 // desde la tarea del menu
  xSemaphoreTake(dCerrojo, portMAX_DELAY);
  jNombre = s; jDesde = time(nullptr) > 1700000000 ? (uint32_t)time(nullptr) : 0; jMs = millis(); jHay = true;
  xSemaphoreGive(dCerrojo);
}

static String dJson(const String& s) {                 // un texto entre comillas
  String o = "\"";
  for (int i = 0; i < (int)s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c >= 32) o += c;
  }
  return o + "\"";
}
static String dUrl(const String& s) {                  // para un formulario
  String o; char t[4];
  for (int i = 0; i < (int)s.length(); i++) {
    char c = s[i];
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.' || c == '~') o += c;
    else { snprintf(t, sizeof t, "%%%02X", (unsigned)(uint8_t)c); o += t; }
  }
  return o;
}
// El valor de una clave: texto o numero. Las respuestas de Discord que se leen aqui son pequenas y planas.
static String dValor(const String& s, const char* clave, int desde = 0) {
  String k = String("\"") + clave + "\"", o;
  int i = desde, n = s.length();
  for (;;) {                                           // la clave, no un valor que se llame igual
    i = s.indexOf(k, i); if (i < 0) return o;
    i += k.length();
    while (i < n && isspace((unsigned char)s[i])) i++;
    if (i < n && s[i] == ':') break;
  }
  for (i++; i < n && isspace((unsigned char)s[i]); i++) {}
  if (i < n && s[i] == '"') {
    for (i++; i < n && s[i] != '"'; i++) {
      if (s[i] != '\\' || i + 1 >= n) { o += s[i]; continue; }
      char c = s[++i];
      if (c == 'n' || c == 'r' || c == 't') { o += c == 'n' ? '\n' : ' '; continue; }
      if (c != 'u' || i + 4 >= n) { o += c; continue; }
      unsigned u = strtoul(s.substring(i + 1, i + 5).c_str(), nullptr, 16); i += 4;
      if (u < 0x80) o += (char)u;
      else if (u < 0x800) { o += (char)(0xC0 | u >> 6); o += (char)(0x80 | (u & 63)); }
      else if (u < 0xD800 || u > 0xDFFF) { o += (char)(0xE0 | u >> 12); o += (char)(0x80 | (u >> 6 & 63)); o += (char)(0x80 | (u & 63)); }
    }
  } else while (i < n && s[i] != ',' && s[i] != '}' && s[i] != ']' && !isspace((unsigned char)s[i])) o += s[i++];
  return o == "null" ? String() : o;
}

static void dCertificados(WiFiClientSecure& c) { c.useBuiltinCACertBundle(); }   // las autoridades de Mozilla

// Una peticion. El numero de la respuesta; 0 o menos: no ha llegado. El certificado se comprueba siempre.
static int dPide(const char* ruta, const char* tipo, const String& cuerpo, String& r, bool conLlave) {
  WiFiClientSecure c; dCertificados(c);
  HTTPClient h; h.setTimeout(10000); h.setReuse(false); h.setUserAgent("SATURNET/0.7.8 (ESP32, shurBAYO)");
  int n = 0; r = "";
  if (h.begin(c, String(D_API) + ruta)) {
    if (conLlave) h.addHeader("Authorization", String("Bearer ") + dLlave);
    if (tipo) h.addHeader("Content-Type", tipo);
    n = tipo ? h.POST(cuerpo) : h.GET();
    if (n > 0) r = h.getString();
    h.end();
  }
  Log.printf("[discord] %s: %d\n", ruta, n);           // nunca el cuerpo: lleva las llaves
  return n;
}
static int dForm(const char* ruta, const String& campos, String& r) { return dPide(ruta, "application/x-www-form-urlencoded", campos + "&client_id=" + dUrl(dApp), r, false); }

static void dGuarda() { Preferences p; p.begin("discord"); p.putString("llave", dRefresco); p.putString("cuenta", dMira().cuenta); p.end(); }
static void dOlvida(const char* por) {
  dRefresco = dLlave = dSesion = dPuesto = ""; dNombre = false;
  dCuenta(""); dGuarda(); dPon(*por ? D_MAL : D_NO, por);
}
static bool dCoge(const String& r) {                   // las llaves de una respuesta. La de renovar cambia cada vez
  String a = dValor(r, "access_token"), b = dValor(r, "refresh_token");
  if (!a.length()) return false;
  dLlave = a; if (b.length()) dRefresco = b;
  int s = dValor(r, "expires_in").toInt();
  dLlaveHasta = millis() + (uint32_t)(s > 86400 ? 86400 : s > 120 ? s - 60 : 60) * 1000;   // como mucho un dia: millis da la vuelta
  dGuarda(); return true;
}
static bool dConLlave() {
  if (dLlave.length() && (int32_t)(millis() - dLlaveHasta) < 0) return true;
  String r; int n = dForm("/oauth2/token", String("grant_type=refresh_token&refresh_token=") + dUrl(dRefresco), r);
  if (n == 200 && dCoge(r)) return true;
  if (n == 400 || n == 401) dOlvida("Discord ya no acepta el permiso. Vuelve a vincular.");
  return false;
}

static void dPideCodigo() {
  dRefresco = dLlave = dSesion = dPuesto = "";
  if (!dApp.length()) { dPon(D_MAL, "Falta el ID de Discord: escanea el QR"); return; }
  if (WiFi.status() != WL_CONNECTED) { dPon(D_MAL, "Sin WiFi"); return; }
  dPon(D_PIDIENDO);
  String r; int n = dForm("/oauth2/device/authorize", "scope=openid%20sdk.social_layer_presence", r);
  dAparato = dValor(r, "device_code");
  if (n != 200 || !dAparato.length()) {
    String e = dValor(r, "error"); if (!e.length()) e = dValor(r, "message");
    dPon(D_MAL, String("Discord no da codigo: ") + (e.length() ? e : String((int)n))); return;
  }
  int cada = dValor(r, "interval").toInt(), dura = dValor(r, "expires_in").toInt();
  dCada = (cada < 5 ? 5 : cada) * 1000; dCodigoHasta = millis() + (dura > 0 ? dura : 300) * 1000;
  dPon(D_CODIGO, "", dValor(r, "user_code"), dValor(r, "verification_uri_complete"));
}
static void dEsperaCodigo() {
  if ((int32_t)(millis() - dCodigoHasta) >= 0) { dPon(D_MAL, "El codigo ha caducado. Pide otro."); return; }
  String r; int n = dForm("/oauth2/token", String("grant_type=urn%3Aietf%3Aparams%3Aoauth%3Agrant-type%3Adevice_code&device_code=") + dUrl(dAparato), r);
  if (n == 200 && dCoge(r)) { dPon(D_SI); Log.println("[discord] vinculado"); return; }
  String e = dValor(r, "error");
  if (e == "slow_down") dCada += 5000;
  else if (e.length() && e != "authorization_pending") dPon(D_MAL, String("Discord dice: ") + e);
}

// La sesion abierta, guardada: al apagar la consola el adaptador se queda sin corriente y no la puede cerrar, y Discord la
// ensena hasta 20 minutos. Al volver a encender se cierra la que quedo.
static String dVieja, dGuardada;
static void dApunta(const String& t) {
  if (t == dGuardada) return;
  Preferences p; p.begin("discord"); if (t.length()) p.putString("sesion", t); else p.remove("sesion"); p.end(); dGuardada = t;
}
static void dQuita() {                                 // el estado, fuera del perfil
  String r;
  if (dSesion.length()) {
    int n = dPide("/users/@me/headless-sessions/delete", "application/json", String("{\"token\":") + dJson(dSesion) + "}", r, true);
    if (n <= 0 || n == 401 || n == 429 || n >= 500) dVieja = dSesion;   // no se ha cerrado: se vuelve a intentar, que si no se queda 20 minutos
  }
  dSesion = ""; dPuesto = ""; dApunta(dVieja);
}
// "Daytona USA (USA) [NetLink]": sin lo que va entre parentesis, que es cosa de la SD
static String dTitulo(const String& s) {
  String o; int dentro = 0;
  for (int i = 0; i < (int)s.length(); i++) {
    char c = s[i];
    if (c == '(' || c == '[') dentro++;
    else if ((c == ')' || c == ']') && dentro) dentro--;
    else if (!dentro) { if (c == '_') c = ' '; if (c != ' ' || (o.length() && o[o.length() - 1] != ' ')) o += c; }
  }
  o.trim(); return o.length() ? o : String("Sega Saturn");
}
static String dActividad() {                           // vacio: nada que ensenar
  String que, nota; uint32_t desde = 0;
  if (menuVivo) return "";                             // en el menu, nada: si se apaga ahi no hay quien lo quite, y Discord lo deja puesto hasta 20 minutos
  if (jHay) { xSemaphoreTake(dCerrojo, portMAX_DELAY); que = jNombre; desde = jDesde; xSemaphoreGive(dCerrojo); que = dTitulo(que); nota = "En una Sega Saturn de verdad"; }
  else return "";
  String s = String("{\"type\":0,\"application_id\":") + dJson(dApp) + ",\"platform\":\"desktop\",\"name\":" + dJson(que) + ",\"details\":" + dJson(nota);
  if (desde) s += String(",\"timestamps\":{\"start\":") + String((unsigned long)desde) + "000}";
  return s + "}";
}
static bool dManda(const String& a) {
  String r;
  for (int v = 0; v < 2; v++) {
    int n = dPide("/users/@me/headless-sessions", "application/json", String("{\"activities\":[") + a + "]" + (dSesion.length() ? String(",\"token\":") + dJson(dSesion) : String()) + "}", r, true);
    if (n == 200) { dSesion = dValor(r, "token"); dApunta(dSesion); dPon(D_SI); return true; }
    if (n == 401) { dLlave = ""; if (!dConLlave()) return false; }
    else if (n > 0 && n < 500 && n != 429 && dSesion.length()) dSesion = "";   // se acabo por su lado: una nueva
    else { if (n > 0) Log.printf("[discord] no vale el estado: %s\n", r.substring(0, 200).c_str()); if (n > 0) dPon(D_SI, String("Discord no acepta el estado: ") + String((int)n)); return false; }
  }
  return false;
}

static void dVuelta() {
  static uint32_t vez = 0;
  if (dAppNueva.length()) { xSemaphoreTake(dCerrojo, portMAX_DELAY); dApp = dAppNueva; dAppNueva = ""; xSemaphoreGive(dCerrojo); }
  if (dSalir) {
    dSalir = dEntrar = false; String r;
    if (dRefresco.length() && WiFi.status() == WL_CONNECTED && dConLlave()) { dQuita(); dForm("/oauth2/token/revoke", String("token=") + dUrl(dRefresco), r); }
    dOlvida(""); return;
  }
  if (dEntrar) { dEntrar = false; dPideCodigo(); vez = millis(); return; }
  int e = dMira().estado;
  if (e == D_CODIGO) { if (millis() - vez >= dCada) { dEsperaCodigo(); vez = millis(); } return; }
  if (e != D_SI || WiFi.status() != WL_CONNECTED) return;
  if (enLlamada) return;                               // en plena llamada, el WiFi y la memoria son para el juego
  if (dFallo && millis() - dFalloEn < (dFallos < 4 ? 5000u : 60000u)) return;
  if (dVieja.length()) {                               // la del encendido anterior
    if (!dConLlave()) { dFallo = true; dFalloEn = millis(); return; }
    String r; int n = dPide("/users/@me/headless-sessions/delete", "application/json", String("{\"token\":") + dJson(dVieja) + "}", r, true);
    static int veces = 0;
    if ((n <= 0 || n == 401 || n == 429 || n >= 500) && ++veces < 6) { if (n == 401) dLlave = ""; dFallo = true; dFalloEn = millis(); if (dFallos < 4) dFallos++; return; }
    veces = 0; dFallos = 0; dVieja = ""; dApunta(dSesion); Log.printf("[discord] cierro la sesion que quedo abierta: %d\n", n);
  }
  if (jHay && millis() - jMs > D_JUEGO_MAX) jHay = false;   // no hay forma de saber que la han apagado: a las 6 horas se quita
  String a = dActividad();
  uint32_t hace = millis() - dPuestoEn;
  if (!a.length()) { if (dSesion.length() && hace >= D_CAMBIO && dConLlave()) { dQuita(); dPuestoEn = millis(); } return; }
  if (a == dPuesto ? hace < D_RENUEVA : dPuesto.length() && hace < D_CAMBIO) return;
  dFallo = !dConLlave();
  if (!dFallo && !dNombre) {
    String r; dNombre = true;
    if (dPide("/oauth2/@me", nullptr, "", r, true) == 200) {
      int u = r.indexOf("\"user\""); String n = u < 0 ? String() : dValor(r, "global_name", u);
      if (u >= 0 && !n.length()) n = dValor(r, "username", u);
      dCuenta(n); dGuarda();
    }
  }
  if (!dFallo && dSesion.length() && a != dPuesto) dQuita();   // otro juego, otra sesion: si no, se queda el tiempo del anterior
  if (!dFallo) dFallo = !dManda(a);
  if (dFallo) { dFalloEn = millis(); if (dFallos < 4) dFallos++; } else { dFallos = 0; dPuesto = a; dPuestoEn = millis(); }
}
static void wVuelta();                                 // juegos.h: la misma tarea hace las dos cosas, de una en una
static void tareaDiscord(void*) { while (true) { vTaskDelay(pdMS_TO_TICKS(200)); wVuelta(); dVuelta(); } }

static void dEmpieza() {
  dCerrojo = xSemaphoreCreateMutex();
  Preferences p; p.begin("discord");
  dRefresco = p.getString("llave", ""); dApp = p.getString("app", DISCORD_APP); if (!dApp.length()) dApp = DISCORD_APP; String c = p.getString("cuenta", ""); p.end();
  p.begin("discord"); dVieja = dGuardada = p.getString("sesion", ""); p.end();
  dCuenta(c); if (dRefresco.length() && dApp.length()) dPon(D_SI);
  xTaskCreatePinnedToCore(tareaDiscord, "discord", 10240, nullptr, 1, nullptr, 0);
}

static String hSin(const String& s) { String o; for (int i = 0; i < (int)s.length(); i++) { char c = s[i]; if (c == '<') o += "&lt;"; else if (c == '&') o += "&amp;"; else if (c == '"') o += "&quot;"; else o += c; } return o; }
static void paginaDiscord() {
  if (web.method() == HTTP_POST) {
    String q = web.arg("que");
    if (q == "app") {
      String n = web.arg("app"), l; for (int i = 0; i < (int)n.length(); i++) if (isdigit((unsigned char)n[i])) l += n[i];
      if (l.length() >= 17 && l.length() <= 20) { xSemaphoreTake(dCerrojo, portMAX_DELAY); dAppNueva = l; xSemaphoreGive(dCerrojo); vTaskDelay(pdMS_TO_TICKS(700)); Preferences p; p.begin("discord"); p.putString("app", l); p.end(); }
    } else if (q == "si") dEntrar = true;
    else if (q == "no") dSalir = true;
    web.sendHeader("Location", "/discord"); web.send(303, "text/plain", ""); return;
  }
  DVista v = dMira();
  String s = "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'><title>SATURNET Discord</title>"
    "<style>body{font:18px system-ui;background:#0b1030;color:#fff;margin:1.5em;max-width:32em}button,input{font:inherit;font-weight:700;padding:.6em 1em;margin:0 .6em .6em 0;border:0;border-radius:.4em}button{background:#ffd23f}b,h2{color:#ffd23f}a{color:#8ab4ff}</style><h1>Discord</h1>";
  if (v.estado == D_PIDIENDO || v.estado == D_CODIGO || dEntrar) s += "<meta http-equiv=refresh content=4>";
  if (v.error.length()) s += "<p>" + hSin(v.error);
  if (v.estado == D_CODIGO) s += "<p>Entra en <a target=_blank href=\"" + hSin(v.enlace.length() ? v.enlace : String("https://discord.com/activate")) + "\">discord.com/activate</a> y escribe:<h2>" + hSin(v.codigo) + "</h2>";
  else if (v.estado == D_SI) s += "<p>Vinculado: <b>" + hSin(v.cuenta.length() ? v.cuenta : String("-")) + "</b><form method=post><button name=que value=no>Desvincular</button></form>";
  else if (dApp.length()) s += "<form method=post><button name=que value=si>Vincular mi cuenta</button></form>";
  s += "<form method=post><p>Numero de la aplicacion (Application ID)<br><input name=app value='" + hSin(dApp) + "'><button name=que value=app>Guardar</button></form><p><a href=/>Estado</a>";
  web.send(200, "text/html", s);
}
