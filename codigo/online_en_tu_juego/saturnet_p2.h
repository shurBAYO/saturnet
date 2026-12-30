// SATURNET - Copyright (C) 2026 shurBAYO
// SPDX-License-Identifier: MIT  (texto / text: LICENSE-MIT)
// El cable: hablar con el adaptador por el puerto de mando 2. / The wire: talking to the adapter on controller port 2.
#ifndef SATURNET_P2_H
#define SATURNET_P2_H
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
void sn_empieza(void);               // al principio / once, first
int  sn_visita(void);                // 1: bien. Una o dos por fotograma / 1: ok. Once or twice a frame
int  sn_listo(void);                 // el adaptador ha contestado / the adapter has answered
int  sn_libre(void);                 // se puede mandar otro trozo / another chunk can be sent
int  sn_manda(const u8 *p, int n);   // hasta 16 bytes; 0: aun no / up to 16 bytes; 0: not yet
int  sn_lee(void);                   // un byte, o -1 / a byte, or -1
int  sn_hay_llamada(void);           // conectado con el rival / connected to the other player
void sn_cuelga(void);
void sn_suelta(void);                // devuelve el puerto 2 a los mandos / gives port 2 back to the pads
#endif
