# Hacer el adaptador WiFi

[Volver](../LEEME.md) · [English](ADAPTER.md)

Primero pon [el menú](https://github.com/shurBAYO/saroo-link-upgrade/blob/main/LEEME.md): desde ahí se elige el WiFi.

> ⚠️ **¿Tienes un BlueRetro de tienda? No le grabes esto.** Las patas son otras y puedes estropearlo.

## Qué necesitas

- Una **SEGA Saturn** con un **SAROO**, firmware **0.9**. Lo he probado en un SAROO clónico.
- Un **ESP32 clásico** (chip ESP32-WROOM-32, placa de 30 o 38 patas). **No valen** el ESP32-S3, S2, C3 ni C6.
- Un **conversor de niveles de 8 canales**, bidireccional, de 5 V a 3,3 V. Lleva escrito HV, LV y GND.
- Un **alargador de mando de Saturn** que puedas cortar. Cuanto más corto, mejor.
- Soldador y **multímetro**.
- Una **tarjeta SD pequeña** para probar.

## Paso 1. Grabar el ESP32

1. Deja el ESP32 suelto, **sin conectar a nada de la Saturn**.
2. Descarga [`ADAPTADOR.zip`](../ADAPTADOR.zip) y descomprímelo **entero**.
3. Conecta el ESP32 al PC con un cable USB que lleve datos. Los de solo cargar no valen.
4. Haz doble clic en **`GRABAR_ADAPTADOR.bat`** y sigue lo que dice. Si Windows avisa, pulsa «Más información» y «Ejecutar de todas formas».
5. Cuando ponga **HECHO**, quita el USB.

¿No ve el ESP32? Prueba otro cable. Si sigue igual, instala el controlador de tu placa: [CP210x](https://www.silabs.com/developer-tools/usb-to-uart-bridge-vcp-drivers) o [CH340](https://www.wch-ic.com/downloads/CH341SER_EXE.html). Si se queda en «Connecting», mantén pulsado el botón BOOT de la placa.

<details><summary>Mac y Linux</summary>

`pip install esptool`, y desde la carpeta `firmware`:

    esptool --chip esp32 write-flash 0x1000 bootloader.bin 0x8000 partitions.bin 0xe000 boot_app0.bin 0x10000 saturnet.bin

</details>

## Paso 2. Montar el adaptador

![Dibujo del montaje](montaje_es.png)

### Primero, tres reglas

1. **Nunca el USB del PC y la Saturn a la vez.** Para volver a grabar, desenchufa antes el adaptador de la consola.
2. **No te fíes de los colores.** Los de la guía son los de mi cable, y cada fabricante usa los suyos.
3. **El ESP32 funciona a 3,3 V y la Saturn a 5 V.** No conectes la Saturn directamente al ESP32: para eso está el conversor.

### Encontrar cada hilo

El conector que entra en la consola tiene 9 contactos en fila. En una punta están los +5V (1) y en la otra la masa (9).

1. Corta el alargador y quédate con la parte que **entra en la consola**. Pela los hilos y sepáralos para que no se toquen.
2. **Masa (9).** Con la consola **apagada** y el cable enchufado al puerto 2, pon el multímetro en continuidad. Toca con una punta el metal de fuera del conector AV de la consola y con la otra ve probando hilos. El que pita es la masa.
3. **+5V (1).** Vuelve a separar bien los hilos y enciende la consola. En voltios de continua, con la punta negra en el hilo de masa, busca el que da **unos 5 V**. No juntes dos hilos con la punta. Apaga la consola.
4. **Los demás.** Desenchufa el cable. En continuidad, busca qué hilo va a cada contacto del conector, contando **desde el de +5V: 1, 2, 3...** hasta la masa, que es el 9. Apúntalo todo.

Así es **mi** cable. **El número es el pin del puerto de la consola** al que va cada hilo. Si el tuyo tiene los mismos colores, seguramente sea igual, pero **mide al menos el +5V y la masa** antes de soldar:

![Conector y colores de mi cable](conector_es.png)

### Las conexiones

El número es siempre **el pin del puerto de mando de la consola**, contando desde el de +5V. No es una patilla del ESP32 ni del conversor.

| Pin de la consola | Conversor, lado HV | Conversor, lado LV | ESP32 | Color en mi cable |
|---|---|---|---|---|
| **1** (+5V) | **HV** | – | **VIN** (5 V) | azul |
| **9** (masa) | **GND** | **GND** | **GND** | blanco |
| – | – | **LV** | **3V3** | – |
| **4** (TH) | HV1 | LV1 | **D22** | naranja |
| **5** (TR) | HV2 | LV2 | **VP** (GPIO36) | rojo |
| **6** (TL) | HV3 | LV3 | **RX2** (GPIO16) | marrón |
| **7** (D3) | HV4 | LV4 | **D25** | amarillo |
| **2** (D1) | HV5 | LV5 | **D19** | verde |
| **3** (D0) | HV6 | LV6 | **D21** | negro |
| **8** (D2) | sin usar: aísla la punta | | | gris |

- El hilo de +5V va a **dos sitios**: a HV y a VIN.
- El de 3V3 del ESP32 va **solo a LV**.
- Da igual qué canal uses, mientras lo que entra por HV1 salga por LV1, y así con todos.

### Comprobar antes de encender

Con todo desenchufado y el multímetro en continuidad:

- **VIN con GND:** no debe pitar seguido.
- **VIN con 3V3:** no debe pitar.
- **3V3 con GND:** no debe pitar seguido.

Si alguna pita, **no lo enchufes** y repasa las soldaduras.

## Paso 3. Encender y elegir el WiFi

1. Quita el USB, enchufa el adaptador al **puerto 2** y enciende la Saturn.
2. En unos segundos, arriba deja de poner «Desconectado».
3. Pulsa **START** y luego **R** hasta la pestaña **Wi-Fi**.
4. Elige tu red, pulsa **A** y escribe la clave con el mando. Tiene que ser WiFi de **2,4 GHz**: el ESP32 no ve las de 5 GHz.
5. Cuando arriba salga una dirección como `192.168.1.50`, ya tienes Internet. Se queda guardado.

**¿Prefieres el móvil?** Si no hay ningún WiFi guardado, el adaptador crea una red que se llama `SATURNET`, con clave `saturnet`. Conéctate a ella, abre `http://192.168.4.1` y elige ahí tu red.

## Paso 4. Discord (si quieres)

Tu perfil enseñará a qué juegas y cuánto llevas.

1. En la Saturn: **START** y luego **R** hasta la pestaña **Discord**.
2. Pulsa **A**. Sale un código de letras.
3. En el móvil o en el PC, entra en **https://discord.com/activate** con tu cuenta y escribe el código.
4. Dale a **Autorizar**. En la tele pondrá «vinculado» y tu nombre.
5. **¿No se ve en tu perfil?** En Discord: Ajustes → **Privacidad de la actividad** → activa que se comparta tu actividad.

No tienes que crear nada en Discord ni darle tu contraseña al adaptador. Solo pide permiso para poner tu estado, no lee mensajes ni amigos. Para quitarlo, pulsa **X** dos veces en esa pestaña.

Discord no documenta esta forma de poner el estado, así que puede dejar de funcionar si la cambian.

## Si algo falla

| Qué pasa | Qué mirar |
|---|---|
| El menú pone «Desconectado» | Que el adaptador esté en el puerto **2**. Repasa los pines 4, 6 y 7 (de la Saturn al ESP32) y 2 y 3 (del ESP32 a la Saturn) |
| La luz del ESP32 no se enciende | El hilo de +5V a VIN y la masa |
| Se reinicia o pierde el WiFi | Mide VIN con todo encendido. Si da menos de 4,5 V, acorta el cable. También ayuda un condensador de 470 µF y 10 V o más entre VIN y GND, con la raya a GND |
| No sale mi red | Tiene que ser de 2,4 GHz |
| En Ajustes salen guiones «-» | Falta el archivo `saroocfg.txt` en la carpeta `SAROO`. Viene con el firmware 0.9 del SAROO |
| No arranca el menú | Pon tu `ssfirm.bin` de antes y dime qué SAROO y qué firmware tienes |

**Para pedir ayuda:** abre en el móvil la dirección que sale en la tele con `/log` detrás (por ejemplo `http://192.168.1.50/log`), pulsa «Guardar» y adjunta ese archivo. El registro no lleva contraseñas, pero sí tu dirección local y nombres de juegos.
