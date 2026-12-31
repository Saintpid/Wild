# n001se licensing

n001se is free software under the GNU General Public License, version 3 only (`GPL-3.0-only`,
full text in `LICENSE`). It is built on [FiMba-1](https://github.com/jadamsowers/fm1-fimba) by Adam Sowers (@jadamsowers) (and through it FoMni, X0X and Felucca), and keeps their
licence. If you distribute n001se, or firmware derived from it, you must give your recipients its
complete corresponding source under the same licence.

## Where the code comes from

| What | Origin | Licence |
| --- | --- | --- |
| Platform: `firmware/hal/`, `firmware/loader/`, `firmware/src/{libc,lcd,gfx,usb,storage,ota,midi_uart}.c`, `firmware/crt0.S`, `firmware/app.ld`, `tools/` (build, package, install, rescue, font), `web/fm1*.js` | [Felucca](https://github.com/hugelton/Felucca), Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments, as changed for [X0X](https://github.com/charlesvestal/fm1-x0x) and [FoMni](https://github.com/charlesvestal/fm1-fomni) (USB names changed here) | GPL-3.0-only |
| `firmware/src/app/{panel,plat_fm1,main_fm1}.c`, `firmware/src/main.c`, `host/n001se_host.c`, the frame of `firmware/src/app/ui.c` (bands, knobs, autosave) and `project.c` | adapted from FiMba-1 (itself from FoMni, X0X and Felucca) | GPL-3.0-only |
| `firmware/src/dsp/fastmath.h` (kept for its test; the engine does not use it) | FoMni / X0X | GPL-3.0-only |
| `web/emu/` (FiMba-1's browser version, not yet ported: it still builds the kalimba) | FiMba-1 | GPL-3.0-only |
| Platform tests (`tests/host/{fastmath,encoder,uac,trs}_test.c`, `tests/{storage,ota,ldr}_test.c`, `tests/install_test.py`) | FoMni / Felucca | GPL-3.0-only |
| The simulated FM-1 for the web installer's tests (`tests/web/fake_fm1.mjs`) and the installer panel's protocol use (`web/fm1ota.js`, `web/fm1pkg.js`, inlined into the page) | Felucca's `web/test_web.mjs` and update modules, by way of FoMni's web installer | GPL-3.0-only |
| The USB-MIDI host: `firmware/src/usb_host.c`, `firmware/src/usb_host_desc.h`, `tests/host/usb_host_test.c`, the host additions in `firmware/hal/fm1_usb.h` | [felucca-bsp](https://github.com/hugelton/felucca-bsp) (commit 9baba54), ported from [Melodee](https://github.com/keremimo/melodee), Copyright (C) 2026 Kerem Kilic (Ellic Studio), Adrien Tibi (Recursive Field Instruments); changes for Wild marked "(Wild)" | MPL-2.0 (<https://mozilla.org/MPL/2.0/>), GPL-compatible: the firmware as a whole stays GPL-3.0-only |
| `firmware/src/app/fire.c` (the AKAI Fire), its scenario `tests/scenarios/fire.kal` | Wild | GPL-3.0-only |
| Everything else: the FM engine, the sequencer and the effects (`firmware/src/dsp/{n001se,nfm,nseq,nfx}.{c,h}`), the UI's instrument, `tests/host/n001se_test.c`, `tests/scenarios/` | n001se | GPL-3.0-only |

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Barlow Semi Condensed (The Barlow Project Authors), the UI face | SIL OFL 1.1 | `assets/fonts/BarlowSemiCondensed-*.ttf`, `assets/fonts/Barlow-OFL.txt` |
| Terminus (Dimitar Toshkov Zhekov), an alternative font set | SIL OFL 1.1 | `assets/fonts/ter-u*.bdf`, `assets/fonts/Terminus-LICENSE.txt` |
| The acid line's calibration (`firmware/src/dsp/nacid.c`): the knob ranges, Env Mod's measured mapping, the VCA's envelope and de-clicker, the filters around the ladder and the 303 square, after Open303 by Robin Schmidt, by way of X0X's port (`bass303.c`, charlesvestal/fm1-x0x) | MIT (Open303), GPL-3.0-only (X0X) | <https://sourceforge.net/projects/open303/> |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package; no SDK files are in this tree | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments. "M-VAVE" and "FM-1" are
trademarks of their respective owners. n001se is independent firmware, not affiliated with, endorsed
by or supported by any of them.

## Radio

n001se never enables the Bluetooth / Wi-Fi radio of the hardware.
