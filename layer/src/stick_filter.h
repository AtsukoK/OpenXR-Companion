#pragma once
// One analog stick, cleaned: drift taken out, jitter smoothed (StickShape's drift filter and smoothing).
//
// Runs once per frame per hand. It measures the stick all the time (the live picture shows it); only Clean() depends
// on the settings. No OpenXR, no engine.
//
// - Where the stick rests is learned while nobody holds it: the thumb is off (touch sensor), or, on a controller
//   whose sensor tells us nothing, while the stick is close to the middle and quite still.
// - The dead zone covers what is left: how far the rest position wanders between pushes, plus the noise.
// - Learned values last for the session: drift changes with wear and warmth, and is learned again in a second.
#include "stick_shape.h"

struct StickMeasure {
    float rawX = 0, rawY = 0;
    float offX = 0, offY = 0; // where the stick rests
    float noise = 0;          // its jitter at rest (standard deviation)
    float dead = 0.08f;       // the automatic dead zone's radius around the rest position
    bool learned = false;     // the rest position is known
    bool sensor = false;      // the touch sensor says when the thumb is off
    bool thumbOff = false;
};

class StickFilter {
public:
    // tracked = the controller is on (a sleeping one reports a stick at 0, which says nothing about its drift).
    void Update(float rawX, float rawY, bool touched, bool clicked, bool tracked, double dt, const StickShape& s);
    void Relearn();
    float X() const { return x_; }
    float Y() const { return y_; }
    const StickMeasure& Measured() const { return m_; }

private:
    void WatchSensor(bool touched, bool clicked, float length, float dt);
    void Learn(float dt, float length);
    void Clean(float dt, const StickShape& s);

    StickMeasure m_;
    float x_ = 0, y_ = 0;
    // touch sensor
    bool sensorOk_ = false, seenOff_ = false;
    float offTime_ = 0;
    // rest position
    float meanX_ = 0, meanY_ = 0, variance_ = 0, spread_ = 0;
    float anchorX_ = 0, anchorY_ = 0, stillTime_ = 0, learnedTime_ = 0;
    bool resting_ = false;
    bool on_ = false; // past the dead zone (with a little hysteresis)
};
