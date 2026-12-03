#pragma once
// 桌面工具页（游戏 / 节拍器 / 倒计时 / 秒表 / 配网页）—— 从 4合1 固件移植。
//
// 页面模型（home 不绘制任何东西，露出小智原有界面 + 待机时钟）：
//   A 单击 → 小智（ToggleChatState）
//   B 单击 → 游戏      C 单击 → 万年历      D 单击 → 计时目录
//   （节拍器在 D 的计时目录里，C 不再重复，改放万年历）
//   A 长按 → 配网页（开热点）
//   B/C 长按 → 音量 ∓        D 长按 → 切到 ota_1 收音机固件（沿用旧行为）
// 进入小智（设备不在 Idle）后全部按键交回原逻辑。
//
// 工具页内部键位与 4合1 完全一致（含"长按 D 回主页"），见 desk_app.cc 的键位表。

namespace desk {

enum Page : int {
    kHome = 0,
    kGame = 1,
    kTimer = 2,
    kConfig = 3,
    kCalendar = 4,
};

// 板级构造函数里调用一次：建 UI（延迟 2s，等 LVGL/资源就绪）+ 起音效任务。
void Start();

// idx: 0=A 1=B 2=C 3=D；gesture: 0=单击 2=长按（1=双击，未使用）。
// 返回 true 表示这次按键已被桌面层消费，板级别再执行原动作。
bool HandleKey(int idx, int gesture);

// 工具页/配网页是否正盖在屏幕上（待机时钟要据此让位）。
bool OverlayActive();

// 语音链路是否占用音频/界面（Connecting/Listening/Speaking/Notifying/Upgrading）。
// 激活态、配网态、启动态都不算占用 —— 否则设备没激活时工具页会一直被强制回主页、
// 音效也全被吞掉，看起来像“刷了没变化”。
bool VoiceBusy();

// 进入小智对话前调用：清掉待播音效并置静默，避免 N32 半双工 UART 被音效占用
// 而与语音通道冲突（4合1 里对应 codec.audio.Stop() + DesktopVoiceStopped()）。
void QuietForVoice();

}  // namespace desk
