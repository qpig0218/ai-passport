<p align="right">
  <a href="passport-suite.md">English</a> · <strong>简体中文</strong>
</p>

# 护照启动器套件

本分支是 FoloToy AI Passport（ESP32-C3、8 MB Flash、无 PSRAM）的单一可烧录固件。主页是启动器。每个应用都有功能菜单和设置页。全局「设置」列出同样的分应用设置。关闭「显示在主菜单」会从启动器隐藏该应用。设置保存在 NVS。Wi-Fi、BLE 和音频只在需要它们的界面打开时启动。

## 工具链

使用 ESP-IDF **6.1.1**（6.0.1 或更新）。上游 `main` 文档仍写 5.5.3；本分支采用 [FoloToy/folo-ai-passport-xiaozhi](https://github.com/FoloToy/folo-ai-passport-xiaozhi) 的 IDF 6 板级接法（ST7789、ES8311、CW2017、ADC 三键）。BSP 链接 IDF 6 拆分后的驱动组件。

Mac 上 SDK 位于 `~/esp/esp-idf-v6.1.1` 时：

```bash
. ~/esp/esp-idf-v6.1.1/export.sh
idf.py set-target esp32c3
idf.py -p /dev/cu.usbmodemXXXX build flash monitor
```

`idf.py flash` 写入 bootloader、分区表和应用，不是全片擦除。从 `0x0` 烧录合并镜像可能重置 NVS。`storage` FAT 分区在首次启动且为空时格式化。

## 分区

| 分区 | 偏移 | 大小 | 用途 |
| --- | ---: | ---: | --- |
| nvs | `0x9000` | 24 KB | 设置、识别证文本、Tesla 私钥 |
| phy_init | `0xF000` | 4 KB | PHY |
| factory | `0x10000` | 3 MB | 应用程序 |
| badgeimg | `0x310000` | 320 KB | 两张 240x320 RGB565 识别证底图，槽位 `0x310000` 与 `0x336000` |
| storage | `0x360000` | 约 4.6 MB | 便条、照片、ICS 缓存 |

## 应用

界面文案是繁体中文，可在设置里改成英文。

| 应用 | 行为 | 无硬件时已检查 |
| --- | --- | --- |
| 启动器与设置 | 三键菜单：动作、开关、数值、枚举、文本。亮度、休眠、待机、语言、热点、电量、关于，以及每个应用的设置。 | 菜单与设置主机测试 |
| 识别证 | 正面是满版照片，叠细状态栏、琥珀色「职称 // 学历」、压缩英文字体的英文姓名，以及分隔线下方的中文姓名。背面是台湾手机条码 Code 39。左右键翻页。可用 BLE GATT `0xFFF1`-`0xFFF6` 或开放热点 `192.168.4.1` 编辑。网页把头像封面裁成 160×213。 | 条码格式与 Code 39 测试。实机扫描、手机编辑和照片排版未验证 |
| 语音便条 | 录音、列表、播放、删除。PCM 存在 FAT。默认 4 秒、16 kHz，避免整段占用 RAM。变声在播放时生效，也可写入文件头。在多数界面长按「上」可立刻录音（可关）。 | 变声步进测试。录音连续性未验证 |
| 番茄钟 | 工作/休息计时，运行时降低背光，阶段切换时短促蜂鸣。倒计时按经过的秒数减少。 | 计时主机测试 |
| 相簿 | 浏览最多六张 120x160 RGB565。热点页面在浏览器里缩放后上传。空位是暖色渐变。 | 仅文件格式 |
| 行事历 | 今日议程、月历、农历、节气、干支，以及简表建除宜忌。SNTP 时区 `CST-8`。主画面「行事历」还会用 NVS 里的 `wifi_ssid`、`wifi_pass` 和 `cal_ics_url` 拉取 HTTPS ICS，把 `Z` 时间换成台北时间，并缓存 15 分钟。 | 农历样例。`20260731T020000Z` 为 10:00，`20260731T200000Z` 为 08-01 04:00 |
| 小游戏 | 贪吃蛇，上键左转、下键右转。画面按蛇身和食物坐标绘制格子。最高分在 NVS。 | 步进与撞墙测试 |
| 待机 | 时钟、农历、下一行程、电量，然后按键可唤醒的深睡。 | 深睡顺序沿用 BSP。实机唤醒未验证 |
| Tesla 钥匙 | 仍可在 NVS 生成 P-256。走近开锁、走远上锁和钥匙卡注册都没有实现。指令菜单不会发出帧。 | 主机测试仍覆盖 VIN 和无签名组帧。签名会话是下面的阻塞项 |
| NFC 名片 | 板上零件是被动 NXP NTAG213（用户区 144 字节）。天线线圈和丝印 `NFC` 就是这枚标签。没有 PN532、ST25 或 RC522，也没有接到 MCU 的 SPI 或 I2C（I2C 只有 ES8311 `0x18` 和 CW2017 `0x63`）。名片页组一条放得进 144 字节的 `text/vcard` NDEF，并显示完整 vCard 的二维码；确定键改成 LINE 链接二维码。手机写一次标签之后，贴一下就能读，MCU 可以是关的。 | NDEF TLV 不超过 144 字节 |
| 手机通知 | Apple Notification Center Service 客户端。徽章以 `AI-Passport` 广播，供 iPhone 配对，然后扫描 ANCS 并把标题和正文按新到旧列出来。Android 没有 ANCS。 | 无主机测试。需要已配对的 iPhone |
| 硬件测试 | 色块与背光、按键电压记录、蜂鸣、电量、Wi-Fi 扫描列表、BLE 广播，以及浅睡或深睡。这些页面使用启动器界面，不打开原来的像素演示壳。 | 原有演示主机测试 |

## 字体

菜单和中文正文用 Noto Sans CJK TC Bold 22 px（4 bpp），行高收到 26 px，一屏仍能放下六行。小状态字用 Share Tech Mono 16 px。识别证上的大号英文姓名用 Bebas Neue 44 px。三套都是 SIL Open Font License 1.1，许可文本在 `assets/fonts/`。完整字库文件不入库。`tools/gen_ui_fonts.py` 用来重建点阵。

中文覆盖是点阵子集，不是运行时 TTF。内容是 `main/` 里的全部非 ASCII，加上 [hermitdave/FrequencyWords](https://github.com/hermitdave/FrequencyWords) 2018 年台湾词表（`content/2018/zh_tw/zh_tw_50k.txt`）里最常见的 2600 个汉字，以及 U+3000–U+303F 和 U+FF01–U+FF5E。子集以外的姓名或职称会显示成缺字方框。完整中文字库或带字形缓存的 `tiny_ttf` 放不进剩余 RAM 和 3 MB 应用分区。主标题用拉丁字母，因为 Bebas Neue 没有汉字。英文姓名为空时，中文姓名改用 22 px 字体显示。识别证上约 46 px 的中文姓名和分隔线由 `tools/make_badge_image.py` 或热点网页烤进 `badgeimg`，固件只在上面画电量和页码。槽位是空的时候，才用 22 px 中文和 44 px 英文字现场绘制。手机改了文字之后，要再上传一次该页照片才会出现在画面上。

## 农历数据

1900-2101 的月长和 1900-2100 的节气日期，用 MIT 许可的 `lunar-python`（`6tail/lunar-python`，寿星天文历算法）制表后写入固件，不包含该项目源码。宜忌是建除十二值日的简表，不是商品通书。抽查：2024-02-10 为农历正月初一且建除为「满」；2024-02-04 为立春；2023-03-22 为闰二月初一。

## NVS 密钥

Wi-Fi 和私人日历网址不入库。`tools/nvs_passport.csv` 只有占位值。命名空间 `passport`，键是 `wifi_ssid`、`wifi_pass`、`cal_ics_url`。在本机换成真实值后，生成 24 KB 映像并写到 `0x9000`。这次写入会覆盖整个 NVS，包括设置、Tesla 私钥和识别证文字。

```bash
python $IDF_PATH/components/nvs_flash/nvs_partition_generator/nvs_partition_gen.py generate tools/nvs_passport.csv secrets.bin 0x6000
esptool.py --chip esp32c3 -p PORT write_flash 0x9000 secrets.bin
```

不要提交填好的 CSV 或 `secrets.bin`。

## Tesla 阻塞项

签名车辆会话没有实现，所以这版固件不会开锁、上锁或开后备箱，也不会假装已经发出。三件事挡住了它：

1. NFC 零件是被动 NTAG213。MCU 读不了 Tesla 钥匙卡，因此不能把原车钥匙卡贴在徽章上完成注册。
2. 车辆只接受已认证的 VCSEC 会话：ECDH，`K = SHA1(shared X)[:16]`，AES-GCM 个性化指令，会话信息的 HMAC，以及 counter/epoch。BLE 服务 `00000211`，写 `00000212`，通知 `00000213`，还要按 MTU 分片。`tesla_proto` 能为主机测试摆好这些字段，但这里没有派生会话密钥，也没有加密一条实车指令。无签名的帧会被拒绝。
3. 走近开锁和走远上锁需要持续的 BLE 广播和 RSSI。NimBLE 只开了一条连接，还要和 ANCS 共用，并且没有 PSRAM。

## 内存

同一时间只打开一个重界面。录音按 512 采样分块，不把整段放进 RAM。照片和头像各用一块 RGB565，离开界面即释放。Wi-Fi 与 NimBLE 进入时启动、退出时停止。识别证底图从 `badgeimg` 映射显示，不把 240x320 帧复制进 RAM。ESP-IDF 6.1.1 的 `idf.py size`：Flash 代码 `.text` 1,504,804 字节，`.rodata` 1,120,272 字节，镜像合计 2,753,891 字节。DRAM 占用 157,039 / 321,296 字节（48.88%），剩余 164,257。应用 2,754,272 字节，位于 3 MB 的 factory 分区内，剩余 391,456 字节（12%）。无 PSRAM，内部 RAM 仍是上限。
