// Wrist panels: a grid of buttons on each forearm. A panel only shows when that arm is turned so
// the panel faces the eyes AND the user is looking at it, held for a moment. The other hand
// presses by poking it (small movement) or by laser + trigger. Optionally a panel shows all the time, hidden only
// when seen from behind; it then answers only while the other hand points at or near it. The right panel can mirror the
// left panel's pages or have its own.
#include "engine.h"
#include <algorithm>

static constexpr float kDeg = 3.14159265f / 180.f;

void ListLayout(int n, int cols, float aspect, bool title, std::vector<Cell>& out, Cell& header) {
    out.clear();
    // work in units of the panel's width: x 0..1, y 0..aspect, then scale y back to 0..1
    const float pad = 0.02f, gap = 0.012f, headH = title ? 0.07f : 0.f;
    header = { pad, pad / aspect, 1 - 2 * pad, headH / aspect };
    if (n <= 0) return;
    cols = std::clamp(std::min(cols, n), 1, 8);
    int rows = (n + cols - 1) / cols;
    float top = pad + headH + (title ? gap : 0.f);
    float cw = (1 - 2 * pad - gap * (cols - 1)) / cols;
    float ch = (aspect - top - pad - gap * (rows - 1)) / rows;
    for (int i = 0; i < n; i++) {
        int r = i / cols, k = i % cols;
        out.push_back({ pad + k * (cw + gap), (top + r * (ch + gap)) / aspect, cw, ch / aspect });
    }
}

void WristLayout(int n, int cols, std::vector<Cell>& out, Cell& header) {
    out.clear();
    const float pad = 0.03f, gap = 0.02f, headH = 0.14f;
    header = { pad, pad, 1 - 2 * pad, headH };
    if (n <= 0) return;
    cols = std::clamp(std::min(cols, n), 1, 4);
    int rows = (n + cols - 1) / cols;
    float top = pad + headH + gap;
    float availW = 1 - 2 * pad, availH = 1 - top - pad;
    float cw = (availW - gap * (cols - 1)) / cols;
    float ch = (availH - gap * (rows - 1)) / rows;
    float c = std::min(cw, ch * 1.25f); // cells a little wider than tall at most
    ch = std::min(ch, c);
    float gridW = c * cols + gap * (cols - 1);
    float left = 0.5f - gridW / 2;
    for (int i = 0; i < n; i++) {
        int r = i / cols, k = i % cols;
        out.push_back({ left + k * (c + gap), top + r * (ch + gap), c, ch });
    }
}

bool WristPanels::PoseNow(int h, XrPosef& pose, Vec3& n) const {
    const WristStyle& W = e.prof->wrist[h];
    const HandRaw& hr = e.fr.h[h];
    if (!hr.gripValid) return false;
    if (W.pose.set) { // placed by hand in adjust mode
        pose = PMul(hr.gripPose, W.pose.p);
        n = Rotate(pose.orientation, { 0, 0, 1 });
        return true;
    }
    const XrQuaternionf& q = hr.gripPose.orientation;
    Vec3 ax = Rotate(q, { 1, 0, 0 }), Z = Rotate(q, { 0, 0, 1 });
    // OpenXR grip space: +X points out of the palm on the left hand and into it on the right.
    Vec3 palmOut = h == 0 ? ax : ax * -1.f;
    n = W.face == ArmSide::Inner ? palmOut : palmOut * -1.f;
    // fingers: top of the text toward the fingers (hand held up, palm toward the face).
    // along_arm: text runs along the forearm, left to right as seen with the arm held across the body.
    // between: halfway between the two, for an arm held half raised.
    Vec3 yFingers = Z * -1.f;
    Vec3 xAlong = h == 0 ? Z * -1.f : Z;
    Vec3 yAlong = Cross(n, xAlong);
    Vec3 y = W.textUp == TextUp::AlongArm ? yAlong : W.textUp == TextUp::Between ? Norm(yFingers + yAlong) : yFingers;
    if (W.textUp == TextUp::Custom) { // turned by rotate_deg from along_arm, around the panel normal
        float a = W.rotateDeg * kDeg;
        y = Norm(yAlong * std::cos(a) + Cross(n, yAlong) * std::sin(a));
    }
    Vec3 x = Cross(y, n);
    Vec3 c = V(hr.gripPose.position) + Z * W.towardElbow + n * W.lift + Norm(Cross(Z, n)) * W.side;
    pose.position = X(c);
    pose.orientation = QuatFromBasis(x, y, n);
    return true;
}

int WristPanels::CellAt(int h, float u, float v) const {
    const WristView& wv = e.wrist[h];
    if (!wv.wheel) return -1;
    std::vector<Cell> cells;
    Cell hd;
    WristLayout((int)wv.wheel->items.size() + (wv.nested ? 1 : 0), e.prof->wrist[h].columns, cells, hd);
    for (int i = 0; i < (int)cells.size(); i++) {
        const Cell& c = cells[i];
        if (u >= c.x && u < c.x + c.w && v >= c.y && v < c.y + c.h) return i;
    }
    return -1;
}

void WristPanels::Activate(int h, int cell, int presser) {
    WristView& wv = e.wrist[h];
    Run& R = run_[h];
    if (e.prof->haptics) e.haptics.push_back({ presser, std::min(1.f, e.prof->hapticAmp * 1.6f), 0.03f });
    wv.pressed = cell;
    R.pressFlashUntil = e.now + 0.15;
    wv.version++;
    int idx = cell - (wv.nested ? 1 : 0);
    if (idx < 0) { // the automatic Back cell
        if (R.stack.size() > 1) R.stack.pop_back();
        wv.hover = -1;
        return;
    }
    const WheelItem& it = wv.wheel->items[idx];
    const Action& a = it.action;
    Log("%s wrist '%s'", h ? "right" : "left", it.label.c_str());
    switch (a.type) {
    case ActType::Page: {
        const auto& pages = e.prof->WristPages(h).pages;
        auto w = pages.find(a.page);
        if (w != pages.end()) {
            R.stack.push_back(&w->second);
            wv.hover = -1;
        }
        return;
    }
    case ActType::Wheel: // a real radial wheel; the panels step aside while it is open
        e.RunAction(a, presser, -1, false);
        e.bindingDisplay.Pressed("Panel: " + it.label, a);
        return;
    case ActType::Back:
        if (R.stack.size() > 1)
            R.stack.pop_back();
        else
            R.closedByItem = true;
        wv.hover = -1;
        return;
    case ActType::Close:
        R.closedByItem = true;
        return;
    default:
        e.RunAction(a, presser, -1, true);
        e.bindingDisplay.Pressed("Panel: " + it.label, a);
    }
}

void WristPanels::Hide(int h) {
    WristView& wv = e.wrist[h];
    if (e.grab.target == WristGrab(h)) e.grab = Engine::GrabRun{};
    if (!wv.visible) return;
    wv.visible = false;
    wv.hover = -1;
    wv.version++;
    if (e.prof->wrist[h].show == WristShow::Look) Log("%s wrist panel hidden", h ? "right" : "left");
}

void WristPanels::ToPanel(int h, const XrPosef& pose, Vec3 worldPoint, float& u, float& v, float& depthM) const {
    const float size = e.prof->wrist[h].size;
    Vec3 l = RotateInv(pose.orientation, worldPoint - V(pose.position));
    u = l.x / size + 0.5f;
    v = 0.5f - l.y / size;
    depthM = l.z;
}

void WristPanels::Show(int h) {
    const WristStyle& src = e.prof->WristPages(h);
    WristView& wv = e.wrist[h];
    Run& R = run_[h];
    // A panel that always shows keeps its page when the arm is turned over and back.
    bool keepsPage = e.prof->wrist[h].show == WristShow::Always && !R.stack.empty();
    if (!keepsPage) R.stack.assign(1, &src.pages.find(src.start)->second);
    uint64_t version = wv.version;
    wv = WristView{};
    wv.visible = true;
    wv.version = version + 1; // keeps counting up, so the last picture is never taken for this one
    wv.pointedAt = false;
    R.shownAt = e.now;
    R.lostSince = -1;
    R.pokeArmed = false;
    R.prevDepth = 1.f;
}

// Always shown, except from behind. No buzz or log line: arms turn over all the time.
bool WristPanels::UpdateAlwaysVisible(int h, bool fromFront, bool forced) {
    WristView& wv = e.wrist[h];
    Run& R = run_[h];
    if (!fromFront && !forced) {
        R.closedByItem = false; // closed with a button: back after turning the arm over
        Hide(h);
        return false;
    }
    if (R.closedByItem) {
        Hide(h);
        R.stack.clear(); // starts on the first page again
        return false;
    }
    if (!wv.visible) Show(h);
    return true;
}

// Is the panel turned toward the eyes and being looked at? Looser once shown, so it does not flicker.
// Shows it after show_ms, hides it hide_ms after the look is lost. False = not shown this frame.
bool WristPanels::UpdateVisibility(int h, const XrPosef& pose, const Vec3& n) {
    const WristStyle& W = e.prof->wrist[h];
    WristView& wv = e.wrist[h];
    Run& R = run_[h];
    Vec3 eye = V(e.fr.head.position), c = V(pose.position);
    Vec3 toEye = eye - c;
    float dist = Len(toEye);
    toEye = Norm(toEye);
    Vec3 fwd = Rotate(e.fr.head.orientation, { 0, 0, -1 });
    float slack = wv.visible ? 15.f : 0.f;
    bool facing = Dot(n, toEye) >= std::cos((W.facingDeg + slack) * kDeg);
    bool looked = Dot(fwd, toEye * -1.f) >= std::cos((W.gazeDeg + slack) * kDeg);
    e.wristFacingNow[h] = std::acos(std::clamp(Dot(n, toEye), -1.f, 1.f)) / kDeg;
    e.wristGazeNow[h] = std::acos(std::clamp(Dot(fwd, toEye * -1.f), -1.f, 1.f)) / kDeg;
    e.wristAngleValid[h] = true;
    e.wristWouldShow[h] = e.wristFacingNow[h] <= W.facingDeg && e.wristGazeNow[h] <= W.gazeDeg && dist < 0.8f;
    bool forced = e.adjust && !e.wristViewTest; // adjust mode: always shown (not while trying when it shows)
    if (W.show == WristShow::Always) {
        const float kShowAgain = 0.05f; // a few degrees past edge-on, so it does not flicker there
        bool fromFront = Dot(n, toEye) > (wv.visible ? 0.f : kShowAgain);
        e.wristWouldShow[h] = fromFront;
        return UpdateAlwaysVisible(h, fromFront, forced);
    }
    bool isWanted = (facing && looked && dist < 0.8f) || forced;

    if (!isWanted) { // Close/Back on the first page needs a fresh look
        R.condSince = -1;
        R.closedByItem = false;
    } else if (R.condSince < 0) {
        R.condSince = e.now;
    }

    if (!wv.visible) {
        bool waitedLongEnough = (e.now - R.condSince) * 1000 >= W.showMs || forced;
        if (!isWanted || R.closedByItem || !waitedLongEnough) return false;
        Show(h);
        if (e.prof->haptics) e.haptics.push_back({ h, e.prof->hapticAmp * 0.6f, 0.02f });
        Log("%s wrist panel shown", h ? "right" : "left");
        return true;
    }
    if (R.closedByItem) {
        Hide(h);
        return false;
    }
    if (isWanted) {
        R.lostSince = -1;
        return true;
    }
    if (R.lostSince < 0) R.lostSince = e.now;
    if ((e.now - R.lostSince) * 1000 >= W.hideMs) {
        Hide(h);
        return false;
    }
    return true;
}

void WristPanels::SyncView(int h, const XrPosef& pose) {
    WristView& wv = e.wrist[h];
    Run& R = run_[h];
    wv.pose = pose;
    wv.sizeM = e.prof->wrist[h].size;
    if (wv.adjust != e.adjust) {
        wv.adjust = e.adjust;
        wv.version++;
    }
    const Wheel* top = R.stack.back();
    bool nested = R.stack.size() > 1;
    if (wv.wheel != top || wv.nested != nested) {
        wv.wheel = top;
        wv.nested = nested;
        wv.hover = -1;
        wv.version++;
    }
    if (wv.pressed >= 0 && e.now > R.pressFlashUntil) {
        wv.pressed = -1;
        wv.version++;
    }
    std::vector<bool> on;
    if (wv.nested) on.push_back(false); // the Back cell
    for (auto& it : wv.wheel->items)
        on.push_back(e.IsOn(it.action));
    if (on != wv.on) {
        wv.on = std::move(on);
        wv.version++;
    }
}

// Adjust mode: the other hand's grip grabs the panel; it follows that hand, and its stick resizes.
bool WristPanels::UpdateGrab(int h, XrPosef& pose) {
    WristView& wv = e.wrist[h];
    const int o = 1 - h; // the grabbing hand
    const HandRaw& hr = e.fr.h[o];
    const float size = e.prof->wrist[h].size;
    bool isGripHeld = e.cur[o][C_GRIP][F_PRESS] && hr.gripValid;
    if (e.grab.target == WristGrab(h) && (!e.adjust || !isGripHeld)) {
        e.grab = Engine::GrabRun{};
        if (e.prof->haptics) e.haptics.push_back({ o, e.prof->hapticAmp * 0.6f, 0.015f });
    }
    bool gripJustPressed = isGripHeld && !e.prev[o][C_GRIP][F_PRESS];
    bool isHandNear = Len(V(hr.gripPose.position) - V(pose.position)) < size * 0.7f + 0.08f;
    if (e.adjust && !e.grab.Active() && gripJustPressed && isHandNear) e.StartGrab(WristGrab(h), o, pose);
    if (e.grab.target != WristGrab(h)) return false;

    WristStyle& Wm = e.prof->wrist[h];
    // Keeps the grabbing hand's angle; saved relative to this arm's controller.
    Wm.pose = { true, PMul(PInv(e.fr.h[h].gripPose), e.GrabbedPose()) };
    float dt = (float)std::clamp(e.now - e.lastNow, 0.0, 0.1);
    auto deadZone = [](float v) {
        return std::fabs(v) < 0.25f ? 0.f : v;
    };
    Wm.size = std::clamp(Wm.size * (1.f + deadZone(hr.sy) * dt * 0.8f), 0.05f, 0.4f);
    Vec3 normal;
    if (PoseNow(h, pose, normal)) {
        wv.pose = pose;
        wv.sizeM = Wm.size;
    }
    wv.cursor = false;
    wv.touchDepth = 1.f;
    if (wv.hover != -1) {
        wv.hover = -1;
        wv.version++;
    }
    return true;
}

// In adjust mode only page navigation and the Adjust button itself ("Done") can be pressed.
bool WristPanels::IsCellAllowed(int h, int cell) const {
    if (!e.adjust) return true;
    const WristView& wv = e.wrist[h];
    int idx = cell - (wv.nested ? 1 : 0);
    if (idx < 0) return true; // the automatic Back cell
    if (idx >= (int)wv.wheel->items.size()) return false;
    ActType t = wv.wheel->items[idx].action.type;
    return t == ActType::Adjust || t == ActType::Page || t == ActType::Back || t == ActType::Keyboard;
}

// Poke: the tip of the other controller pushes through the panel surface. False = the panel closed.
bool WristPanels::UpdatePoke(int h, const XrPosef& pose, bool settled, int& hover) {
    const float size = e.prof->wrist[h].size;
    WristView& wv = e.wrist[h];
    Run& R = run_[h];
    const int o = 1 - h; // the pressing hand
    Vec3 tip = e.FingertipPos(o);
    float u, v, d;
    ToPanel(h, pose, tip, u, v, d);
    bool inside = u >= 0 && u <= 1 && v >= 0 && v <= 1;
    wv.touchDepth = inside ? d : 1.f;
    if (inside && d > -0.04f && d < WristView::kPokeTakeoverM) hover = CellAt(h, u, v);
    // Touch cursor: shows where the fingertip will land, shrinking and filling in as it gets close.
    const float kCursorRange = 0.08f; // shown a little before the laser hands over, so the spot can be aimed
    wv.cursor = inside && d > -0.04f && d < kCursorRange;
    if (wv.cursor) {
        float k = d <= 0.f ? 0.f : d / kCursorRange; // 0 touching .. 1 far
        Vec3 at = V(pose.position) + Rotate(pose.orientation, { (u - 0.5f) * size, (0.5f - v) * size, 0.002f });
        wv.cursorPose = { pose.orientation, { at.x, at.y, at.z } };
        wv.cursorSize = 0.010f + 0.018f * k;
        wv.cursorLevel = d <= 0.f ? 8 : std::min(7, (int)((1.f - k) * 8.f));
    }
    if (!inside || d > 0.02f) R.pokeArmed = true; // pulled back out: ready for the next poke
    bool pushedThrough = inside && R.prevDepth > 0.f && d <= 0.f;
    if (settled && R.pokeArmed && pushedThrough && hover >= 0 && IsCellAllowed(h, hover)) {
        R.pokeArmed = false;
        Activate(h, hover, o);
        if (!wv.visible || R.closedByItem) {
            Hide(h);
            return false;
        }
    }
    R.prevDepth = inside ? d : 1.f;
    return true;
}

// Point: laser from the other hand, trigger to press. False = the panel closed.
bool WristPanels::UpdatePoint(int h, const XrPosef& pose, const Vec3& n, bool settled, int& hover) {
    const int o = 1 - h; // the pressing hand
    const HandRaw& hr = e.fr.h[o];
    Vec3 ro = V(hr.aimPose.position), rd = Rotate(hr.aimPose.orientation, { 0, 0, -1 });
    float den = Dot(rd, n);
    if (std::fabs(den) > 1e-4f) {
        float t = Dot(V(pose.position) - ro, n) / den;
        if (t > 0 && t < 1.5f) {
            float u, v, d;
            ToPanel(h, pose, ro + rd * t, u, v, d);
            hover = CellAt(h, u, v);
        }
    }
    bool trigEdge = e.cur[o][C_TRIGGER][F_PRESS] && !e.prev[o][C_TRIGGER][F_PRESS];
    if (settled && trigEdge && hover >= 0 && IsCellAllowed(h, hover)) {
        Activate(h, hover, o);
        if (run_[h].closedByItem) {
            Hide(h);
            return false;
        }
    }
    return true;
}

// A panel that always shows is in the way of hands that are busy with the game, so it only answers (and the laser and
// fingertip only show) while the other hand points at or near its front, or the fingertip is close, with the panel in view.
bool WristPanels::IsPointedAt(int h, const XrPosef& pose, const Vec3& n) const {
    const WristStyle& W = e.prof->wrist[h];
    if (W.show == WristShow::Look || e.adjust) return true;
    const WristView& wv = e.wrist[h];
    const int o = 1 - h; // the pressing hand
    const HandRaw& hr = e.fr.h[o];
    if (!hr.aimValid) return false;
    // A trigger already held elsewhere belongs to the game (firing while the hand sweeps past).
    if (e.cur[o][C_TRIGGER][F_PRESS] && wv.hover < 0) return false;
    Vec3 fwd = Rotate(e.fr.head.orientation, { 0, 0, -1 });
    Vec3 toPanel = Norm(V(pose.position) - V(e.fr.head.position));
    if (Dot(fwd, toPanel) < std::cos(45.f * kDeg)) return false;

    const float marginM = wv.pointedAt ? 0.07f : 0.04f; // looser once on, so it does not flicker
    auto isNearPanel = [&](Vec3 worldPoint, float& depthM) {
        float u, v;
        ToPanel(h, pose, worldPoint, u, v, depthM);
        float m = marginM / W.size;
        return u >= -m && u <= 1 + m && v >= -m && v <= 1 + m;
    };
    float depthM;
    if (W.press != PressMethod::Point && isNearPanel(e.FingertipPos(o), depthM) && depthM > -0.04f && depthM < 0.10f) return true;

    Vec3 ro = V(hr.aimPose.position), rd = Rotate(hr.aimPose.orientation, { 0, 0, -1 });
    float den = Dot(rd, n);
    if (den > -0.15f) return false; // along the panel or from behind
    float t = Dot(V(pose.position) - ro, n) / den;
    float reachM = W.press == PressMethod::Poke ? 0.25f : 1.5f;
    return t > 0 && t < reachM && isNearPanel(ro + rd * t, depthM);
}

bool WristPanels::UpdatePointedAt(int h, const XrPosef& pose, const Vec3& n) {
    WristView& wv = e.wrist[h];
    Run& R = run_[h];
    bool isPointedAt = IsPointedAt(h, pose, n);
    if (isPointedAt && !wv.pointedAt) {
        R.pointedSince = e.now;
        R.pokeArmed = false; // a fingertip already in the panel must come out first
        R.prevDepth = 1.f;
    }
    wv.pointedAt = isPointedAt;
    if (isPointedAt) return true;
    wv.cursor = false;
    wv.touchDepth = 1.f;
    if (wv.hover != -1) {
        wv.hover = -1;
        wv.version++;
    }
    return false;
}

void WristPanels::Update(int h) {
    const WristStyle& W = e.prof->wrist[h];
    const WristStyle& src = e.prof->WristPages(h); // whose pages are shown
    WristView& wv = e.wrist[h];
    Run& R = run_[h];
    bool hasPages = src.pages.count(src.start) > 0;
    bool isBlocked = (e.wr.open && !e.adjust) || e.kb.visible || !e.fr.headValid;
    XrPosef pose;
    Vec3 n;
    if (!W.enabled || !hasPages || isBlocked || !PoseNow(h, pose, n)) {
        Hide(h);
        R.condSince = -1;
        return;
    }
    if (!UpdateVisibility(h, pose, n)) return;
    SyncView(h, pose);
    if (UpdateGrab(h, pose)) return;
    if (!UpdatePointedAt(h, pose, n)) return;

    const int o = 1 - h; // the pressing hand
    const HandRaw& hr = e.fr.h[o];
    // (a panel shown by looking is pointed at from the start)
    double usableSince = W.show == WristShow::Always ? std::max(R.shownAt, R.pointedSince) : R.shownAt;
    bool settled = e.now - usableSince > 0.2; // nothing fires in the first moment
    int hover = -1;
    wv.cursor = false;
    wv.touchDepth = 1.f;
    if (W.press != PressMethod::Point && hr.aimValid && !UpdatePoke(h, pose, settled, hover)) return;
    if (W.press != PressMethod::Poke && hover < 0 && hr.aimValid && !UpdatePoint(h, pose, n, settled, hover)) return;
    if (hover != wv.hover) {
        wv.hover = hover;
        wv.version++;
        if (hover >= 0 && e.prof->haptics) e.haptics.push_back({ o, e.prof->hapticAmp * 0.5f, 0.008f });
    }
}
