#include "hand_steady.h"

namespace {
constexpr float kPi = 3.14159265f;
constexpr float kLongestGapSec = 0.25f; // a longer pause between reads restarts the filter
constexpr float kTeleportMetres = 0.3f; // moved this far between two reads: a recentre or a tracking jump, not a hand
constexpr float kLeastHz = 8.f;         // strength just above 0
constexpr float kMostHz = 0.35f;        // strength 1
constexpr float kOffHz = 20.f;          // only steady aim is used, and it is fading in or out
constexpr float kLongRangeLeastHz = 0.5f;
constexpr float kLongRangeMostHz = 0.08f;
constexpr float kFadeInSec = 0.2f;
constexpr float kFadeOutSec = 0.35f;
constexpr float kSpeedHz = 1.5f;         // how quickly the measured speed follows
constexpr float kOpenPerMetreSec = 8.f;  // Hz more per m/s
constexpr float kOpenPerRadSec = 3.f;    // Hz more per rad/s
constexpr float kLooseMetres = 0.02f;    // trailing the hand by more than this ...
constexpr float kPullPerMetre = 60.f;    // ... opens it up this many Hz per metre
constexpr float kLooseRad = 3.f * kPi / 180.f;
constexpr float kPullPerRad = 40.f;

float Alpha(float cutoffHz, float dt) {
    float tau = 1.f / (2.f * kPi * cutoffHz);
    return dt / (dt + tau);
}

// The turn from a to b as axis * angle (radians), the short way round.
Vec3 TurnBetween(const XrQuaternionf& a, const XrQuaternionf& b) {
    XrQuaternionf d = QMul(b, QInv(a));
    float sign = d.w < 0 ? -1.f : 1.f;
    Vec3 v{ d.x * sign, d.y * sign, d.z * sign };
    float s = Len(v);
    if (s < 1e-7f) return v * 2.f;
    return v * (2.f * std::atan2(s, d.w * sign) / s);
}

XrPosef Between(const XrPosef& a, const XrPosef& b, float position, float angle) {
    return { HeavyCam::Toward(a.orientation, b.orientation, angle), X(V(a.position) + (V(b.position) - V(a.position)) * position) };
}
} // namespace

void HandSteady::Reset() {
    started_ = false;
    last_ = 0;
    lastDt_ = 0;
    newest_ = -1;
    before_ = state_ = State{};
    for (auto& a : answers_)
        a = Answer{};
}

void HandSteady::Start(XrTime t, const XrPosef& raw) {
    Reset();
    started_ = true;
    last_ = t;
    state_.stage1 = state_.stage2 = state_.lastRaw = raw;
    Remember(t, raw, raw);
}

void HandSteady::Remember(XrTime t, const XrPosef& raw, const XrPosef& out) {
    bool sameTime = newest_ >= 0 && answers_[newest_].t == t;
    if (!sameTime) newest_ = (newest_ + 1) % kAnswers;
    answers_[newest_] = { t, out, raw };
}

// An older time than the newest one: between the two answers around it.
XrPosef HandSteady::AnswerFor(XrTime t, const XrPosef& raw) const {
    const Answer* after = &answers_[newest_];
    for (int i = 1; i < kAnswers; i++) {
        const Answer& a = answers_[(newest_ + kAnswers - i) % kAnswers];
        if (!a.t) break;
        if (a.t <= t) {
            float k = (float)((double)(t - a.t) / (double)(after->t - a.t));
            return Between(a.pose, after->pose, k, k);
        }
        after = &a;
    }
    // older than everything remembered: moved as the oldest answer was
    XrQuaternionf dq = QMul(after->pose.orientation, QInv(after->raw.orientation));
    return { QMul(dq, raw.orientation), X(V(raw.position) + (V(after->pose.position) - V(after->raw.position))) };
}

float HandSteady::CutoffHz(const State& s, const SteadyStrength& strength) {
    float always = strength.always > 0.001f ? kLeastHz * std::pow(kMostHz / kLeastHz, std::min(strength.always, 1.f)) : kOffHz;
    if (s.longRange <= 0.f) return always;
    float longRange = kLongRangeLeastHz * std::pow(kLongRangeMostHz / kLongRangeLeastHz, std::min(s.longRangeStrength, 1.f));
    longRange = std::min(longRange, always); // never less steady than without it
    return always * std::pow(longRange / always, s.longRange);
}

HandSteady::State HandSteady::Filter(const State& from, const XrPosef& raw, float dt, const SteadyStrength& strength) {
    State s = from;
    bool steadyAim = strength.longRange > 0.001f;
    if (steadyAim) s.longRangeStrength = strength.longRange;
    s.longRange = std::clamp(s.longRange + (steadyAim ? dt / kFadeInSec : -dt / kFadeOutSec), 0.f, 1.f);

    // how fast the hand really goes somewhere: shakes cancel out
    float a = Alpha(kSpeedHz, dt);
    Vec3 move = (V(raw.position) - V(s.lastRaw.position)) * (1.f / dt);
    Vec3 turn = TurnBetween(s.lastRaw.orientation, raw.orientation) * (1.f / dt);
    s.move1 = s.move1 + (move - s.move1) * a;
    s.move2 = s.move2 + (s.move1 - s.move2) * a;
    s.turn1 = s.turn1 + (turn - s.turn1) * a;
    s.turn2 = s.turn2 + (s.turn1 - s.turn2) * a;
    s.lastRaw = raw;

    float behindMetres = Len(V(raw.position) - V(s.stage2.position));
    float behindRad = Len(TurnBetween(s.stage2.orientation, raw.orientation));
    float stillHz = CutoffHz(s, strength);
    float positionHz = stillHz + kOpenPerMetreSec * Len(s.move2) + kPullPerMetre * std::max(0.f, behindMetres - kLooseMetres);
    float angleHz = stillHz + kOpenPerRadSec * Len(s.turn2) + kPullPerRad * std::max(0.f, behindRad - kLooseRad);

    // two stages, each twice as quick, so the lag is that of one stage at this cutoff
    float kp = Alpha(2.f * positionHz, dt);
    float kr = Alpha(2.f * angleHz, dt);
    s.stage1 = Between(s.stage1, raw, kp, kr);
    s.stage2 = Between(s.stage2, s.stage1, kp, kr);
    return s;
}

XrPosef HandSteady::Step(XrTime t, const XrPosef& raw, uint64_t flags, const SteadyStrength& strength) {
    const uint64_t need = XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT |
                          XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT | XR_SPACE_LOCATION_POSITION_TRACKED_BIT;
    bool fadingOut = started_ && state_.longRange > 0.f;
    if ((flags & need) != need || (!strength.Any() && !fadingOut)) {
        Reset();
        return raw;
    }

    double sinceLast = (double)(t - last_) * 1e-9;
    bool pausedOrClockRestarted = sinceLast > kLongestGapSec || sinceLast < -1.0;
    if (!started_ || pausedOrClockRestarted) {
        Start(t, raw);
        return raw;
    }
    if (t < last_) return AnswerFor(t, raw);

    if (t > last_) {
        if (Len(V(raw.position) - V(state_.lastRaw.position)) > kTeleportMetres) {
            Start(t, raw);
            return raw;
        }
        before_ = state_;
        lastDt_ = (float)sinceLast;
        last_ = t;
    }
    if (lastDt_ > 0.f)
        state_ = Filter(before_, raw, lastDt_, strength); // a new time, or the newest one read again: redone
    else
        state_.stage1 = state_.stage2 = state_.lastRaw = raw; // still the very first time
    Remember(t, raw, state_.stage2);
    return state_.stage2;
}
