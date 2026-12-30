// SATURNET - Copyright (C) 2026 shurBAYO
// SPDX-License-Identifier: MIT  (texto / text: LICENSE-MIT)
// Enlace con el adaptador por el puerto 2. Una visita por fotograma: hasta 16 bytes en cada sentido.
#include "saturnet_p2.h"
#ifndef PDR2                                      // en la prueba del PC son otra cosa
#define PDR2  (*(volatile u8 *)0x20100077)
#define DDR2  (*(volatile u8 *)0x2010007B)
#define IOSEL (*(volatile u8 *)0x2010007D)
#endif
enum { TH = 0x40, TR = 0x20, D1 = 2, D0 = 1, MAX = 16, COLA = 512 };

static u8 out[MAX], nout, tseq, rseq, clk, listo, cd, cuelgo;
static u8 rx[COLA]; static int rx_e, rx_l;

static u32 crc(u32 c, int b)                      // CRC16: polinomio 1021, empieza en FFFF
{
	c ^= b << 8;
	for (int k = 8; k; k--) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1;
	return c & 0xffff;
}

static int octeto(int s)                          // manda y recibe 8 bits a la vez, el mas alto primero
{
	int r = 0;
	for (int b = 8; b; b--, s <<= 1) {
		int d = s & 0x80 ? TR : 0, t = 1500, n;
		PDR2 = clk | d;                               // el dato, antes que el reloj
		for (n = 25; n; n--) __asm__ volatile("");
		clk ^= TH;
		PDR2 = clk | d;
		while (((PDR2 & D0) != 0) != (clk != 0)) if (!--t) return -1;   // el adaptador confirma copiando TH en D0
		for (n = 100; n; n--) __asm__ volatile("");
		r = r << 1 | (PDR2 >> 1 & 1);
	}
	return r;
}

int sn_visita(void)                               // 1 si ha ido bien; si no, se repite entera en la siguiente
{
	u8 in[MAX + 6];
	int i, r, L = 0, n = nout, ctl = tseq | rseq >> 1 | (cuelgo ? 0 : listo ? 1 : 3);
	u32 cs = 0xffff, ce = 0xffff;
	clk = TH;
	IOSEL = 2; PDR2 = TH | TR; DDR2 = TH | TR;      // puerto 2 a mano: TH y TR salen, lo demas entra
	for (i = 8; i; i--) {                           // TR baja cuatro veces con TH alto: empieza una trama
		PDR2 = TH | (i & 1) << 5;
		for (r = 100; r; r--) __asm__ volatile("");
	}
	for (i = 1500; !(PDR2 & D0);) if (!--i) goto mal;
	for (i = 0; i < L + 6; i++) {
		int s = i == 0 ? 0xC3 : i == 1 ? ctl : i == 2 ? n : i == 3 ? ~(ctl ^ n) : 0;
		if (i >= 4) s = i >= L + 4 ? (i == L + 4 ? cs >> 8 : cs) : i - 4 < n ? out[i - 4] : 0;
		s &= 255;
		if (i < 4 || (i < L + 4 && i - 4 < n)) cs = crc(cs, s);
		if ((r = octeto(s)) < 0) goto mal;
		in[i] = r;
		if (i == 3) {
			if (in[0] != 0x5A || (u8)~(in[1] ^ in[2]) != in[3] || in[2] > MAX) goto mal;
			L = in[2] > n ? in[2] : n;
		}
	}
	for (i = 0; i < in[2] + 4; i++) ce = crc(ce, in[i]);
	if (ce != (u32)(in[L + 4] << 8 | in[L + 5])) goto mal;
	PDR2 = TH | TR;
	if (!listo) { listo = in[1] & 2; return 1; }    // primera visita: el adaptador se pone a cero
	cd = in[1] & 1;                                 // hay llamada
	if (n && (in[1] << 1 & 0x80) == tseq) nout = 0, tseq ^= 0x80;      // ya tiene lo mio
	if (in[2] && (in[1] & 0x80) != rseq && ((rx_l - rx_e - 1) & (COLA - 1)) >= in[2]) {
		for (i = 0; i < in[2]; i++) rx[rx_e] = in[4 + i], rx_e = (rx_e + 1) & (COLA - 1);
		rseq ^= 0x80;                                 // trozo nuevo suyo
	}
	return 1;
mal:
	PDR2 = TH | TR;
	return 0;
}

int sn_manda(const u8 *p, int n)                  // hasta 16 bytes; 0 si el trozo anterior sigue sin confirmar
{
	if (nout || n > MAX) return 0;
	for (int i = 0; i < n; i++) out[i] = p[i];
	nout = n;
	return 1;
}
int sn_lee(void) { int c; if (rx_l == rx_e) return -1; c = rx[rx_l]; rx_l = (rx_l + 1) & (COLA - 1); return c; }
int sn_hay_llamada(void) { return cd; }

void sn_cuelga(void) { cuelgo = 1; }              // en la siguiente visita buena, el adaptador corta la llamada
void sn_empieza(void)                             // como recien encendido: la siguiente visita pone a cero el adaptador
{
	nout = tseq = rseq = listo = cd = cuelgo = 0;
	rx_e = rx_l = 0;
}
void sn_suelta(void) { DDR2 = 0; IOSEL = 0; }     // el puerto 2 vuelve a ser de los mandos
int sn_listo(void) { return listo; }
int sn_libre(void) { return !nout; }
