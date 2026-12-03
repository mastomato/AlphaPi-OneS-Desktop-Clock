# 版本记录

本仓库对应「桌面时钟 + 天气 + 小智 + 收音机」双固件线，与 `AlphaPi-OneS-4in1` 是两条独立产品线。
版本号从内部迭代 v1 起算；公开发布从 v16 开始。

每一版完整的逐条技术记录（含 v1–v16 的排版演进、配色取值、刷机注意事项）见
[firmware/v16/README.md](firmware/v16/README.md)。

## v16 增补 · 桌面工具与小智音效（2026-12-03）

- 加入游戏、日历和计时工具。小智激活期间会保留 A 键对话请求，激活后再处理。
- 修复节拍器与小智共用 N32 半双工串口时的播放调度。实机确认节拍器发声，退出后小智能正常语音回复。
- 首次升级到这一版请配套更新 `xiaozhi.bin`（`0x20000`）和 `generated_assets.bin`（`0x600000`）。两段的校验值见 `firmware/v16/md5sums.txt`。

---

## v16 增补 · 双镜像就地更新（2026-12-01）

按用户要求不新建版本号，直接在 v16 包内替换 `xiaozhi.bin` 与 `radio.bin`（11-20 的两个镜像存入
`extras/xiaozhi-v16-1120回滚.bin` 与 `extras/radio-v16-m2b回滚.bin`）。
其余四段（bootloader / 分区表 / otadata / assets）不变，分区表仍是 v16 双 OTA 布局。
已刷 v16 的设备升级只需单刷这两个 app（见 `firmware/v16/flash_update.bat`）。

**xiaozhi.bin** — 2,144,720 B，md5 `ee1a7dc47060ea3d33566fae80fe5845`，
`esptool image_info` = `Checksum valid` / `Validation hash valid`。

- **换网络仍连旧网修复**（2026-12-01 二次更新）：新网络其实已写入 NVS，但连不上、看起来像"没保存"。
  三处根因：`StartScan()` 只扫已保存网络信道（新网 channel=0 被跳过→扫不到）；`HandleScanResult()`
  连接队列纯按 RSSI 排、忽略默认网络（信号强的旧网抢先）；`Stop()` 没清空连接队列（旧记录残留）。
  分别改为：有 channel=0 的网络时全信道扫描、默认网络（列表首项）提到队首、Stop 时清空队列。
- **配网修复**：`/wifi/scan` 不再用阻塞扫描与配网组件 AP 周期扫描撞车——AP 模式读组件缓存、
  STA 模式自扫一次并缓存 15s；从 4合1 恢复时整包刷机先擦 NVS，避免旧凭据卡配网。
- **统一深色设置页**：配网 / 天气定位 / 网络收音机三块内容改为参考 4合1 的深色配色与
  tab 结构（`#0E1420/#FFD27A/#8FE3F0/#7186A0`），标题仍为「AlphaPi One S 设置」，
  不照搬 4合1 的游戏页等内容；设置页新增「扫描附近 WiFi」按钮。
- **语音唤醒（assets 分区）**：基于 esp-sr WakeNet，`CONFIG_USE_ESP_WAKE_WORD=y` 支持 ESP32-S2+PSRAM；
  模型 `srmodels.bin` 从 assets 分区提前加载，主程序不含模型（体积未因模型增大）。

**radio.bin** — 2,651,696 B，md5 `f0e18da34e60d0a486ab56d34b304d0c`，
`esptool image_info` = `Checksum valid` / `Validation hash valid`。
基于官方 2.3.2 完整源码重编（不再是二进制补丁）：

- **本机睡眠定时**：电台列表页长按 D 进入定时菜单（B/C 调整、A 确认、D 取消），
  主页常驻「定时 Xm」角标与倒计时，档位 0/15/30/45/60/90/120 分。
- **网页添加电台**：电台列表下方常驻添加表单（原生 `/station/add`）。
- **自定义排序**：网页序号输入框 + HTML5 拖动 + ▲▼，按 StationKey 持久化到 NVS `order`。
- **定时字库修复**：原 10 号精简字库缺「睡眠定分整确认取消将后止闭减增」等字导致方块，
  以 11 号库符号表重建 10 号全中文字库。
- **配网页深色化** + 启动时 `esp_ota_mark_app_valid_cancel_rollback()` 防回滚弹回 ota_0。

## v16 增补 · xiaozhi.bin 就地更新（2026-11-20）

按用户要求不新建版本号，直接在 v16 包内替换 `xiaozhi.bin`（原版存入 `extras/xiaozhi-v16原版回滚.bin`）。
其余五段（bootloader / 分区表 / otadata / radio / assets）不变，无 radio.bin 改动，不影响 M2b 配色。

- **新 `xiaozhi.bin`**：2,138,544 B，md5 `e71295325b3aa8e18c79961291b01e72`，
  `esptool image_info` = `Checksum 0x43 valid` / `Validation hash valid`。
- **修复白底界面**：资源包 `index.json` 的 `skin.light` 是白底黑字，设备默认 light 主题，
  v14 只锁了 dark。`lcd_display.cc::SetTheme()` 现将 light/dark 两主题都锁成 `#0E1420` 深底，
  开机首帧也改为深色（RGB565 `0x08A4`）。
- **修复卡顿**：v16 原镜像编译于卡死修复之前，本版含 `lv_refr_now` 重入移除、12 个 label 文本缓存、
  时钟构建独立任务。
- **配网只配一次**：`SsidManager::SaveToNvs()` 保存时把默认 SSID/密码同步写入收音机的
  NVS namespace `alphapi_radio`，切槽后收音机直接联网。
- **三合一设置页**：配网 / 天气位置 / 网络收音机合并为单页，配网在最上。
- **WiFi 历史记录与会话失败恢复**：`ssid_manager.cc` / `application.cc` 的断流恢复改动。
- 已刷 v16 的设备升级只需单刷 `0x20000` 的 `xiaozhi.bin`；NVS 配网与收音机槽不动。

## v16 · M2b 日期色收音机并入整包（2026-11-12）

- **唯一变化的镜像是 `radio.bin`**（2,398,544 B，md5 `027fb3ee01891b9818100a44ad773ce2`），
  其余五段与 v15 逐字节一致。
- 四个按键块（暂停 / 上台 / 下台 / 静音，列表页提示键共用 `MakeKey()`）与电台名称改用
  小智首页日期色 `#7186A0`；主文字 / 时钟 / 计数 / 外框仍为 `#93AAC6`。
- 改动方式是二进制补丁：6 个颜色常量 + 6 条 `l32r` 引用重定向（共 60 字节），
  不改源码、不重新编译——重编会丢长按 D 切槽逻辑。脚本与改色前原版见 `firmware/v16/extras/`。
- 校验：`esptool image_info` = `Checksum c9 valid` / `Validation Hash valid`；反汇编复核 6 条重定向落点。
- **尚未上板实测**。

## v15 · 资源包底色统一（2026-11-12）

- `generated_assets.bin` 换完整资源包（1,865,367 B，字体 + 22 表情 gif + index.json）。
- `index.json` 的 `skin.dark.background_color` 由 `#1f2937` 改为 `#0e1420`，与首页底色一致；
  重算资源包校验和 `0x8A00 → 0x89F0`（`Σ(uint8) & 0xFFFF`，逐项回读验证通过）。

## v14 · 状态栏色差根治（2026-11-12）

- 真因是资源包 `index.json` 把深色主题底色覆盖成 `#1F2937`，与首页写死的 `#0E1420` 差一条 22px 色带。
- `lcd_display.cc` 的活跃 `SetupUI()` / `SetTheme()` 改为 `LV_OPA_COVER`，并在 `SetTheme()` 里把深色主题底色锁回 `#0E1420`。
- 仅 `xiaozhi.bin` 变化（2,220,320 → 2,220,464 B，md5 `f9415214…`）。

## v13 · 状态栏刷新 + 预报行图标顺序（2026-11-12）

- 时钟页显示时补一次整屏 `lv_obj_invalidate()` + `lv_refr_now()`（清残影；色差真因见 v14）。
- 底部三天预报改成「日名 · 温度 · 图标」，图标位置按温度实际文本宽度实时计算。
- 仅 `xiaozhi.bin` 变化（2,220,176 → 2,220,320 B，md5 `2d6485cc…`）。

## v12 · 温度符号修正（2026-11-12）

- 新增温度专用字体 `alphapi_temp_16`（Segoe UI Bold，`0-9 - ° C`），解决 `°` 缺字回退导致的粗细 / 基线不一致。
- 温度 label y 由 39 调到 43，墨迹位置不变。仅 `xiaozhi.bin` 变化（md5 `d36c1b63…`）。

## v11 · 排版换回「左时右天」+ 三天预报（2026-11-12）

- 整块内容上移（日期 y30 → y22），底部补三天预报（今 / 明 / 后，矢量图标 + 日名 + 最高温）。
- 时间改 32px；未配置天气位置时显示设备 IP，预报行整体隐藏。
- 仅 `xiaozhi.bin` 变化（2,220,416 → 2,219,280 B，md5 `785622b1…`）。

## v10 · 天气图标改矢量 + 配色统一（2026-11-11）

- 天气图标从 `lv_canvas` 逐像素画（有深蓝底）改为 LVGL 矢量图元，背景透明、矢量抗锯齿。
- 一套 16 单位几何等比生成 32×32 与 12×12 两种尺寸，不再维护两份手绘图。
- 状态栏改不透明铺满，消除 RGB565 半透明舍入造成的色带。

## v9–v1 · 早期迭代（2026-11-11）

- v9：首页 C 版「大时间居中 + 三天预报」，40px 时间字体替换 230 KB 通用字库（体积减 237 KB）。
- v8：垂直节奏按文字墨迹重排，城市与设备 IP 互斥共用一行。
- v7：首页 B 版「左时右天」，32×32 天气图标 + 1px 分栏线。
- v6：首页 A 版「中轴三段」，未配置天气时显示 IP 提示。
- v5：修复长按 D 切回小智卡死（关掉开机 ROM 下载模式辅助开关）；天气配置后 IP 自动消失。
- v1–v4：双固件框架与桌面 UI 基础。

详见 `firmware/v16/README.md` 的对应章节。
