// Adjust mode (Calibrate Positions): grab wheels, wrist panels, the screen and the keyboard with a grip
// and place them by hand. Grabbed things keep the pose they had in the hand.
#include "engine.h"
#include "keys.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

// ---------------------------------------------------------------- setup of positions
// The editor's "Set up my positions at the start of the next game" writes setup_positions.json { "pending": true }.
// A few seconds after the headset is tracked, adjust mode turns on by itself with a card that says what to do. Leaving
// adjust mode (Done adjusting, or the Calibrate button) saves the positions and the file says { "pending": false }.
std::wstring Engine::SetupFile() { return DataDir() + L"\\setup_positions.json"; }

static bool SetupPending() {
    std::ifstream in(Engine::SetupFile(), std::ios::binary);
    if (!in) return false;
    std::stringstream ss;
    ss << in.rdbuf();
    std::string t = ss.str();
    t.erase(std::remove_if(t.begin(), t.end(), [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }), t.end());
    return t.find("\"pending\":true") != std::string::npos;
}

void Engine::SetupFinish() {
    setup.running = false;
    guideText.clear();
    guideVersion++;
    grab = GrabRun{};
    saveRequested = true; // keep what was placed
    std::ofstream o(SetupFile(), std::ios::binary | std::ios::trunc);
    o << "{ \"pending\": false }";
    // shown even with notifications off: the user is waiting for it
    toast = "All set: your positions are saved";
    toastUntil = NowSec() + 3.5;
    toastVersion++;
    Log("setup of positions done");
}

void Engine::UpdateSetup() {
    if (setup.running) {
        if (!adjust) SetupFinish();
        return;
    }
    if (setup.checked) return;
    if (!fr.headValid) {
        setup.trackedSince = -1;
        return;
    }
    if (setup.trackedSince < 0) setup.trackedSince = now;
    if (now - setup.trackedSince < 4.0) return; // let the game settle first
    setup.checked = true;
    if (!SetupPending()) return;
    if (menu.IsOpen()) menu.Close();
    if (wr.open) CloseWheel();
    adjust = true;
    grab = GrabRun{};
    setup.running = true;
    guideText = "Set up your positions\n"
                "Grab and move your panels to your preferred location with the grip, and resize them with the analog stick.\n"
                "Click Done adjusting (under the screen mirror) when you are done";
    guideVersion++;
    Log("setup of positions started");
}

// Calibrating: a name tag over each wrist panel and the screen that always faces you, so something turned away (or
// lying somewhere odd) can be found and grabbed.
void Engine::UpdateCalibrationMarkers() {
    auto set = [&](int i, bool show, const char* name, const XrPosef& pose, float halfHeightM) {
        CalibrationMarker& m = markers.items[i];
        m.show = show;
        if (!show) return;
        Vec3 c = V(pose.position), eye = V(fr.head.position);
        m.turnedAway = Dot(Rotate(pose.orientation, { 0, 0, 1 }), eye - c) <= 0.f;
        std::string label = std::string(name) + (m.turnedAway ? " (turned away)" : "");
        if (label != m.label) {
            m.label = label;
            markers.version++;
        }
        float scale = std::clamp(Len(eye - c) / 0.5f, 1.f, 4.f); // readable further away too
        m.size = { 0.15f * scale, 0.15f * scale * CalibrationMarkers::kRowH / CalibrationMarkers::kW };
        Vec3 at = c + Vec3{ 0, halfHeightM + m.size.height * 0.7f, 0 };
        for (int k = 0; k < i; k++) { // two things in the same place: one tag above the other
            const CalibrationMarker& other = markers.items[k];
            if (other.show && Len(at - V(other.pose.position)) < m.size.height * 1.5f) at.y = other.pose.position.y + m.size.height * 1.3f;
        }
        m.pose = { BillboardTo(at, eye), X(at) };
    };
    bool calibrating = adjust && fr.headValid;
    for (int h = 0; h < 2; h++)
        set(h, calibrating && wrist[h].visible, h ? "Right wrist panel" : "Left wrist panel", wrist[h].pose, prof->wrist[h].size / 2);
    bool flat = std::fabs(Rotate(screen.pose.orientation, { 0, 1, 0 }).y) < 0.5f; // lying down or on its side: its height isn't upward
    float screenHalf = screen.widthM * screen.aspect / 2;
    set(2, calibrating && screen.shown && screen.poseValid, "Screen mirror", screen.pose, flat ? 0.03f : screenHalf);
}

// Calibrating: what each hand's grip would grab right now, shown as a ring at the hand (green + the thing's name when
// something is in reach), the thing itself glows, and a short buzz when the hand comes into reach. The ranges and the
// order (who wins when two are in reach) are the same as the grabs themselves: fingertip, wheel, keyboard, wrist
// panel, screen. Keep them in step when a grab's range changes.
void Engine::UpdateGrabHints() {
    bool wheelGlow = false, wristGlow[2] = { false, false };
    for (int g = 0; g < 2; g++) {
        GrabHintView& v = grabHint[g];
        const HandRaw& hr = fr.h[g];
        bool show = adjust && hr.gripValid && fr.headValid && !(grab.Active() && grab.hand == g);
        std::string label;
        if (show && !grab.Active()) {
            Vec3 hand = GrabPoint(g);
            int t = 1 - g;
            if (label.empty() && fr.h[t].aimValid && Len(hand - FingertipPos(t)) <= 0.05f) label = "Fingertip";
            if (label.empty() && wr.open && g == 1 - wr.openerHand && Len(hand - V(wr.pose.position)) < prof->style.radius + 0.08f) {
                label = "Wheel";
                wheelGlow = true;
            }
            if (label.empty() && kb.visible && !(prof->dock.mode == DockMode::KeysUnderScreen && screen.shown)) {
                Vec3 l = RotateInv(kb.pose.orientation, hand - V(kb.pose.position));
                if (std::fabs(l.x) < kb.widthM / 2 + 0.06f && std::fabs(l.y) < kb.heightM / 2 + 0.06f && std::fabs(l.z) < 0.12f) label = "Keyboard";
            }
            int w = 1 - g; // a hand grabs the panel on the other arm
            if (label.empty() && wrist[w].visible && Len(hand - V(wrist[w].pose.position)) < prof->wrist[w].size * 0.7f + 0.08f) {
                label = "Wrist panel";
                wristGlow[w] = true;
            }
            bool onWrist = IsWristPlace(screen.place);
            if (label.empty() && screen.poseValid && !(onWrist && g == WristHandOf(screen.place)) &&
                Len(hand - V(screen.pose.position)) < screen.widthM * 0.6f + 0.08f)
                label = "Screen";
        }
        if (show) { // facing the eyes, where the laser starts
            Vec3 pos = GrabPoint(g), z = Norm(V(fr.head.position) - pos), up{ 0, 1, 0 };
            Vec3 x = Norm(Cross(up, z));
            v.pose = { QuatFromBasis(x, Cross(z, x), z), X(pos) };
        }
        bool active = !label.empty();
        if (show != v.show || active != v.active || label != v.label) {
            if (active && !v.active && prof->haptics) haptics.push_back({ g, prof->hapticAmp * 0.35f, 0.012f }); // came into reach
            v.show = show;
            v.active = active;
            v.label = label;
            v.version++;
        }
    }
    if (view.grabGlow != wheelGlow) { view.grabGlow = wheelGlow; Dirty(); }
    for (int h = 0; h < 2; h++)
        if (wrist[h].grabGlow != wristGlow[h]) { wrist[h].grabGlow = wristGlow[h]; wrist[h].version++; }
}

// Adjust mode, wheel: grab the open wheel with the other hand's grip and move it; its stick resizes.
void Engine::UpdateAdjustWheel() {
    if (grab.target == GrabTarget::Wheel && (!adjust || !wr.open)) grab = GrabRun{};
    // Adjust mode shows the main wheel by itself (again shortly after it is closed), following the hand.
    if (adjust && wr.open)
        adjustClosedAt = -1;
    else if (adjust && !kb.visible &&
             IsHandAnchor(
                 prof->style
                     .anchor)) { // wheels in front of you aren't brought out: they got in the way (open one with its button to place it)
        if (adjustClosedAt < 0) adjustClosedAt = now;
        if (now - adjustClosedAt > 0.6 && !prof->wheels.empty()) {
            int hand = fr.h[1].gripValid ? 1 : 0;
            Action a;
            a.type = ActType::Wheel;
            a.confirm = ConfirmMode::Button;
            a.wheel = prof->wheels.count(hand ? "right" : "left") ? (hand ? "right" : "left") : prof->wheels.begin()->first;
            for (auto& b : prof->bindings) // prefer the wheel this hand really opens
                if (b.enabled && b.action.type == ActType::Wheel && !b.chord.empty() && b.chord.back().hand == hand &&
                    prof->wheels.count(b.action.wheel)) {
                    a.wheel = b.action.wheel;
                    break;
                }
            OpenWheel(a, -1, hand);
            wr.locked = false;
            adjustClosedAt = -1;
        }
    }
    if (!adjust || !wr.open || (grab.Active() && grab.target != GrabTarget::Wheel)) return;
    int g = 1 - wr.openerHand;
    const HandRaw& hr = fr.h[g];
    Style& st = prof->style;
    Vec3 c = V(wr.pose.position);
    if (!grab.Active()) {
        bool edge = cur[g][C_GRIP][F_PRESS] && !prev[g][C_GRIP][F_PRESS];
        if (edge && hr.gripValid && Len(GrabPoint(g) - c) < st.radius + 0.08f) StartGrab(GrabTarget::Wheel, g, wr.pose);
        return;
    }
    if (!cur[g][C_GRIP][F_PRESS] || !hr.gripValid) {
        grab = GrabRun{};
        if (prof->haptics) haptics.push_back({ g, prof->hapticAmp * 0.6f, 0.015f });
        return;
    }
    XrPosef obj = GrabbedPose(); // keeps the hand's angle: tilt and turn it however you like
    st.poses[EnumKey(kWheelAnchorNames, st.anchor)] = { true, PMul(PInv(WheelFrame(wr.openerHand)), obj) };
    float dt = (float)std::clamp(now - lastNow, 0.0, 0.1);
    st.radius = std::clamp(st.radius * (1.f + hr.sy * dt * 0.8f), 0.05f, 0.4f);
    wr.pose = obj;
}

// Adjust mode, fingertips: both poking fingertips show; grab one with the other hand's grip and put it where your
// real fingertip is. It is stored relative to the laser start (forward, up, toward the middle) and saved on leaving.
void Engine::UpdateAdjustFingertips() {
    bool holding = grab.target == GrabTarget::LeftFingertip || grab.target == GrabTarget::RightFingertip;
    if (!adjust) {
        if (holding) grab = GrabRun{};
        return;
    }
    const float kGrabRangeM = 0.05f;
    if (!grab.Active()) {
        for (int g = 0; g < 2; g++) {
            int t = 1 - g; // the grabbing hand takes the other hand's fingertip
            const HandRaw& gh = fr.h[g];
            bool edge = cur[g][C_GRIP][F_PRESS] && !prev[g][C_GRIP][F_PRESS];
            if (!edge || !gh.gripValid || !fr.h[t].aimValid) continue;
            Vec3 tip = FingertipPos(t);
            if (Len(GrabPoint(g) - tip) > kGrabRangeM) continue;
            StartGrab(FingertipGrab(t), g, { fr.h[t].aimPose.orientation, X(tip) });
            if (prof->haptics) haptics.push_back({ g, prof->hapticAmp * 0.6f, 0.015f });
            return;
        }
        return;
    }
    if (!holding) return;
    int g = grab.hand, t = grab.target == GrabTarget::LeftFingertip ? 0 : 1;
    if (!cur[g][C_GRIP][F_PRESS] || !fr.h[g].gripValid || !fr.h[t].aimValid) {
        grab = GrabRun{};
        if (prof->haptics) haptics.push_back({ g, prof->hapticAmp * 0.6f, 0.015f });
        return;
    }
    // where the fingertip is held, in the pointing hand's laser frame
    const XrPosef& aim = fr.h[t].aimPose;
    Vec3 local = RotateInv(aim.orientation, V(GrabbedPose().position) - V(aim.position));
    PointerStyle& P = prof->pointer;
    P.tipForwardM = std::clamp(-local.z, -0.1f, 0.15f);
    P.tipUpM = std::clamp(local.y, -0.1f, 0.1f);
    P.tipInwardM = std::clamp(t == 1 ? -local.x : local.x, -0.1f, 0.1f);
}

void Engine::StartGrab(GrabTarget target, int hand, const XrPosef& obj) {
    grab = GrabRun{};
    grab.target = target;
    grab.hand = hand;
    grab.rel = PMul(PInv(fr.h[hand].gripPose), obj);
    if (prof->haptics) haptics.push_back({ hand, prof->hapticAmp, 0.02f });
}
XrPosef Engine::GrabbedPose() const {
    return PMul(fr.h[grab.hand].gripPose, grab.rel);
}

// Adjust mode: the wheel turns see-through so it doesn't block the wrist panels or the screen you are placing.
// Solid again when a hand comes near it (to grab it) or while it is held; fainter still while something else is held.
void Engine::UpdateAdjustFade() {
    float want = 1.f;
    if (adjust && view.visible) {
        if (grab.target == GrabTarget::Wheel)
            want = 1.f;
        else if (grab.Active())
            want = 0.12f;
        else {
            float d = 1e9f;
            Vec3 c = V(view.pose.position);
            for (int h = 0; h < 2; h++) // the hand that would grab it (the opening hand carries the wheel along)
                if (fr.h[h].gripValid && !(wr.open && h == wr.openerHand)) d = std::min(d, Len(V(fr.h[h].gripPose.position) - c));
            float edge = view.size * 0.5f;                              // from the wheel's rim
            float t = std::clamp((d - edge - 0.08f) / 0.15f, 0.f, 1.f); // solid within 8 cm of the rim, faint 23 cm away
            want = 1.f - 0.7f * t;
        }
    }
    float dt = (float)std::clamp(now - lastNow, 0.0, 0.1);
    float k = std::min(1.f, dt * 12.f); // about a tenth of a second to fade
    view.alpha += (want - view.alpha) * (dt > 0 ? k : 1.f);
    if (std::fabs(view.alpha - want) < 0.01f) view.alpha = want;
    if (std::fabs(view.alpha - wheelAlphaDrawn) > 0.04f || (view.alpha != wheelAlphaDrawn && view.alpha == want)) {
        wheelAlphaDrawn = view.alpha;
        view.version++;
    }
}
