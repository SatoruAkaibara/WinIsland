#pragma once
#include <cmath>
#include <stdexcept>

namespace island {
struct SpringPreset { double stiffness, damping; };
inline constexpr SpringPreset smooth{240, 31}, standard{320, 25}, bouncy{380, 20}, snappy{480, 36};

// Exact unit-mass damped oscillator. No Euler integration or frame-rate-dependent substeps.
class Spring {
public:
    explicit Spring(double position, SpringPreset preset = standard)
        : position_(position), target_(position), preset_(preset) {}
    double position() const { return position_; }
    double velocity() const { return velocity_; }
    double target() const { return target_; }
    bool settled() const { return position_ == target_ && velocity_ == 0; }
    void setTarget(double value) { target_ = value; }
    void setPreset(SpringPreset value) {
        if (!std::isfinite(value.stiffness) || !std::isfinite(value.damping) || value.stiffness <= 0 || value.damping <= 0)
            throw std::invalid_argument("Spring stiffness and damping must be positive and finite");
        preset_ = value;
    }
    void snap() { position_ = target_; velocity_ = 0; }
    void advance(double seconds) {
        if (!std::isfinite(seconds) || seconds <= 0 || settled()) return;
        const double a = preset_.damping / 2.0;
        const double delta = a * a - preset_.stiffness;
        const double y = position_ - target_, v = velocity_;
        double nextY = 0, nextV = 0;
        if (std::abs(delta) < 1e-7) {
            const double b = v + a * y, e = std::exp(-a * seconds);
            nextY = e * (y + b * seconds);
            nextV = e * (b - a * (y + b * seconds));
        } else if (delta < 0) {
            const double w = std::sqrt(-delta), b = (v + a * y) / w;
            const double c = std::cos(w * seconds), s = std::sin(w * seconds), e = std::exp(-a * seconds);
            nextY = e * (y * c + b * s);
            nextV = e * ((-a * y + w * b) * c + (-a * b - w * y) * s);
        } else {
            const double root = std::sqrt(delta), r1 = -a + root, r2 = -a - root;
            const double b1 = (v - r2 * y) / (r1 - r2), b2 = y - b1;
            nextY = b1 * std::exp(r1 * seconds) + b2 * std::exp(r2 * seconds);
            nextV = r1 * b1 * std::exp(r1 * seconds) + r2 * b2 * std::exp(r2 * seconds);
        }
        position_ = target_ + nextY; velocity_ = nextV;
        if (std::abs(nextY) < .01 && std::abs(nextV) < .02) snap();
    }
private:
    double position_, target_, velocity_ = 0;
    SpringPreset preset_;
};
}
