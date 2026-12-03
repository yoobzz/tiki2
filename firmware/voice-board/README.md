# Voice board: open Xiaozhi with the `tiki-zzpet` board

The ZZPET voice board (Spotpear "ESP32-S3-AI-Dog": ESP32-S3, 16 MB flash, 8 MB PSRAM) is Tiki's voice and hearing.
Instead of the closed factory firmware it runs open [xiaozhi-esp32](https://github.com/78/xiaozhi-esp32) with an extra board, `tiki-zzpet`.
The conversation state goes over Wi-Fi straight to the Tiki screen (`tiki.local`, UDP 4210); no computer in between.

## Files

| file | what |
|---|---|
| `tiki-zzpet.patch` | all changes against xiaozhi-esp32 at the commit in `WERSJA.txt`: the board folder plus small edits in `CMakeLists.txt`, `Kconfig.projbuild` and `application.cc` |
| `board/` | the same board sources as plain files, for reading |
| `zbuduj.sh` | build (ESP-IDF release/v6.1); sets the wake word |
| `wgraj.sh` | finds the board by its USB serial number, backs up the whole flash, flashes |
| `sprawdz_pieska.py` | prints the port of the board (needs `PIESEK_MAC`) |

## Build and flash

```bash
cd firmware/voice-board
git clone https://github.com/78/xiaozhi-esp32
git -C xiaozhi-esp32 checkout a73e9a7e266e3196d1368ba46c30bee0d81f0a64
git -C xiaozhi-esp32 apply ../tiki-zzpet.patch
IDF=~/esp/esp-idf-v6.1 ./zbuduj.sh
PIESEK_MAC=AA:BB:CC:DD:EE:FF ./wgraj.sh
```

- `zbuduj.sh` builds with Polish language and the wake word "tiki" (MultiNet7, pinyin `ti ji`, threshold 10). Change it with `SLOWO="..." POKAZ="..." PROG=..`; `SLOWO=hiesp` keeps the standard "Hi ESP".
- `wgraj.sh` saves a full 16 MB flash backup to `kopie/` first (skip with `BEZ_KOPII=1`). **The backup holds your Wi-Fi password in plain text: never share it.** NVS (Wi-Fi, device ID) is kept.
- First start: if the board opens its own Wi-Fi setup network, join it with a phone and enter your Wi-Fi. If it says an activation code, enter it in the xiaozhi.me console.

## Pins (read from the factory firmware over JTAG)

| what | GPIO |
|---|---|
| microphone, standard I2S (not PDM): WS / SCK / DIN | 4 / 5 / 6 |
| speaker, I2S TX: DOUT / BCLK / LRCK | 7 / 15 / 16 |
| 4 × WS2812 lamp | 8 |
| status WS2812 | 48 |
| 5 servo headers | 12, 13, 14, 17, 18 (header 4 = GPIO17, header 2 = GPIO13, header 5 = GPIO18) |
| touch on the head (active high) | 10 |
| BOOT | 0 |

## What the board does in Tiki

- **TALK**: the switch on the BOOT pads. Hold to listen, release to get the answer. A click during start-up opens Wi-Fi setup.
- **Touch on the head**: tap to start or stop a conversation without holding.
- **Light line** (`tiki_pasek.cc`, `TIKI_PASEK 1`): 5 LEDs of a WS2812 strip on servo header 4 (GPIO17). That header is then not a servo port.
- **Status LED** (GPIO48): red while listening, blue while speaking, green while connecting.
- **Lamp** (4 LEDs on GPIO8): voice controlled through MCP tools `self.lamp.*`.
- **Servos** (`tiki_serwa.cc`, `TIKI_SERWA 1`): MCP tools `self.servo.set_angle` and `self.servo.wiggle`.
- **Robot body** (`tiki_robot.cc`, `TIKI_ROBOT 1`): Tiki on wheels (`robot/`). Text commands go to the Arduino Uno of the robot over UART (TX only, 38400 baud) on servo header 5 (GPIO18), which is then not a servo port. MCP tools `self.robot.drive`, `self.robot.gesture` (dance, bow), `self.robot.lights`, `self.robot.stop`. The conversation state (listening, speaking) and the emotion from the server go to the robot by themselves, so its lights and wheels react. Test from a computer: UDP 4211 `{"t":"robot","c":"J 40 0 1500"}`. Set `TIKI_ROBOT 0` for Tiki without the robot.
- **To the screen**: UDP lines on `tiki.local:4210`: `STATE: listening|speaking|idle|...`, heard text (`>>`), spoken text (`<<`), emotion, and the real speaker level for the mouth (`TIKI_POZIOM 1`). If `tiki.local` does not resolve, packets go out as broadcast.
- **From the screen**: JSON lines on UDP 4211, e.g. `{"t":"glosnosc","v":0..100}` sets the volume. No password: use only on your home network.
- **Own echo**: the wake word is ignored for 1.5 s after the speaker played something (`application.cc`).
- **OTA name** `tiki-zzpet`: the xiaozhi.me server has no such board, so it will not replace this firmware with an "update".
- `tiki_muzyka.cc` (UDP 4212) plays audio frames sent by a separate bridge on a computer. The bridge is not in this repo.

Comments in the code are in Polish.
