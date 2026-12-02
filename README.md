# Tiki 2

Tiki is a small pocket AI assistant. It has a face on a 2.4" screen, a TALK key on the side and a slide-in pill capsule for one day underneath.
This repo has everything for the second, flat version: the printable enclosure (66 × 27 × 129 mm), the parts list, the screen firmware and the voice board changes.

![Tiki 2](enclosure/renders/01_przod.jpg)

| | |
|---|---|
| ![exploded](enclosure/renders/04_rozlozenie.jpg) | ![back](enclosure/renders/03_tyl.jpg) |

## What is where

| folder | what |
|---|---|
| `enclosure/stl/` | 10 STL files, already oriented for printing, watertight |
| `enclosure/print/` | Bambu Studio project for the A1 (PETG, textured PEI): one full set on one plate, 2 h 36 min, 62 g |
| `enclosure/cad/` | Rhino 8 C# scripts that build the whole model, STEP of all printed parts, Blender render script |
| `enclosure/renders/` | renders |
| `BOM.csv` | parts list |
| `docs/druk-i-montaz.md` | print and assembly notes (Polish) |
| `firmware/display-c3/` | screen firmware (Arduino, ESP32-C3) |
| `firmware/voice-board/` | patch for open Xiaozhi with the `tiki-zzpet` board (ESP-IDF, ESP32-S3) |
| `robot/` | Tiki on legs: a two-wheeled balancing robot with Tiki as its head (CadQuery model, STL, Bambu A1 projects, Arduino Uno firmware; notes in Polish) |
| `stacja/` | programming station: one click on a USB stick turns an Xubuntu PC (e.g. a NUC without a keyboard) into a machine that builds and flashes all the boards, driven from the Claude phone app over Remote Control; it also copies the sliced robot prints onto the printer's SD card (notes in Polish) |

## How it works

- The **voice board** (ZZPET / Spotpear ESP32-S3-AI-Dog) runs [xiaozhi-esp32](https://github.com/78/xiaozhi-esp32) with our board definition. It listens, talks and sends the conversation state (listening, speaking, what was said, emotion) over Wi-Fi as UDP packets to `tiki.local:4210`.
- The **screen** (2.4" ESP32-C3 board) draws the face and the menus and reacts to these packets. It also sets the volume of the voice board over UDP 4211.
- The **TALK key** on the left side presses a 6 × 6 mm switch wired to the BOOT pads of the voice board: hold to talk, release to get the answer.
- Five **WS2812 LEDs** from a strip light the line above the four capsule chambers through a 0.6 mm thin wall.

## Printing

PETG, 0.2 mm layers, 3 walls, 20 % infill, no supports. The light pipe is clear TPU, 100 % infill.

| file | qty | orientation | notes |
|---|---|---|---|
| 01_glowa_przod (front shell) | 1 | front face down | |
| 02_glowa_plecy (back shell) | 1 | back face down | |
| 03_probka_okna (window fit test) | 1 | front face down | **print first**, about 20 min |
| 04_kapsula (capsule) | 7 | bottom down | one per weekday |
| 05_klapka_1..4 (flaps) | 7 each | face down | |
| 06_klawisz_mow (TALK key) | 1 | cap down | |
| 07_swiatlowod_tpu (light pipe) | 1 | upright | clear TPU |

**Print 03 first.** It is a cut-out of the front wall with the window, the glass pocket, the C3 board clips and the mic and LED tubes. Put your panel and board in it and check that the image fills the window. The position of the image on the glass is taken from a standard 2.4" panel. If yours differs, change `AA_GORA` (and if needed `PANEL_H`, `PANEL_T`) at the top of `enclosure/cad/tiki2.csx` and rebuild.

Bambu Studio may show a "floating cantilever" warning for the front shell. It comes from the ceilings of the TALK and USB-C holes (short bridges) and the rounded edges at the bed.

## Rebuilding the model (Rhino 8)

1. Open a new Rhino document and tag it, so the script never touches your other files: run `RhinoDoc.ActiveDoc.Strings.SetString("tiki", "tiki2");` in a C# script.
2. Run in a C# script (or through the Rhino MCP):
   ```csharp
   #load "<repo>/enclosure/cad/tiki2.csx"
   output.AppendLine(Buduj(true));   // true = also write STL files to ~/Desktop/tiki2_stl/
   ```
3. Weld and check the STL files: `python3 enclosure/cad/stl_spaw.py ~/Desktop/tiki2_stl/*.stl`, then `python3 enclosure/cad/stl_szczelnosc.py ~/Desktop/tiki2_stl`.

All dimensions are constants at the top of `tiki2.csx`. Comments are in Polish.

`render_blender.py` renders the pictures in Blender (Cycles): export the parts as OBJ into `cad/czesci/` with a `lista.tsv` (number, layer, colour, name) and put a face image `twarz.png` next to the script.

## Firmware

**Screen (ESP32-C3).** Needs the esp32 Arduino core 3.x and the U8g2 library (fonts only).

```bash
arduino-cli compile --upload -p <port> --fqbn esp32:esp32:esp32c3:PartitionScheme=min_spiffs firmware/display-c3/awatar_lcd
```

Wi-Fi: copy `sekrety.example.h` to `sekrety.h` and fill it in, or leave it out: after a minute without Wi-Fi the screen opens its own network "Tiki" with a setup page at 192.168.4.1.

**Voice board (ESP32-S3).** See `firmware/voice-board/README.md`.

## License

[CC BY-NC-SA 4.0](LICENSE): you can print, change and share it, but not sell it, and changes are shared under the same license.
`firmware/voice-board` is a patch for xiaozhi-esp32, which is MIT licensed; the upstream code keeps its MIT license.
