# Phosphor development setup (Windows)

Setup for building and flashing **Phosphor** on a clean Windows 10 PC.
Phosphor is firmware for the Waveshare ESP32-S3-Touch-LCD-3.49, a 640×172 touch bar.
The supported build is `build.sh` with Arduino CLI and ESP32 core **3.3.12**.

Commands that compile run in **Git Bash**, inside the Phosphor directory.
Commands that flash a `COMx` port run in **PowerShell**.

Upstream tree: <https://github.com/melihkoray/phosphor>
In that clone, `build.sh` is at the repository root.
In the `esp32_s3_lcd` checkout, the same directory is `phosphor/`.

## Hardware

- Board: [Waveshare ESP32-S3-Touch-LCD-3.49](https://www.waveshare.com/esp32-s3-touch-lcd-3.49.htm).
  Tested on **V2** (V2 sticker on the case, **Rev1.1** printed on the PCB). V1 is untested.
- A USB-C cable that carries data.
- A 2.4 GHz Wi-Fi network. The ESP32-S3 joins 2.4 GHz only.
- A phone on that network, for the setup portal and `http://<name>.local/settings`.

The board uses the ESP32-S3 native USB port. Windows 10 enumerates it with the built-in USB serial driver once that port is visible.

Back-edge buttons after the firmware is running:

| Button | Short press | Hold |
|---|---|---|
| PWR | Screen off / on | 3 s on battery: power off |
| BOOT | Brightness | 5 s: forget Wi-Fi and open setup again |
| RESET | Restart | — |

The board is required to flash and run. Compile works without it.

## Tools to install

Leave about **3 GB** free. The ESP32 core and the first `build/` folder use most of that.
Clone into a short path such as `C:\Projects\phosphor`. A very deep path can break the ESP32 build on Windows.

| Tool | Role | How |
|---|---|---|
| Git for Windows | Source, version string, and Git Bash | <https://git-scm.com/download/win> |
| arduino-cli | Compile and USB upload | <https://arduino.github.io/arduino-cli/installation/> or `winget install ArduinoSA.CLI` |
| Python 3 | Asset pack (`tools/pack_assets.py`) | <https://www.python.org/downloads/windows/>. Tick **Add python.exe to PATH** and **Install pip** |
| esptool | Write `assets.bin` after a USB upload | `py -3 -m pip install esptool` |

Close the installer windows, then open a **new** PowerShell and a **new** Git Bash so both see the updated `PATH`.

```powershell
arduino-cli version
py -3 --version
esptool version
git --version
```

If `esptool version` fails, the Python `Scripts` directory is missing from `PATH`. Either add it, or call `py -3 -m esptool` in the flash commands below.

`build.sh` calls `python3`. The Windows installer provides `python.exe` and `py.exe`. In Git Bash, once:

```bash
mkdir -p "$HOME/bin"
printf '#!/usr/bin/env bash\nexec python "$@"\n' > "$HOME/bin/python3"
chmod +x "$HOME/bin/python3"
echo 'export PATH="$HOME/bin:$PATH"' >> "$HOME/.bashrc"
```

Open a new Git Bash window and check:

```bash
python3 --version
arduino-cli version
```

Windows 10 includes `curl.exe`. Git Bash uses that for a later Wi-Fi upload.

These arrive with the steps below, so they are not separate installers:

- The Xtensa compiler, ESP32 headers, and the core’s uploader, from `arduino-cli core install`.
- U8g2 **2.36.18**, WiFiManager **2.0.17**, and SensorLib **0.3.1**, installed by `./build.sh` into `Documents\Arduino\libraries`. That step needs the network.
- ESP32-audioI2S and QRCode, already in `libraries/` in the git clone.

`firmware/secrets.h` is optional. The sketch compiles without it.

## 1. Clone

Git for Windows defaults to converting shell scripts to CRLF, and Bash then stops on `build.sh`. Keep Unix line endings for this clone:

```bash
git clone --config core.autocrlf=input https://github.com/melihkoray/phosphor.git C:/Projects/phosphor
cd /c/Projects/phosphor
```

For the existing `esp32_s3_lcd` tree, use that copy of the Phosphor directory instead:

```bash
cd /c/Projects/esp32_s3_lcd/phosphor
```

## 2. Install the ESP32 core

Do this once, online, **before** the first `./build.sh`. The script does not install the core.

```bash
arduino-cli config init
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.3.12 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core list
```

`core list` must show `esp32:esp32 3.3.12`. The download is about 1 GB and lands under `%LOCALAPPDATA%\Arduino15\packages\esp32`.

## 3. What the build is

Board options inside `build.sh`:

```text
esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,CDCOnBoot=cdc
```

That is an ESP32-S3 with 16 MB flash, OPI PSRAM, and USB CDC serial on boot.

`firmware/partitions.csv` replaces the menu partition scheme:

| Name | Offset | Size | Role |
|---|---|---|---|
| nvs | 0x9000 | 20 KB | Wi-Fi, theme, brightness |
| otadata | 0xe000 | 8 KB | which app slot boots |
| app0 / app1 | 0x10000 / 0x490000 | 4.5 MB each | firmware (OTA slots) |
| assets | 0x910000 | 6 MB | read-only pictures (`build/assets.bin`) |
| ffat | 0xF10000 | 896 KB | settings the device writes |
| coredump | 0xFF0000 | 64 KB | crash dump |

Compile flags, also listed in `firmware/build_opt.h`:

- `-DBOARD_TOUCH349` — required. The sketch stops without it.
- `-DAUDIO_NO_FLAC -DAUDIO_NO_OPUS -DAUDIO_NO_VORBIS` — stations are MP3 and AAC.
- `-DFW_VERSION=\"...\"` — `PHOSPHOR_VERSION` if set, otherwise `git describe --tags --always`, otherwise `dev`.

A successful build writes:

- `build/firmware.ino.bin` — app image (USB app slot and OTA)
- `build/phosphor-full.bin` — bootloader + partition table + `boot_app0` + app, written at offset `0x0`
- `build/assets.bin` — packed `assets/`, written at `0x910000`

`build/` and `*.bin` are gitignored.

## 4. Optional OTA token

Wi-Fi update, rename, and Wi-Fi reset stay off until the firmware is built with a token.

```bash
cp firmware/secrets.h.example firmware/secrets.h
```

Edit `firmware/secrets.h`:

```c
#define OTA_TOKEN "a-long-random-string"
```

`firmware/secrets.h` is gitignored. The string in this file and the string already flashed on the board must match. After any change, flash once over USB before using OTA again. Leave the token empty when you only flash over USB.

## 5. Compile

Git Bash, from the Phosphor directory, online the first time (library index):

```bash
./build.sh
```

The script installs the three Library Manager libraries, compiles `firmware/`, writes `phosphor-full.bin`, and packs assets. The first compile is slow.

Fixed version string:

```bash
PHOSPHOR_VERSION=dev ./build.sh
```

Expect the ending to look like:

```text
Version: <git describe>
Built: build/firmware.ino.bin (app), build/phosphor-full.bin (full flash image, write at 0x0),
       build/assets.bin (asset pack, write at 0x910000)
```

Later compiles still call `arduino-cli lib install`. A PC with no network can fail on that line even after the libraries are cached.

## 6. Find the COM port

1. Unplug the board.
2. In PowerShell: `arduino-cli board list`
3. Plug the USB-C cable into a port on the PC.
4. Run `arduino-cli board list` again. The new port is the board. With USB CDC it usually shows as **USB JTAG/serial debug unit** on `COM5`, `COM6`, and so on.

If the port is missing:

- Use another cable and another USB socket on the PC.
- Hold **BOOT**, plug the cable in, then release BOOT.
- Close anything that already has the port open (serial monitor, Arduino IDE, a previous `esptool`).
- In Device Manager, an unknown device with vendor id `303A` needs the Espressif USB JTAG/serial driver from Espressif’s Windows serial-connection page. After that driver is installed, list the boards again.

## 7. Flash over USB

`./build.sh COM5` does not flash. The script treats an argument that starts with `/dev/` as a serial port, and any other argument as an OTA hostname. A Windows `COMx` name takes the OTA path.

PowerShell, after a successful build, with your real port:

```powershell
cd C:\Projects\phosphor

$fqbn = "esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,CDCOnBoot=cdc"

arduino-cli upload --fqbn $fqbn --port COM5 --input-dir build firmware

esptool --chip esp32s3 --port COM5 write_flash 0x910000 build/assets.bin
```

The upload writes the app, plus the bootloader and partition table the core includes. The second command writes the pictures. Without `assets.bin`, scenes fall back to the plain drawing.

A full image, for a first bring-up or a corrupted flash:

```powershell
esptool --chip esp32s3 --port COM5 write_flash 0x0 build/phosphor-full.bin
esptool --chip esp32s3 --port COM5 write_flash 0x910000 build/assets.bin
```

NVS stays at `0x9000`, so a normal `arduino-cli upload` keeps Wi-Fi, theme, and brightness. A full erase clears them.

## 8. Serial log

`firmware/firmware.ino` opens USB serial at **115200**. Opening the port resets the chip. That is normal for USB CDC.

```powershell
arduino-cli monitor -p COM5 -c baudrate=115200
```

Quit with `Ctrl+C` before the next upload. Windows allows one program on the COM port.

Frame times on screen are a compile flag. Add `-DPHOSPHOR_FRAME_DEBUG` to `DEFINES` in `build.sh` and rebuild. `GameRunner.cpp` draws them only in that build.

## 9. First boot

With no saved Wi-Fi, the panel shows a network such as `Phosphor-Setup-1A2B` and a QR code. The setup portal is
non-blocking: a tap on that screen puts the gadget back on while the access point stays open in the background.

1. Join that network from a phone. There is no password. “No internet” is expected.
2. If the setup page stays closed, turn off mobile data and open `http://192.168.4.1`.
3. Pick the 2.4 GHz network, enter the password, set **Device name** to something short (`desk`), and save.
4. Rejoin home Wi-Fi. Open `http://desk.local/settings`. If `.local` fails, use the IP shown in **Settings → Wi-Fi** on the board (tap the header of the network list for the IP and the QR code).
5. Set city (weather and timezone come from Open-Meteo), language, clock, and radio there. Settings live in the FAT partition and survive restarts and app updates.

After that the board boots straight to the clock: it joins the saved network in the background and never opens the
setup portal by itself (if the network is down, the gadget works offline and the board retries every 30 seconds).
To change networks without a phone, open **Settings → WI-FI** on the board: it lists nearby networks (strongest
first), a tap joins an open or remembered one, and a secured network without a remembered password opens an
on-device keyboard (letters, capitals, digits and symbols; tap the password field to show the typed characters).
The last five joined networks are remembered in NVS; a check mark beside a name in the list means the board knows
its password and the tap joins at once without the keyboard.

Hold BOOT for 5 seconds (or hold twice on the WI-FI item) to forget the saved Wi-Fi and open the setup portal again.
The list on the board keeps working in setup mode and the remembered networks stay, so one tap reconnects to a known
network; the setup access point stays up in the background for the phone.

## 10. Day-to-day loop

1. Edit under `firmware/`.
2. Git Bash: `./build.sh`
3. PowerShell: `arduino-cli upload ...` and, after any change under `assets/`, the `esptool` write of `build/assets.bin`.
4. Monitor the serial port, or:

```powershell
curl http://desk.local/status
```

`GET /status` is JSON (IP, page, battery, and more). Other local HTTP calls:

| Request | Effect |
|---|---|
| `GET /status` | JSON status |
| `GET /screen` | Current frame, raw RGB565, 640×172 |
| `POST /page` with `name=clock\|radio\|weather\|timer\|study\|...` | Show that page |
| `POST /cmd` with `name=theme` `arg=vfd\|c64\|amiga\|atari` | Change the look |
| `POST /cmd` with `name=app` `arg=fener\|blackjack\|runner\|...\|close` | Open or close an app |
| `POST /cmd` with `name=wifi` `arg=scan\|connect:<ssid>[\|<password>]\|clear` | Scan for networks, or join one (same as tapping it in Settings → WI-FI) |
| `GET /api/settings` | Settings as `key=value` lines |
| `POST /api/settings` | Same body; header `X-Phosphor: 1` is required |
| `POST /update` | App binary; header `X-Token: <OTA_TOKEN>` |
| `POST /assets` | `assets.bin`; same token |

Anyone on the same Wi-Fi can change page, radio, and brightness. Settings writes need the `X-Phosphor` header. OTA, rename, and Wi-Fi reset need the token. Keep the board off the public internet.

## 11. OTA after the token is on the device

Flash once over USB with `secrets.h` included in the build. After that, Git Bash:

```bash
./build.sh desk.local
```

The script reads `OTA_TOKEN` from `firmware/secrets.h`, posts `build/firmware.ino.bin` to `http://desk.local/update`, waits until `/status` answers, then posts `build/assets.bin` to `/assets`. A board that still has the pre-1.1 partition table has no assets slot. Flash that board over USB.

## 12. Where to change the software

| Path | What it is |
|---|---|
| `firmware/firmware.ino` | `setup` / `loop`, clock sync from the compile timestamp, buttons |
| `firmware/src/core/` | Wi-Fi (background join, setup portal, scan and connect for Settings → WI-FI), HTTP API, OTA, mDNS, audio wrapper, asset pack, Improv serial |
| `firmware/src/boards/touch349/` | This board: display, touch, buttons |
| `firmware/src/boards/touch349/gadget/` | Pages, themes, games |
| `firmware/src/hw/` | I2C and ADC |
| `assets/art/*.img` | Scene blobs packed into the assets partition |
| `design/retro-proto/convert.py` | Turns a picture into a machine-limited `.img` |
| `libraries/` | Vendored audio and QR |
| `tools/pack_assets.py` | Packs `assets/` into `PHPK` format. Names are the filename without the extension, unique, at most 23 bytes |
| `firmware/test/runner_fair_test.cpp` | Host test of the runner. It is not part of the device image |

A new tool or game is an `App` in `gadget/Apps.h`. Implement it (see `ToolApps.cpp`) and list it in `TOOLS` or `PLAY` in `Apps.cpp`. A menu page appears in the swipe ring only when it has at least one app. Tile names are at most 9 letters.

A new full page in the swipe ring is a `Mode` that `Gadget_Draws` / `Gadget_Render` handle, plus an entry in the gadget page list and a matching `POST /page` name.

Theme art: `convert.py` writes a 640×172 preview and an `.img` (RGB565 palette + RLE) that `RetroScene.cpp` reads. Put the `.img` under `assets/art/`, rebuild, and flash the asset pack. The pack format is at the top of `tools/pack_assets.py`.

## 13. Optional extras

**Scene art** needs two Python packages:

```powershell
py -3 -m pip install pillow numpy
```

**Runner fairness test** (desktop, not the device). From the Phosphor directory, with `g++` from MSYS2 or WSL:

```bash
g++ -std=c++17 -O2 -o runner_fair_test.exe firmware/test/runner_fair_test.cpp
./runner_fair_test.exe
```

**Arduino IDE.** The supported path is `build.sh`. The IDE can open `firmware/firmware.ino` because `firmware/build_opt.h` already passes `BOARD_TOUCH349`, the audio exclusions, and `FW_VERSION=\"dev\"`.

Board menu, matching the FQBN:

- Board: **ESP32S3 Dev Module**
- Flash Size: **16MB**
- Partition Scheme: any 16MB scheme; `firmware/partitions.csv` next to the sketch replaces it
- PSRAM: **OPI PSRAM**
- USB CDC On Boot: **Enabled**
- Port: the COM port from section 6

The IDE size check follows the menu scheme, often a 3 MB app slot. This firmware’s slots are 4.5 MB (`upload.maximum_size` in `build.sh` is 4718592). A sketch that fits the real table can still be rejected by the IDE. Use the CLI in that case. The IDE also does not pack or flash `assets.bin`. Run `python3 tools/pack_assets.py` and `esptool` yourself.

Point the IDE’s library path at `libraries/` as well as `Documents\Arduino\libraries`, so the vendored audio and QR libraries are the ones that compile.

## 14. When something fails

| What you see | What to do |
|---|---|
| `build.sh`: `$'\r': command not found` | Re-clone with `--config core.autocrlf=input`, or in Git Bash run `sed -i 's/\r$//' build.sh` |
| `platform not installed` / missing ESP32 core | Section 2, then `./build.sh` again |
| `python3` not found at the end of the build | Section “Tools to install”. The `.elf` may already exist; the asset pack step did not run |
| `esptool` not found after upload | `py -3 -m pip install esptool` and put `Scripts` on `PATH`, then write `build/assets.bin` at `0x910000` |
| No COM port | Data cable, another USB socket, hold BOOT while plugging in, or the Espressif `303A` driver |
| Upload says the port is busy | Quit `arduino-cli monitor` and any other serial program |
| `./build.sh COM5` talks about OTA | Flash with `arduino-cli upload --port COM5` as in section 7 |
| Compile error `Phosphor only supports the Waveshare...` | Build with `./build.sh`, which passes `-DBOARD_TOUCH349` |
| Board never joins Wi-Fi | Use the 2.4 GHz network. Open Settings → WI-FI on the board and tap the network (or hold BOOT 5 seconds and repeat setup) |
| Your network is missing from the board's Wi-Fi list | The board scans 2.4 GHz only and skips hidden networks. Make sure the router's 2.4 GHz band is on and broadcasts its name (Keenetic: Wi-Fi networks › 2.4 GHz) |
| `desk.local` does not open | Same Wi-Fi as the board. Use the IP from Settings → Wi-Fi when `.local` does not resolve |
| Scenes look like flat placeholders | The app is flashed and the asset pack is not. Write `build/assets.bin` at `0x910000` |
| OTA returns 403 or asks for `OTA_TOKEN` | USB-flash a binary built with the same `secrets.h` token you are sending |

## License

Phosphor is GPL-3.0 (`LICENSE`). Firmware you ship that includes this code stays under that license.
