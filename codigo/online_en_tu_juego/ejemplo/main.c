// SATURNET - Copyright (C) 2026 shurBAYO
// SPDX-License-Identifier: GPL-3.0-only
// Ejemplo: dos cuadros persiguen a un tercero. Todo lo que hace falta para un vs online esta en juego().
// Example: two squares chase a third one. All that an online vs needs is in juego().
#include "../saturnet_vs.h"
#ifndef NUMERO
#define NUMERO "#100#"                            // la direccion puesta en http://<adaptador>/directa
#endif
#define W(a) (*(volatile u16 *)(a))
#define B(a) (*(volatile u8 *)(a))
#define VRAM ((volatile u8 *)0x25E00000)
#define ESPERA_VBLANK() do { while (W(0x25F80004) & 8); while (!(W(0x25F80004) & 8)); } while (0)

void *memset(void *d, int c, unsigned long n) { u8 *p = d; while (n--) { *p++ = c; __asm__ volatile(""); } return d; }

// ---------------------------------------------------------------- la pantalla: un mapa de 512x256 puntos
static void cuadro(int x, int y, int w, int h, int c)
{
	for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) VRAM[j * 512 + i] = c;
}
static const char LETRAS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:=/.-#";
static const u8 F[][5] = {                        // columnas de 7 puntos
	{126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},
	{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},
	{70,73,73,73,49},{1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},{7,8,112,8,7},{97,81,73,69,67},
	{62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},{24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30},
	{0,54,54,0,0},{20,20,20,20,20},{32,16,8,4,2},{0,96,96,0,0},{8,8,8,8,8},{20,127,20,127,20}};
static void texto(int x, int y, const char *s, int c)
{
	for (; *s; s++, x += 6) {
		int k = 0;
		while (LETRAS[k] && LETRAS[k] != *s) k++;
		for (int i = 0; i < 6; i++) for (int j = 0; j < 8; j++) VRAM[(y + j) * 512 + x + i] = LETRAS[k] && i < 5 && F[k][i] >> j & 1 ? c : 0;
	}
}
static void numero(int x, int y, u32 n, int c)
{
	char t[9]; int i = 8;
	t[8] = 0;
	do t[--i] = '0' + n % 10, n /= 10; while (n && i);
	while (i) t[--i] = ' ';
	texto(x, y, t, c);
}
static void pantalla(void)
{
	W(0x25F80000) = 0;                              // apagada mientras se prepara
	W(0x25F8000E) = 0x1000;                         // RAMCTL: colores de 16 bits, 2048
	for (int i = 0; i < 8; i++) W(0x25F80010 + 2 * i) = 0x44FF;   // NBG0 lee dos veces por punto de 8
	W(0x25F80020) = 0x0001; W(0x25F80028) = 0x0012; W(0x25F8002C) = 0; W(0x25F8003C) = 0;
	for (int a = 0x70; a < 0x80; a += 2) W(0x25F80000 + a) = 0;
	W(0x25F80078) = 1; W(0x25F8007C) = 1;           // sin ampliar
	W(0x25F800F8) = 7;                              // delante
	W(0x25F800AC) = 0; W(0x25F800AE) = 0;
	static const u16 COL[] = {0x8000, 0xFFFF, 0x83FF, 0xFE10, 0x83F0, 0xBDEF, 0x801F};
	for (int i = 0; i < 7; i++) W(0x25F00000 + 2 * i) = COL[i];
	for (int i = 0; i < 0x20000; i++) VRAM[i] = 0;
	W(0x25F80000) = 0x8000;
}

// ---------------------------------------------------------------- el mando 1, con el puerto 2 en manos de SATURNET
static u16 mando(void)
{
	int t = 200000;
	while (B(0x20100063) & 1 && --t);
	B(0x20100063) = 1; B(0x20100001) = 0; B(0x20100003) = 0xCA; B(0x20100005) = 0xF0;   // P2MD=3: el puerto 2, ni tocarlo
	B(0x2010001F) = 0x10;
	for (t = 200000; B(0x20100063) & 1 && --t;);
	if ((B(0x20100021) & 0x0F) != 1 || B(0x20100023) != 2) return 0;
	return ~(B(0x20100025) << 8 | B(0x20100027));
}
enum { DER = 0x8000, IZQ = 0x4000, ABA = 0x2000, ARR = 0x1000, START = 0x0800, A = 0x0400, C = 0x0200, B_ = 0x0100 };

// ---------------------------------------------------------------- la partida: solo depende de la semilla y de los mandos
struct { int x[3], y[3], puntos[2]; u32 azar, pasos; } g;
static int sorteo(int n) { g.azar = g.azar * 1103515245 + 12345; return (g.azar >> 16 & 0x7fff) % n; }
static void prepara(u32 semilla)
{
	g.azar = semilla; g.pasos = g.puntos[0] = g.puntos[1] = 0;
	g.x[0] = 60; g.x[1] = 250; g.y[0] = g.y[1] = 120;
	g.x[2] = 20 + sorteo(270); g.y[2] = 50 + sorteo(130);
}
static void avanza(u16 j1, u16 j2)
{
	for (int i = 0; i < 2; i++) {
		u16 m = i ? j2 : j1;
		if (m & DER && g.x[i] < 300) g.x[i] += 2;
		if (m & IZQ && g.x[i] > 8) g.x[i] -= 2;
		if (m & ABA && g.y[i] < 196) g.y[i] += 2;
		if (m & ARR && g.y[i] > 44) g.y[i] -= 2;
		int dx = g.x[i] - g.x[2], dy = g.y[i] - g.y[2];
		if (dx > -12 && dx < 12 && dy > -12 && dy < 12) g.puntos[i]++, g.x[2] = 20 + sorteo(270), g.y[2] = 50 + sorteo(130);
	}
	g.pasos++;
}
static u32 suma(void) { u32 s = g.azar; for (int i = 0; i < 3; i++) s = s * 31 + g.x[i] * 512 + g.y[i]; return s * 31 + g.puntos[0] * 256 + g.puntos[1]; }
static void dibuja(void)
{
	static int ax[3], ay[3];
	static const int col[3] = {4, 3, 2};
	for (int i = 0; i < 3; i++) if (ax[i]) cuadro(ax[i], ay[i], 12, 12, 0);
	for (int i = 2; i >= 0; i--) cuadro(ax[i] = g.x[i], ay[i] = g.y[i], 12, 12, col[i]);
	numero(40, 24, g.puntos[0], 4); numero(200, 24, g.puntos[1], 3); numero(110, 212, g.pasos, 5); numero(250, 212, vs_esperas(), 5);
}

static void juego(int llamo, u32 azar)
{
	static const char *const TXT[] = {"BUSCANDO EL ADAPTADOR ", "PREPARANDO            ", "LLAMANDO              ", "ESPERANDO AL RIVAL    ", "CONECTANDO            ", "JUGANDO               ", "NO HAY NADIE          ", "SE HA CORTADO         "};
	int e;
	vs_empieza(llamo, NUMERO, 6, 0x53, azar);
	while ((e = vs_vuelta()) < VS_JUGANDO) {
		texto(16, 8, TXT[e], 1);
		ESPERA_VBLANK();
		if (mando() & START) { vs_cuelga(); return; }
	}
	texto(16, 8, TXT[e], 1);
	if (e == VS_JUGANDO) {
		texto(16, 24, llamo ? "TU" : "J1", 4); texto(180, 24, llamo ? "J2" : "TU", 3); texto(16, 212, "PASOS", 5); texto(180, 212, "ESPERAS", 5);
		prepara(vs_semilla());
		for (;;) {
			u16 j1, j2;
			int r = vs_mandos(mando(), &j1, &j2);     // <- esto en lugar de leer los dos mandos
			if (r < 0) break;
			if (r) {
				avanza(j1, j2);
				vs_suma(suma());
				if (vs_separados()) { texto(16, 8, "PARTIDAS DISTINTAS", 6); break; }
			}
			dibuja();
			ESPERA_VBLANK();
		}
		if (!vs_separados()) texto(16, 8, TXT[VS_CORTADO], 6);
	}
	vs_cuelga();
}

void programa(void)
{
	pantalla();
	for (u32 azar = 1;;) {
		texto(16, 40, "SATURNET: EJEMPLO DE VS ONLINE", 2);
		texto(16, 60, "A: ESPERAR / WAIT   B: LLAMAR / CALL", 1);
		u16 m;
		do { ESPERA_VBLANK(); azar++; m = mando(); } while (!(m & (A | B_)));
		cuadro(0, 0, 320, 224, 0);
		juego(!!(m & B_), azar);
		while (!(mando() & C)) { ESPERA_VBLANK(); texto(16, 60, "C: OTRA VEZ / AGAIN", 1); }
		cuadro(0, 0, 320, 224, 0);
	}
}
