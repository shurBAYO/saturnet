# Adding online vs to your game

[Español](LEEME.md) · For people who make Saturn ports, patches or translations.

## First: what have you got?

| Your case | What to do | How hard |
|---|---|---|
| **A port or a game of yours, with its source code** | Use this library. It is for you | Medium |
| **A translation of a game that already had online** (NetLink or XBAND) | Do not use the library. Its modem has to be moved: [section 5](#5-games-that-already-had-online) | Hard |
| **A translation of a game with no online** | This library has to go into the game by reverse engineering: [section 6](#6-games-with-no-online-and-no-source-code) | Very hard |

The adapter only carries data from one console to the other. **It does not make a game online by itself.**

## 1. How it works

The match is not sent, **the pads are**. Both consoles run the same game with the same buttons, and the same thing happens on both. The library does the calling, waiting, connecting and repeating of what gets lost, and gives you both pads on each step.

It is for **two players** only. The adapter sits in port 2, so each player uses the pad in port 1.

## 2. Try it before you touch your game

`ejemplo/SNEJEMPLO.BIN` is a tiny game that already works.

1. Copy `SNEJEMPLO.BIN` to the card's `/SAROO/BIN` folder, on both consoles.
2. In the SAROO's menu: **Load binary**, and pick it.
3. For the console that will call, open `http://<its adapter's address>/directa` on your phone and enter the other adapter's address. Each one's address is at the top of the menu.
4. Press **A** (wait) on one and **B** (call) on the other.

That is for the same house. Over the Internet, whoever waits has to open **TCP 65432** and **UDP 20001** on the router towards the adapter, and the other enters that public IP.

## 3. Put it in your game

Copy these four files into your project: `saturnet_p2.c`, `saturnet_p2.h`, `saturnet_vs.c` and `saturnet_vs.h`. They take about 3.7 KB of program and 1 KB of memory. No dynamic memory, no second processor.

**Connecting:**

```c
#include "saturnet_vs.h"

vs_empieza(calling, "#100#", 6, 0x53, counter);  // calling: 1 calls, 0 waits. 0x53: a number of yours
int e;
while ((e = vs_vuelta()) < VS_JUGANDO) {         // once a frame
    draw_state(e);                               // looking, calling, waiting...
    wait_vblank();
}
if (e != VS_JUGANDO) { vs_cuelga(); back_to_menu(); }

my_seed = vs_semilla();                          // the same on both consoles
set_up_match();
```

**Playing.** Where you used to read both pads, now:

```c
u16 p1, p2;
int r = vs_mandos(read_pad_1(), &p1, &p2);
if (r < 0) { /* cut off */ }
if (r) {                          // both pads are here: one step
    move_the_match(p1, p2);
    vs_suma(sum_of_what_matters());
}
draw();                           // when r is 0, the same is drawn again
wait_vblank();
```

The pad's 16 bits are whatever you like, as long as both consoles use the same. **Call `vs_mandos` once a frame, also if you run at 30 or 20 pictures per second**: when `r` is 0, wait for the next one.

**Whom to call:**

| Number | What it does |
|---|---|
| `"#192168001050#"` | Calls 192.168.1.50. Always 12 digits, with zeros |
| `"#100#"` | Calls the address set on the adapter's `/directa` page. You need no keyboard in the game |

Finding a player automatically through a server **is not open to new games yet**.

## 4. The rules that keep both matches the same

This is the hard part. The match may only depend on **the seed and the pads**.

- **Random numbers:** start from `vs_semilla()`. Do not use the clock or counters that run in the menu. If you also draw random numbers for decoration (smoke, sparks), use another generator for that.
- **A step is a step.** No skipping steps when the game is slow, and no moving things by real time.
- **CD loading:** it does not take the same on both. Load everything before going on, and do not let the match move by how long it takes. If a load lasts over 10 seconds without calling `vs_mandos`, the call is cut: call `vs_mandos` while you load, with the pad at 0.
- **Uninitialised memory:** clear it.
- **Options, characters and difficulty:** pick them once connected and through `vs_mandos`, as if they were part of the match.
- **Pause and reset:** also from the pads `vs_mandos` gives, never straight from yours.

**Do this first, before you connect anything:** record the pads of one match and play it again with them on the same console. If it does not come out identical, the game is not ready for online. It is the cheapest test and the one that finds most bugs.

When `vs_separados()` gives 1, the matches are no longer the same. To find out why, keep each step's sum and look for the first one that differs.

### The delay

What you press is seen a few steps later, the same on both. A short delay is felt less but stops more often.

| Ping between the two | Delay to start with |
|---|---|
| same house | 4 |
| about 60 ms | 5 |
| about 130 ms | 6 |
| about 200 ms | 7 |

They come from a simulation on a PC with a steady Internet. On bad Wi-Fi, add one or two. `vs_esperas()` tells how many frames were lost waiting.

### What it costs

Each `vs_mandos` talks to the adapter once, which I estimate at **about 5 ms** of a frame's 16.7. **Measure it in your game**: if time is short, run it while the second processor or the VDP1 are working.

- Do not call it from an interrupt while another call is halfway.
- The SMPC cannot read port 2 while you play. When you ask for the pads (INTBACK), set bits 7 and 6 of IREG1 to 1. `ejemplo/main.c`, function `mando()`, does it.
- `vs_cuelga()` gives port 2 back to the pads.

## 5. Games that already had online

NetLink and XBAND games already know how to play between two consoles. They only have to talk to the adapter instead of the modem:

1. Search the disc for whatever uses address `0x25895001`, the modem's, with a register every 4 bytes.
2. See what the game expects: send a byte, get a byte, know if there is a call, hang up.
3. Replace those routines with ones that use `saturnet_p2.c`: `sn_manda`, `sn_lee`, `sn_hay_llamada`, `sn_cuelga`, with one `sn_visita` each time round. If you only want the adapter, they fit where the old ones were. If you want the modem to keep working, see below.
4. Look for copies: the same routine may be in the connection menu, in the match's library and in the executable.
5. **With a SAROO, take out anything that writes to `0x25FE00B0`** (ASR0). Some discs put `0x21` there and stay black.
6. If the image has 2352 bytes per sector, rebuild the EDC and ECC of the sectors you change.

The adapter behaves as a Hayes modem: `AT`, `ATE0`, `ATDT...`, `RING`, `ATA`, `CONNECT 14400`, `NO CARRIER`, `+++`, `ATH0`.

### Working with both: modem and adapter

You do not have to remove the modem. Leave its routines as they are, put the new ones in free memory and choose when the online mode starts:

```c
int adapter = 0;
sn_empieza();
for (int i = 0; i < 180 && !adapter; i++) {     // about 3 seconds
    sn_visita();
    adapter = sn_listo();
    wait_vblank();
}
if (!adapter) sn_suelta();                      // none: port 2 goes back to the pads and the modem is used
```

Then, wherever the game uses the modem: if `adapter` is 1, the new routines; if it is 0, its own. **This has not been tried in a game yet.**

**If your translation is of one of these games, talk to us first**: several are already done, and it is a matter of joining both patches. If the game carries someone else's patch, ask them for permission.

## 6. Games with no online and no source code

You have to find in the game: where it reads the pads, the main loop, the random number generator and about 5 KB of free memory. Then this library goes in, and reading the pads is replaced by `vs_mandos`. Start with section 4's test of replaying a match: if it fails, stop there.

## 7. Sharing it

- **Share only the patch**, never the game. And have it check that the copy is the right one before touching it.
- Say in your README that the SATURNET adapter is needed.
- The four `saturnet_*` files are **MIT**: you can put them in your game and you do not have to publish your code. Just include the text of `LICENSE-MIT` with what you share. The rest of the package is GPL-3.0-only.

## What is tested and what is not

- **On a PC:** the library against the adapter's real code, 14 tests out of 14 (delays, up to 30 % loss, noise on the cable, cut calls). Run them with `python3 prueba_pc/prueba.py`.
- **In an emulator:** the example, between two Saturns, over 2,300 steps without coming apart.
- **Not tested yet: on a real Saturn.** If you try it, tell me how it goes and send the adapter's log (`/log`).

To build the example: `cd ejemplo && make`. It needs `sh-elf-gcc`. The library only asks for `memset`.
