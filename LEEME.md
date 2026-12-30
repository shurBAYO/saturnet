# SATURNET

**WiFi para tu SEGA Saturn por el puerto de mando 2.** Un ESP32, un conversor de niveles y un cable de mando. Se alimenta de la propia consola.

[English](README.md)

> ⚠️ Proyecto casero y en pruebas. Funciona en mi consola y lo ha probado muy poca gente. Hay que soldar. Cada uno por su cuenta y riesgo.

## Hacerlo

Se hace con un ESP32 clásico, un conversor de niveles y un alargador de mando. La guía va paso a paso, con dibujos:

### 👉 [**Hacer el adaptador**](guia/ADAPTADOR.md)

> 🛑 **No grabes este firmware en un adaptador BlueRetro de tienda.** Las patas son otras y puedes estropearlo.

## Qué hace hoy

| | Estado |
|---|---|
| Elegir el WiFi desde la tele, con el mando | Funciona en consola |
| Discord: a qué juegas, en tu perfil | Funciona en consola |
| Fecha y hora por Internet | Funciona en consola |
| Resumen de Wikipedia de cada juego | Probado solo en emulador |
| **Jugar online** | **En desarrollo. Esta versión no lo trae listo para usar** |

Para verlo en la tele hace falta un **SAROO** con mi menú: [**SAROO Link Upgrade**](https://github.com/shurBAYO/saroo-link-upgrade/blob/main/LEEME.md).

## Preguntas

**¿Hay juegos o parches?** No, ni los habrá.

**¿Haces ports?** [Cómo meter el online en tu juego](codigo/online_en_tu_juego/LEEME.md).

**¿Algo va mal?** Abre un [aviso](https://github.com/shurBAYO/saturnet/issues) y adjunta el registro: en el móvil, abre la dirección del adaptador con `/log` detrás y pulsa «Guardar». No lleva contraseñas, pero sí tu dirección local y nombres de juegos.

---

Por **shurBAYO** (Los SaturninoS). [Créditos](CREDITOS.md) · Licencia [GPL-3.0](LICENSE) · [El código](codigo/COMPILAR.md)
