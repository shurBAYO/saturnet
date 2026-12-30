// SATURNET - Copyright (C) 2026 shurBAYO
// SPDX-License-Identifier: MIT  (texto / text: LICENSE-MIT)
// Un vs online para dos: llama, espera, y en cada fotograma da los mandos de los dos, los mismos en las dos consolas.
// Online vs for two: it calls, it waits, and each frame it gives both players' pads, the same on both consoles.
#ifndef SATURNET_VS_H
#define SATURNET_VS_H
#include "saturnet_p2.h"

enum {
	VS_BUSCANDO,      // no contesta ningun adaptador (todavia) / no adapter answers (yet)
	VS_PREPARANDO,
	VS_LLAMANDO,
	VS_ESPERANDO,     // esperando a que llamen / waiting for a call
	VS_SALUDANDO,     // conectados: se ponen de acuerdo / connected: agreeing on the start
	VS_JUGANDO,       // ya se puede usar vs_mandos / vs_mandos can be used now
	VS_NADIE,         // no hay rival, o no se puede llamar / nobody there, or the call cannot be made
	VS_CORTADO        // se ha perdido la conexion / the connection is lost
};

// llamo: 1 llama (es el jugador 1), 0 espera (es el jugador 2) / 1: calls (player 1), 0: waits (player 2).
// numero: a quien llama. "#192168001050#" es la direccion 192.168.1.50; "#100#", la puesta en la pagina /directa del adaptador.
//         Para esperar, 0. / whom to call: "#192168001050#" is 192.168.1.50; "#100#", the one set on the adapter's /directa page.
// retraso: fotogramas entre pulsar y ver, de 1 a 12. 4 para empezar. Manda el del que llama. / input delay; the caller's is used.
// juego: un numero tuyo; si el del rival es otro, no se conectan. / a number of yours; a different one does not connect.
// semilla: cualquier cosa que cambie (un contador). Manda la del que llama. / anything that changes; the caller's is used.
void vs_empieza(int llamo, const char *numero, int retraso, int juego, u32 semilla);

// Una vez por fotograma hasta que de VS_JUGANDO. / Once a frame until it gives VS_JUGANDO.
int vs_vuelta(void);
u32 vs_semilla(void);                // para tus numeros aleatorios / for your random numbers

// Una vez por fotograma, jugando. mio: el mando de esta consola, 16 bits, 1 = pulsado.
// 1: j1 y j2 listos, avanza el juego UN paso. 0: falta el mando del rival, no avances (dibuja lo mismo). -1: cortado.
// Once a frame while playing. mio: this console's pad, 16 bits, 1 = pressed.
// 1: j1 and j2 are ready, move the game ONE step. 0: the other's pad is not here, do not move. -1: cut off.
int vs_mandos(u16 mio, u16 *j1, u16 *j2);

// Despues de cada paso, un numero hecho con lo importante de la partida. vs_separados() da 1 si no coincide con el del rival.
// After each step, a number made of what matters in the match. vs_separados() gives 1 if it differs from the other's.
void vs_suma(u32 suma);
int vs_separados(void);

int vs_esperas(void);                // fotogramas perdidos esperando / frames lost waiting
void vs_cuelga(void);                // cuelga y suelta el puerto 2 / hangs up and frees port 2
#endif
