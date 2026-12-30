# Build the Wi-Fi adapter

[Back](../README.md) · [Español](ADAPTADOR.md)

Install [the menu](https://github.com/shurBAYO/saroo-link-upgrade) first: the Wi-Fi is picked from there.

> ⚠️ **Do you have a shop-bought BlueRetro? Do not flash this on it.** Its pins are different and you could damage it.

## What you need

- A **SEGA Saturn** with a **SAROO**, firmware **0.9**. I tested it on a clone SAROO.
- A **classic ESP32** (ESP32-WROOM-32 chip, 30 or 38 pin board). The ESP32-S3, S2, C3 and C6 **will not do**.
- An **8-channel level shifter**, bidirectional, 5 V to 3.3 V. It has HV, LV and GND written on it.
- A **Saturn controller extension cable** you can cut. The shorter the better.
- A soldering iron and a **multimeter**.
- A **small SD card** to try it on.

## Step 1. Flash the ESP32

1. Keep the ESP32 on its own, **not connected to anything of the Saturn**.
2. Download [`ADAPTADOR.zip`](../ADAPTADOR.zip) and unzip **all** of it.
3. Connect the ESP32 to the PC with a USB cable that carries data. Charge-only ones will not do.
4. Double-click **`GRABAR_ADAPTADOR.bat`** and follow what it says. If Windows warns you, press "More info" and "Run anyway".
5. When it says **DONE**, take the USB out.

It cannot see the ESP32? Try another cable. If nothing changes, install your board's driver: [CP210x](https://www.silabs.com/developer-tools/usb-to-uart-bridge-vcp-drivers) or [CH340](https://www.wch-ic.com/downloads/CH341SER_EXE.html). If it stays at "Connecting", hold the board's BOOT button.

<details><summary>Mac and Linux</summary>

`pip install esptool`, and from the `firmware` folder:

    esptool --chip esp32 write-flash 0x1000 bootloader.bin 0x8000 partitions.bin 0xe000 boot_app0.bin 0x10000 saturnet.bin

</details>

## Step 2. Build the adapter

![Wiring drawing](montaje_en.png)

### Three rules first

1. **Never the PC's USB and the Saturn at the same time.** To flash it again, unplug the adapter from the console first.
2. **Do not trust the colours.** This guide's are those of my cable, and each maker uses its own.
3. **The ESP32 runs at 3.3 V and the Saturn at 5 V.** Do not connect the Saturn straight to the ESP32: that is what the shifter is for.

### Find each wire

The plug that goes into the console has 9 contacts in a row. +5V (1) is at one end and ground (9) at the other.

1. Cut the extension cable and keep the half that **goes into the console**. Strip the wires and keep them apart.
2. **Ground (9).** With the console **off** and the cable in port 2, set the multimeter to continuity. Touch the outer metal of the console's AV connector with one probe and try the wires with the other. The one that beeps is ground.
3. **+5V (1).** Make sure the wires are apart and turn the console on. In DC volts, with the black probe on the ground wire, look for the one that gives **about 5 V**. Do not bridge two wires with the probe. Turn the console off.
4. **The rest.** Unplug the cable. In continuity, find which wire goes to each contact of the plug, counting **from the +5V one: 1, 2, 3...** up to ground, which is 9. Write it all down.

This is **my** cable. **The number is the console port's pin** each wire goes to. If yours has the same colours it is probably the same, but **measure at least +5V and ground** before you solder:

![The plug and my cable's colours](conector_en.png)

### The connections

The number is always **the pin of the console's controller port**, counting from the +5V one. It is not a pin of the ESP32 or the shifter.

| Console pin | Shifter, HV side | Shifter, LV side | ESP32 | Colour in my cable |
|---|---|---|---|---|
| **1** (+5V) | **HV** | – | **VIN** (5 V) | blue |
| **9** (ground) | **GND** | **GND** | **GND** | white |
| – | – | **LV** | **3V3** | – |
| **4** (TH) | HV1 | LV1 | **D22** | orange |
| **5** (TR) | HV2 | LV2 | **VP** (GPIO36) | red |
| **6** (TL) | HV3 | LV3 | **RX2** (GPIO16) | brown |
| **7** (D3) | HV4 | LV4 | **D25** | yellow |
| **2** (D1) | HV5 | LV5 | **D19** | green |
| **3** (D0) | HV6 | LV6 | **D21** | black |
| **8** (D2) | not used: insulate its end | | | grey |

- The +5V wire goes to **two places**: HV and VIN.
- The ESP32's 3V3 goes **only to LV**.
- Any channel will do, as long as what goes in at HV1 comes out at LV1, and so on.

### Check before you turn it on

With everything unplugged and the multimeter in continuity:

- **VIN to GND:** no steady beep.
- **VIN to 3V3:** no beep.
- **3V3 to GND:** no steady beep.

If any of them beeps, **do not plug it in** and go over your soldering.

## Step 3. Turn it on and pick the Wi-Fi

1. Take the USB out, plug the adapter into **port 2** and turn the Saturn on.
2. In a few seconds the top of the screen shows it is connected to the adapter.
3. Press **START** and then **R** until the **Wi-Fi** tab.
4. Pick your network, press **A** and type the password with the pad. It has to be **2.4 GHz** Wi-Fi: the ESP32 does not see 5 GHz ones.
5. When an address such as `192.168.1.50` shows at the top, you have Internet. It is remembered.

**Rather use your phone?** With no Wi-Fi saved, the adapter makes a network called `SATURNET`, password `saturnet`. Join it, open `http://192.168.4.1` and pick your network there.

## Step 4. Discord (optional)

Your profile will show what you are playing and for how long.

1. On the Saturn: **START** and then **R** until the **Discord** tab.
2. Press **A**. A code of letters shows.
3. On your phone or PC, go to **https://discord.com/activate** with your account and type the code.
4. Press **Authorize**. The TV shows that it is linked, and your name.
5. **Not on your profile?** In Discord: Settings → **Activity Privacy** → turn on sharing your activity.

You do not have to create anything on Discord, nor give the adapter your password. It only asks to set your status: it reads no messages and no friends. To undo it, press **X** twice on that tab.

Discord does not document this way of setting the status, so it may stop working if they change it.

## If something fails

| What happens | What to check |
|---|---|
| The menu says it is disconnected | That the adapter is in port **2**. Go over pins 4, 6 and 7 (Saturn to ESP32) and 2 and 3 (ESP32 to Saturn) |
| The ESP32's light does not turn on | The +5V wire to VIN, and ground |
| It restarts or drops the Wi-Fi | Measure VIN with everything on. Under 4.5 V, shorten the cable. A 470 µF capacitor, 10 V or more, between VIN and GND helps too, stripe to GND |
| My network is not there | It has to be 2.4 GHz |
| Settings shows dashes "-" | `saroocfg.txt` is missing from the `SAROO` folder. It comes with the SAROO's firmware 0.9 |
| The menu does not start | Put your old `ssfirm.bin` back and tell me which SAROO and firmware you have |

**To ask for help:** on your phone, open the address on the TV with `/log` after it (for example `http://192.168.1.50/log`), press "Save" and attach that file. The log has no passwords, but it does have your local address and game names.
