#pragma once
// The mirrored screen, engine side: where it sits, its on/off/monitor/window actions, pointing at it to use the mouse, and its bar and picker.
#include "config.h"
#include "engine_types.h"

class Engine;

class ScreenMirror {
public:
    explicit ScreenMirror(Engine& engine) : e(engine) {}

    void BarActivate(ScreenBarButton button);
    void BuildPicker();
    void OpenPicker();
    bool IsPressing(int hand) const { return run_.press.active && HoverHand() == hand; } // a click or drag is going on
    bool IsSeenFromFront() const;
    bool IsInFrontOf(int hand, float distanceM) const; // the screen takes this hand's laser before something that far away
    bool PanelRay(int h, const XrPosef& pose, float w, float hgt, float& u, float& v) const;
    void PickerActivate(int cell);
    void ScreenAction(const Action& a); // screen on/off, monitor, frame rate, place
    void Interact();
    void UpdatePose();
    bool Ray(int h, float& u, float& v, float& t) const;
    void UpdateUi();
    void Update();

private:
    friend class Engine;
    Engine& e;

    int HoverHand() const;
    // A trigger / A press on the screen. Like a touch screen: let go quickly = a click on the spot first pointed at;
    // held longer, or moved clearly = the button goes down there (hold, drag). Small shakes never turn a click into a drag.
    struct Press {
        bool active = false;
        int button = 0;         // 0 left, 1 right
        bool isDown = false;    // the mouse button was sent down (a hold or a drag)
        bool moved = false;     // left the spot: the mouse follows from here on
        double at = 0;          // when it started
        float u = 0, v = 0;     // the spot
    };
    void UpdatePress(int hand, float u, float v, float distanceM, int& x, int& y);
    void DesktopPixel(float u, float v, int& x, int& y) const;
    bool IsSameSpot(float u0, float v0, float u1, float v1, float distanceM) const;

    struct Run {
        Press press;
        double pullAt = -1;          // the trigger started moving: the spot aimed at then (pulling it tips the hand)
        float pullU = 0, pullV = 0;
        double lastClickAt = -1;     // a second click close by lands on the same spot (double-click)
        float lastClickU = 0, lastClickV = 0;
        bool usedDesktop = false;    // clicked or scrolled since the laser came in
        bool init = false;       // the profile's start-on setting has been applied
        bool placeFront = false; // put it in front of the head on the next update
        XrPosef frontPose{ { 0, 0, 0, 1 }, { 0, 0, 0 } }, frontFrame{ { 0, 0, 0, 1 }, { 0, 0, 0 } };
        bool mouseL = false, mouseR = false; // mouse buttons we hold down on the desktop
        bool clicked = false;                // clicked into the desktop: give the game focus back later
        int lastMx = -1, lastMy = -1;
        float wheelAcc = 0; // stick scrolling, in notches
        double leftAt = -1; // when the pointer left the screen after a click
        int pickPage = 0;
        std::vector<int> pickMap; // picker cell -> choice index
        uint64_t seenChoices = 0;
        PickerMode pickMode = PickerMode::Source;
        double barUntil = -1, uiFlashUntil = 0;
        int uiHand = -1; // the hand on the bar or picker this frame
    } run_;
};
