// 桌面工具页：游戏 / 万年历 / 计时目录（倒计时·节拍器·秒表）/ 配网页
// ---------------------------------------------------------------------------
// 界面与键位都从 4合1 固件（C:/esp/ones-desktop 的 desktop_ui.h + desktop_board.cc）
// 搬过来，坐标、配色、文案一字不改，只把绘制后端换成这里的 LVGL 对象，
// 把"页面状态"换成 desk 命名空间里的几个变量。
//
// 与小智原有界面的关系：
//   - home 页不画东西 ⇒ 露出小智自己的对话界面 / 待机时钟；
//   - 工具页是一块 160×128 的不透明覆盖层（盖住顶部状态栏），退出即隐藏；
//   - 设备一旦不在 Idle（唤醒、说话、配网），工具页自动让位回 home，
//     按键也随之交回小智原逻辑 —— 这就是"进小智恢复原本按键功能"。

#include "desk_app.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/idf_additions.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <lvgl.h>

#include <wifi_manager.h>

#include "assets.h"
#include "application.h"
#include "board.h"
#include "alphapi_idle_clock.h"
#include "alphapi_one_audio_codec.h"
#include "desk_game.h"
#include "desk_logic.h"
#include "desk_sfx.h"
#include "display/display.h"

LV_FONT_DECLARE(desk_font_14);
LV_FONT_DECLARE(desk_num_28);
LV_FONT_DECLARE(desk_cal_12);

/* 2026-12-03 键位链路诊断：确认按键有没有到达 desk 层、当时在哪个页面、
   工具页到底建起来了没有。串口拿不到 app 日志，只能靠 /status。 */
volatile unsigned g_alphapi_key_n = 0;
volatile int g_alphapi_key_page = -1;
volatile int g_alphapi_key_built = 0;
volatile int g_alphapi_key_idx = -1;

namespace desk {
namespace {

constexpr char kTag[] = "DeskApp";

// ---- 配色（与待机时钟 / 4合1 同源）----
constexpr uint32_t kBg = 0x0E1420;
constexpr uint32_t kCard = 0x16233A;
constexpr uint32_t kCardHi = 0x1E2C46;
constexpr uint32_t kLine = 0x27395A;
constexpr uint32_t kInk = 0xF2F5FF;
constexpr uint32_t kMuted = 0x7186A0;
constexpr uint32_t kAccent = 0x8FE3F0;
constexpr uint32_t kWarm = 0xFFD27A;
constexpr uint32_t kDotRest = 0x4A3F2E;

constexpr int kTimerMenu = 0;
constexpr int kTimerCount = 1;
constexpr int kTimerMetro = 2;
constexpr int kTimerWatch = 3;

// 只有真正占用 N32 半双工音频链路 / 语音界面的状态才让工具页让位。
// 激活态（kDeviceStateActivating）不算：设备没激活时同样要能玩工具页、听到音效。
bool IsVoiceBusy(DeviceState state) {
    return state == kDeviceStateConnecting || state == kDeviceStateListening ||
           state == kDeviceStateSpeaking || state == kDeviceStateNotifying ||
           state == kDeviceStateUpgrading;
}

std::atomic<int> g_page{kHome};
std::atomic<bool> g_built{false};
// 0: waiting, 1: building, 2: ready, -1: task allocation failed, -2: UI allocation failed.
std::atomic<int> g_boot_state{0};
std::atomic<bool> g_ap_desired{false};
std::atomic<bool> g_ap_busy{false};

int g_timer_view = kTimerMenu;
int g_menu_sel = 0;
int g_alarm_beeps = 0;
int64_t g_hint_until = 0;

Countdown g_countdown;
Metro g_metro;
Stopwatch g_watch;

dui::GameUi g_game;

// 界面对象
lv_obj_t* g_root = nullptr;
lv_obj_t* g_timer = nullptr;
lv_obj_t* g_menu = nullptr;
lv_obj_t* g_count = nullptr;
lv_obj_t* g_metro_layer = nullptr;
lv_obj_t* g_watch_layer = nullptr;
lv_obj_t* g_cfg = nullptr;

// 计时目录
lv_obj_t* m_card[3] = {};
lv_obj_t* m_name[3] = {};
lv_obj_t* m_desc[3] = {};

// 倒计时
lv_obj_t* c_card[2] = {};
lv_obj_t* c_min = nullptr;
lv_obj_t* c_min2 = nullptr;
lv_obj_t* c_sec = nullptr;
lv_obj_t* c_sec2 = nullptr;
lv_obj_t* c_state = nullptr;
lv_obj_t* c_bar = nullptr;
lv_obj_t* c_hint = nullptr;

// 节拍器
lv_obj_t* t_bpm = nullptr;
lv_obj_t* t_bpm2 = nullptr;
lv_obj_t* t_state = nullptr;
lv_obj_t* t_dot[6] = {};
lv_obj_t* t_bar = nullptr;
lv_obj_t* t_hint = nullptr;

// 秒表
lv_obj_t* w_time = nullptr;
lv_obj_t* w_time2 = nullptr;
lv_obj_t* w_cent = nullptr;
lv_obj_t* w_lap = nullptr;
lv_obj_t* w_state = nullptr;
lv_obj_t* w_hint = nullptr;

// 配网页
lv_obj_t* f_switch = nullptr;
lv_obj_t* f_knob = nullptr;
lv_obj_t* f_state = nullptr;
lv_obj_t* f_ssid = nullptr;
lv_obj_t* f_ip = nullptr;
lv_obj_t* f_diag = nullptr;

// 万年历（6 周 × 7 天）
constexpr int kCalX = 6;
constexpr int kCalY = 32;
constexpr int kCalCellW = 21;
constexpr int kCalCellH = 16;

lv_obj_t* g_cal = nullptr;
lv_obj_t* cal_title = nullptr;
// 按「列」组织：7 个 label，每个用 \n 装 6 天。
// 早先用 42 个 label 逐格摆，直接把 LVGL 内置 64KB 池吃干（这台机型是 2MB PSRAM，
// 走的是内置池而不是 PSRAM 大堆），lv_obj_create 返回 NULL 后踩断言重启。
lv_obj_t* cal_col[7] = {};
lv_obj_t* cal_today = nullptr;
int g_cal_year = 0;    // 0 = 系统时间还没同步，整页留空
int g_cal_month = 0;
int cal_key = -1;      // 显示月 + 今天的组合键，没变就不重算月历

// 只在 UI 线程里比对的缓存，避免每帧重写 style（重写 = 重绘）
int c_menu_sel = -1;
int c_field = -1;
int c_finished = -1;
int c_wstate = -1;
int t_field = -1;
int t_beats = -1;
int t_lit = -1;
int t_running = -1;
int64_t w_ms = -1;

inline lv_color_t C(uint32_t v) { return lv_color_hex(v); }

lv_obj_t* Box(lv_obj_t* parent, int x, int y, int w, int h, uint32_t color, int radius) {
    lv_obj_t* o = lv_obj_create(parent);
    // 内存不足时 lv_obj_create 返回 NULL，后面每个 set_style 都会踩断言（ASSERT_NULL
    // 是开着的），直接把整台机器拖进重启循环。工具页画不出来可以忍，崩机器不行。
    if (o == nullptr) return nullptr;
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, C(color), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

lv_obj_t* Label(lv_obj_t* parent, const lv_font_t* font, uint32_t color, int x, int y, int w,
                const char* text, int align = LV_TEXT_ALIGN_LEFT) {
    lv_obj_t* l = lv_label_create(parent);
    if (l == nullptr) return nullptr;
    lv_obj_set_pos(l, x, y);
    if (w > 0) lv_obj_set_width(l, w);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, C(color), 0);
    lv_obj_set_style_text_align(l, static_cast<lv_text_align_t>(align), 0);
    lv_obj_set_style_text_letter_space(l, 0, 0);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_SCROLLABLE);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    lv_label_set_text(l, text);
    return l;
}

// 文本没变就不写——LVGL 的 set_text 即使内容相同也会重新分配字符串并标脏。
void Set(lv_obj_t* label, const char* text) {
    if (label == nullptr || text == nullptr) return;
    const char* cur = lv_label_get_text(label);
    if (cur != nullptr && std::strcmp(cur, text) == 0) return;
    lv_label_set_text(label, text);
}

void Show(lv_obj_t* obj, bool visible) {
    if (obj == nullptr) return;
    const bool hidden = lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN);
    if (visible == !hidden) return;
    if (visible) lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

// ---------------------------------------------------------------- 音效
// 4合1 的音效是 assets 分区里的音频文件 + 合成音兜底。这里没有那套资源包，
// 优先用 assets 分区里的 8bit/24kHz PCM；资源缺失才按同一张表里的兜底参数
// （频率/时长/波形）现场合成，两种都写进 N32。
struct BeepReq {
    int freq;
    int ms;
    int type;
    int sfx;   // >=0 = assets 音效 id；-1 = 合成音
};

std::atomic<QueueHandle_t> g_beep_q{nullptr};
// 进对话前置静默：置位后 BeepTask 立即停止写 N32，避免与语音通道抢半双工 UART。
std::atomic<uint32_t> g_sfx_quiet_started_ms{0};
std::atomic<unsigned> g_sfx_asset_plays{0};
std::atomic<unsigned> g_sfx_pcm_bytes{0};
std::atomic<unsigned> g_sfx_write_failures{0};
std::atomic<unsigned> g_sfx_queued{0};
std::atomic<unsigned> g_sfx_dequeued{0};

bool SfxMuted() {
    const auto now = static_cast<uint32_t>(esp_timer_get_time() / 1000);
    const auto started = g_sfx_quiet_started_ms.load();
    return (started != 0 && now - started < 500) ||
           IsVoiceBusy(Application::GetInstance().GetDeviceState());
}

constexpr double kPi = 3.14159265358979323846;
constexpr int kSfxRate = 24000;

// N32 每次重开播放会话会吞掉开头 100~150ms（接收缓冲还没填满）。4合1 那边
// 实测过：把静音补在尾部没用，必须补在**前面**；所以每次音效之前先送一段
// 240ms 静音，否则 40~80ms 的短提示音会整个被吞掉，板上一点声音都听不到。
bool WriteSfxBlock(AlphaPiOneAudioCodec* codec, const int16_t* data, int samples,
                   bool audible) {
    if (SfxMuted()) return false;
    const int written = codec->WritePcm(data, samples);
    if (audible && written > 0) {
        g_sfx_pcm_bytes.fetch_add(static_cast<unsigned>(written), std::memory_order_relaxed);
    }
    if (written == samples) return true;
    g_sfx_write_failures.fetch_add(1, std::memory_order_relaxed);
    return false;
}

bool WriteSfxSilence(AlphaPiOneAudioCodec* codec, int ms) {
    static const int16_t silence[200] = {};
    const int samples = kSfxRate * ms / 1000;
    for (int off = 0; off < samples; off += 200) {
        if (!WriteSfxBlock(codec, silence, std::min(200, samples - off), false)) return false;
    }
    return true;
}

void Synth(int freq, int ms, int type, std::vector<int16_t>& out) {
    // 与 4合1 desktop_audio.cc::PlayBeep 完全同一套参数：
    // - 短于 83ms 的音 N32 来不及起播，钳到 sr/12；
    // - 幅度 20000（原来 9000 → 8bit 转换后只有约 -11dBFS，小喇叭上基本听不见）；
    // - type 2 = 节拍器click，用方波 + 短尾，避免 120BPM 时前后叠在一起。
    int tone = kSfxRate * ms / 1000;
    if (tone < kSfxRate / 12) tone = kSfxRate / 12;
    if (tone > kSfxRate / 2) tone = kSfxRate / 2;
    const bool click = (type == 2);
    const int pre = click ? kSfxRate / 100 : kSfxRate / 50;   // 10 / 20 ms
    const int tail = click ? kSfxRate / 25 : kSfxRate * 3 / 20;  // 40 / 150 ms
    const int total = pre + tone + tail;
    out.assign(static_cast<size_t>(total), 0);
    const int fade = kSfxRate / 200;   // 5ms 淡入淡出，去掉开关噪声
    const double step = 2.0 * kPi * freq / kSfxRate;
    double phase = 0.0;
    for (int k = 0; k < total; ++k) {
        double v = 0.0;
        if (k >= pre && k < pre + tone) {
            const int j = k - pre;
            const double t = static_cast<double>(j) / kSfxRate;
            if (type == 1) {
                v = std::sin(phase);
            } else {
                // type 0/2 都走方波：方波在 8bit 转换后仍保留足够能量
                const double ph = std::fmod(t * freq, 1.0);
                v = ph < 0.5 ? 0.92 : -0.92;
            }
            if (j < fade) v *= static_cast<double>(j) / fade;
            else if (j > tone - fade) v *= static_cast<double>(tone - j) / fade;
            phase += step;
        }
        out[k] = static_cast<int16_t>(v * 20000.0);
    }
}

// assets 里是 8bit unsigned / 24kHz 原始 PCM。逐块转成 int16 喂给 codec，
// 利用 codec->Write() 自己的 N32 半双工/ACK 逻辑；不额外占用大块内存。
void WritePcmAsset(AlphaPiOneAudioCodec* codec, const uint8_t* data, size_t bytes) {
    if (!WriteSfxSilence(codec, 240)) return;
    int16_t block[200];
    for (size_t off = 0; off < bytes; off += 200) {
        const size_t count = std::min<size_t>(200, bytes - off);
        for (size_t i = 0; i < count; ++i) {
            block[i] = static_cast<int16_t>((static_cast<int>(data[off + i]) - 128) * 256);
        }
        if (!WriteSfxBlock(codec, block, static_cast<int>(count), true)) return;
    }
    WriteSfxSilence(codec, 60);
}

void BeepTask(void* arg) {
    const auto queue = static_cast<QueueHandle_t>(arg);
    BeepReq req{};
    std::vector<int16_t> pcm;
    for (;;) {
        if (xQueueReceive(queue, &req, portMAX_DELAY) != pdTRUE) continue;
        g_sfx_dequeued.fetch_add(1, std::memory_order_relaxed);
        if (SfxMuted()) continue;
        auto* codec = static_cast<AlphaPiOneAudioCodec*>(Board::GetInstance().GetAudioCodec());
        if (codec == nullptr) continue;

        size_t bytes = 0;
        const uint8_t* asset = nullptr;
        if (req.sfx >= 0 && req.sfx < desk_sfx::kCount) {
            asset = desk_sfx::Data(static_cast<desk_sfx::Id>(req.sfx), &bytes);
        }
        const bool has_asset = asset != nullptr && bytes > 0;
        if (!has_asset) Synth(req.freq, req.ms, req.type, pcm);

        auto& audio = Application::GetInstance().GetAudioService();
        auto audio_lock = audio.LockHalfDuplexAudio();
        if (SfxMuted() || !audio.IsPlaybackIdle()) continue;
        if (has_asset) {
            g_sfx_asset_plays.fetch_add(1, std::memory_order_relaxed);
            WritePcmAsset(codec, asset, bytes);
            continue;
        }

        if (pcm.empty() || !WriteSfxSilence(codec, 240)) continue;
        bool complete = true;
        for (size_t off = 0; off < pcm.size(); off += 200) {
            const int count = static_cast<int>(std::min<size_t>(200, pcm.size() - off));
            if (!WriteSfxBlock(codec, pcm.data() + off, count, true)) {
                complete = false;
                break;
            }
        }
        if (complete) WriteSfxSilence(codec, 60);
    }
}

void EnqueueBeep(int freq, int ms, int type) {
    if (g_beep_q == nullptr) return;
    BeepReq req{freq, ms, type, -1};
    // 队列满了就丢：宁可少响一声，也不要让按键处理卡在入队上
    xQueueSend(g_beep_q, &req, 0);
}

void EnqueueSfx(int id) {
    if (g_beep_q == nullptr || id < 0 || id >= desk_sfx::kCount) return;
    const desk_sfx::Clip* t = desk_sfx::Table();
    BeepReq req{t[id].freq, t[id].ms, t[id].type, id};
    if (xQueueSend(g_beep_q, &req, 0) == pdTRUE) {
        g_sfx_queued.fetch_add(1, std::memory_order_relaxed);
    }
}

// ---------------------------------------------------------------- 界面搭建
void BuildTimerLayers(lv_obj_t* scr) {
    static const char* kNames[3] = {"定时器", "节拍器", "计时器"};
    static const char* kDesc[3] = {"倒数", "BPM", "秒表"};

    g_timer = Box(scr, 0, 0, 160, 128, kBg, 0);

    // ---- 目录（2×2 网格，选中的那格暖黄描边）----
    g_menu = Box(g_timer, 0, 0, 160, 128, kBg, 0);
    Label(g_menu, &desk_font_14, kAccent, 8, 1, 70, "计时");
    Label(g_menu, &desk_font_14, kMuted, 96, 1, 56, "3 项", LV_TEXT_ALIGN_RIGHT);
    Box(g_menu, 7, 20, 146, 1, kLine, 0);
    const int cx[3] = {7, 83, 7};
    const int cy[3] = {26, 26, 64};
    for (int i = 0; i < 3; ++i) {
        m_card[i] = Box(g_menu, cx[i], cy[i], 70, 32, kCard, 5);
        m_name[i] = Label(g_menu, &desk_font_14, kInk, cx[i] + 6, cy[i] + 3, 58, kNames[i]);
        m_desc[i] = Label(g_menu, &desk_font_14, kMuted, cx[i] + 6, cy[i] + 17, 58, kDesc[i]);
    }
    Box(g_menu, 83, 64, 70, 32, kCard, 5);
    lv_obj_t* tip = Label(g_menu, &desk_font_14, kMuted, 89, 68, 58, "长按D\n回主页");
    lv_label_set_long_mode(tip, LV_LABEL_LONG_MODE_WRAP);
    Label(g_menu, &desk_font_14, kMuted, 0, 106, 160, "A 进入  B/C 选择  D 返回",
          LV_TEXT_ALIGN_CENTER);

    // ---- 倒计时 ----
    g_count = Box(g_timer, 0, 0, 160, 128, kBg, 0);
    Label(g_count, &desk_font_14, kAccent, 8, 1, 70, "定时器");
    c_state = Label(g_count, &desk_font_14, kMuted, 86, 1, 66, "设定", LV_TEXT_ALIGN_RIGHT);
    c_card[0] = Box(g_count, 15, 24, 60, 56, kCard, 10);
    c_card[1] = Box(g_count, 85, 24, 60, 56, kCard, 10);
    // montserrat_28 没有粗体：同一串数字向右错一像素再画一遍当粗体
    c_min = Label(g_count, &desk_num_28, kInk, 15, 40, 60, "05", LV_TEXT_ALIGN_CENTER);
    c_min2 = Label(g_count, &desk_num_28, kInk, 16, 40, 60, "05", LV_TEXT_ALIGN_CENTER);
    c_sec = Label(g_count, &desk_num_28, kInk, 85, 40, 60, "00", LV_TEXT_ALIGN_CENTER);
    c_sec2 = Label(g_count, &desk_num_28, kInk, 86, 40, 60, "00", LV_TEXT_ALIGN_CENTER);
    Box(g_count, 15, 93, 130, 3, kCard, 2);
    c_bar = Box(g_count, 15, 93, 0, 3, kAccent, 2);
    c_hint = Label(g_count, &desk_font_14, kMuted, 0, 105, 160, "", LV_TEXT_ALIGN_CENTER);

    // ---- 节拍器 ----
    g_metro_layer = Box(g_timer, 0, 0, 160, 128, kBg, 0);
    lv_obj_add_flag(g_metro_layer, LV_OBJ_FLAG_HIDDEN);
    Label(g_metro_layer, &desk_font_14, kWarm, 8, 1, 70, "节拍器");
    t_state = Label(g_metro_layer, &desk_font_14, kMuted, 96, 1, 56, "4/4");
    lv_label_set_long_mode(t_state, LV_LABEL_LONG_MODE_CLIP);
    Box(g_metro_layer, 7, 20, 146, 1, kLine, 0);
    t_bpm = Label(g_metro_layer, &desk_num_28, kInk, 0, 31, 160, "120", LV_TEXT_ALIGN_CENTER);
    t_bpm2 = Label(g_metro_layer, &desk_num_28, kInk, 1, 31, 160, "120", LV_TEXT_ALIGN_CENTER);
    Label(g_metro_layer, &desk_font_14, kMuted, 0, 58, 160, "BPM", LV_TEXT_ALIGN_CENTER);
    for (int i = 0; i < 6; ++i) {
        t_dot[i] = Box(g_metro_layer, 0, 80, 10, 10, i == 0 ? kDotRest : kLine, LV_RADIUS_CIRCLE);
        lv_obj_add_flag(t_dot[i], LV_OBJ_FLAG_HIDDEN);
    }
    Box(g_metro_layer, 30, 98, 100, 3, kCard, 2);
    t_bar = Box(g_metro_layer, 30, 98, 0, 3, kWarm, 2);
    t_hint = Label(g_metro_layer, &desk_font_14, kMuted, 0, 110, 160, "A起停 B切换 C减 D增",
                   LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(t_hint, LV_LABEL_LONG_MODE_CLIP);

    // ---- 秒表 ----
    g_watch_layer = Box(g_timer, 0, 0, 160, 128, kBg, 0);
    lv_obj_add_flag(g_watch_layer, LV_OBJ_FLAG_HIDDEN);
    Label(g_watch_layer, &desk_font_14, kAccent, 8, 1, 70, "计时器");
    w_state = Label(g_watch_layer, &desk_font_14, kMuted, 86, 1, 66, "归零", LV_TEXT_ALIGN_RIGHT);
    w_time = Label(g_watch_layer, &desk_num_28, kInk, 0, 27, 160, "00:00", LV_TEXT_ALIGN_CENTER);
    w_time2 = Label(g_watch_layer, &desk_num_28, kInk, 1, 27, 160, "00:00", LV_TEXT_ALIGN_CENTER);
    w_cent = Label(g_watch_layer, &desk_font_14, kMuted, 0, 54, 160, ".00", LV_TEXT_ALIGN_CENTER);
    w_lap = Label(g_watch_layer, &desk_font_14, kMuted, 0, 74, 160, "", LV_TEXT_ALIGN_CENTER);
    Box(g_watch_layer, 7, 94, 146, 1, kLine, 0);
    w_hint = Label(g_watch_layer, &desk_font_14, kMuted, 0, 104, 160, "A起停 B计次 C归零 D退",
                   LV_TEXT_ALIGN_CENTER);
}

void BuildConfig(lv_obj_t* scr) {
    g_cfg = Box(scr, 0, 0, 160, 128, kBg, 0);
    Box(g_cfg, 0, 0, 160, 20, kCard, 0);
    Label(g_cfg, &desk_font_14, kAccent, 8, 1, 60, "配网");
    Label(g_cfg, &desk_font_14, kMuted, 76, 1, 78, "长按A返回", LV_TEXT_ALIGN_RIGHT);
    Label(g_cfg, &desk_font_14, kMuted, 14, 28, 50, "热点");
    f_switch = Box(g_cfg, 100, 24, 46, 24, kLine, 12);
    f_knob = Box(f_switch, 4, 3, 18, 18, kMuted, 9);
    f_state = Label(g_cfg, &desk_font_14, kMuted, 0, 52, 160, "热点已关闭 按A开启",
                    LV_TEXT_ALIGN_CENTER);
    f_ssid = Label(g_cfg, &desk_font_14, kMuted, 0, 70, 160, "AlphaPi", LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(f_ssid, LV_LABEL_LONG_MODE_DOTS);
    f_ip = Label(g_cfg, &desk_font_14, kMuted, 0, 92, 160, "--", LV_TEXT_ALIGN_CENTER);
    f_diag = Label(g_cfg, &desk_font_14, kMuted, 0, 111, 160, "", LV_TEXT_ALIGN_CENTER);
}

// ---------------------------------------------------------------- 万年历
// 160×128 装一整月：标题 14px（行高 17）占 0–17，表头与日号用 12px，
// 网格从 32 起、行高 16，六周正好压到 128，不挤标题。
void BuildCalendar(lv_obj_t* scr) {
    static const char* kWd[7] = {"日", "一", "二", "三", "四", "五", "六"};

    g_cal = Box(scr, 0, 0, 160, 128, kBg, 0);
    lv_obj_add_flag(g_cal, LV_OBJ_FLAG_HIDDEN);
    Label(g_cal, &desk_font_14, kAccent, 6, 0, 60, "万年历");
    cal_title = Label(g_cal, &desk_font_14, kMuted, 64, 0, 90, "--年--月", LV_TEXT_ALIGN_RIGHT);
    Box(g_cal, kCalX, 17, 148, 1, kLine, 0);

    for (int i = 0; i < 7; ++i) {
        Label(g_cal, &desk_cal_12, kMuted, kCalX + i * kCalCellW, 18, kCalCellW, kWd[i],
              LV_TEXT_ALIGN_CENTER);
    }

    // 今天的高亮底先建：后建的日号 label 会压在它上面（label 背景透明），
    // 所以不用每次刷新再 move_foreground，反过来会把数字盖掉。
    cal_today = Box(g_cal, kCalX, kCalY, kCalCellW, kCalCellH, kCardHi, 3);
    lv_obj_add_flag(cal_today, LV_OBJ_FLAG_HIDDEN);

    // 一列一个 label：每列 6 天用 \n 拼在一起，行距用 line_space 从字库的
    // line_height=12 补到 16，和表格行高对齐。对象数 42 → 7。
    for (int c = 0; c < 7; ++c) {
        cal_col[c] = Label(g_cal, &desk_cal_12, kInk, kCalX + c * kCalCellW, kCalY + 2,
                           kCalCellW, "", LV_TEXT_ALIGN_CENTER);
        if (cal_col[c] != nullptr) {
            lv_obj_set_style_text_line_space(cal_col[c], kCalCellH - 12, 0);
        }
    }
}

// 计时页内切视图：四层同尺寸叠在一起，隐藏/显示即可。
void SyncTimerView(int view) {
    lv_obj_t* layers[4] = {g_menu, g_count, g_metro_layer, g_watch_layer};
    for (int i = 0; i < 4; i++) {
        if (layers[i] == nullptr) continue;
        if (i == view) {
            lv_obj_remove_flag(layers[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_foreground(layers[i]);
        } else {
            lv_obj_add_flag(layers[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
}

// ---------------------------------------------------------------- 刷新
void RefreshTimerMenu(int64_t now) {
    const int sel = std::clamp(g_menu_sel, 0, 2);
    if (sel != c_menu_sel) {
        c_menu_sel = sel;
        for (int i = 0; i < 3; ++i) {
            const bool on = (i == sel);
            lv_obj_set_style_bg_color(m_card[i], C(on ? kCardHi : kCard), 0);
            lv_obj_set_style_border_width(m_card[i], on ? 2 : 0, 0);
            if (on) lv_obj_set_style_border_color(m_card[i], C(kWarm), 0);
            lv_obj_set_style_text_color(m_name[i], C(on ? kWarm : kInk), 0);
        }
    }
    char buf[24];
    if (g_countdown.finished) {
        std::snprintf(buf, sizeof(buf), "时间到");
    } else if (g_countdown.running) {
        const int left = g_countdown.Remaining(now) / 1000;
        std::snprintf(buf, sizeof(buf), "余%02d:%02d", left / 60, left % 60);
    } else {
        std::snprintf(buf, sizeof(buf), "倒数");
    }
    Set(m_desc[0], buf);
    Set(m_desc[1], "BPM");
    if (g_watch.running) {
        const int total = static_cast<int>(g_watch.Elapsed(now) / 1000);
        std::snprintf(buf, sizeof(buf), "%02d:%02d", total / 60, total % 60);
    } else {
        std::snprintf(buf, sizeof(buf), "秒表");
    }
    Set(m_desc[2], buf);
}

void RefreshCountdown(int64_t now) {
    const int left = g_countdown.Remaining(now);
    const int total = (left + 999) / 1000;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d", std::clamp(total / 60, 0, 99));
    Set(c_min, buf);
    Set(c_min2, buf);
    std::snprintf(buf, sizeof(buf), "%02d", total % 60);
    Set(c_sec, buf);
    Set(c_sec2, buf);

    const bool running = g_countdown.running;
    const bool finished = g_countdown.finished;
    const int field = g_countdown.field;
    const bool editing = !running && !finished;
    const int preset = g_countdown.preset_ms;

    if (field != c_field || finished != c_finished) {
        c_field = field;
        c_finished = finished;
        for (int i = 0; i < 2; i++) {
            const bool on = editing && field == i;
            lv_obj_set_style_bg_color(c_card[i], C(on ? kCardHi : kCard), 0);
            lv_obj_set_style_border_width(c_card[i], on ? 2 : 0, 0);
            if (on) lv_obj_set_style_border_color(c_card[i], C(kAccent), 0);
        }
        const uint32_t ink = running ? kWarm : kInk;
        lv_obj_set_style_text_color(c_min, C(finished ? kWarm : (editing && field == 0 ? kAccent : ink)), 0);
        lv_obj_set_style_text_color(c_min2, C(finished ? kWarm : (editing && field == 0 ? kAccent : ink)), 0);
        lv_obj_set_style_text_color(c_sec, C(finished ? kWarm : (editing && field == 1 ? kAccent : ink)), 0);
        lv_obj_set_style_text_color(c_sec2, C(finished ? kWarm : (editing && field == 1 ? kAccent : ink)), 0);
    }

    Set(c_state, finished ? "时间到" : running ? "运行中" : (left < preset ? "已暂停" : "设定"));
    lv_obj_set_style_text_color(c_state, C(finished ? kWarm : kMuted), 0);

    const int bar = (preset > 0 && !editing)
                        ? std::clamp(static_cast<int>(static_cast<int64_t>(left) * 130 / preset), 0, 130)
                        : 0;
    lv_obj_set_width(c_bar, bar);
    lv_obj_set_style_bg_color(c_bar, C((finished || running) ? kWarm : kAccent), 0);

    if (finished) {
        Set(c_hint, "任意键确认");
        lv_obj_set_style_text_color(c_hint, C(kWarm), 0);
        lv_obj_set_style_bg_opa(c_bar, (now / 400) % 2 == 0 ? LV_OPA_COVER : LV_OPA_20, 0);
    } else if (editing && field == 2) {
        Set(c_hint, g_countdown.tick_sound ? "读秒声 开  C关 D开" : "读秒声 关  C关 D开");
        lv_obj_set_style_text_color(c_hint, C(kAccent), 0);
        lv_obj_set_style_bg_opa(c_bar, LV_OPA_COVER, 0);
    } else if (now < g_hint_until) {
        Set(c_hint, "长按B 返回目录");
        lv_obj_set_style_text_color(c_hint, C(kAccent), 0);
        lv_obj_set_style_bg_opa(c_bar, LV_OPA_COVER, 0);
    } else {
        if (running) {
            Set(c_hint, g_countdown.tick_sound ? "A暂停 B静音 C减 D增" : "A暂停 B开声 C减 D增");
        } else {
            Set(c_hint, "A开始 B切换 C减 D增");
        }
        lv_obj_set_style_text_color(c_hint, C(kMuted), 0);
        lv_obj_set_style_bg_opa(c_bar, LV_OPA_COVER, 0);
    }
}

void RefreshMetro(int64_t now) {
    const int64_t us = esp_timer_get_time();
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%d", g_metro.bpm);
    Set(t_bpm, buf);
    Set(t_bpm2, buf);
    std::snprintf(buf, sizeof(buf), "%d/4", g_metro.beats);
    Set(t_state, buf);

    if (g_metro.field != t_field) {
        t_field = g_metro.field;
        const uint32_t bpm_ink = (g_metro.field == 1) ? kInk : kWarm;
        lv_obj_set_style_text_color(t_bpm, C(bpm_ink), 0);
        lv_obj_set_style_text_color(t_bpm2, C(bpm_ink), 0);
        lv_obj_set_style_text_color(t_state, C(g_metro.field == 1 ? kWarm : kMuted), 0);
    }
    if (g_metro.beats != t_beats) {
        t_beats = g_metro.beats;
        t_lit = -1;
        const int x0 = (160 - (g_metro.beats * 20 - 10)) / 2;
        for (int i = 0; i < 6; ++i) {
            const bool vis = i < g_metro.beats;
            if (vis) lv_obj_remove_flag(t_dot[i], LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(t_dot[i], LV_OBJ_FLAG_HIDDEN);
            if (vis) lv_obj_set_x(t_dot[i], x0 + i * 20);
        }
    }
    const int lit = g_metro.LitBeat(us);
    if (lit != t_lit) {
        t_lit = lit;
        for (int i = 0; i < g_metro.beats; ++i) {
            const bool on = (i + 1) == lit;
            const uint32_t rest = (i == 0) ? kDotRest : kLine;
            lv_obj_set_style_bg_color(t_dot[i], C(on ? (i == 0 ? kWarm : kAccent) : rest), 0);
        }
    }
    lv_obj_set_width(t_bar, g_metro.Progress(us));
    if (g_metro.running != t_running) {
        t_running = g_metro.running;
        lv_obj_set_style_bg_color(t_bar, C(g_metro.running ? kWarm : kLine), 0);
    }
    const bool hint_mode = now < g_hint_until;
    Set(t_hint, hint_mode ? "长按B 返回目录" : "A起停 B切换 C减 D增");
    lv_obj_set_style_text_color(t_hint, C(hint_mode ? kAccent : kMuted), 0);
}

void RefreshWatch(int64_t now) {
    const int64_t ms = g_watch.Elapsed(now);
    if (ms != w_ms) {
        w_ms = ms;
        char mmss[16];
        int cent = 0;
        Stopwatch::Format(ms, mmss, sizeof(mmss), &cent);
        Set(w_time, mmss);
        Set(w_time2, mmss);
        char cbuf[8];
        std::snprintf(cbuf, sizeof(cbuf), ".%02d", cent);
        Set(w_cent, cbuf);
        char lbuf[56];
        if (g_watch.lap_count > 0) {
            const int lap_s = static_cast<int>(g_watch.last_lap_ms / 1000);
            std::snprintf(lbuf, sizeof(lbuf), "第%d次计次  本圈 %02d:%02d",
                          g_watch.lap_count, lap_s / 60, lap_s % 60);
        } else {
            std::snprintf(lbuf, sizeof(lbuf), "A 开始 · B 记一圈");
        }
        Set(w_lap, lbuf);
    }
    const int state = g_watch.running ? 2 : (g_watch.HasTime() ? 1 : 0);
    if (state != c_wstate) {
        c_wstate = state;
        Set(w_state, state == 2 ? "计时中" : (state == 1 ? "已暂停" : "归零"));
        lv_obj_set_style_text_color(w_state, C(state == 2 ? kWarm : kMuted), 0);
        const uint32_t ink = (state == 2) ? kWarm : kInk;
        lv_obj_set_style_text_color(w_time, C(ink), 0);
        lv_obj_set_style_text_color(w_time2, C(ink), 0);
    }
}

// ---------------------------------------------------------------- 万年历逻辑
// 系统时间统一存 UTC（见 alphapi_idle_clock.cc），这里同样 +8 再换算，
// 与待机时钟、状态栏走同一套规则，不依赖 TZ 环境变量是否生效。
bool TodayYmd(int* year, int* month, int* day) {
    constexpr time_t kChinaUtcOffset = 8 * 3600;
    const time_t t = time(nullptr) + kChinaUtcOffset;
    struct tm v = {};
    gmtime_r(&t, &v);
    if (v.tm_year + 1900 < 2020) return false;   // SNTP 还没校准
    *year = v.tm_year + 1900;
    *month = v.tm_mon + 1;
    *day = v.tm_mday;
    return true;
}

int DaysInMonth(int year, int month) {
    static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 31;
    if (month != 2) return kDays[month - 1];
    const bool leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    return leap ? 29 : 28;
}

int FirstWeekday(int year, int month) {   // Sakamoto：0 = 周日
    static const int kShift[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (month < 1 || month > 12) return 0;
    int y = year;
    if (month < 3) y -= 1;
    const int w = (y + y / 4 - y / 100 + y / 400 + kShift[month - 1] + 1) % 7;
    return (w + 7) % 7;
}

int CalKey() {
    int y = 0, m = 0, d = 0;
    const bool ok = TodayYmd(&y, &m, &d);
    const bool same = ok && g_cal_year == y && g_cal_month == m;
    // 显示月 + 今天：跨天要重刷高亮，翻月也要重刷，其余时候不用动
    return g_cal_year * 10000 + g_cal_month * 100 + (same ? d : 0);
}

void RefreshCalendar() {
    if (cal_title == nullptr) return;
    if (g_cal_year == 0) {
        Set(cal_title, "时间未同步");
        for (int c = 0; c < 7; ++c) Set(cal_col[c], "");
        Show(cal_today, false);
        return;
    }

    char buf[24];
    std::snprintf(buf, sizeof(buf), "%d年%d月", g_cal_year, g_cal_month);
    Set(cal_title, buf);

    const int first = FirstWeekday(g_cal_year, g_cal_month);
    const int days = DaysInMonth(g_cal_year, g_cal_month);

    // 逐列拼 6 行。列号就是星期，所以第 0 列整天是周日、第 6 列整天是周六，
    // 原来"周末压暗一档"改成整列换色即可，效果一致。
    char col[64];
    for (int c = 0; c < 7; ++c) {
        col[0] = '\0';
        for (int r = 0; r < 6; ++r) {
            const int day = (r * 7 + c) - first + 1;
            // 空位放一个空格而不是空串：连续空行在部分版本里会被折掉，整列就错位了
            char num[12] = " ";
            if (day >= 1 && day <= days) {
                std::snprintf(num, sizeof(num), "%d", day);
            }
            if (r > 0) std::strncat(col, "\n", sizeof(col) - std::strlen(col) - 1);
            std::strncat(col, num, sizeof(col) - std::strlen(col) - 1);
        }
        Set(cal_col[c], col);
        if (cal_col[c] != nullptr) {
            lv_obj_set_style_text_color(cal_col[c], C((c == 0 || c == 6) ? kMuted : kInk), 0);
        }
    }

    int ty = 0, tm_ = 0, td = 0;
    const bool have = TodayYmd(&ty, &tm_, &td);
    if (have && ty == g_cal_year && tm_ == g_cal_month) {
        const int idx = first + td - 1;
        lv_obj_set_pos(cal_today, kCalX + (idx % 7) * kCalCellW, kCalY + (idx / 7) * kCalCellH);
        Show(cal_today, true);
    } else {
        Show(cal_today, false);   // 翻到别的月份，这一页没有"今天"
    }
}

void ShiftCalendar(int delta) {
    if (g_cal_year == 0) return;
    int y = g_cal_year;
    int m = g_cal_month + delta;
    while (m < 1) { m += 12; --y; }
    while (m > 12) { m -= 12; ++y; }
    if (y < 2000 || y > 2099) return;   // 别翻出界，Sakamoto 也吃 2000 年以后
    g_cal_year = y;
    g_cal_month = m;
    cal_key = -1;
    RefreshCalendar();
}

void CalendarBackToToday() {
    int y = 0, m = 0, d = 0;
    if (!TodayYmd(&y, &m, &d)) return;
    g_cal_year = y;
    g_cal_month = m;
    cal_key = -1;
    RefreshCalendar();
}

void RefreshConfig() {
    auto& wifi = WifiManager::GetInstance();
    // 这一页的信息来自驱动（AP 状态 / IP / RSSI），没必要 33Hz 去问，
    // 500ms 一次足够，也少踩 wifi 组件内部锁。
    static int64_t last = 0;
    const int64_t now = esp_timer_get_time() / 1000;
    if (now - last < 500) return;
    last = now;

    const bool ap = wifi.IsConfigMode();
    const bool want = g_ap_desired.load();
    (void)want;

    lv_obj_set_style_bg_color(f_switch, C(ap ? kAccent : kLine), 0);
    lv_obj_set_x(f_knob, ap ? 24 : 4);
    lv_obj_set_style_bg_color(f_knob, C(ap ? kInk : kMuted), 0);

    Set(f_state, ap ? "热点已开启 按A关闭" : "热点已关闭 按A开启");
    lv_obj_set_style_text_color(f_state, C(ap ? kWarm : kMuted), 0);

    std::string title = ap ? wifi.GetApSsid() : wifi.GetSsid();
    if (title.empty()) title = ap ? "AlphaPi" : "未连接";
    Set(f_ssid, title.c_str());
    lv_obj_set_style_text_color(f_ssid, C(ap ? kWarm : kInk), 0);

    // 热点开着就告诉手机往哪打；关着就报设备在家庭网络里的地址
    std::string ip = ap ? wifi.GetApWebUrl() : wifi.GetIpAddress();
    if (ip.empty()) ip = ap ? "192.168.4.1" : "--";
    Set(f_ip, ip.c_str());
    lv_obj_set_style_text_color(f_ip, C(kAccent), 0);

    char diag[48];
    if (ap) {
        std::snprintf(diag, sizeof(diag), "手机连热点后打开 %s", ip.c_str());
    } else if (wifi.IsConnected()) {
        std::snprintf(diag, sizeof(diag), "已连接 · 信号 %d dBm", wifi.GetRssi());
    } else {
        std::snprintf(diag, sizeof(diag), "未连接");
    }
    Set(f_diag, diag);
}

// ---------------------------------------------------------------- 页面切换
void ApApplyTask(void*) {
    auto& wifi = WifiManager::GetInstance();
    const bool want = g_ap_desired.load();
    if (want) {
        wifi.StartConfigAp();
    } else {
        wifi.StopConfigAp();   // 会触发 ConfigModeExit → WifiBoard 重新连站点
    }
    g_ap_busy.store(false);
    vTaskDelete(nullptr);
}

void ApplyApDesired(bool on) {
    g_ap_desired.store(on);
    if (g_ap_busy.exchange(true)) {
        return;   // 上一次切换还没收尾
    }
    if (xTaskCreate(ApApplyTask, "desk_ap", 4096, nullptr, 3, nullptr) != pdPASS) {
        g_ap_busy.store(false);
    }
}

void GoTo(int page) {
    // LVGL 互斥是可重入的（esp_lvgl_port 用 RecursiveMutex）：从按键任务进来会
    // 自己上锁，从 lv_timer 回调（已持锁）进来再上一把也不会死锁。
    Display* display = Board::GetInstance().GetDisplay();
    DisplayLockGuard lock(display);

    const int prev = g_page.load();

    // 离开功能页即收摊：节拍器停拍、游戏清局面，倒计时/秒表继续走（时间戳推导）
    if (prev == kTimer && g_timer_view == kTimerMetro) {
        g_metro.Stop();
    }
    if (prev == kGame) {
        g_game.LeaveCleanup();
    }
    if (prev == kConfig && page != kConfig) {
        // 回主页就关热点并重新联网：小智要在线才能说话
        if (WifiManager::GetInstance().IsConfigMode()) {
            ApplyApDesired(false);
        }
    }

    g_page.store(page);
    if (g_root == nullptr) return;

    Show(g_root, page != kHome);
    if (page == kHome) {
        AlphapiIdleClockKick();   // 立刻把待机时钟叫回来，别留 1 秒空白
        return;
    }
    lv_obj_move_foreground(g_root);   // 必须压在待机时钟 / 对话界面之上

    if (page == kGame) {
        Show(g_game.root, true);
        lv_obj_move_foreground(g_game.root);
    } else {
        Show(g_game.root, false);
    }

    if (page == kTimer) {
        Show(g_timer, true);
        lv_obj_move_foreground(g_timer);
        SyncTimerView(g_timer_view);
    } else {
        Show(g_timer, false);
    }

    if (page == kConfig) {
        Show(g_cfg, true);
        lv_obj_move_foreground(g_cfg);
    } else {
        Show(g_cfg, false);
    }

    if (page == kCalendar) {
        Show(g_cal, true);
        lv_obj_move_foreground(g_cal);
    } else {
        Show(g_cal, false);
    }
    lv_obj_invalidate(lv_screen_active());
}

void EnterTimer(int view) {
    g_timer_view = view;
    g_hint_until = esp_timer_get_time() / 1000 + 8000;
    g_metro.Stop();
    GoTo(kTimer);
}

// 每次从主页进来都回到当月；时间没同步就先空着，等 SNTP/天气 Date 校准后 Tick 会自己补上。
void EnterCalendar() {
    // 按键任务上下文：先拿显示锁再动 42 个 label（GoTo 内部还会再上一把，可重入）
    Display* display = Board::GetInstance().GetDisplay();
    DisplayLockGuard lock(display);
    int y = 0, m = 0, d = 0;
    g_cal_year = TodayYmd(&y, &m, &d) ? y : 0;
    g_cal_month = g_cal_year != 0 ? m : 0;
    cal_key = -1;
    RefreshCalendar();   // 进页面先填好，不等下一次 Tick
    GoTo(kCalendar);
}

// ---------------------------------------------------------------- 按键
int64_t NowMs() { return esp_timer_get_time() / 1000; }

void AdjustVolume(int delta) {
    auto* codec = Board::GetInstance().GetAudioCodec();
    if (codec == nullptr) return;
    int v = codec->output_volume() + delta;
    v = v < 0 ? 0 : (v > 100 ? 100 : v);
    codec->SetOutputVolume(v);
}

// 计时目录 / 倒计时 / 节拍器 / 秒表 的键位表（与 4合1 一致）。
void TimerKey(int idx, bool hold) {
    Display* display = Board::GetInstance().GetDisplay();
    DisplayLockGuard lock(display);
    const int64_t now = NowMs();
    switch (g_timer_view) {
        case kTimerMenu:
            if (hold) {
                if (idx == 3) GoTo(kHome);           // 长按 D 回主页
                return;
            }
            if (idx == 0) {
                g_timer_view = std::clamp(g_menu_sel, 0, 2) + 1;
                g_metro.Stop();
                g_hint_until = now + 5000;
                SyncTimerView(g_timer_view);
            } else if (idx == 1) {
                g_menu_sel = (g_menu_sel + 2) % 3;
            } else if (idx == 2) {
                g_menu_sel = (g_menu_sel + 1) % 3;
            } else {
                GoTo(kHome);
            }
            return;

        case kTimerCount:
            if (hold) {
                if (idx == 0) g_countdown.Reset();
                else if (idx == 1) { g_timer_view = kTimerMenu; g_hint_until = now + 6000; SyncTimerView(g_timer_view); }
                else if (idx == 2) AdjustVolume(+5);
                else GoTo(kHome);
                return;
            }
            if (g_countdown.finished) g_countdown.Acknowledge();
            if (idx == 0) g_countdown.Toggle(now);
            else if (idx == 1) g_countdown.NextField();
            else if (idx == 2) g_countdown.Step(-1, now);
            else g_countdown.Step(1, now);
            return;

        case kTimerMetro:
            if (hold) {
                if (idx == 0) g_metro.Reset();
                else if (idx == 1) { g_metro.Stop(); g_timer_view = kTimerMenu; g_hint_until = now + 6000; SyncTimerView(g_timer_view); }
                else if (idx == 2) AdjustVolume(+5);
                else { g_metro.Stop(); GoTo(kHome); }
                return;
            }
            if (idx == 0) g_metro.Toggle(esp_timer_get_time());
            else if (idx == 1) g_metro.NextField();
            else if (idx == 2) g_metro.Step(-1);
            else g_metro.Step(1);
            return;

        case kTimerWatch:
            if (hold) {
                if (idx == 0) g_watch.Reset();
                else if (idx == 1) { g_timer_view = kTimerMenu; g_hint_until = now + 6000; SyncTimerView(g_timer_view); }
                else if (idx == 2) AdjustVolume(+5);
                else GoTo(kHome);
                return;
            }
            if (idx == 0) g_watch.Toggle(now);
            else if (idx == 1) g_watch.Lap(now);
            else if (idx == 2) g_watch.Reset();
            else { g_timer_view = kTimerMenu; g_hint_until = now + 6000; SyncTimerView(g_timer_view); }
            return;

        default:
            return;
    }
}

// 万年历键位：A 回本月 · B 上一月 · C 下一月 · D 回主页 · 长按 A/D 回主页
void CalendarKey(int idx, bool hold) {
    Display* display = Board::GetInstance().GetDisplay();
    DisplayLockGuard lock(display);
    if (hold) {
        if (idx == 1) { AdjustVolume(-10); return; }
        if (idx == 2) { AdjustVolume(+10); return; }
        GoTo(kHome);
        return;
    }
    if (idx == 0) {
        CalendarBackToToday();
    } else if (idx == 1) {
        ShiftCalendar(-1);
    } else if (idx == 2) {
        ShiftCalendar(1);
    } else {
        GoTo(kHome);
    }
}

// ---------------------------------------------------------------- 30ms 心跳
void TickCb(lv_timer_t*) {
    if (g_root == nullptr) return;
    const int page = g_page.load();
    const DeviceState state = Application::GetInstance().GetDeviceState();


    // 设备一旦离开 Idle（被唤醒 / 在说话 / 在配网），工具页立刻让位：
    // 语音界面必须能被看见，按键也要交回小智原逻辑。
    if (page != kHome && page != kConfig && IsVoiceBusy(state)) {
        GoTo(kHome);
        return;
    }
    if (page == kHome) return;

    const int64_t now = NowMs();
    if (page == kGame) {
        g_game.Tick();
        return;
    }
    if (page == kTimer) {
        g_countdown.Tick(now);
        if (g_countdown.ConsumeTick()) {
            const int left = (g_countdown.Remaining(now) + 999) / 1000;
            EnqueueSfx(left <= 3 ? desk_sfx::kTickHi : desk_sfx::kTick);
        }
        // 时间到：连响三声就停，剩下的靠"时间到"闪烁提示，不做无限闹铃
        if (g_countdown.finished) {
            if (g_alarm_beeps < 3 && now % 700 < 40) {
                EnqueueSfx(desk_sfx::kAlarm);
                ++g_alarm_beeps;
            }
        } else {
            g_alarm_beeps = 0;
        }
        const int beat = g_metro.Tick(esp_timer_get_time());
        if (beat > 0) {
            EnqueueSfx(beat == 1 ? desk_sfx::kClickHi : desk_sfx::kClick);
        }
        if (g_timer_view == kTimerMenu) RefreshTimerMenu(now);
        else if (g_timer_view == kTimerCount) RefreshCountdown(now);
        else if (g_timer_view == kTimerMetro) RefreshMetro(now);
        else RefreshWatch(now);
        return;
    }
    if (page == kConfig) {
        RefreshConfig();
    }
    if (page == kCalendar) {
        // 进页面时时间还没同步（标题显示"时间未同步"）：一旦校准就自动补到当月
        int y = 0, m = 0, d = 0;
        if (g_cal_year == 0 && TodayYmd(&y, &m, &d)) {
            g_cal_year = y;
            g_cal_month = m;
            cal_key = -1;
        }
        // 只在"显示月 + 今天"变了才重排 42 个日号；跨天由这里自动跟上
        const int key = CalKey();
        if (key != cal_key) {
            cal_key = key;
            RefreshCalendar();
        }
    }
}

// ---------------------------------------------------------------- 启动
int BuildPages() {
    Display* display = Board::GetInstance().GetDisplay();
    if (display == nullptr) {
        return 0;
    }
    {
        DisplayLockGuard lock(display);
        if (!lock) {
            return 0;
        }
        lv_obj_t* screen = lv_screen_active();
        if (screen == nullptr) {
            // 没有活动屏幕时 lv_obj_create(nullptr) 会新建一张屏，等于把小智界面顶掉
            return 0;
        }
        g_root = lv_obj_create(screen);
        if (g_root == nullptr) {
            ESP_LOGW(kTag, "desk root allocation failed");
            return 0;
        }
        lv_obj_remove_style_all(g_root);
        lv_obj_set_size(g_root, 160, 128);
        lv_obj_set_pos(g_root, 0, 0);
        lv_obj_set_style_bg_color(g_root, C(kBg), 0);
        lv_obj_set_style_bg_opa(g_root, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(g_root, 0, 0);
        lv_obj_set_style_pad_all(g_root, 0, 0);
        lv_obj_remove_flag(g_root, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(g_root, LV_OBJ_FLAG_HIDDEN);

        g_game.Build(g_root, &desk_font_14, nullptr);
        if (g_game.root != nullptr) {
            lv_obj_set_pos(g_game.root, 0, 0);
            Show(g_game.root, false);
        }

        BuildTimerLayers(g_root);
        Show(g_timer, false);

        BuildCalendar(g_root);
        Show(g_cal, false);

        BuildConfig(g_root);
        Show(g_cfg, false);

        // 任何一个页面没建起来，说明池已到临界值。整块撤掉换回小智原生界面——
        // 半截工具页比没有更糟：界面残缺，按键还会被 desk 吃掉。
        if (g_game.root == nullptr || g_timer == nullptr || g_cal == nullptr || g_cfg == nullptr ||
            lv_timer_create(TickCb, 30, nullptr) == nullptr) {
            ESP_LOGE(kTag, "desk pages incomplete (out of LVGL mem), overlay disabled");
            lv_obj_del(g_root);
            g_root = nullptr;
            g_timer = g_cal = g_cfg = nullptr;
            cal_title = nullptr;
            cal_today = nullptr;
            for (int i = 0; i < 7; ++i) cal_col[i] = nullptr;
            return -2;
        }

        g_countdown.Load();
        g_metro.Load();

        g_ap_desired.store(WifiManager::GetInstance().IsConfigMode());

        g_built.store(true);
        ESP_LOGI(kTag, "desk pages ready");
    }
    return 2;
}

void BootTask(void*) {
    g_boot_state.store(BuildPages());
    vTaskDelete(nullptr);
}

}  // namespace

// 游戏模块（desk_game.h）要求的两个入口
void PlaySfxId(int id) {
    EnqueueSfx(id);
}

bool OverlayActive() {
    return g_page.load() != kHome;
}

bool VoiceBusy() {
    return IsVoiceBusy(Application::GetInstance().GetDeviceState());
}

void QuietForVoice() {
    g_sfx_quiet_started_ms.store(static_cast<uint32_t>(esp_timer_get_time() / 1000));
    if (g_beep_q != nullptr) {
        BeepReq dummy{};
        while (xQueueReceive(g_beep_q, &dummy, 0) == pdTRUE) {}
    }
    // 给正在写 N32 的音效一点时间收尾（一帧 200 样本 @24kHz ≈ 8ms）。
    vTaskDelay(pdMS_TO_TICKS(30));
}

void Start() {
    const int state = g_boot_state.load();
    if (state == 0 || state == -1) {
        g_boot_state.store(1);
        if (xTaskCreate(BootTask, "desk_boot", 6144, nullptr, 2, nullptr) != pdPASS) {
            g_boot_state.store(-1);
            if (state != -1) ESP_LOGW(kTag, "desk boot task allocation failed; will retry");
        }
        return;
    }
    if (state != 2 || g_beep_q.load() != nullptr) return;

    // The UI task has finished. Allocate the sound worker separately from its stack.
    const auto queue = xQueueCreate(8, sizeof(BeepReq));
    if (queue == nullptr) return;
    // The sound worker reads mapped assets and writes PCM to UART.
    if (xTaskCreateWithCaps(BeepTask, "desk_beep", 4096, queue, 4, nullptr,
                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS) {
        g_beep_q.store(queue);
    } else {
        vQueueDelete(queue);
    }
}

int BootState() {
    return g_boot_state.load();
}

bool SfxReady() {
    return g_beep_q.load() != nullptr;
}

unsigned SfxAssetPlays() {
    return g_sfx_asset_plays.load(std::memory_order_relaxed);
}

bool HandleKey(int idx, int gesture) {
    g_alphapi_key_n = g_alphapi_key_n + 1;
    g_alphapi_key_idx = idx * 10 + gesture;
    g_alphapi_key_page = g_page.load();
    g_alphapi_key_built = (g_built.load() && g_root != nullptr) ? 1 : 0;
    if (!g_built.load() || g_root == nullptr) return false;
    if (idx < 0 || idx > 3) return false;
    const bool hold = (gesture >= 2);
    const int page = g_page.load();

    if (page == kGame) {
        Display* display = Board::GetInstance().GetDisplay();
        DisplayLockGuard lock(display);
        g_game.Key(idx, hold ? 2 : 0);
        return true;
    }
    if (page == kTimer) {
        TimerKey(idx, hold);
        return true;
    }
    if (page == kCalendar) {
        CalendarKey(idx, hold);
        return true;
    }
    if (page == kConfig) {
        if (hold && idx == 0) {          // 长按 A 回主页
            GoTo(kHome);
            return true;
        }
        if (!hold && idx == 0) {         // 短按 A 开关热点
            ApplyApDesired(!WifiManager::GetInstance().IsConfigMode());
            return true;
        }
        return true;                     // 配网页里其它键不作数
    }

    // 以下都是 home 页
    if (IsVoiceBusy(Application::GetInstance().GetDeviceState())) {
        return false;   // 对话中：按键交回小智原逻辑
    }
    if (hold) {
        if (idx == 0) {
            ApplyApDesired(true);
            GoTo(kConfig);
            return true;
        }
        if (idx == 1) { AdjustVolume(-10); return true; }
        if (idx == 2) { AdjustVolume(+10); return true; }
        return false;   // 长按 D 留给板级（切收音机固件）
    }
    switch (idx) {
        case 0:
            QuietForVoice();   // 先停 N32 音效，再开语音通道（对齐 4合1 时序）
            Application::GetInstance().ToggleChatState();
            return true;
        case 1:
            GoTo(kGame);
            return true;
        case 2:
            EnterCalendar();
            return true;
        default:
            EnterTimer(kTimerMenu);
            return true;
    }
}

}  // namespace desk

// desk_game.h 里以全局符号声明的两个入口
void GameSfx(int id) { desk::PlaySfxId(id); }
void GameGotoHome() { desk::HandleKey(3, 2); }   // 等价于长按 D 回主页

namespace desk_sfx {
namespace {
const uint8_t* g_ptr[kCount] = {};
size_t g_len[kCount] = {};
int g_tries = 0;
}  // namespace

const uint8_t* Data(Id id, size_t* bytes) {
    if (id < 0 || id >= kCount) {
        if (bytes) *bytes = 0;
        return nullptr;
    }
    // assets 分区的 mmap 初始化比板级构造函数晚；前几次调用再重试。
    if (g_ptr[kMove] == nullptr && g_tries < 3) {
        ++g_tries;
        auto& assets = Assets::GetInstance();
        const Clip* t = Table();
        for (int i = 0; i < kCount; ++i) {
            void* data = nullptr;
            size_t size = 0;
            if (assets.GetAssetData(std::string(t[i].name), data, size) && size > 0) {
                g_ptr[i] = static_cast<const uint8_t*>(data);
                g_len[i] = size;
            }
        }
        ESP_LOGI("DeskSfx", "音效资源 %s（%d 个）",
                 g_ptr[kMove] != nullptr ? "已加载" : "缺失，退回合成音",
                 static_cast<int>(kCount));
    }
    if (bytes) *bytes = g_len[id];
    return g_ptr[id];
}

void Play(Id id, int tail_ms) {
    (void)tail_ms;
    desk::PlaySfxId(static_cast<int>(id));
}

}  // namespace desk_sfx

// The application clock tick invokes this after activation releases its task stack.
extern "C" void AlphapiDeskStart() {
    desk::Start();
}

extern "C" int AlphapiDeskBootState() {
    return desk::BootState();
}

extern "C" bool AlphapiDeskSfxReady() {
    return desk::SfxReady();
}

extern "C" unsigned AlphapiDeskSfxAssetPlays() {
    return desk::SfxAssetPlays();
}

extern "C" unsigned AlphapiDeskSfxPcmBytes() {
    return desk::g_sfx_pcm_bytes.load(std::memory_order_relaxed);
}

extern "C" unsigned AlphapiDeskSfxWriteFailures() {
    return desk::g_sfx_write_failures.load(std::memory_order_relaxed);
}

extern "C" unsigned AlphapiDeskSfxQueued() {
    return desk::g_sfx_queued.load(std::memory_order_relaxed);
}

extern "C" unsigned AlphapiDeskSfxDequeued() {
    return desk::g_sfx_dequeued.load(std::memory_order_relaxed);
}
