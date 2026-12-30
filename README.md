# SATURNET

**Wi-Fi for your SEGA Saturn through controller port 2.** An ESP32, a level shifter and a controller cable. The console itself powers it.

[Español](LEEME.md)

> ⚠️ A home project, still being tested. It works on my console and very few people have tried it. It needs soldering. Use it at your own risk.

## Build it

It takes a classic ESP32, a level shifter and a controller extension cable. The guide goes step by step, with drawings:

### 👉 [**Build the adapter**](guia/ADAPTER.md)

> 🛑 **Do not flash this firmware on a shop-bought BlueRetro adapter.** Its pins are different and you could damage it.

## What it does today

| | State |
|---|---|
| Wi-Fi picked on the TV, with the pad | Works on a console |
| Discord: what you are playing, on your profile | Works on a console |
| Date and time from the Internet | Works on a console |
| Wikipedia's summary of each game | Only tested in an emulator |
| **Online play** | **In development. Not ready to use in this version** |

To see it on the TV you need a **SAROO** with my menu: [**SAROO Link Upgrade**](https://github.com/shurBAYO/saroo-link-upgrade).

## Questions

**Are there games or patches?** No, and there will not be any.

**Do you make ports?** [How to add online to your game](codigo/online_en_tu_juego/README.md).

**Something is wrong?** Open an [issue](https://github.com/shurBAYO/saturnet/issues) and attach the log: on your phone, open the adapter's address with `/log` after it and press "Save". It has no passwords, but it does have your local address and game names.

---

By **shurBAYO** (Los SaturninoS). [Credits](CREDITOS.md) · [GPL-3.0](LICENSE) licence · [Source code](codigo/COMPILAR.md)
