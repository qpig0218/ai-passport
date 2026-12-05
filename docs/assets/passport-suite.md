<p align="right">
  <a href="passport-suite.zh_CN.md">简体中文</a> · <strong>English</strong>
</p>

# Passport launcher suite

This branch is a single flashable firmware for the FoloToy AI Passport
(ESP32-C3, 8 MB flash, no PSRAM). The home screen is a launcher. Every app
has a function menu and a settings page. Global Settings lists the same
per-app settings. An enable toggle hides an app from the launcher. Settings
are stored in NVS. Wi-Fi, BLE, and audio start only while the screen that
needs them is open.

## Toolchain

Build with ESP-IDF **6.1.1** (6.0.1 or newer). Upstream `main` documents
5.5.3; this branch follows the IDF 6 board port used by
[FoloToy/folo-ai-passport-xiaozhi](https://github.com/FoloToy/folo-ai-passport-xiaozhi)
for the same ST7789, ES8311, CW2017, and ADC-button wiring. The BSP links
the IDF 6 split driver components (`esp_driver_gpio`, `esp_driver_spi`,
`esp_driver_ledc`, `esp_driver_i2c`, `esp_driver_i2s`).

On a Mac with the SDK at `~/esp/esp-idf-v6.1.1`:

```bash
. ~/esp/esp-idf-v6.1.1/export.sh
idf.py set-target esp32c3
idf.py -p /dev/cu.usbmodemXXXX build flash monitor
```

`idf.py flash` writes the bootloader, partition table, and app without a
full-chip erase. A merged image at `0x0` can reset NVS. The `storage` FAT
partition is formatted on first boot when empty.

## Partition map

| Partition | Offset | Size | Role |
| --- | ---: | ---: | --- |
| nvs | `0x9000` | 24 KB | settings, badge text, Tesla private key |
| phy_init | `0xF000` | 4 KB | PHY |
| factory | `0x10000` | 3 MB | application |
| badgeimg | `0x310000` | 320 KB | two 240x320 RGB565 badge frames, slots at `0x310000` and `0x336000` |
| storage | `0x360000` | about 4.6 MB | memos, photos, ICS cache |

## Apps

| App | What it does | Verified without hardware |
| --- | --- | --- |
| Launcher and Settings | Three-button menus: action, toggle, number, enum, text. Brightness, sleep, idle, language, Wi-Fi hotspot, battery, about, and every app's settings. | Menu and settings host tests |
| Badge | Front is a full-bleed photo with a slim status line, an amber `title // credentials` line, the Latin name in a condensed display face, and the Traditional Chinese name under a divider. Back is the Taiwan e-invoice carrier as Code 39. Left and right flip pages. Edit over BLE GATT `0xFFF1`-`0xFFF6` or the open hotspot page at `192.168.4.1`. The phone page cover-crops the avatar to 160x213. | Carrier and Code 39 tests. On-device scan, phone edit, and the photo layout are unverified |
| Voice memo | Record, list, play, delete. PCM files on FAT. Default length 4 s at 16 kHz so the chunk buffer stays small. Pitch presets change playback (and can be stored in the file header). Hold Up from most screens starts a memo when that shortcut is enabled. | Pitch-step host test. Audio continuity is unverified |
| Pomodoro | Work/break timer, dimmed backlight while running, short beep on phase change. The countdown follows elapsed seconds. | Timer host test |
| Album | Browse up to six 120x160 RGB565 images. The hotspot page resizes a photo in the browser and uploads it. Empty slots are warm gradients. | Not host-tested beyond the file format |
| Calendar | Today agenda, month grid, lunar date, solar term, sexagenary cycle, and a compact suitable/avoid list from the twelve day-officer cycle. SNTP uses `CST-8`. ICS URL and extra events come from the hotspot page and are cached on FAT. | Lunar dates 2024-02-10, 2024-02-04, 2024-04-04, 2023-03-22, 2025-01-29 and a small ICS sample |
| Game | Snake with relative turns (Up left, Down right). The board is drawn from the snake and food cells. Best score in NVS. | Step/collision host test |
| Idle | Clock, lunar line, next event, battery, then deep sleep with key wake. | Sleep path reuses the BSP deep-sleep order. On-device wake is unverified |
| Tesla key | P-256 key in NVS via PSA Crypto. VIN check and BLE local-name hash. Builds vehicle-command frames for add-key (present-key / whitelist) and for lock, unlock, wake, trunk, charge port, and charge state. | Frame bytes and VIN rules. **Needs a real car** for radio session and owner card tap |
| NFC | Explains the passive NTAG213, shows a vCard QR, and tells the user to write the tag from a phone. Optional PN532 read-only driver is Kconfig `PASSPORT_PN532_READER`, off by default. No card cloning. | NDEF size for the default profile |
| Hardware tests | Display color and backlight, button ADC log, tone, battery, a Wi-Fi scan list, BLE advertise, and light or deep sleep. These pages use the launcher shell. | Existing demo host tests. The launcher pages are not the pixel demo shell |

## Typography

Menus and Chinese body text use Noto Sans CJK TC Bold at 22 px (4 bpp), with the line box tightened to 26 px so six rows still fit. Small status text uses Share Tech Mono at 16 px. The badge's large Latin name uses Bebas Neue at 44 px. All three are SIL Open Font License 1.1; the license texts are in `assets/fonts/`. The full font files are not in the repository. `tools/gen_ui_fonts.py` rebuilds the bitmap subsets.

Chinese coverage is a bitmap subset, not a live TTF. It includes every non-ASCII character in `main/` plus the 2,600 most frequent Traditional Chinese characters from the 2018 Taiwan list in [hermitdave/FrequencyWords](https://github.com/hermitdave/FrequencyWords) (`content/2018/zh_tw/zh_tw_50k.txt`), and the CJK punctuation ranges U+3000–U+303F and U+FF01–U+FF5E. Names or titles outside that subset show a placeholder box. A full CJK face, or `tiny_ttf` with a glyph cache, does not fit the remaining RAM and the 3 MB app partition together. The hero line is Latin because Bebas Neue has no Han glyphs. When the Latin name is empty, the Chinese name is shown in the 22 px face instead.

## Lunar data

Month lengths for 1900-2101 and solar-term dates for 1900-2100 were tabulated
from the Shou-Xing algorithm through the MIT-licensed `lunar-python` package
(`6tail/lunar-python`). The firmware stores the dates, not that project's
code. The suitable/avoid lines are a short original mapping of the twelve
day officers, not a commercial almanac. Sample checks: 2024-02-10 is lunar
2024-01-01 and day-officer index Full; 2024-02-04 is Start of Spring;
2023-03-22 is the leap second month.

## Memory

Only one heavy screen is active. Voice uses a 512-sample chunk instead of a
multi-second RAM buffer. Photos and the avatar are one RGB565 buffer freed
when the screen closes. Wi-Fi and NimBLE are started on entry and stopped on
exit. Static badge captions are baked into the `badgeimg` frames by
`tools/make_badge_image.py` or the hotspot page. The firmware maps that flash
and draws only the battery readout and the page pill on top, because a 46 px
CJK face for arbitrary edited names does not fit in the remaining application
partition. When a slot is empty, the same strings are drawn with the 22 px
CJK face and the 44 px display face. String edits from the phone are stored
in NVS immediately and appear in the picture the next time that page's photo
is uploaded. `storage` is reformatted the first boot after this partition
move, which clears memos, album photos, and the cached calendar.
`idf.py size` for this firmware: flash code `.text` 1,484,110 bytes, flash
data `.rodata` 1,098,728 bytes, total image 2,711,877 bytes. DRAM uses
154,087 bytes (47.96%) of 321,296, leaving 167,209. The application binary
is 2,712,032 bytes, leaving about 434 KB in the 3 MB factory partition.
