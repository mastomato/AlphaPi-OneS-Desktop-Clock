#pragma once
// 桌面工具页的状态机：倒计时 / 节拍器 / 秒表。
//
// 三个结构体原样搬自 4合1 固件（desktop_countdown.h / desktop_metro.h /
// desktop_stopwatch.h），只去掉了那里的逐像素 Draw()（这里是 LVGL 版界面）
// 和 desktop_gfx/st7789 依赖，逻辑一个字没改——那套"用绝对时间戳推导，
// 不在 UI 循环里累加"的写法是踩过"跑几分钟就走慢"之后定下来的。
//
// 键位语义见 desk_app.cc 的键位表。

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "settings.h"

namespace desk {

// ---------------------------------------------------------------- 倒计时
struct Countdown {
    static constexpr int kMinSec = 1;
    static constexpr int kMaxSec = 5999;
    int preset_ms = 300000;
    int remain_ms = 300000;
    int64_t end_ms = 0;
    bool running = false;
    bool finished = false;
    int field = 0;   // 0=分 1=秒 2=读秒声开关
    bool tick_sound = true;
    int last_tick_sec = -1;
    bool tick_event = false;

    void Load() {
        Settings s("desk_timer", true);
        int sec = std::clamp(static_cast<int>(s.GetInt("preset", 300)), kMinSec, kMaxSec);
        preset_ms = sec * 1000;
        remain_ms = preset_ms;
        tick_sound = s.GetBool("tick", true);
    }
    void Save() {
        Settings s("desk_timer", true);
        s.SetInt("preset", preset_ms / 1000);
        s.SetBool("tick", tick_sound);
    }
    void Reset() {
        running = false; finished = false; remain_ms = preset_ms; end_ms = 0;
        last_tick_sec = -1; tick_event = false;
    }
    void SetPreset(int sec) {
        sec = std::clamp(sec, kMinSec, kMaxSec);
        preset_ms = sec * 1000; remain_ms = preset_ms;
        running = false; finished = false; end_ms = 0;
        last_tick_sec = -1; tick_event = false;
        Save();
    }
    int Remaining(int64_t now) const {
        if (finished) return 0;
        if (running) return std::max(0, static_cast<int>(end_ms - now));
        return remain_ms;
    }
    void Start(int64_t now) {
        if (finished) Reset();
        if (remain_ms <= 0) remain_ms = preset_ms;
        end_ms = now + remain_ms;
        running = true; finished = false; last_tick_sec = -1; tick_event = false;
    }
    void Pause(int64_t now) {
        if (!running) return;
        remain_ms = Remaining(now);
        running = false;
    }
    void Toggle(int64_t now) { if (running) Pause(now); else Start(now); }
    void NextField() {
        // 跑表时 B 直接开关读秒声；停下来才在 分 / 秒 / 读秒声 之间轮换。
        if (running) { tick_sound = !tick_sound; Save(); return; }
        field = (field + 1) % 3;
    }
    void Step(int delta, int64_t now) {
        if (field == 2) { tick_sound = (delta > 0); Save(); return; }
        if (running) Pause(now);
        if (finished) { finished = false; remain_ms = preset_ms; }
        int total = std::clamp(remain_ms / 1000 + (field == 0 ? delta * 60 : delta),
                               kMinSec, kMaxSec);
        remain_ms = total * 1000;
        preset_ms = total * 1000;
        Save();
    }
    void Tick(int64_t now) {
        if (running && end_ms <= now) {
            running = false; finished = true; remain_ms = 0;
            last_tick_sec = -1; tick_event = false;
            return;
        }
        if (!running || !tick_sound) { last_tick_sec = -1; return; }
        const int sec = (Remaining(now) + 999) / 1000;
        if (sec == last_tick_sec) return;
        const bool first = (last_tick_sec < 0);
        last_tick_sec = sec;
        // 起拍那一秒不响：刚按下 A 的按键音还没落，再叠一声反而糊
        if (!first && sec > 0) tick_event = true;
    }
    bool ConsumeTick() { const bool v = tick_event; tick_event = false; return v; }
    void Acknowledge() { if (finished) { finished = false; Reset(); } }
};

// ---------------------------------------------------------------- 节拍器
struct Metro {
    static constexpr int kMinBpm = 40;
    static constexpr int kMaxBpm = 240;
    static constexpr int kBpmStep = 5;
    static constexpr int kMinBeats = 2;
    static constexpr int kMaxBeats = 6;

    int bpm = 120;
    int beats = 4;
    int field = 0;      // 0 = 编辑 BPM，1 = 编辑拍号
    bool running = false;
    int beat = 0;       // 当前拍（1..beats），0 = 还没起拍
    int64_t next_us = 0;
    int64_t last_us = 0;

    void Load() {
        Settings s("desk_metro", true);
        bpm = std::clamp(static_cast<int>(s.GetInt("bpm", 120)), kMinBpm, kMaxBpm);
        beats = std::clamp(static_cast<int>(s.GetInt("beats", 4)), kMinBeats, kMaxBeats);
    }
    void Save() {
        Settings s("desk_metro", true);
        s.SetInt("bpm", bpm);
        s.SetInt("beats", beats);
    }
    int IntervalUs() const { return 60000000 / std::max(1, bpm); }
    int PeriodMs() const { return 60000 / std::max(1, bpm); }
    void Start(int64_t now_us) {
        running = true;
        beat = 0;
        next_us = now_us + 30000;   // 30ms 起拍余量，按键那一下不会被吃掉
        last_us = 0;
    }
    void Stop() { running = false; beat = 0; next_us = 0; last_us = 0; }
    void Toggle(int64_t now_us) { if (running) Stop(); else Start(now_us); }
    void Reset() { Stop(); bpm = 120; beats = 4; field = 0; Save(); }
    void NextField() { field = (field + 1) % 2; }
    void Step(int delta) {
        if (field == 0) {
            bpm = std::clamp(bpm + delta * kBpmStep, kMinBpm, kMaxBpm);
        } else {
            beats = std::clamp(beats + delta, kMinBeats, kMaxBeats);
            if (beat > beats) beat = 1;
        }
        Save();
    }
    // 返回本轮要响的拍号（1..beats），0 表示这一轮不响。
    // 落后不补打，但 next_us 留在原网格上，所以长时间运行不会越拖越慢。
    int Tick(int64_t now_us) {
        if (!running) return 0;
        if (next_us == 0) next_us = now_us;
        if (now_us < next_us) return 0;
        const int64_t step = IntervalUs();
        next_us += step;
        while (next_us <= now_us) next_us += step;
        beat = (beat % std::max(1, beats)) + 1;
        last_us = now_us;
        return beat;
    }
    bool Lit(int64_t now_us) const { return running && last_us > 0 && now_us - last_us < 140000; }
    int LitBeat(int64_t now_us) const { return Lit(now_us) ? beat : 0; }
    int Progress(int64_t now_us) const {
        if (!running || last_us <= 0) return 0;
        const int64_t step = IntervalUs();
        if (step <= 0 || now_us < last_us) return 0;
        return std::clamp(static_cast<int>((now_us - last_us) * 100 / step), 0, 100);
    }
};

// ---------------------------------------------------------------- 秒表
constexpr int64_t kSwMaxMs = (99 * 60 + 59) * 1000;

struct Stopwatch {
    int64_t start_ms = 0;
    int64_t base_ms = 0;
    bool running = false;
    int lap_count = 0;
    int64_t lap_mark_ms = 0;
    int64_t last_lap_ms = 0;

    int64_t Elapsed(int64_t now) const {
        const int64_t ms = running ? base_ms + (now - start_ms) : base_ms;
        return std::clamp<int64_t>(ms, 0, kSwMaxMs);
    }
    bool HasTime() const { return running || base_ms > 0 || lap_count > 0; }
    void Start(int64_t now) { if (running) return; start_ms = now; running = true; }
    void Pause(int64_t now) { if (!running) return; base_ms = Elapsed(now); running = false; }
    void Toggle(int64_t now) { if (running) Pause(now); else Start(now); }
    void Reset() {
        running = false; start_ms = 0; base_ms = 0;
        lap_count = 0; lap_mark_ms = 0; last_lap_ms = 0;
    }
    void Lap(int64_t now) {
        if (!running) return;
        const int64_t ms = Elapsed(now);
        last_lap_ms = ms - lap_mark_ms;
        lap_mark_ms = ms;
        ++lap_count;
    }
    // "MM:SS" 与百分秒分开：28px 只放得下 MM:SS，百分位另起一行小字。
    static void Format(int64_t ms, char* mmss, size_t mmss_size, int* hundredths) {
        const int total = static_cast<int>(std::clamp<int64_t>(ms, 0, kSwMaxMs) / 1000);
        std::snprintf(mmss, mmss_size, "%02d:%02d", total / 60, total % 60);
        if (hundredths) *hundredths = static_cast<int>((ms % 1000) / 10);
    }
};

}  // namespace desk
