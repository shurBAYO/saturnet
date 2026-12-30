// SATURNET - Copyright (C) 2026 shurBAYO
// SPDX-License-Identifier: GPL-3.0-only
// Lo que el menu pregunta de cada juego y no esta en la SD: que es (el resumen de Wikipedia) y cuanto se ha jugado.
#pragma once

// ---------------------------------------------------------------- tiempo jugado
// Desde que la Saturn avisa de que lanza un juego hasta que vuelve el menu. Se apunta cada 5 minutos, porque al apagar la
// consola el adaptador se queda sin corriente: se pierden 5 minutos como mucho.
struct Jugado { uint32_t segundos, ultima; };
static bool tQuieto = false; static char tClave[12] = ""; static uint32_t tDesde = 0;   // el juego en marcha
#define T_APUNTA (5 * 60 * 1000UL)

static void tNombre(const char* juego, char* k) {      // la clave de la memoria admite 15 letras: un resumen del nombre
  uint32_t h = 2166136261u;
  for (; *juego; juego++) h = (h ^ (uint8_t)*juego) * 16777619u;
  snprintf(k, 12, "j%08lx", (unsigned long)h);
}
static Jugado tLee(const char* k) {
  Jugado j = {0, 0}; Preferences p;
  if (p.begin("jugado", true)) { if (p.getBytesLength(k) == sizeof j) p.getBytes(k, &j, sizeof j); p.end(); }
  return j;
}
static void tSuma(uint32_t s, bool empieza) {
  Jugado j = tLee(tClave); Preferences p; time_t t = time(nullptr);
  j.segundos += s; if (empieza && t > 1700000000) j.ultima = t;
  if (p.begin("jugado", false)) { if (!p.putBytes(tClave, &j, sizeof j)) Log.println("[juegos] no cabe mas tiempo jugado"); p.end(); }
}
static void tEmpieza(const char* juego) {
  tClave[0] = 0; if (!*juego) return;                  // un disco: no sabemos cual
  tNombre(juego, tClave); tDesde = millis(); tSuma(0, true);
}
static void tVuelta(bool acaba) {                      // desde la tarea del menu
  if (!tClave[0]) return;
  uint32_t v = millis() - tDesde;
  if (acaba && tQuieto) v = 0;                         // apagada: ya se apunto hasta donde llego
  if (acaba || v >= T_APUNTA) { tSuma(v / 1000, false); tDesde += v / 1000 * 1000; }
  if (acaba) tClave[0] = 0;
}
// En un juego la Saturn pregunta por los mandos en cada imagen, y eso mueve TH (visto en consola: 60 veces por segundo).
// Tres minutos quieto despues de haberse movido: esta apagada. Se deja de contar y de salir en Discord, y si vuelve a
// moverse se sigue. Un juego que nunca pregunte por el puerto 2 no se da por apagado.
static void tVigila() {                                // desde la tarea del menu, tambien con el juego en marcha
  static uint32_t antes = 0, base = 0, movido = 0; static bool parado = false, habia = false; static char de[12] = "";
  if (strcmp(de, tClave)) { strlcpy(de, tClave, sizeof de); base = e2CambiosTH; movido = millis(); parado = tQuieto = false; }
  uint32_t n = e2CambiosTH;
  if (n != antes) {
    antes = n; movido = millis();
    if (parado) { parado = tQuieto = false; tDesde = millis(); jHay = habia; Log.println("[juegos] la consola sigue"); }
  }
  if (!tClave[0] || menuVivo) return;
  if (!parado && n - base > 600 && millis() - movido > 180000) {
    uint32_t v = movido - tDesde; if (movido > tDesde) tSuma(v / 1000, false);
    parado = tQuieto = true; habia = jHay; jHay = false; Log.println("[juegos] consola apagada");
  }
  if (!parado) tVuelta(false);
}
static String tCuando(uint32_t t) {
  if (!t) return "";
  time_t x = t; struct tm h; localtime_r(&x, &h); char b[16]; strftime(b, sizeof b, idioma == 1 ? "%m/%d/%Y" : "%d/%m/%Y", &h); return b;
}

// ---------------------------------------------------------------- Wikipedia
// La pide la tarea de Discord, la que tiene sitio para una conexion segura; la del menu sigue atendiendo a la Saturn.
enum { W_BUSCANDO, W_ESTA, W_NADA, W_SIN_RED };        // about_state del menu
#define W_TEXTO 3800
static char wJuego[64]; static uint32_t wIdioma, wIndice; static volatile int wFase = 0;   // 1 pedida, 2 lista
static int wEstado; static String wTitulo, wTexto;

static bool wLetra(char c) { return isalnum((unsigned char)c) || (c & 0x80); }
// Las palabras de un nombre, en minusculas y entre espacios, sin lo que va entre parentesis ni lo que solo dice que edicion
// es: "Daytona USA C.C.E. Net Link Edition (USA)" -> " daytona usa "
static String wPalabras(const String& s) {
  static const char* const sobra = " the of no de edition netlink net link segaNet seganet for version plus saturnet xband disc disk cd es en v ";
  String o = " ", p; int d = 0;
  for (int i = 0; i <= (int)s.length(); i++) {
    char c = i < (int)s.length() ? s[i] : ' ';
    if (c == '(' || c == '[') d++;
    if (!d && c == '\'') continue;
    if (!d && wLetra(c)) { p += (char)tolower((unsigned char)c); continue; }
    if ((c == ')' || c == ']') && d) d--;
    if (p.length() && (p.length() > 1 || isdigit((unsigned char)p[0])) && String(sobra).indexOf(String(" ") + p + " ") < 0) o += p + " ";
    p = "";
  }
  return o;
}
// Es ese juego: dos de cada tres palabras suyas estan en el titulo, y el titulo no lleva un numero que el juego no lleva
// ("Sega Rally 2006" no es Sega Rally Championship). La busqueda siempre trae algo, venga o no a cuento.
static bool wVale(const String& jp, const String& titulo) {
  String t = wPalabras(titulo); int van = 0, estan = 0;
  for (int i = 1; i < (int)jp.length();) { int f = jp.indexOf(" ", i); van++; if (t.indexOf(jp.substring(i - 1, f + 1)) >= 0) estan++; i = f + 1; }
  for (int i = 1; i < (int)t.length();) {
    int f = t.indexOf(" ", i); bool n = true;
    for (int k = i; k < f; k++) n &= isdigit((unsigned char)t[k]) != 0;
    if (n && jp.indexOf(t.substring(i - 1, f + 1)) < 0) return false;
    i = f + 1;
  }
  if (van && estan * 3 >= van * 2) return true;
  int a = jp.indexOf(" ", 1), b = a < 0 ? -1 : jp.indexOf(" ", a + 1);   // "Warcraft II - The Dark Saga" es de Warcraft II
  return b > 0 && t.startsWith(jp.substring(0, b + 1));
}
static const char* wLengua(uint32_t l) {               // lang_id del SAROO
  static const char* const q[] = {"zh", "en", "pt", "ja", "fr", "ru", "zh", "de", "es", "it", "pl", "sv", "el", "ro"};
  return l < sizeof q / sizeof *q ? q[l] : "en";
}
// Que hable de un juego: "Batman Forever" a secas es una pelicula.
static bool wJuega(const char* l, const String& x) {
  return !strcmp(l, "es") ? x.indexOf("juego") >= 0 : !strcmp(l, "en") ? x.indexOf("game") >= 0 : !strcmp(l, "pt") ? x.indexOf("jogo") >= 0 : true;
}
static int wPide(const char* l, const String& jp, const String& que) {
  WiFiClientSecure c; dCertificados(c);
  HTTPClient h; h.setTimeout(8000); h.setReuse(false); h.setUserAgent("SATURNET/0.7.8 (ESP32, shurBAYO)");
  String r; int n = 0;
  if (h.begin(c, String("https://") + l + ".wikipedia.org/w/api.php?action=query&format=json&formatversion=2&prop=extracts&exintro=1&explaintext=1&exchars=1200&redirects=1&" + que)) {
    n = h.GET(); if (n == 200 && h.getSize() < 30000) r = h.getString(); h.end();
  }
  bool mal = n != 200 || r.indexOf("\"error\"") >= 0;  // "too busy" viene con un 200
  Log.printf("[juegos] wikipedia %s: %d%s\n", l, n, mal ? ", no contesta" : "");
  if (mal) return W_SIN_RED;
  String t = dValor(r, "title"), x = dValor(r, "extract"); x.trim();
  if (!x.length() || !wVale(jp, t) || !wJuega(l, x)) return W_NADA;
  if ((int)x.length() > W_TEXTO) { int k = W_TEXTO; while (k && (x[k] & 0xC0) == 0x80) k--; x = x.substring(0, k); }
  wTitulo = t; wTexto = x; return W_ESTA;
}
static void wVuelta() {                                // desde la tarea de Discord
  if (wFase != 1) return;
  String jp = wPalabras(wJuego), j = jp; j.trim();
  const char* l = wLengua(wIdioma); uint32_t t0 = millis();
  wTitulo = wTexto = ""; wEstado = W_NADA;
  if (WiFi.status() != WL_CONNECTED || enLlamada) wEstado = W_SIN_RED;
  else if (j.length()) {
    // El nombre tal cual, sin buscar, y luego la busqueda (Wikipedia pone limite a las busquedas). En su idioma y en ingles.
    String nombre = wJuego; int q = nombre.indexOf("("); if (q > 0) nombre = nombre.substring(0, q); nombre.trim();
    int red = 0;                                       // con dos sin respuesta se deja: insistir es lo que hace que corten
    for (int v = 0; v < 4 && red < 2 && wEstado != W_ESTA && millis() - t0 < 16000; v++) {
      const char* k = v < 2 ? l : "en";
      if (v >= 2 && !strcmp(l, "en")) break;
      wEstado = wPide(k, jp, v & 1 ? String("generator=search&gsrlimit=1&gsrsearch=") + dUrl(j + (!strcmp(k, "es") ? " videojuego" : " video game")) : String("titles=") + dUrl(nombre));
      if (wEstado == W_SIN_RED) red++;
    }
    if (wEstado == W_NADA && red) wEstado = W_SIN_RED; // alguna no contesto: no se puede decir que no este
  }
  __sync_synchronize(); wFase = 2;
}
