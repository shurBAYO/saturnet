// SATURNET - Copyright (C) 2026 shurBAYO
// SPDX-License-Identifier: MIT  (texto / text: LICENSE-MIT)
// Ver saturnet_vs.h. Sin memoria dinamica. De la libreria de C solo pide memset.
#include "saturnet_vs.h"

#define N 64                                      // mandos guardados; potencia de 2
#define CORTE 600                                 // 10 segundos sin nada del rival
enum { P = 16, HOLA = 0x48, MANDO = 0x4D };       // cada paquete llena un trozo del cable

static int est, soy, D, id, paso, reloj, sal_n, sal_i, cola_n, perdidas;
static const char *num;
static char sal[40], cola[8];
static u32 sem;
static u16 mio_[N], suyo_[N];
static int f, hechos, vistos, enviados, confirmados, parado, sordo;   // f: el fotograma que toca
static u32 sumas[4]; static int sumas_f[4], ultima, separados;

static void pon(const char *a, const char *b)     // una orden al modem: a, b y un retorno
{
	sal_n = sal_i = cola_n = reloj = 0;
	while (*a) sal[sal_n++] = *a++;
	while (*b && sal_n < 38) sal[sal_n++] = *b++;
	sal[sal_n++] = '\r';
}

static int dice(const char *s)                    // lo ultimo que ha llegado acaba asi
{
	int n = 0;
	while (s[n]) n++;
	if (n > cola_n) return 0;
	for (int i = 0; i < n; i++) if (cola[(cola_n - n + i) & 7] != s[i]) return 0;
	return 1;
}

static u8 cuenta(const u8 *p)                     // CRC8 de los 15 primeros
{
	u32 c = 0x5A;
	for (int i = 0; i < P - 1; i++) {
		c ^= p[i];
		for (int k = 8; k; k--) c = c & 0x80 ? (c << 1 ^ 7) & 255 : c << 1;
	}
	return c;
}

void vs_empieza(int llamo, const char *numero, int retraso, int juego, u32 semilla)
{
	soy = llamo; num = llamo ? numero : "000"; D = retraso < 1 ? 1 : retraso > 12 ? 12 : retraso; id = juego & 255; sem = semilla;
	est = VS_BUSCANDO; paso = reloj = sal_n = sal_i = cola_n = 0;
	sn_empieza();
}

static void arranca(void)
{
	for (int i = 0; i < N; i++) mio_[i] = suyo_[i] = 0;
	f = parado = sordo = ultima = separados = perdidas = 0;
	hechos = vistos = enviados = confirmados = D;   // los D primeros van con el mando suelto, y los dos lo saben
	for (int i = 0; i < 4; i++) sumas_f[i] = -1;
	est = VS_JUGANDO;
}

static void hola(void)
{
	u8 p[P] = {0xA5, HOLA, id, D, sem >> 24, sem >> 16, sem >> 8, sem, soy};
	if (!sn_libre()) return;
	p[P - 1] = cuenta(p);
	sn_manda(p, P);
}

static void recibe(const u8 *p)
{
	sordo = 0;
	if (p[1] == HOLA) {
		if (est != VS_SALUDANDO || p[8] == soy) return;
		if (p[2] != id) { est = VS_NADIE; return; }   // otro juego u otra version
		u32 s = (u32)p[4] << 24 | p[5] << 16 | p[6] << 8 | p[7];
		if (!soy) sem = s, D = p[3], paso = 9;        // lo que diga el que llama; y se le repite hasta que empiece
		else if (s == sem && p[3] == D) arranca();
		return;
	}
	if (p[1] != MANDO) return;
	if (est == VS_SALUDANDO && !soy && paso == 9) arranca();
	if (est != VS_JUGANDO) return;
	int n = p[4] & 7, i = vistos + (signed char)(p[2] - (u8)vistos), c = confirmados + (signed char)(p[3] - (u8)confirmados);
	if (n > 4) return;
	for (int k = 0; k < n; k++, i++) if (i == vistos && vistos - f < N - 1) suyo_[vistos++ & (N - 1)] = p[5 + 2 * k] << 8 | p[6 + 2 * k];
	if (c > confirmados && c <= hechos) confirmados = c, parado = 0;
	int q = p[4] >> 4;                              // la suma de un fotograma multiplo de 32, y cual (1 a 15; 0, ninguna)
	if (q) for (int k = 0; k < 4; k++)
		if (sumas_f[k] >= 0 && sumas_f[k] / 32 % 15 + 1 == q && f - sumas_f[k] < 200 && (sumas[k] & 0xffff) != (u32)(p[13] << 8 | p[14])) separados = 1;
}

static void lee(void)                             // junta los paquetes; lo que no lo sea se salta
{
	static u8 b[P]; static int n;
	int c;
	if (est < VS_SALUDANDO) n = 0;
	while ((c = sn_lee()) >= 0) {
		if (est < VS_SALUDANDO) {
			cola[cola_n++ & 7] = c;
			if (cola_n > 1000) cola_n -= 800;
			if (est >= VS_LLAMANDO && dice("CONNECT")) { est = VS_SALUDANDO; reloj = sordo = 0; continue; }
			if (est >= VS_LLAMANDO && dice("CARRIER")) { est = VS_NADIE; return; }
			if (est == VS_ESPERANDO && dice("RING")) pon("ATA", "");
			if (est == VS_PREPARANDO && dice("OK")) {
				if (!paso++) pon("ATE0", "");
				else pon("ATDT", num), est = soy ? VS_LLAMANDO : VS_ESPERANDO;
			}
			continue;
		}
		b[n++] = c;
		while (n) {
			if (b[0] == 0xA5 && n < P) break;
			if (b[0] == 0xA5 && cuenta(b) == b[P - 1]) { n = 0; recibe(b); break; }
			for (n--, c = 0; c < n; c++) b[c] = b[c + 1];   // no empezaba aqui
		}
	}
}

int vs_vuelta(void)
{
	if (est >= VS_JUGANDO) return est;
	sn_visita();
	if (est == VS_BUSCANDO) {
		if (sn_listo()) est = VS_PREPARANDO, pon("AT", "");
		return est;
	}
	lee();
	reloj++;
	if (est == VS_SALUDANDO) {
		if ((reloj > 30 && !sn_hay_llamada()) || ++sordo > CORTE) est = VS_CORTADO;
		else if (soy || paso == 9) hola();
	} else if (est < VS_SALUDANDO) {
		if (sal_i < sal_n && sn_libre()) {
			int n = sal_n - sal_i > 16 ? 16 : sal_n - sal_i;
			sn_manda((u8 *)sal + sal_i, n);
			sal_i += n;
		}
		if (est == VS_PREPARANDO && reloj > 180) paso = 0, pon("AT", "");
	}
	return est;
}

u32 vs_semilla(void) { return sem; }

static void manda(void)
{
	u8 p[P] = {0xA5, MANDO};
	if (!sn_libre()) return;
	if (confirmados < enviados && ++parado > 20) enviados = confirmados, parado = 0;   // se ha perdido algo: otra vez desde ahi
	int i = enviados - 2 > confirmados ? enviados - 2 : confirmados, n = hechos - i;    // y siempre se repiten los dos ultimos
	if (n > 4) n = 4;
	p[2] = i; p[3] = vistos; p[4] = n;
	for (int k = 0; k < n; k++) p[5 + 2 * k] = mio_[(i + k) & (N - 1)] >> 8, p[6 + 2 * k] = mio_[(i + k) & (N - 1)];
	if (ultima) {
		int k = (ultima - 1) & 3;
		p[4] |= (sumas_f[k] / 32 % 15 + 1) << 4; p[13] = sumas[k] >> 8; p[14] = sumas[k];
	}
	p[P - 1] = cuenta(p);
	if (sn_manda(p, P) && i + n > enviados) enviados = i + n;
}

int vs_mandos(u16 mio, u16 *j1, u16 *j2)
{
	if (est != VS_JUGANDO) return -1;
	if (hechos == f + D) mio_[hechos++ & (N - 1)] = mio;   // uno por paso, aunque haya que esperar
	manda();
	sn_visita();
	lee();
	if (!sn_hay_llamada() || ++sordo > CORTE) { est = VS_CORTADO; return -1; }
	if (vistos <= f) { perdidas++; return 0; }
	u16 a = mio_[f & (N - 1)], b = suyo_[f & (N - 1)];
	*j1 = soy ? a : b; *j2 = soy ? b : a;
	f++;
	return 1;
}

void vs_suma(u32 s)                               // la del paso que se acaba de dar
{
	if ((f - 1) % 32) return;
	sumas[ultima & 3] = s ^ s >> 16; sumas_f[ultima & 3] = f - 1;
	ultima = ultima + 1 & 0xffff;
}
int vs_separados(void) { return separados; }
int vs_esperas(void) { return perdidas; }

void vs_cuelga(void)
{
	sn_cuelga();
	for (int i = 0; i < 4; i++) sn_visita();
	sn_suelta();
	est = VS_CORTADO;
}
