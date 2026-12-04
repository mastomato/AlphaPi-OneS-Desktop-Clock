# AlphaPi One S · 深色桌面时钟双固件

> 一块 ESP32-S2 桌面设备，两套固件共存：**ota_0 = 小智语音（自定义深色时钟页 + 中文天气 + 配网页）**，
> **ota_1 = 网络收音机（M2b 日期色版）**。长按 D 键在两个槽之间互切，Wi-Fi 配置共用，互不干扰。

本项目与 [AlphaPi-OneS-4in1](https://github.com/mastomato/AlphaPi-OneS-4in1) 使用不同的分区布局，请使用对应项目的刷机包。

## 功能与按键

| 入口 | 功能 |
|---|---|
| 小智主页 | 深色时钟、中文天气、三天预报 |
| 主页短按 A | 小智语音对话，也支持语音唤醒 |
| 主页短按 B | 桌面游戏 |
| 主页短按 C | 万年历 |
| 主页短按 D | 倒计时、节拍器和秒表 |
| 主页长按 D | 切换到收音机。收音机主页长按 D 可切回小智 |
| 浏览器打开设备 IP | Wi-Fi、天气和收音机设置 |
| 收音机 | M2b 日期色界面、睡眠定时、网页添加电台与自定义排序 |

## 硬件

| 项目 | 规格 |
|---|---|
| 主控 | ESP32-S2（单核 240 MHz，2 MB 外挂 PSRAM） |
| 屏幕 | 160×128 ST7735 SPI |
| 音频 | N32 协处理器，半双工 UART @ 460800，24 kHz / 8 bit 无符号 PCM |
| 输入 | 4 键（A / B / C / D），长按 D 切换小智 / 收音机 |
| Flash | 8 MB，双 OTA 槽（0x20000 / 0x310000） |

## 界面预览

所有界面按 160×128 实机像素绘制（放大展示）。屏幕截图源文件在 [docs/screens/](docs/screens/)。

### 小智槽（ota_0）

**桌面时钟页** — 深色 `#0E1420`，左「日期 / 大字时间 / 城市」+ 右「天气图标 / 温度 / 天气」，
底部三天预报（今 / 明 / 后）：

| 已配置天气（v11 B 版定稿） | 未配置天气位置（显示 IP + 设置提示） |
|---|---|
| ![首页时钟](docs/screens/01-home-clock.png) | ![未配置天气](docs/screens/02-home-no-weather.png) |

**小智对话** — 待机 / 唤醒聆听 / 对话气泡三态（同一套深色主题）：

![小智三态](docs/screens/08-xiaozhi-idle-listen-chat.png)

### 收音机槽（ota_1）— M2b 日期色版（v16 新配色）

| 播放中 · LIVE | 缓冲中 · WAIT | 已暂停 · STOP |
|---|---|---|
| ![播放](docs/screens/03-radio-live.png) | ![缓冲](docs/screens/04-radio-wait.png) | ![暂停](docs/screens/05-radio-stop.png) |

| 静音 · MUTE | 电台列表 | v15 原配色对照 |
|---|---|---|
| ![静音](docs/screens/06-radio-mute.png) | ![电台列表](docs/screens/07-radio-station-list.png) | [配色总览](firmware/v16/extras/M2b日期色版-预览总览.png) |

四个按键块与电台名用日期色 `#7186A0`，LIVE / 电台图标等暖色为播报色 `#FFD27A`，
频谱高条 / 选中行用青 `#8FE3F0` —— 即 v16 相对 v15 的唯一变化。

### 统一设置页（2026-12-01 版：深色 tab 结构）

配网 + 天气位置 + 网络收音机整合到一个页面，配网与天气定位同页；STA / AP 两种网络模式下看到的是同一页面。
打开 `http://192.168.1.9/` 即可看到「AlphaPi One S 设置」，顶部 Wi-Fi / 天气 / 收音机三个 tab，
配色参考 4合1 统一为深色（`#0E1420/#FFD27A/#8FE3F0/#7186A0`），但不照搬游戏页等内容。
「附近网络」旁新增「扫描附近 WiFi」按钮。配网只需一次——保存时同步写入收音机的 NVS namespace，
长按 D 切到收音机即可直接联网。

![统一设置页 STA/AP 两态](docs/screens/09-web-settings-dev.png)

> 上图是早期两栏预览稿（配网 + 天气），发布版在其基础上增加了「③ 网络收音机」一栏并统一了深色主题。
> 原始预览稿（含逐项说明与坐标参数）：[docs/统一设置页预览-20261112.html](docs/统一设置页预览-20261112.html)。
> 收音机的电台列表 / 自定义电台地址仍有独立 token 鉴权，需在收音机自身页面设置，三合一页只做状态展示。

## 最新发布

**[v16 · 2026-12-04 稳定性更新](https://github.com/mastomato/AlphaPi-OneS-Desktop-Clock/releases/tag/v16-20261120)** · [刷机说明](firmware/v16/README.md)

- 修复小智 GIF 表情解码失败后仍尝试绘制越界帧的问题。实机确认能进入聆听、播完约一分钟的回复，单轮纯待机观测越过此前约两分钟的复位点。偶发重启仍在观察。
- 已安装 12-03 桌面工具版及配套资源的设备，只需更新 `xiaozhi.bin`。较早的 v16 还需更新 `generated_assets.bin`。以下为 12-01 的双镜像更新记录。

- `firmware/v16/` — 六段式完整刷机包（bootloader / 分区表 / otadata / 小智 / 收音机 / 资源包），
  含一键刷机脚本、浏览器 web flasher、md5 校验清单与配色预览。
- **2026-12-01**：`xiaozhi.bin`（md5 `92c14403…`）换成配网修复 + 深色 tab 设置页 + 语音唤醒（模型放 assets 分区，
  主程序不含模型）版；`radio.bin`（md5 `f0e18da3…`）换成三功能版（本机睡眠定时 / 网页添加电台 /
  自定义排序）+ 定时字库修复 + 网页深色。11-20 的两个镜像留作 `extras/xiaozhi-v16-1120回滚.bin`
  和 `extras/radio-v16-m2b回滚.bin`。已刷过 v16 的设备**只需单刷 `0x20000` 与 `0x310000` 两个 app**
  （`flash_update.bat`），其余四段不用动。
- **2026-11-20**（历史）：`xiaozhi.bin` 首次就地更新，修复白底 + 卡顿、新增三合一设置页、配网共享。
- 想快速上手，直接看 [firmware/v16/README.md](firmware/v16/README.md) 的「刷机前必做」和「六段文件与地址」。
- **`source/`** — 小智槽完整源码（ESP-IDF 6.0.2），含板级移植、定制的配网共享组件、语音唤醒（assets 加载）
  与已定稿 sdkconfig；定制点和编译步骤见 [source/README.alphapi.md](source/README.alphapi.md)。
  收音机槽从 2026-12-01 起改为官方 2.3.2 完整源码重编（此前为二进制补丁固件）。

### v16 是什么

v16 是「桌面时钟双固件线」的公开基线（六段刷机包）。打包初期相对 v15 只把 `radio.bin`
的按键块与电台名改成日期色 `#7186A0`（二进制补丁，脚本和改色前原版在 `firmware/v16/extras/`）。
**此后两个 app 都已在 v16 包内就地更新多次**（见上「最新发布」与 CHANGELOG），版本号仍沿用 v16，
分区布局始终为双 OTA：ota_0=小智 `0x20000` / ota_1=收音机 `0x310000` / assets `0x600000`。

小智侧的深色时钟页（`#0E1420` 底 + 青 `#8FE3F0` / 暖黄 `#FFD27A`）、中文天气与温度、
矢量天气图标、三天预报，在 v10–v15 已定型；收音机段从 2026-12-01 起改为官方 2.3.2 源码重编，
保留 M2b 日期色配色并新增本机睡眠定时 / 网页添加电台 / 自定义排序。

完整的历史版本演进（v1 → v16 每一版改了什么）见 [CHANGELOG.md](CHANGELOG.md)。

## 刷机速览

六段一次写入（地址见下表），或用 `firmware/v16/flash_all.py` / `alphapi-one-s-web-flasher.html` 一键完成：

| 地址 | 文件 | 说明 |
|---|---|---|
| `0x001000` | `bootloader.bin` | ESP-IDF 6.0 bootloader |
| `0x008000` | `partition-table.bin` | 双 OTA 槽分区表 |
| `0x00D000` | `ota_data_initial.bin` | 把启动槽设为 ota_0 = 小智 |
| `0x020000` | `xiaozhi.bin` | 小智语音 + 桌面时钟 + 天气 |
| `0x310000` | `radio.bin` | 网络收音机（M2b 日期色版） |
| `0x600000` | `generated_assets.bin` | 完整资源包（字体 + 表情 + 皮肤） |

`nvs` 分区（0x9000）**不在这六段里**，刷机后已保存的 Wi-Fi 不会丢。

> 从 v15 升级只需写一段：`write_flash 0x310000 radio.bin`，其余五段不动。
> 参数用下划线 `no_reset` / `default_reset`（本机 esptool 4.8.1 不认连字符写法）。

## 校验

`firmware/v16/md5sums.txt` 列出六段镜像的 md5，用附带脚本自检：

```
python flash_all.py --check-only
```

`radio.bin` 经 `esptool image_info` 校验 `Checksum valid` / `Validation Hash valid`。

## 许可与致谢

见 [LICENSE](LICENSE) 与 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。
本仓库的固件基于开源项目 [xiaozhi-esp32](https://github.com/78/xiaozhi-esp32)，保留其 MIT 许可与版权声明。

> v16 的收音机改色尚未上板实测；配色引用表已定位清楚，如某处颜色不符，改对应一条 `l32r` 即可修正。
> 欢迎在 Issues 反馈现象。
