#pragma once
// Steadies one game hand space (grip or aim), as the game reads it: the profile's steadying all the time, plus much
// stronger steadying while "steady aim" is on (scopes and long shots).
//
// - Two smoothing stages, so hand tremor (5 to 10 Hz) falls away twice as fast as with one at the same lag.
// - What opens the filter up is the direction of the movement, averaged: a shake goes back and forth and cancels
//   out, a real move does not. A hand that gets far from its steadied pose also opens it, so it never trails far.
// - Every pose the game gets comes out of the filter. Games read the same time twice a frame (Unity: again just
//   before drawing, with a newer prediction): that read redoes the step with the newer pose. Reads of an older time
//   are answered from the steadied poses already handed out, in between two of them when needed.
// - Only fully tracked poses are steadied; anything else passes through untouched and restarts the filter, so a
//   lost or inferred controller never drags the steadied hand toward a stale or zero position.
#include "common.h"

struct SteadyStrength {
    float always = 0;    // 0 = off .. 1 = strongest
    float longRange = 0; // the same while steady aim is on; 0 = steady aim is off
    bool Any() const { return always > 0.001f || longRange > 0.001f; }
};

class HandSteady {
public:
    void Reset();
    // Returns the pose to hand the game; flags = the runtime's location flags.
    XrPosef Step(XrTime t, const XrPosef& raw, uint64_t flags, const SteadyStrength& strength);

private:
    struct State {
        XrPosef stage1{ { 0, 0, 0, 1 }, { 0, 0, 0 } };
        XrPosef stage2{ { 0, 0, 0, 1 }, { 0, 0, 0 } };
        XrPosef lastRaw{ { 0, 0, 0, 1 }, { 0, 0, 0 } };
        Vec3 move1{ 0, 0, 0 }, move2{ 0, 0, 0 }; // averaged speed of the raw pose, m/s (two stages)
        Vec3 turn1{ 0, 0, 0 }, turn2{ 0, 0, 0 }; // and its turning, rad/s about each axis
        float longRange = 0;                     // how far steady aim has faded in, 0..1
        float longRangeStrength = 0;             // the strength it fades in to, or out from
    };
    struct Answer {
        XrTime t = 0;
        XrPosef pose{ { 0, 0, 0, 1 }, { 0, 0, 0 } };
        XrPosef raw{ { 0, 0, 0, 1 }, { 0, 0, 0 } };
    };
    static constexpr int kAnswers = 16;

    void Start(XrTime t, const XrPosef& raw);
    void Remember(XrTime t, const XrPosef& raw, const XrPosef& out);
    XrPosef AnswerFor(XrTime t, const XrPosef& raw) const;
    static State Filter(const State& from, const XrPosef& raw, float dt, const SteadyStrength& strength);
    static float CutoffHz(const State& s, const SteadyStrength& strength);

    bool started_ = false;
    XrTime last_ = 0;
    float lastDt_ = 0;     // 0: only the first pose so far, nothing to redo
    State before_, state_; // the filter before and after the newest time
    Answer answers_[kAnswers];
    int newest_ = -1; // index into answers_
};
