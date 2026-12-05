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
| storage | `0x310000` | 约 5.0 MB | 便条、照片、头像、ICS 缓存 |

## 应用

界面文案是繁体中文，可在设置里改成英文。

| 应用 | 行为 | 无硬件时已检查 |
| --- | --- | --- |
| 启动器与设置 | 三键菜单：动作、开关、数值、枚举、文本。亮度、休眠、待机、语言、热点、电量、关于，以及每个应用的设置。 | 菜单与设置主机测试 |
| 识别证 | 正面是满版照片，叠细状态栏、琥珀色「职称 // 学历」、压缩英文字体的英文姓名，以及分隔线下方的中文姓名。背面是台湾手机条码 Code 39。左右键翻页。可用 BLE GATT `0xFFF1`-`0xFFF6` 或开放热点 `192.168.4.1` 编辑。网页把头像封面裁成 160×213。 | 条码格式与 Code 39 测试。实机扫描、手机编辑和照片排版未验证 |
| 语音便条 | 录音、列表、播放、删除。PCM 存在 FAT。默认 4 秒、16 kHz，避免整段占用 RAM。变声在播放时生效，也可写入文件头。在多数界面长按「上」可立刻录音（可关）。 | 变声步进测试。录音连续性未验证 |
| 番茄钟 | 工作/休息计时，运行时降低背光，阶段切换时短促蜂鸣。倒计时按经过的秒数减少。 | 计时主机测试 |
| 相簿 | 浏览最多六张 120x160 RGB565。热点页面在浏览器里缩放后上传。空位是暖色渐变。 | 仅文件格式 |
| 行事历 | 今日议程、月历、农历、节气、干支，以及简表建除宜忌。SNTP 时区 `CST-8`。ICS 网址和手工行程来自热点页面并缓存在 FAT。 | 农历样例与一小段 ICS |
| 小游戏 | 贪吃蛇，上键左转、下键右转。画面按蛇身和食物坐标绘制格子。最高分在 NVS。 | 步进与撞墙测试 |
| 待机 | 时钟、农历、下一行程、电量，然后按键可唤醒的深睡。 | 深睡顺序沿用 BSP。实机唤醒未验证 |
| Tesla 钥匙 | PSA Crypto 生成 P-256 并写入 NVS。校验 VIN 并计算 BLE 广播名。组 vehicle-command 帧：加钥匙（present-key / 白名单）以及开锁、上锁、唤醒、后备箱、充电口、充电状态。 | 帧字节与 VIN 规则。**需要实车** 验证会话和原车钥匙卡确认 |
| NFC | 说明板载被动 NTAG213，显示 vCard 二维码，并提示用手机写入。可选 PN532 只读驱动由 Kconfig `PASSPORT_PN532_READER` 控制，默认关闭。不克隆卡片。 | 默认名片的 NDEF 长度 |
| 硬件测试 | 色块与背光、按键电压记录、蜂鸣、电量、Wi-Fi 扫描列表、BLE 广播，以及浅睡或深睡。这些页面使用启动器界面，不打开原来的像素演示壳。 | 原有演示主机测试 |

## 字体

菜单和中文正文用 Noto Sans CJK TC Bold 22 px（4 bpp），行高收到 26 px，一屏仍能放下六行。小状态字用 Share Tech Mono 16 px。识别证上的大号英文姓名用 Bebas Neue 44 px。三套都是 SIL Open Font License 1.1，许可文本在 `assets/fonts/`。完整字库文件不入库。`tools/gen_ui_fonts.py` 用来重建点阵。

中文覆盖是点阵子集，不是运行时 TTF。内容是 `main/` 里的全部非 ASCII，加上 [hermitdave/FrequencyWords](https://github.com/hermitdave/FrequencyWords) 2018 年台湾词表（`content/2018/zh_tw/zh_tw_50k.txt`）里最常见的 2600 个汉字，以及 U+3000–U+303F 和 U+FF01–U+FF5E。子集以外的姓名或职称会显示成缺字方框。完整中文字库或带字形缓存的 `tiny_ttf` 放不进剩余 RAM 和 3 MB 应用分区。主标题用拉丁字母，因为 Bebas Neue 没有汉字。英文姓名为空时，中文姓名改用 22 px 字体显示。

## 农历数据

1900-2101 的月长和 1900-2100 的节气日期，用 MIT 许可的 `lunar-python`（`6tail/lunar-python`，寿星天文历算法）制表后写入固件，不包含该项目源码。宜忌是建除十二值日的简表，不是商品通书。抽查：2024-02-10 为农历正月初一且建除为「满」；2024-02-04 为立春；2023-03-22 为闰二月初一。

## 内存

同一时间只打开一个重界面。录音按 512 采样分块，不把整段放进 RAM。照片和头像各用一块 RGB565，离开界面即释放。Wi-Fi 与 NimBLE 进入时启动、退出时停止。ESP-IDF 6.1.1 的 `idf.py size`：Flash 代码 `.text` 1,482,370 字节，`.rodata` 1,093,008 字节，镜像合计 2,704,409 字节。DRAM 占用 153,663 / 321,296 字节（47.83%），剩余 167,633。应用 2,704,560 字节，位于 3 MB 的 factory 分区内，约剩 441 KB。中文点阵是 Flash 的主要增量。无 PSRAM，内部 RAM 仍是上限。
