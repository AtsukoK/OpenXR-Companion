#include "stick_filter.h"
#include <algorithm>

namespace {
constexpr float kThumbOffAfter = 0.05f; // s without touch: the thumb is off (a flicker of the sensor isn't)
constexpr float kSettled = 0.25f;       // s without touch: the stick has sprung back, its position can be learned
constexpr float kMaxDrift = 0.35f;      // further than this is never drift
constexpr float kSensorLies = 0.5f;     // pushed this far "without a thumb": don't trust the sensor
constexpr float kStillBand = 0.03f;     // no sensor: resting = within this ...
constexpr float kStillAfter = 1.f;      // ... for this long ...
constexpr float kStillMax = 0.2f;       // ... and this close to the middle (a slow walk is pushed further)
constexpr float kMinDead = 0.05f, kMaxDead = 0.3f, kUnknownDead = 0.08f;

float Len(float x, float y) {
    return std::sqrt(x * x + y * y);
}
float Ease(float dt, float seconds) {
    return 1.f - std::exp(-dt / seconds);
}
} // namespace

void StickFilter::Relearn() {
    m_.learned = false;
    m_.offX = m_.offY = m_.noise = 0;
    m_.dead = kUnknownDead;
    variance_ = spread_ = stillTime_ = learnedTime_ = 0;
    resting_ = false;
}

void StickFilter::Update(float rawX, float rawY, bool touched, bool clicked, bool tracked, double frameTime, const StickShape& s) {
    float dt = (float)frameTime;
    m_.rawX = rawX;
    m_.rawY = rawY;
    if (dt <= 0.f || dt > 0.25f) { // first frame, or a long pause: no history to go by
        offTime_ = stillTime_ = 0;
        resting_ = false;
        dt = 0;
    }
    float length = Len(rawX, rawY);
    WatchSensor(touched, clicked, length, dt);
    if (tracked && dt > 0) Learn(dt, length);
    Clean(dt, s);
}

void StickFilter::WatchSensor(bool touched, bool clicked, float length, float dt) {
    if (touched && !clicked) sensorOk_ = true; // (a "touch" that only comes with the click is no sensor)
    bool held = touched || clicked;
    offTime_ = held ? 0.f : offTime_ + dt;
    if (!held && sensorOk_) seenOff_ = true;
    if (offTime_ > 0.1f && length > kSensorLies) sensorOk_ = seenOff_ = false; // trusted again after the next plain touch
    m_.sensor = sensorOk_ && seenOff_;
    m_.thumbOff = m_.sensor && offTime_ >= kThumbOffAfter;
}

void StickFilter::Learn(float dt, float length) {
    if (Len(m_.rawX - anchorX_, m_.rawY - anchorY_) > kStillBand) {
        anchorX_ = m_.rawX;
        anchorY_ = m_.rawY;
        stillTime_ = 0;
    } else
        stillTime_ += dt;
    bool rests = m_.sensor ? offTime_ > kSettled && length < kMaxDrift : stillTime_ > kStillAfter && length < kStillMax;
    if (rests && !resting_) { // just came to rest
        meanX_ = m_.rawX;
        meanY_ = m_.rawY;
    }
    resting_ = rests;
    if (!rests) return;
    float devX = m_.rawX - meanX_, devY = m_.rawY - meanY_;
    float a = Ease(dt, 0.1f);
    meanX_ += devX * a;
    meanY_ += devY * a;
    if (!m_.learned) {
        m_.offX = meanX_;
        m_.offY = meanY_;
        m_.learned = true;
    }
    learnedTime_ += dt;
    // quick while new (about the plain average), then slow: one odd rest doesn't move it much
    float b = Ease(dt, std::clamp(learnedTime_, 0.1f, 3.f));
    m_.offX += (meanX_ - m_.offX) * b;
    m_.offY += (meanY_ - m_.offY) * b;
    variance_ += ((devX * devX + devY * devY) - variance_) * Ease(dt, std::clamp(learnedTime_, 0.1f, 2.f));
    m_.noise = std::sqrt(std::max(0.f, variance_));
    // how far a rest can be from the learned one (sticks don't always spring back to the same spot); fades in 10 s of rest
    spread_ = std::max(spread_ * std::exp(-dt / 10.f), Len(meanX_ - m_.offX, meanY_ - m_.offY));
    m_.dead = std::clamp(spread_ + 3.f * m_.noise + 0.03f, kMinDead, kMaxDead);
}

void StickFilter::Clean(float dt, const StickShape& s) {
    float x = m_.rawX, y = m_.rawY;
    if (s.driftFilter) {
        if (s.thumbOffZero && m_.thumbOff && Len(x, y) < kMaxDrift) {
            x_ = y_ = 0;
            on_ = false;
            return;
        }
        if (m_.learned) { // from the rest position, stretched so every edge is still a full push
            float vx = x - m_.offX, vy = y - m_.offY, l = Len(vx, vy);
            if (l > 1e-6f) {
                float dx = vx / l, dy = vy / l, along = m_.offX * dx + m_.offY * dy;
                float reach = -along + std::sqrt(std::max(0.f, along * along + 1.f - m_.offX * m_.offX - m_.offY * m_.offY));
                float k = std::min(1.f, l / std::max(0.3f, reach));
                x = dx * k;
                y = dy * k;
            } else
                x = y = 0;
        }
        if (s.autoDeadzone) {
            float l = Len(x, y), dead = m_.dead;
            on_ = l > (on_ ? dead : dead + std::max(0.02f, m_.noise)); // no flicker at the edge
            if (!on_) {
                x_ = y_ = 0; // at once: letting go never leaves a slow tail
                return;
            }
            float k = std::min(1.f, (l - dead) / (1.f - dead)) / l;
            x *= k;
            y *= k;
        }
    }
    if (s.smoothing <= 0.f || (x == 0.f && y == 0.f)) {
        x_ = x;
        y_ = y;
        return;
    }
    // Small trembling around where the stick is gets smoothed, a real move (further than a tremble) comes through.
    float strength = std::min(1.f, s.smoothing);
    float away = Len(x - x_, y - y_);
    float hz = 12.f * std::pow(0.8f / 12.f, strength) + 90.f * std::max(0.f, away - 0.08f * strength);
    float a = dt > 0.f ? Ease(dt, 1.f / (2.f * 3.14159265f * hz)) : 1.f;
    x_ += (x - x_) * a;
    y_ += (y - y_) * a;
}
