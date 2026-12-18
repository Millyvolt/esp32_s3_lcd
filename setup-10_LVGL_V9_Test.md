# 10_LVGL_V9_Test setup (Windows)

Build and flash `10_LVGL_V9_Test` on a clean Windows 10 PC.
The sketch is LVGL 9 on the Waveshare ESP32-S3-Touch-LCD-3.49 (640×172 bar).
It opens a touch menu (Wi-Fi scan and join, a BLE placeholder page, and Off).

Pinned versions:

- ESP32 Arduino core **3.3.12**
- LVGL Arduino library **9.3.0**

The display driver, touch reader, and TCA9554 expander are already in the sketch (`src/`). The only library you install is LVGL. `WiFi.h` comes with the ESP32 core.

Arduino CLI and the Arduino IDE use the same core and the same `Documents\Arduino\libraries` folder. Install the core and LVGL once. Then use either tool to compile and upload.

## Hardware

- Board: [Waveshare ESP32-S3-Touch-LCD-3.49](https://www.waveshare.com/esp32-s3-touch-lcd-3.49.htm).
- A USB-C cable that carries data.
- The ESP32-S3 native USB port. Windows 10 uses its built-in USB serial driver once the port shows up.

Leave about **3 GB** free. The ESP32 core download is most of that.

## 1. Install the tools

Install one or both. A PC that will use the IDE still needs nothing else for this sketch.

| Tool | Role |
|---|---|
| [Arduino IDE 2](https://www.arduino.cc/en/software) | Boards Manager, Library Manager, Upload, Serial Monitor |
| [arduino-cli](https://arduino.github.io/arduino-cli/installation/) | Same build from PowerShell. `winget install ArduinoSA.CLI` |

Open a new terminal after installing the CLI:

```powershell
arduino-cli version
```

Python, esptool, and Git Bash are not part of this sketch.

## 2. Get the sketch

The sketch folder must keep this name, because Arduino matches the folder to the `.ino` file:

`10_LVGL_V9_Test\10_LVGL_V9_Test.ino`

On this PC that folder is:

`C:\Projects\esp32_s3_lcd\10_LVGL_V9_Test`

Copy or clone the `esp32_s3_lcd` tree onto the blank PC and keep that folder name.

## 3. Install ESP32 core 3.3.12

The sketch uses the ESP32 Arduino 3.x drivers (`driver/i2c_master.h`, `esp_lcd_*`). Do this once, online.

**Arduino IDE**

1. File → Preferences → Additional boards manager URLs:

   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`

2. Tools → Board → Boards Manager. Search `esp32`.
3. Install **esp32 by Espressif Systems**, version **3.3.12**.

**arduino-cli**

```powershell
arduino-cli config init
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.3.12 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core list
```

`core list` must show `esp32:esp32 3.3.12`. Files land in `%LOCALAPPDATA%\Arduino15\packages\esp32`.

## 4. Install LVGL 9.3.0

**Arduino IDE:** Library Manager, search `lvgl`, choose version **9.3.0**, Install.

**arduino-cli:**

```powershell
arduino-cli lib install "lvgl@9.3.0"
arduino-cli lib list
```

The library is installed under the sketchbook, normally:

`C:\Users\<you>\Documents\Arduino\libraries\lvgl`

If the IDE preferences show a different sketchbook location, that folder is the one that receives `lvgl` and `lv_conf.h`. The CLI uses the same place (`arduino-cli config get directories.user`).

## 5. Create lv_conf.h

LVGL reads `lv_conf.h` from the folder **next to** the `lvgl` library. The sketch does not contain this file.

PowerShell, with the default sketchbook:

```powershell
copy "$env:USERPROFILE\Documents\Arduino\libraries\lvgl\lv_conf_template.h" "$env:USERPROFILE\Documents\Arduino\libraries\lv_conf.h"
```

Open `lv_conf.h`. The template starts disabled. Change the first guard from:

```c
#if 0 /* Set this to "1" to enable content */
```

to:

```c
#if 1 /* Set this to "1" to enable content */
```

The 9.3.0 template already matches this sketch. Confirm these lines stayed as they are:

| Define | Value | Why |
|---|---|---|
| `LV_COLOR_DEPTH` | `16` | RGB565 panel |
| `LV_USE_OS` | `LV_OS_NONE` | The sketch calls `lv_tick_inc` and `lv_timer_handler` itself |
| `LV_USE_DRAW_SW` | `1` | Software renderer |
| `LV_DRAW_SW_SUPPORT_RGB565` | `1` | |
| `LV_DRAW_SW_SUPPORT_RGB565_SWAPPED` | `1` | Flush swaps bytes with `lv_draw_sw_rgb565_swap` |
| `LV_MEM_SIZE` | `(64 * 1024U)` | LVGL heap. Raise it if a screen fails to create objects |
| `LV_FONT_MONTSERRAT_14` | `1` | Default font, including the Wi-Fi / BLE / power symbols |
| `LV_USE_BUTTON` | `1` | |
| `LV_USE_LABEL` | `1` | |
| `LV_USE_LIST` | `1` | Wi-Fi network list |
| `LV_USE_TEXTAREA` | `1` | Password field |
| `LV_USE_KEYBOARD` | `1` | On-screen keyboard |
| `LV_USE_FLEX` | `1` | Menu layout |

`LV_USE_OS` must stay `LV_OS_NONE`. `LV_OS_FREERTOS` starts LVGL’s own task and fights the task in `lvgl_port.c`.

A build that prints `Possible failure to include lv_conf.h` is still using the disabled template or the file is in the wrong folder. The enabled file is `libraries\lv_conf.h`, beside the `lvgl` directory, not inside it.

## 6. Board settings

Framebuffers are allocated with `MALLOC_CAP_SPIRAM` (`172 × 640 × 2` bytes, two of them). OPI PSRAM has to be on, or `lvgl_port_init` asserts and the board resets.

**Arduino IDE** — Tools menu, for this board:

| Menu | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| USB CDC On Boot | Enabled |
| Flash Mode | QIO 80MHz |
| Flash Size | 16MB (128Mb) |
| Partition Scheme | Huge APP (3MB No OTA/1MB SPIFFS) |
| PSRAM | OPI PSRAM |
| Core Debug Level | Info |
| Port | the COM port from section 7 |

16MB Flash (3MB APP/9.9MB FATFS) is the other scheme that leaves a 3 MB app. The default 1.2 MB app scheme is too small once LVGL is linked.

**arduino-cli** uses this FQBN for the same menus:

```text
esp32:esp32:esp32s3:FlashSize=16M,FlashMode=qio,PartitionScheme=huge_app,PSRAM=opi,CDCOnBoot=cdc
```

## 7. Find the COM port

1. Unplug the board.
2. `arduino-cli board list` or Tools → Port in the IDE.
3. Plug the cable into a USB port on the PC.
4. List again. The new port is the board, usually **USB JTAG/serial debug unit** on `COM5`, `COM6`, and so on.

If nothing appears: use another cable and socket, hold **BOOT** while plugging in, and close any serial monitor already holding the port. An unknown device with vendor id `303A` needs the Espressif USB JTAG/serial driver.

## 8. Build and flash with arduino-cli

PowerShell:

```powershell
cd C:\Projects\esp32_s3_lcd

$fqbn = "esp32:esp32:esp32s3:FlashSize=16M,FlashMode=qio,PartitionScheme=huge_app,PSRAM=opi,CDCOnBoot=cdc"

arduino-cli compile --fqbn $fqbn .\10_LVGL_V9_Test
arduino-cli upload -p COM5 --fqbn $fqbn .\10_LVGL_V9_Test
arduino-cli monitor -p COM5 -c baudrate=115200
```

Use the COM port from section 7. Quit the monitor with `Ctrl+C` before the next upload. Windows allows one program on that port.

`Serial.begin(115200)` is in `10_LVGL_V9_Test.ino`. Opening the port resets the chip. That is normal for USB CDC.

## 9. Build and flash with the Arduino IDE

1. File → Open → `10_LVGL_V9_Test\10_LVGL_V9_Test.ino`.
2. Set the Tools menu from section 6, including the port.
3. Sketch → Upload.
4. Tools → Serial Monitor, baud **115200**.

The IDE and the CLI read the same `lv_conf.h` and the same LVGL 9.3.0. A change to that header applies to both.

There is no second flash step. The panel driver is compiled into the sketch.

## 10. What you should see

The bar shows a dark menu: status **Not connected**, then **WiFi**, **BLE**, and **Off**.

- **WiFi** scans and lists networks. An open network joins immediately. A locked network opens the on-screen keyboard.
- **BLE** opens a page with that title and Back. It does not start a BLE stack.
- **Off** turns the backlight off and drops the expander `SYS_EN` line.

With Core Debug Level at Info, the serial log includes `lvgl_port` init lines and a `Touch` line on each touch read.

## 11. Day-to-day

1. Edit the sketch.
2. Compile and upload again (CLI commands in section 8, or the IDE Upload button).
3. Watch the serial monitor.

| File | What you change |
|---|---|
| `10_LVGL_V9_Test.ino` | `setup` / `loop`. `Backlight_Testing` in `user_config.h` cycles the backlight from `loop` when set to `1` |
| `user_config.h` | Pins, 172×640 resolution, LVGL task sizes, `Rotated` |
| `lvgl_port.c` | Display init, touch, and the LVGL screens |
| `wifi_scan.cpp` | Scan and join |
| `src/axs15231b/` | AXS15231B panel driver |
| `src/tca9554/` | IO expander (reset, backlight enable, power) |
| `src/touch/` | Touch driver types |
| `src/lcd_bl_bsp/` | Backlight PWM |
| `Documents\Arduino\libraries\lv_conf.h` | LVGL features and heap. Not in the git tree |

`Rotated` in `user_config.h` is `USER_DISP_ROT_NONO` (0). The display is created as 172×640. Set `Rotated` to `USER_DISP_ROT_90` only when you want the software rotation path in `lvgl_port.c`.

## 12. When something fails

| What you see | What to do |
|---|---|
| `lvgl.h: No such file` | Section 4. Library Manager / `arduino-cli lib install "lvgl@9.3.0"` |
| `Possible failure to include lv_conf.h` | Section 5. `lv_conf.h` sits beside the `lvgl` folder and starts with `#if 1` |
| `lv_button_create` / `lv_screen_load` / `lv_list_add_button` unknown | LVGL is not 9.3.0. Install that version. LVGL 8 uses the old `lv_btn_*` names |
| `i2c_master.h` or `esp_lcd_panel_io.h` missing | ESP32 core is missing or older than 3.x. Install 3.3.12 |
| Sketch too big | Partition scheme is still the 1.2 MB default. Choose Huge APP (section 6) |
| Reboot loop, assert on the framebuffer | PSRAM is not **OPI PSRAM** |
| No COM port | Data cable, another USB socket, hold BOOT while plugging in, or the Espressif `303A` driver |
| Port busy on upload | Close the Serial Monitor |
| Blank screen, serial shows init | Backlight was turned off by the Off button, or `Backlight_Testing` is `1` and the duty is cycling. Reset the board |
| Wi-Fi list stays empty | The ESP32-S3 scans 2.4 GHz only |
