// SATURNET - Copyright (C) 2026 shurBAYO - SPDX-License-Identifier: GPL-3.0-only
// Una consola con su adaptador, en el PC: la biblioteca de verdad contra el codigo de verdad del adaptador (modem.h y enlace2.h).
#include <string>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cstdarg>
#include <cctype>
#include <algorithm>
using std::max;
struct String:std::string{using std::string::string;String(){}String(const std::string&s):std::string(s){}int indexOf(const char*a)const{auto p=find(a);return p==npos?-1:(int)p;}void toUpperCase(){for(auto&c:*this)c=toupper(c);}String substring(int a)const{return substr(a);}void remove(int a){erase(a);}};
struct{void println(const char*){} void printf(const char*,...){}}Log;
static uint32_t T;                                // centesimas de ms
static uint32_t millis(){return T/100;}
static void copia(char*d,const char*s,size_t n){snprintf(d,n,"%s",s);}
#define strlcpy copia
static void delayMicroseconds(int){}
enum{P_RET=2,P_ACK=1}; static int lin=3; static void poner(int p,int v){lin=v?lin|p:lin&~p;}
static uint16_t crc16(const uint8_t*p,int n){uint32_t c=0xffff;while(n--){c^=*p++<<8;for(int k=8;k;k--)c=c&0x8000?c<<1^0x1021:c<<1;c&=0xffff;}return c;}
#include "../../adaptador/saturnet/modem.h"
#include "../../adaptador/saturnet/enlace2.h"
static bool esperoYo(){return mNumero[0]=='0';}
static int salida=0x60, ruido; static unsigned az=1;
static int dado(){az=az*1103515245+12345;return az>>16&0x7fff;}
struct Pto{operator int(){T++;e2Mira(salida>>6&1,salida>>5&1);return (salida|lin)^(ruido&&dado()<ruido?1<<(dado()&1):0);} void operator=(int v){salida=v&0x60;T++;e2Mira(salida>>6&1,salida>>5&1);}};
static Pto PDR2_; static int DDR2_, IOSEL_;
#define PDR2 PDR2_
#define DDR2 DDR2_
#define IOSEL IOSEL_
#include "../saturnet_p2.c"
#undef cuenta
#include "../saturnet_vs.c"
extern "C" {
void c_empieza(int llamo,int D,int juego,unsigned s,int r,unsigned a){az=a;ruido=r;vs_empieza(llamo,"#192168001050#",D,juego,s);}
int c_vuelta(){return vs_vuelta();}
int c_mandos(int m,unsigned short*a,unsigned short*b){return vs_mandos(m,a,b);}
void c_suma(unsigned s){vs_suma(s);} int c_sep(){return vs_separados();} unsigned c_sem(){return vs_semilla();} int c_esp(){return vs_esperas();} void c_cuelga(){vs_cuelga();}
void c_fotograma(int n){T=(unsigned)(n*1668);for(int i=0;i<40;i++)e2Mira(salida>>6&1,salida>>5&1);}
int c_marcado(){return mMarcado||mEnlace==CONECTADO;} void c_enlace(int e){mEnlace=e;} int c_malas(){return mMalas;} int c_colgado(){return mCuelga;}
int c_saca(unsigned char*b){int n=0;while(n<64&&aServidor.hay())b[n++]=aServidor.saca();return n;}
void c_mete(const unsigned char*b,int n){for(int i=0;i<n;i++)aSaturn.mete(b[i]);}
}
