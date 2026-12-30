// SATURNET - Copyright (C) 2026 shurBAYO
// SPDX-License-Identifier: GPL-3.0-only
// SATURNET: elegir el WiFi desde el movil. Si no hay red guardada (o la guardada no aparece en un rato) el aparato crea la suya.
#include <DNSServer.h>
#define PORTAL_RED "SATURNET"
#define PORTAL_CLAVE "saturnet"
static DNSServer dns;
static volatile bool portal = false;
static String portalAviso;
static uint32_t portalFin = 0;                         // cuando apagar la red propia, ya conectados

static String limpio(const String& s) {                // un nombre de red puede traer cualquier cosa
  String o;
  for (int i = 0; i < (int)s.length(); i++) {
    char c = s[i];
    if (c == '&') o += "&amp;"; else if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;"; else if (c == '"') o += "&quot;"; else if (c == '\'') o += "&#39;"; else o += c;
  }
  return o;
}

static void portalPagina() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED) WiFi.scanNetworks(true);
  String p = "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'><title>SATURNET</title>"
    "<style>body{font:18px system-ui;background:#0b1030;color:#fff;margin:1.5em;max-width:26em}input,select,button{font:inherit;width:100%;box-sizing:border-box;padding:.6em;margin:.3em 0 1em;border-radius:.4em;border:0}button{background:#ffd23f;font-weight:700}a{color:#8ab4ff}.e{color:#ff9d8a}</style><h1>SATURNET</h1>";
  if (WiFi.status() == WL_CONNECTED) { String ip = WiFi.localIP().toString(); p += "<p>OK! Log: http://" + ip + "/log"; }
  if (portalAviso.length()) p += "<p class=e>" + portalAviso;
  p += "<form method=post action=/wifi><label>WiFi<select name=red><option value=''>-- elige / choose --</option>";
  for (int i = 0; i < n; i++) if (WiFi.SSID(i).length()) { String s = limpio(WiFi.SSID(i)); p += "<option value=\"" + s + "\">" + s + "</option>"; }
  p += "</select></label><label>u otra / or type it<input name=otra maxlength=32 autocapitalize=off></label>"
       "<label>Clave / password<input name=clave type=password maxlength=63></label><button>Conectar / Connect</button></form>";
  p += n < 0 ? "<p>Buscando redes / scanning...<script>setTimeout(()=>location.reload(),3000)</script>" : "<p><a href=/buscar>Buscar otra vez / scan again</a>";
  p += "<p>Solo redes de 2,4 GHz / 2.4 GHz networks only";
  web.send(200, "text/html", p);
}

static bool portalPrueba(const String& r, const String& c) {
  WiFi.disconnect(); vTaskDelay(pdMS_TO_TICKS(100));
  WiFi.begin(r.c_str(), c.c_str());
  for (uint32_t t = millis(); millis() - t < 20000;) { if (WiFi.status() == WL_CONNECTED) return true; vTaskDelay(pdMS_TO_TICKS(100)); }
  WiFi.disconnect();
  return false;
}

static void portalGuarda() {
  String r = web.arg("otra"), c = web.arg("clave");
  if (!r.length()) r = web.arg("red");
  if (!r.length() || r.length() > 32 || c.length() > 63) { portalAviso = "Falta la red / choose a network"; web.sendHeader("Location", "/"); web.send(303, "text/plain", ""); return; }
  web.send(200, "text/html", "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'><body style='font:18px system-ui;background:#0b1030;color:#fff;margin:1.5em'><h1>SATURNET</h1>"
    "<p>Probando... si la red SATURNET desaparece del movil, ya esta conectado.<p>Trying... if the SATURNET network disappears from your phone, it worked.<h2 id=i></h2><script>async function t(){try{let d=await(await fetch('/ip')).text();if(d){document.getElementById('i').innerHTML='OK! '+d+'<p>Log: http://'+d+'/log<br>http://saturnet.local/log';return}}catch(e){}if(++n>14)location='/';else setTimeout(t,2000)}var n=0;setTimeout(t,3000)</script>");
  vTaskDelay(pdMS_TO_TICKS(500));                      // que la pagina llegue antes de que la radio cambie de canal
  Log.println("[portal] probando la red elegida");
  if (portalPrueba(r, c)) {
    red = r; clave = c;
    Preferences p; p.begin("saturnet"); p.putString("red", red); p.putString("clave", clave); p.end();
    portalAviso = ""; portalFin = millis() + 30000;   // da tiempo a leer la direccion en el movil
    Log.println("[portal] conectado y guardado");
  } else { portalAviso = "No conecta: revisa la clave / could not connect: check the password"; Log.println("[portal] no conecta"); }
}

static void portalAbre() {
  portal = true; portalFin = 0;
  WiFi.setAutoReconnect(false); WiFi.disconnect();     // buscando la red vieja, la propia se cortaria
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(PORTAL_RED, PORTAL_CLAVE);
  dns.start(53, "*", WiFi.softAPIP());
  WiFi.scanNetworks(true);
  Log.println("[portal] sin WiFi: conecta el movil a la red " PORTAL_RED " (clave " PORTAL_CLAVE ") y abre http://192.168.4.1/");
}
static void portalCierra() {
  dns.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA); WiFi.setAutoReconnect(true); WiFi.scanDelete();
  portal = false;
  Log.println("[portal] cerrado");
}

// Desde la tarea del menu, muy a menudo
static void portalMira() {
  static uint32_t sin = 0, reintento = 0, pulsado = 0; static bool espera1 = true;
  uint32_t t = millis();
  if (digitalRead(0)) pulsado = 0;                     // boton BOOT 4 segundos: abrir la red propia, sin borrar la guardada
  else if (!pulsado) pulsado = t ? t : 1;
  else if (!portal && t - pulsado > 4000) { pulsado = t; reintento = t; portalAbre(); return; }
  bool con = WiFi.status() == WL_CONNECTED;
  if (portal) {
    dns.processNextRequest();
    if (con && !portalFin) portalFin = t + 3000;
    if (portalFin && (int32_t)(t - portalFin) > 0) { portalFin = 0; if (con) portalCierra(); }
    else if (!con && red.length() && !WiFi.softAPgetStationNum() && t - reintento > 60000) { reintento = t; WiFi.begin(red.c_str(), clave.c_str()); }   // nadie configurando: por si ha vuelto la red
    return;
  }
  if (con) { sin = 0; espera1 = false; return; }
  if (!sin) sin = t ? t : 1;
  if (!menuVivo && (!red.length() || t - sin > (espera1 ? 45000UL : 180000UL))) { sin = 0; reintento = t; portalAbre(); }
}
