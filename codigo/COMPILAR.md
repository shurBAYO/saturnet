# Compilar / Building

Desde esta carpeta, con Arduino IDE o arduino-cli y el core ESP32 4.0.0. / From this folder, with the Arduino IDE or arduino-cli and ESP32 core 4.0.0.

    arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=min_spiffs adaptador/saturnet

- Con el reparto normal no cabe. / It does not fit the default partition scheme.
- Sin `servidor_privado.h` no hay emparejamiento por servidor. / Without `servidor_privado.h` there is no matchmaking server.

El menú / the menu: [saroo-link-upgrade](https://github.com/shurBAYO/saroo-link-upgrade).

Dibujos / drawings: `python3 dibujos/dibujo.py`
