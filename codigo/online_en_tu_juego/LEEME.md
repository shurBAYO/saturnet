# Meter el vs online en tu juego

[English](README.md) · Para quien hace ports, parches o traducciones de Saturn.

## Primero: ¿qué tienes entre manos?

| Tu caso | Qué hacer | Dificultad |
|---|---|---|
| **Un port o un juego tuyo, con el código fuente** | Usa esta biblioteca. Es para ti | Media |
| **Una traducción de un juego que ya tenía online** (NetLink o XBAND) | No uses la biblioteca. Hay que cambiar de sitio su módem: [apartado 5](#5-juegos-que-ya-tenían-online) | Alta |
| **Una traducción de un juego sin online** | Hay que meter esta biblioteca dentro del juego con ingeniería inversa: [apartado 6](#6-juegos-sin-online-y-sin-código-fuente) | Muy alta |

El adaptador solo lleva datos de una consola a otra. **No convierte un juego en online por sí solo.**

## 1. Cómo funciona

No se manda la partida, **se mandan los mandos**. Las dos consolas ejecutan el mismo juego con los mismos botones, y sale lo mismo en las dos. La biblioteca se encarga de llamar, esperar, conectar, repetir lo que se pierda y darte en cada paso los dos mandos.

Es solo para **dos jugadores**. El adaptador va en el puerto 2, así que cada uno juega con el mando del puerto 1.

## 2. Pruébalo antes de tocar tu juego

`ejemplo/SNEJEMPLO.BIN` es un juego mínimo que ya funciona.

1. Copia `SNEJEMPLO.BIN` a la carpeta `/SAROO/BIN` de la tarjeta, en las dos consolas.
2. En el menú del SAROO: **Cargar binario** y elígelo.
3. En la que va a llamar, abre en el móvil `http://<dirección de su adaptador>/directa` y pon la dirección del adaptador de la otra. La dirección de cada uno sale arriba en el menú.
4. En una pulsa **A** (esperar) y en la otra **B** (llamar).

Así va dentro de la misma casa. Por Internet, el que espera tiene que abrir en su router el puerto **TCP 65432** y el **UDP 20001** hacia su adaptador, y el otro pone su IP pública.

## 3. Meterlo en tu juego

Copia estos cuatro archivos a tu proyecto: `saturnet_p2.c`, `saturnet_p2.h`, `saturnet_vs.c` y `saturnet_vs.h`. Ocupan unos 3,7 KB de programa y 1 KB de memoria. No usan memoria dinámica ni el segundo procesador.

**Conectar:**

```c
#include "saturnet_vs.h"

vs_empieza(llamo, "#100#", 6, 0x53, contador);   // llamo: 1 llama, 0 espera. 0x53: un número tuyo
int e;
while ((e = vs_vuelta()) < VS_JUGANDO) {         // una vez por fotograma
    dibuja_estado(e);                            // buscando, llamando, esperando...
    espera_vblank();
}
if (e != VS_JUGANDO) { vs_cuelga(); vuelve_al_menu(); }

mi_semilla = vs_semilla();                       // la misma en las dos consolas
prepara_partida();
```

**Jugar.** Donde leías los dos mandos, ahora:

```c
u16 j1, j2;
int r = vs_mandos(lee_mando_1(), &j1, &j2);
if (r < 0) { /* se ha cortado */ }
if (r) {                          // están los dos mandos: un paso
    avanza_la_partida(j1, j2);
    vs_suma(suma_de_lo_importante());
}
dibuja();                         // si r es 0, se dibuja lo mismo otra vez
espera_vblank();
```

Los 16 bits del mando son lo que tú quieras, mientras las dos consolas usen lo mismo. **Llama a `vs_mandos` una vez por fotograma, también si vas a 30 o a 20 imágenes por segundo**: con `r` a 0, espera al siguiente.

**A quién se llama:**

| Número | Qué hace |
|---|---|
| `"#192168001050#"` | Llama a 192.168.1.50. Siempre 12 cifras, con ceros |
| `"#100#"` | Llama a la dirección puesta en la página `/directa` del adaptador. No tienes que hacer un teclado en el juego |

Buscar rival automáticamente por un servidor **todavía no está abierto a juegos nuevos**.

## 4. Las reglas para que no se separen las partidas

Es lo que da guerra de verdad. La partida solo puede depender de **la semilla y los mandos**.

- **Números aleatorios:** parte de `vs_semilla()`. No uses el reloj ni contadores que corran en el menú. Si también tiras números aleatorios para adornos (humo, chispas), usa otro generador para eso.
- **Un paso es un paso.** Nada de saltarse pasos cuando el juego va lento, ni de mover las cosas según el tiempo real.
- **Cargas del CD:** no tardan lo mismo en las dos. Carga todo antes de seguir, y no dejes que la partida avance según lo que tarde. Si una carga dura más de 10 segundos sin llamar a `vs_mandos`, se corta: llama a `vs_mandos` mientras cargas, con el mando a 0.
- **Memoria sin inicializar:** ponla a cero.
- **Opciones, personajes y dificultad:** elígelos ya conectados y con `vs_mandos`, como si fuera parte de la partida.
- **Pausa y reinicio:** también con los mandos que da `vs_mandos`, nunca con el tuyo directamente.

**Haz esto lo primero, antes de conectar nada:** graba los mandos de una partida y vuelve a jugarla con ellos en la misma consola. Si no sale idéntica, el juego aún no vale para online. Es la prueba más barata y la que más fallos saca.

Si `vs_separados()` da 1, las partidas ya no son iguales. Para encontrar por qué, guarda la suma de cada paso y busca el primero que cambia.

### El retraso

Lo que pulsas se ve unos pasos después, igual en las dos. Con poco, se nota menos, pero hay más parones.

| Ping entre los dos | Retraso para empezar |
|---|---|
| misma casa | 4 |
| unos 60 ms | 5 |
| unos 130 ms | 6 |
| unos 200 ms | 7 |

Salen de una simulación en el PC con Internet estable. Con WiFi malo, sube uno o dos. `vs_esperas()` dice cuántos fotogramas se han perdido esperando.

### Lo que cuesta

Cada `vs_mandos` habla con el adaptador una vez, y calculo **unos 5 ms** de los 16,7 que dura un fotograma. **Mídelo en tu juego**: si vas justo, ejecútalo mientras el segundo procesador o el VDP1 trabajan.

- Que no se llame desde una interrupción mientras hay otra llamada a medias.
- El SMPC no puede leer el puerto 2 mientras juegas. Al pedir los mandos (INTBACK), pon en IREG1 los bits 7 y 6 a 1. En `ejemplo/main.c`, función `mando()`, está hecho.
- `vs_cuelga()` devuelve el puerto 2 a los mandos.

## 5. Juegos que ya tenían online

Los juegos NetLink y XBAND ya saben jugar a dos bandas. Solo hay que hacer que hablen con el adaptador en vez de con el módem:

1. Busca en el disco quién usa la dirección `0x25895001`, que es la del módem, con un registro cada 4 bytes.
2. Mira qué espera el juego: mandar un byte, recibir un byte, saber si hay llamada y colgar.
3. Cambia esas rutinas por otras que usen `saturnet_p2.c`: `sn_manda`, `sn_lee`, `sn_hay_llamada`, `sn_cuelga`, con una `sn_visita` por vuelta. Si solo quieres el adaptador, caben en el hueco de las viejas. Si quieres que el módem siga funcionando, mira más abajo.
4. Busca copias: la misma rutina puede estar en el menú de conexión, en la librería de la partida y en el ejecutable.
5. **Con SAROO, quita lo que escriba en `0x25FE00B0`** (ASR0). Algunos discos ponen ahí `0x21` y se quedan en negro.
6. Si la imagen es de 2352 bytes por sector, rehaz el EDC y el ECC de los sectores que cambies.

El adaptador se porta como un módem Hayes: `AT`, `ATE0`, `ATDT...`, `RING`, `ATA`, `CONNECT 14400`, `NO CARRIER`, `+++`, `ATH0`.

### Que funcione con los dos: módem y adaptador

No hace falta quitar el módem. Deja sus rutinas como están, pon las nuevas en memoria libre y elige al entrar en el online:

```c
int adaptador = 0;
sn_empieza();
for (int i = 0; i < 180 && !adaptador; i++) {   // unos 3 segundos
    sn_visita();
    adaptador = sn_listo();
    espera_vblank();
}
if (!adaptador) sn_suelta();                    // no hay: puerto 2 para los mandos y se usa el modem
```

Después, en cada sitio donde el juego usa el módem: si `adaptador` es 1, las rutinas nuevas; si es 0, las suyas. **Esto aún no se ha probado en un juego.**

**Si tu traducción es de uno de estos juegos, háblalo antes con nosotros**: varios ya están hechos y se trata de juntar los dos parches. Si el juego lleva un parche de otra persona, pídele permiso.

## 6. Juegos sin online y sin código fuente

Hay que encontrar en el juego: dónde lee los mandos, el bucle principal, el generador de números aleatorios y unos 5 KB de memoria libre. Después se mete esta biblioteca y se cambia la lectura de los mandos por `vs_mandos`. Empieza por la prueba de repetir una partida del apartado 4: si no sale, no sigas.

## 7. Repartirlo

- **Reparte solo el parche**, nunca el juego. Y que compruebe que la copia es la correcta antes de tocarla.
- Avisa en tu LEEME de que hace falta el adaptador SATURNET.
- Los cuatro archivos `saturnet_*` son **MIT**: puedes meterlos en tu juego y no tienes que publicar tu código. Solo hay que incluir el texto de `LICENSE-MIT` con lo que repartas. El resto del paquete es GPL-3.0-only.

## Qué está probado y qué no

- **En el PC:** la biblioteca contra el código real del adaptador, 14 pruebas de 14 (retrasos, hasta un 30 % de pérdidas, ruido en el cable, cortes). Se repiten con `python3 prueba_pc/prueba.py`.
- **En emulador:** el ejemplo, entre dos Saturn, más de 2.300 pasos sin separarse.
- **Sin probar todavía: en una Saturn de verdad.** Si lo pruebas, cuéntame cómo va y manda el registro del adaptador (`/log`).

Para compilar el ejemplo: `cd ejemplo && make`. Hace falta `sh-elf-gcc`. La biblioteca solo pide `memset`.
