#pragma once
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <string>

namespace island {
enum class Phase { Focus, ShortBreak, LongBreak };
class Pomodoro {
public:
    Phase phase() const { return phase_; }
    const wchar_t* phaseName() const { return phase_ == Phase::Focus ? L"Focus" : phase_ == Phase::ShortBreak ? L"Short break" : L"Long break"; }
    bool running() const { return running_; }
    int completedFocus() const { return completedFocus_; }
    int durationMinutes() const { return duration_ / 60; }
    double remaining(double now) const { return running_ ? std::max(0.0, deadline_ - now) : remaining_; }
    double progress(double now) const { return std::clamp(1.0 - remaining(now) / duration_, 0.0, 1.0); }
    std::wstring display(double now) const {
        const int value = static_cast<int>(std::ceil(remaining(now)));
        wchar_t text[16]{};
        std::swprintf(text, 16, L"%02d:%02d", value / 60, value % 60);
        return text;
    }
    void start(double now) { if (!running_) { deadline_ = now + remaining_; running_ = true; } }
    void pause(double now) { if (running_) { remaining_ = remaining(now); running_ = false; } }
    void reset() { running_ = false; remaining_ = duration_; }
    bool setMinutes(int minutes) {
        if (running_) return false;
        duration_ = std::clamp(minutes, 1, 90) * 60;
        if (phase_ == Phase::Focus) focusMinutes_ = duration_ / 60;
        remaining_ = duration_; return true;
    }
    // Completion pauses at the next phase rather than silently starting another session.
    bool tick(double now) {
        if (!running_ || now < deadline_) return false;
        if (phase_ == Phase::Focus) ++completedFocus_;
        nextPhase(true); return true;
    }
    void skip() { nextPhase(false); } // Skipping never counts as a completed focus session.
    void configureDurations(int focus, int shortBreak, int longBreak) {
        const int previousDefault = phase_ == Phase::Focus ? focusMinutes_ : phase_ == Phase::ShortBreak ? shortBreakMinutes_ : longBreakMinutes_;
        focusMinutes_ = std::clamp(focus, 1, 90);
        shortBreakMinutes_ = std::clamp(shortBreak, 1, 30);
        longBreakMinutes_ = std::clamp(longBreak, 5, 60);
        const int nextDefault = phase_ == Phase::Focus ? focusMinutes_ : phase_ == Phase::ShortBreak ? shortBreakMinutes_ : longBreakMinutes_;
        if (!running_ && previousDefault != nextDefault) {
            duration_ = nextDefault * 60;
            remaining_ = duration_;
        }
    }
private:
    void nextPhase(bool justCompletedFocus) {
        if (phase_ == Phase::Focus) phase_ = justCompletedFocus && completedFocus_ > 0 && completedFocus_ % 4 == 0 ? Phase::LongBreak : Phase::ShortBreak;
        else phase_ = Phase::Focus;
        duration_ = (phase_ == Phase::Focus ? focusMinutes_ : phase_ == Phase::ShortBreak ? shortBreakMinutes_ : longBreakMinutes_) * 60;
        reset();
    }
    Phase phase_ = Phase::Focus;
    int duration_ = 25 * 60, focusMinutes_ = 25, shortBreakMinutes_ = 5, longBreakMinutes_ = 15, completedFocus_ = 0;
    double remaining_ = 25 * 60, deadline_ = 0;
    bool running_ = false;
};
}
