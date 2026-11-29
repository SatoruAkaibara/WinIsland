#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string_view>

namespace island {
// A peak meter, not an FFT: the six capsules share the measured output envelope.
class LiveWaveform {
public:
    void sample(float peak) {
        target_ = std::isfinite(peak) ? std::clamp(peak, 0.f, 1.f) : 0.f;
        if (target_ < .002f) target_ = 0;
    }
    void advance(double dt) {
        if (!std::isfinite(dt) || dt <= 0) return;
        const float blend = static_cast<float>(1 - std::exp(-dt / (target_ > level_ ? .045 : .16)));
        level_ += (target_ - level_) * blend;
        if (target_ == 0 && level_ < .001f) level_ = 0;
    }
    bool moving() const { return level_ > 0 || target_ > 0; }
    std::array<float,6> heights(double time) const {
        constexpr float weights[]{.40f,.78f,1.f,.88f,.62f,.35f};
        std::array<float,6> result{};
        const float amplitude = std::sqrt(level_);
        for (std::size_t i=0; i<result.size(); ++i) {
            const float ripple = .78f + .22f * static_cast<float>(std::sin(time*9.0-i*.85));
            result[i] = 3.f + 15.f * amplitude * weights[i] * ripple;
        }
        return result;
    }
private:
    float target_=0, level_=0;
};

// Rest at each end; the title returns along the same path, with no wrap jump.
inline float marqueeOffset(float overflow, double elapsed) {
    if (!(overflow > 0) || !std::isfinite(elapsed) || elapsed <= 1.2) return 0;
    const double travel=overflow/24.0;
    const double phase=std::fmod(elapsed-1.2,2*travel+2.4);
    if (phase < travel) return static_cast<float>(phase*24);
    if (phase < travel+1.2) return overflow;
    if (phase < 2*travel+1.2) return overflow-static_cast<float>((phase-travel-1.2)*24);
    return 0;
}
inline float smoothProgress(double elapsed,double start,double duration) {
    const float p=static_cast<float>(std::clamp((elapsed-start)/duration,0.0,1.0));
    return p*p*(3-2*p);
}
inline std::optional<unsigned> hexSwatch(std::wstring_view value) {
    if((value.size()!=4 && value.size()!=7) || value[0]!=L'#') return {};
    unsigned result=0;
    for(std::size_t i=1;i<value.size();++i) {
        const wchar_t c=value[i];
        const int digit=c>=L'0' && c<=L'9'?c-L'0':c>=L'a' && c<=L'f'?c-L'a'+10:c>=L'A' && c<=L'F'?c-L'A'+10:-1;
        if(digit<0) return {};
        result=value.size()==4?(result<<8)|static_cast<unsigned>(digit*17):(result<<4)|static_cast<unsigned>(digit);
    }
    return result;
}
}
