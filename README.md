# AI Passport 啟動器

ESP32-C3（8 MB Flash、無 PSRAM）單一韌體。開機是主選單，用三顆按鍵進入各個應用。每個應用有自己的功能選單和設定頁；全域「設定」也能進到同一個設定。關閉「顯示於主選單」會把該應用從主畫面藏起來。設定存在 NVS。

介面預設繁體中文，可改成英文。

## 在 Mac 上燒錄

ESP-IDF 需為 **6.1.1**（至少 6.0.1）。若安裝在 `~/esp/esp-idf-v6.1.1`：

```bash
. ~/esp/esp-idf-v6.1.1/export.sh
cd ai-passport
idf.py set-target esp32c3
idf.py -p /dev/cu.usbmodemXXXX build flash monitor
```

把 `XXXX` 換成 `ls /dev/cu.usb*` 看到的連接埠。這條命令會寫入 bootloader、分區表和應用程式，不會做全片抹除。從 `0x0` 燒錄合併映像可能清掉 NVS；要保留設定時用上面的分段 `idf.py flash`。識別證底圖改放在 `badgeimg`（`0x310000` 與 `0x336000`）之後，`storage` 會在下一次開機重新格式化，便條、相簿和行事曆快取會清空。

行事曆的 Wi-Fi 和 ICS 網址放在 NVS 命名空間 `passport`，鍵是 `wifi_ssid`、`wifi_pass`、`cal_ics_url`。倉庫裡的 `tools/nvs_passport.csv` 只有占位值。在自己的電腦改好之後再產生映像，不要把填好的檔案提交：

```bash
python $IDF_PATH/components/nvs_flash/nvs_partition_generator/nvs_partition_gen.py generate tools/nvs_passport.csv secrets.bin 0x6000
esptool.py --chip esp32c3 -p PORT write_flash 0x9000 secrets.bin
```

寫入 `0x9000` 會蓋掉整個 NVS，包含設定、Tesla 金鑰和識別證文字。

用一張照片產生兩個槽並寫入（不要把私人照片放進版本庫）：

```bash
python3 tools/make_badge_image.py photo.jpg --style A --slot 0 -o slot0.bin \
  --font-cjk /path/NotoSansCJKtc-Black.otf \
  --font-display ~/fonts/BebasNeue-Regular.ttf \
  --font-mono ~/fonts/ShareTechMono-Regular.ttf
python3 tools/make_badge_image.py photo.jpg --style B --slot 1 -o slot1.bin \
  --font-cjk /path/NotoSansCJKtc-Black.otf \
  --font-display ~/fonts/BebasNeue-Regular.ttf \
  --font-mono ~/fonts/ShareTechMono-Regular.ttf
esptool.py --chip esp32c3 -p /dev/cu.usbmodemXXXX write_flash \
  0x310000 slot0.bin 0x336000 slot1.bin
```

更完整的應用說明、分區表、農曆資料來源與尚未上機驗證的項目見 [docs/assets/passport-suite.md](docs/assets/passport-suite.md)。

## 主選單

| 項目 | 做什麼 |
| --- | --- |
| 識別證 | 正面是滿版照片，上面疊公司、電量、職稱、大寫英文姓名和中文姓名。背面是台灣手機條碼（`/` 加 7 碼，Code 39）。左右鍵翻頁。可用藍牙或熱點網頁 `192.168.4.1` 修改，頭像會裁成 160×213。預設樣本是廖家德 / Chia-Te Liao，CTO，The One AITech 本一科技。 |
| 語音便條 | 錄音、清單、播放、刪除，檔案在 Flash。可變聲。多數畫面長按「上」可立刻錄音。 |
| 番茄鐘 | 工作與休息計時，畫面變暗時繼續走，階段切換有短提示音。 |
| 相簿 | 左右瀏覽照片。用熱點網頁上傳；尚未上傳時是色塊占位。 |
| 行事曆 | 今日行程、月曆、農曆、節氣、干支、宜忌。Wi-Fi 對時（台北時區）。主選單的行事曆會用 NVS 裡的 Wi-Fi 和 ICS 網址拉取 HTTPS 日曆，並把 UTC 換成台北時間。 |
| 小遊戲 | 三鍵可玩的蛇。上鍵左轉、下鍵右轉。 |
| 待機 | 時鐘、農曆、下一件事、電量，逾時後深眠，按鍵喚醒。 |
| Tesla 鑰匙 | 可以在 NVS 產生 P-256。走近開鎖、走遠上鎖、以及把 Tesla 鑰匙卡貼在徽章上註冊，都沒有做。指令畫面只說明原因，不會假裝已經送出。 |
| NFC 名片 | 板載是被動 NTAG213，天線和絲印 `NFC` 就是這枚標籤，沒有接到 MCU。名片頁組好 NDEF，並用 QR 當備援。用手機寫入一次之後，別的手機貼上去就能存聯絡人。確定鍵切換 LINE 連結。 |
| 通知 | 和 iPhone 配對後讀取 ANCS，列出 App 通知。Android 不支援。 |
| 硬體測試 | 原本的螢幕、按鍵、音訊、電池、Wi-Fi、藍牙、低功耗測試頁。 |
| 設定 | 亮度、休眠、語言、熱點、電量、關於，以及各應用設定。 |

## English

This branch is one firmware image for the AI Passport handheld. The home screen is a launcher. Each app has its own function menu and settings page, and global Settings links to those same pages. Build with ESP-IDF 6.1.1:

```bash
. ~/esp/esp-idf-v6.1.1/export.sh
idf.py set-target esp32c3
idf.py -p /dev/cu.usbmodemXXXX build flash monitor
```

Details, the partition map, the lunar-data source, and what still needs a device or a car are in [docs/assets/passport-suite.md](docs/assets/passport-suite.md).
