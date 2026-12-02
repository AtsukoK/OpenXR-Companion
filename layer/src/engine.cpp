#include "engine.h"
#include "gamepad.h"
#include "keys.h"
#include <algorithm>

void Engine::SetProfile(std::shared_ptr<Profile> p) {
    Reset();
    prof = std::move(p);
    bs.assign(prof ? prof->bindings.size() : 0, BState{});
    if (prof) Keys::SetFocusWindow(prof->focusWindow);
    if (prof) { // the editor's screen settings apply on every (re)load; on/off survives a reload
        const ScreenStyle& S = prof->screen;
        screen.place = S.place;
        screen.monitor = S.monitor;
        screen.fps = S.fps;
        if (S.source == ScreenSource::Window && screen.source != ScreenSource::Window) {
            screen.source = ScreenSource::Window;
            screen.windowMatch = S.window;
            screen.windowTitle = S.windowTitle;
            screen.windowStep = 0;
            screen.windowAsk++;
        } else if (S.source == ScreenSource::Monitor)
            screen.source = ScreenSource::Monitor;
        if (!screenMirror.run_.init) {
            screen.on = S.startOn;
            screenMirror.run_.placeFront = screen.on;
            screenMirror.run_.init = true;
        } else if (screen.on)
            screenMirror.run_.placeFront = true;
        bindingDisplay.ProfileChanged();
        offs = prof->offsets; // controller offsets: the file's values (also after the editor saves)
        offsetsPanel.run_.sel = offs.linkHands ? 2 : (offsetsPanel.run_.sel == 2 ? 1 : offsetsPanel.run_.sel);
        offsetsPanel.run_.kind = offs.aimSame ? 2 : (offsetsPanel.run_.kind == 2 ? 0 : offsetsPanel.run_.kind);
    }
}

void Engine::Reset() {
    if (wr.open) CloseWheel();
    { // the views start over, but their version numbers keep counting up: the overlay redraws a panel only when its
      // version differs from the one it drew, so a restart from 0 could leave an old picture (old columns) on screen
        uint64_t v = kb.version, bv = kb.barVersion;
        kb = KeyboardView{};
        kb.version = v + 1;
        kb.barVersion = bv + 1;
    }
    keyboard.run_.repeatKey = keyboard.run_.repeatHand = -1;
    for (int h = 0; h < 2; h++) {
        uint64_t wv = wrist[h].version;
        wrist[h] = WristView{};
        wrist[h].version = wv + 1; // see above: always a new number after a reload
        wristPanels.run_[h] = {};
    }
    adjust = false;
    grab = GrabRun{};
    adjustClosedAt = -1;
    offView.open = false;
    offView.version++;
    menu.Close();
    offsetsPanel.run_.grabArmed = false;
    offGrabHand = -1;
    offsetsPanel.run_.uiHand = -1;
    offsetsPanel.run_.saveAt = -1;
    screenMirror.run_.press.active = false;
    if (screenMirror.run_.mouseL) Keys::MouseButton(0, false);
    if (screenMirror.run_.mouseR) Keys::MouseButton(1, false);
    screenMirror.run_.mouseL = screenMirror.run_.mouseR = false;
    screen.hoverHand = -1;
    Keys::ReleaseAll();
    keyToggles.clear();
    xrToggles.clear();
    xrHolds.clear();
    pulses.clear();
    padToggles.clear();
    padHolds.clear();
    padPulses.clear();
    steadyAim = HeldSwitch{};
    bindingDisplay.labels.holds.clear();
    bindingDisplay.presses.holds.clear();
    toggledModes.clear();
    layers.clear();
    for (auto& b : bs)
        b = BState{};
    memset(blockOut, 0, sizeof(blockOut));
    for (auto& h : ovOut)
        for (auto& o : h)
            o = Override{};
}

bool Engine::IsOn(const Action& a) const {
    switch (a.type) {
    case ActType::Key:
        return a.mode == ActMode::Toggle && keyToggles.count(a.keys) > 0;
    case ActType::XrInput:
        return a.mode == ActMode::Toggle && xrToggles.count({ a.target.hand, a.target.comp }) > 0;
    case ActType::Gamepad:
        return a.mode == ActMode::Toggle && padToggles.count(a.pad) > 0;
    case ActType::Layer:
        return layers.count(a.layer) > 0;
    case ActType::Screen:
        return (a.mode == ActMode::Toggle || a.mode == ActMode::On) && screen.on && (!a.place || *a.place == screen.place);
    case ActType::Mirror:
        return a.mode != ActMode::Off && mirrorOn;
    case ActType::Offsets:
        return (a.mode == ActMode::Panel && offView.open) || ((a.mode == ActMode::Enable || a.mode == ActMode::On) && offs.enabled);
    case ActType::SteadyAim:
        if (a.mode == ActMode::Enable) return steadyAimAllowed;
        return a.mode != ActMode::Off && steadyAim.On();
    case ActType::BindingLabels:
        return a.mode != ActMode::Off && bindingDisplay.labels.On();
    case ActType::PressFeed:
        return a.mode != ActMode::Off && bindingDisplay.presses.On();
    case ActType::Menu:
        return menuView.open;
    default:
        return false;
    }
}

void Engine::Toast(const std::string& s, double sec) {
    if (prof && !prof->notifications) return;
    toast = s;
    toastUntil = NowSec() + sec;
    toastVersion++;
}

// The Index grip's "full squeeze": force once the grip is closed (a light squeeze is already near 1 on the value).
static constexpr float kIndexGripFullOn = 0.5f, kIndexGripFullOff = 0.35f;

void Engine::ComputeDown() {
    memcpy(prev, cur, sizeof(cur));
    memset(cur, 0, sizeof(cur));
    const Profile& p = *prof;
    for (int h = 0; h < 2; h++) {
        const HandRaw& r = fr.h[h];
        auto hyst = [&](int c, int f, bool cond_on, bool cond_hold) {
            cur[h][c][f] = prev[h][c][f] ? cond_hold : cond_on;
        };
        cur[h][C_BTN1][F_PRESS] = r.b1;
        cur[h][C_BTN1][F_TOUCH] = r.b1t || r.b1;
        cur[h][C_BTN2][F_PRESS] = r.b2;
        cur[h][C_BTN2][F_TOUCH] = r.b2t || r.b2;
        hyst(C_TRIGGER, F_PRESS, r.trig > p.pressOn, r.trig > p.pressOff);
        cur[h][C_TRIGGER][F_TOUCH] = r.trigT || cur[h][C_TRIGGER][F_PRESS];
        hyst(C_GRIP, F_PRESS, r.grip > p.pressOn, r.grip > p.pressOff);
        cur[h][C_GRIP][F_TOUCH] = r.gripTouch || cur[h][C_GRIP][F_PRESS];
        // The click at the end of the squeeze. The Index grip has no click: a firm squeeze (force) stands in for it.
        if (r.kind == ControllerKind::Index)
            hyst(C_GRIP, F_FULL, r.gripForce > kIndexGripFullOn, r.gripForce > kIndexGripFullOff);
        else
            cur[h][C_GRIP][F_FULL] = r.gripClick;
        cur[h][C_TRIGGER][F_FULL] = r.trigClick; // and of the pull
        cur[h][C_STICK][F_PRESS] = r.sc;
        cur[h][C_STICK][F_TOUCH] = r.st || r.sc;
        // A direction also has to be within the hand's direction zone (when one is set), so a forward push that
        // leans a little sideways doesn't also count as left or right.
        const StickShape& zone = p.sticks[h];
        bool up = InDirectionZone(zone, r.sx, r.sy, 0, 1), down = InDirectionZone(zone, r.sx, r.sy, 0, -1);
        bool right = InDirectionZone(zone, r.sx, r.sy, 1, 0), left = InDirectionZone(zone, r.sx, r.sy, -1, 0);
        hyst(C_STICK, F_UP, up && r.sy > p.stickOn, up && r.sy > p.stickOff);
        hyst(C_STICK, F_DOWN, down && r.sy < -p.stickOn, down && r.sy < -p.stickOff);
        hyst(C_STICK, F_RIGHT, right && r.sx > p.stickOn, right && r.sx > p.stickOff);
        hyst(C_STICK, F_LEFT, left && r.sx < -p.stickOn, left && r.sx < -p.stickOff);
        cur[h][C_THUMBREST][F_TOUCH] = cur[h][C_THUMBREST][F_PRESS] = r.rest;
        cur[h][C_MENU][F_PRESS] = cur[h][C_MENU][F_TOUCH] = r.menu;
        for (int c = C_FRAME_FIRST; c <= C_FRAME_LAST; c++) {
            cur[h][c][F_PRESS] = r.more[c];
            cur[h][c][F_TOUCH] = r.moreT[c] || r.more[c];
        }
        // The trackpad: pressed (by force or click), touched, and swiped: touched toward an edge.
        hyst(C_TRACKPAD, F_PRESS, r.padPress > p.pressOn, r.padPress > p.pressOff);
        cur[h][C_TRACKPAD][F_TOUCH] = r.padTouch || cur[h][C_TRACKPAD][F_PRESS];
        bool padOn = cur[h][C_TRACKPAD][F_TOUCH];
        hyst(C_TRACKPAD, F_UP, padOn && r.padY > p.stickOn && std::fabs(r.padY) > std::fabs(r.padX), padOn && r.padY > p.stickOff);
        hyst(C_TRACKPAD, F_DOWN, padOn && r.padY < -p.stickOn && std::fabs(r.padY) > std::fabs(r.padX), padOn && r.padY < -p.stickOff);
        hyst(C_TRACKPAD, F_RIGHT, padOn && r.padX > p.stickOn && std::fabs(r.padX) > std::fabs(r.padY), padOn && r.padX > p.stickOff);
        hyst(C_TRACKPAD, F_LEFT, padOn && r.padX < -p.stickOn && std::fabs(r.padX) > std::fabs(r.padY), padOn && r.padX < -p.stickOff);
    }
}

bool Engine::CompActive(int h, int c) const {
    const HandRaw& r = fr.h[h];
    switch (c) {
    case C_TRIGGER:
        return r.trig > prof->pressOff * 0.5f;
    case C_GRIP:
        return r.grip > prof->pressOff * 0.5f;
    case C_STICK:
        return r.sc || std::sqrt(r.sx * r.sx + r.sy * r.sy) > 0.25f;
    case C_THUMBREST:
        return false;
    default:
        return cur[h][c][F_PRESS];
    }
}

bool Engine::LayersOk(const Binding& b) const {
    for (auto& l : b.layers)
        if (!layers.count(l)) return false;
    for (auto& l : b.notLayers)
        if (layers.count(l)) return false;
    return true;
}

void Engine::EditBindings(const std::function<void(std::vector<Binding>&)>& edit) {
    for (int i = 0; i < (int)bs.size(); i++)
        if (bs[i].armed) EndB(i);
    xrHolds.clear();
    edit(prof->bindings);
    bs.assign(prof->bindings.size(), BState{});
    steadyAim.holds.clear();
    bindingDisplay.BindingsChanged();
}

void Engine::EditProfile(const std::function<void(Profile&)>& edit) {
    if (wr.open) CloseWheel();
    for (int h = 0; h < 2; h++) {
        wristPanels.Hide(h);
        wristPanels.run_[h].stack.clear();
        wrist[h].version++;
    }
    EditBindings([&](std::vector<Binding>&) { edit(*prof); });
}

Override Engine::MakeOv(const InputId& t) {
    Override o;
    o.on = true;
    switch (t.feat) {
    case F_PRESS:
    case F_FULL:
        o.press = true;
        o.touch = true;
        o.value = 1;
        break;
    case F_TOUCH:
        o.touch = true;
        break;
    case F_UP:
        o.y = 1;
        o.touch = true;
        break;
    case F_DOWN:
        o.y = -1;
        o.touch = true;
        break;
    case F_LEFT:
        o.x = -1;
        o.touch = true;
        break;
    case F_RIGHT:
        o.x = 1;
        o.touch = true;
        break;
    }
    return o;
}

void Engine::SetLayer(const std::string& l, bool on) {
    bool had = layers.count(l) > 0;
    if (on == had) return;
    if (on)
        layers.insert(l);
    else
        layers.erase(l);
    if (!on) toggledModes.erase(l);
    Log("layer %s %s", l.c_str(), on ? "on" : "off");
    std::string up = l;
    for (char& c : up) c = (char)toupper((unsigned char)c);
    Toast(up + " mode " + (on ? "ON" : "off"), 1.5);
    if (prof && prof->haptics) haptics.push_back({ 1, prof->hapticAmp * (on ? 0.8f : 0.4f), 0.03f });
    ShowModes();
}

std::vector<std::string> Engine::ModeNames() const {
    std::set<std::string> s;
    if (!prof) return {};
    auto act = [&](const Action& a) { if (a.type == ActType::Layer && !a.layer.empty()) s.insert(a.layer); };
    for (auto& b : prof->bindings) {
        for (auto& l : b.layers) s.insert(l);
        for (auto& l : b.notLayers) s.insert(l);
        act(b.action);
        if (b.hasTapAction) act(b.tapAction);
    }
    for (auto& [n, w] : prof->wheels)
        for (auto& i : w.items) act(i.action);
    for (int h = 0; h < 2; h++)
        for (auto& [n, w] : prof->wrist[h].pages)
            for (auto& i : w.items) act(i.action);
    for (auto& [n, m] : prof->modes) s.insert(n);
    return { s.begin(), s.end() };
}

// The badge over the wrist panels and in the wheel: the modes on now, the switched-on ones first.
void Engine::ShowModes() {
    std::string text;
    uint32_t color = 0;
    auto add = [&](const std::string& l) {
        std::string up = l;
        for (char& c : up) c = (char)toupper((unsigned char)c);
        if (!text.empty()) text += " + ";
        text += up;
        if (!color) {
            auto it = prof ? prof->modes.find(l) : decltype(prof->modes.end()){};
            color = prof && it != prof->modes.end() ? it->second.color : 0xFFE0A030;
        }
    };
    for (auto& l : toggledModes)
        if (layers.count(l)) add(l);
    for (auto& l : layers)
        if (!toggledModes.count(l)) add(l);
    for (int h = 0; h < 2; h++)
        if (wrist[h].mode != text || wrist[h].modeColor != color) {
            wrist[h].mode = text;
            wrist[h].modeColor = color;
            wrist[h].version++;
        }
    if (view.mode != text || view.modeColor != color) {
        view.mode = text;
        view.modeColor = color;
        Dirty();
    }
}

// Returns true when the action keeps running until EndAction (hold behaviour).
bool Engine::RunAction(const Action& a, int hand, int bi, bool fromWheel) {
    bool hold = (a.mode == ActMode::Hold) && !fromWheel;
    switch (a.type) {
    case ActType::Key:
        if (a.mode == ActMode::Toggle) {
            if (keyToggles.count(a.keys)) {
                keyToggles.erase(a.keys);
                Keys::Up(a.keys);
            } else {
                keyToggles.insert(a.keys);
                Keys::Down(a.keys);
            }
            return false;
        }
        // A key on a controller button (bi >= 0) acts like the real key: down while you hold the button, up when you
        // let go, at least tapMs long. Wheel items, panel buttons and menus have no button held: one quick tap.
        if (hold || (a.mode == ActMode::Tap && bi >= 0)) {
            Keys::Down(a.keys);
            if (bi >= 0) keyDownAt[bi] = now;
            return true;
        }
        Keys::Tap(a.keys, a.tapMs);
        return false;
    case ActType::Sequence:
        Keys::Sequence(a.steps);
        return false;
    case ActType::XrInput: {
        auto key = std::make_pair(a.target.hand, a.target.comp);
        if (a.mode == ActMode::Toggle) {
            if (xrToggles.count(key))
                xrToggles.erase(key);
            else
                xrToggles[key] = MakeOv(a.target);
            return false;
        }
        if (hold || (a.mode == ActMode::Tap && bi >= 0)) { // like the key: held while the controller button is
            xrHolds[bi] = { key, MakeOv(a.target) };
            if (!hold) // and at least tapMs, however short the press
                pulses.push_back({ a.target.hand, a.target.comp, MakeOv(a.target), now + std::max(a.tapMs, 30) / 1000.0 });
            return true;
        }
        pulses.push_back({ a.target.hand, a.target.comp, MakeOv(a.target), now + std::max(a.tapMs, 30) / 1000.0 });
        return false;
    }
    case ActType::Gamepad: {
        double until = now + std::max(a.tapMs, 60) / 1000.0;
        if (a.mode == ActMode::Toggle) {
            if (!padToggles.erase(a.pad)) padToggles.insert(a.pad);
            return false;
        }
        if (hold || (a.mode == ActMode::Tap && bi >= 0)) { // like a real pad button: held while the controller button is
            padHolds[bi] = a.pad;
            if (!hold) padPulses.push_back({ a.pad, until });
            return true;
        }
        padPulses.push_back({ a.pad, until });
        return false;
    }
    case ActType::Layer: {
        if (a.mode == ActMode::Hold && !fromWheel) {
            SetLayer(a.layer, true);
            return true;
        }
        bool turnOn = a.mode == ActMode::On || (a.mode != ActMode::Off && !layers.count(a.layer));
        if (turnOn) {
            std::string me = a.layer;
            for (char& c : me) c = (char)tolower((unsigned char)c);
            auto together = [&](const std::string& l) {
                std::string k = l;
                for (char& c : k) c = (char)tolower((unsigned char)c);
                auto it = prof->modes.find(k);
                return it != prof->modes.end() && it->second.together;
            };
            if (!together(a.layer)) // exclusive: the other switched-on modes go off
                for (auto l : std::vector<std::string>(toggledModes.begin(), toggledModes.end()))
                    if (l != a.layer && !together(l)) SetLayer(l, false);
            toggledModes.insert(a.layer);
            SetLayer(a.layer, true);
        } else
            SetLayer(a.layer, false);
        return false;
    }
    case ActType::Wheel:
        if (fromWheel) {
            auto it = prof->wheels.find(a.wheel);
            if (it != prof->wheels.end()) PushWheel(&it->second);
            return false;
        }
        OpenWheel(a, bi, hand);
        return wr.open && wr.confirm == ConfirmMode::Release;
    case ActType::Back:
        if (wr.open) {
            if (wr.stack.size() > 1) {
                wr.stack.pop_back();
                wr.hovered = -1;
                Dirty();
            } else
                CloseWheel();
        }
        return false;
    case ActType::Close:
        if (wr.open) CloseWheel();
        return false;
    case ActType::Reload:
        reloadRequested = true;
        return false;
    case ActType::Keyboard:
        keyboard.Open(bi);
        return false;
    case ActType::Screen:
        ScreenAction(a);
        return false;
    case ActType::Offsets:
        OffsetsAction(a);
        return false;
    case ActType::SteadyAim:
    case ActType::BindingLabels:
    case ActType::PressFeed:
        return SwitchAction(a, fromWheel ? -1 : bi);
    case ActType::Mirror:
        mirrorAsk = a.mode == ActMode::On ? MirrorRequest::On : a.mode == ActMode::Off ? MirrorRequest::Off : MirrorRequest::Toggle;
        return false;
    case ActType::Menu:
        if (wr.open) CloseWheel();
        menu.Toggle();
        return false;
    case ActType::Adjust:
        adjust = !adjust;
        grab = GrabRun{};
        if (adjust)
            Toast("Grab and move things with the grip, resize with the stick, then click Done adjusting", 4.0);
        else {
            saveRequested = true;
            Toast("Positions saved", 2.0);
            if (wr.open) CloseWheel();
        }
        Log("adjust mode %s", adjust ? "on" : "off");
        return false;
    default:
        return false;
    }
}

HeldSwitch& Engine::SwitchOf(ActType t) {
    return t == ActType::BindingLabels ? bindingDisplay.labels : t == ActType::PressFeed ? bindingDisplay.presses : steadyAim;
}

// Held: on while the controller button is. A wheel item, a tap or a double-tap has nothing to hold, so it switches.
bool Engine::SwitchAction(const Action& a, int bi) {
    if (a.type == ActType::SteadyAim && a.mode == ActMode::Enable) {
        steadyAimAllowed = !steadyAimAllowed;
        Log("Steady aim %s (master switch)", steadyAimAllowed ? "allowed" : "blocked");
        Toast(steadyAimAllowed ? "Steady aim allowed" : "Steady aim OFF: no button turns it on", 1.5);
        return false;
    }
    HeldSwitch& sw = SwitchOf(a.type);
    bool canHold = bi >= 0 && prof->bindings[bi].gesture != Gesture::Tap && prof->bindings[bi].gesture != Gesture::DoubleTap;
    if (a.mode == ActMode::Hold && canHold) {
        sw.holds.insert(bi); // no message or buzz: either would disturb a steadied shot
        return true;
    }
    sw.on = a.mode == ActMode::On ? true : a.mode == ActMode::Off ? false : !sw.on;
    std::string name = a.type == ActType::BindingLabels ? "Bindings around the controllers"
                       : a.type == ActType::PressFeed   ? "Presses on the wrist panels"
                                                        : "Steady aim";
    Log("%s %s", name.c_str(), sw.on ? "on" : "off");
    bool needsOffsets = a.type == ActType::SteadyAim && sw.on && !offs.enabled;
    Toast(needsOffsets ? "Steady aim needs controller offsets turned on" : name + (sw.on ? " ON" : " off"), 1.5);
    return false;
}

void Engine::EndAction(const Action& a, int bi) {
    switch (a.type) {
    case ActType::Key: {
        auto it = keyDownAt.find(bi);
        int wait = 0;
        if (it != keyDownAt.end()) {
            wait = std::max(0, a.tapMs - (int)((now - it->second) * 1000));
            keyDownAt.erase(it);
        }
        Keys::UpAfter(a.keys, wait);
        break;
    }
    case ActType::XrInput:
        xrHolds.erase(bi);
        break;
    case ActType::Gamepad:
        padHolds.erase(bi);
        break;
    case ActType::SteadyAim:
    case ActType::BindingLabels:
    case ActType::PressFeed:
        SwitchOf(a.type).holds.erase(bi);
        break;
    case ActType::Layer:
        SetLayer(a.layer, false);
        break;
    case ActType::Wheel:
        if (wr.open && wr.opener == bi && wr.confirm == ConfirmMode::Release) {
            if (wr.hovered >= 0)
                Select(wr.hovered);
            else
                CloseWheel();
        }
        break;
    default:
        break;
    }
}

void Engine::Fire(int bi) {
    const Binding& b = prof->bindings[bi];
    BState& s = bs[bi];
    s.fired = true;
    Log("fire '%s' (%s)", b.name.c_str(), b.chordText.c_str());
    bool holds = RunAction(b.action, b.chord.back().hand, bi, false);
    bool wantsEnd = holds && (b.gesture == Gesture::Press || b.gesture == Gesture::Hold || b.gesture == Gesture::WhileHeld ||
                              b.gesture == Gesture::DoubleTapHold);
    bindingDisplay.Fired(bi, b.action, wantsEnd, false);
    if (wantsEnd)
        s.needEnd = true;
    else if (holds)
        EndAction(b.action, bi);
}

void Engine::EndB(int bi) {
    BState& s = bs[bi];
    if (s.needEnd) {
        s.needEnd = false;
        EndAction(prof->bindings[bi].action, bi);
        bindingDisplay.Released(bi);
    }
}

float Engine::AnalogOf(const InputId& i) const {
    const HandRaw& r = fr.h[i.hand];
    if (i.feat == F_PRESS) {
        if (i.comp == C_TRIGGER) return r.trig;
        if (i.comp == C_GRIP) return r.grip;
        if (i.comp == C_TRACKPAD && r.kind == ControllerKind::Index) return r.padPress; // WMR's is a click
    }
    if (i.feat == F_FULL && i.comp == C_GRIP && r.kind == ControllerKind::Index) return r.gripForce;
    return -1;
}

void Engine::UpdateBindingPressPoints() {
    auto& B = prof->bindings;
    for (int i = 0; i < (int)B.size() && i < (int)bs.size(); i++) {
        BState& s = bs[i];
        s.analogPrev = s.analogDown;
        float at = B[i].pressAt;
        float v = at > 0 ? AnalogOf(B[i].chord.back()) : -1;
        if (v < 0) {
            s.analogDown = false;
            continue;
        }
        float off = std::max(at - 0.12f, at * 0.5f); // a small gap so a shaky hand near the point doesn't flicker
        s.analogDown = s.analogDown ? v > off : v > at;
    }
}

// A running double flick with its own release point: the stick's distance from the middle, in any direction.
static bool IsDirection(const InputId& t) {
    return (t.comp == C_STICK || t.comp == C_TRACKPAD) && (t.feat == F_UP || t.feat == F_DOWN || t.feat == F_LEFT || t.feat == F_RIGHT);
}

bool Engine::TrigDown(int i) const {
    const Binding& b = prof->bindings[i];
    if (b.gesture == Gesture::DoubleTapHold && b.releaseAt > 0 && bs[i].fired && IsDirection(b.chord.back())) {
        const HandRaw& r = fr.h[b.chord.back().hand];
        float x = b.chord.back().comp == C_STICK ? r.sx : r.padX, y = b.chord.back().comp == C_STICK ? r.sy : r.padY;
        if (b.chord.back().comp == C_TRACKPAD && !r.padTouch) return false;
        return std::sqrt(x * x + y * y) > b.releaseAt;
    }
    if (b.pressAt > 0 && AnalogOf(b.chord.back()) >= 0) return bs[i].analogDown;
    return Down(b.chord.back());
}

bool Engine::TrigPressed(int i) const {
    const Binding& b = prof->bindings[i];
    if (b.pressAt > 0 && AnalogOf(b.chord.back()) >= 0) return bs[i].analogDown && !bs[i].analogPrev;
    return Pressed(b.chord.back());
}

void Engine::ProcessBindings() {
    auto& B = prof->bindings;
    UpdateBindingPressPoints();
    // Releases and holds of armed bindings.
    for (int i = 0; i < (int)B.size(); i++) {
        BState& s = bs[i];
        if (!s.armed) continue;
        const Binding& b = B[i];
        const InputId& trig = b.chord.back();
        double dur = now - s.armTime;
        if (!TrigDown(i)) {
            s.armed = false;
            if (b.gesture == Gesture::Tap && dur * 1000 < b.tapMs) {
                bool otherFired = false;
                for (int j = 0; j < (int)B.size(); j++)
                    if (j != i && bs[j].fired && bs[j].armTime == s.armTime && B[j].chord.back() == trig) otherFired = true;
                if (!otherFired) Fire(i);
            }
            if (b.gesture == Gesture::Hold && !s.fired && b.hasTapAction) {
                // A short press does its own thing: one quick tap of it (nothing stays held, the button is already up).
                Action t = b.tapAction;
                if (t.mode == ActMode::Hold) t.mode = ActMode::Tap;
                Log("short press '%s' (%s)", b.name.c_str(), b.chordText.c_str());
                if (RunAction(t, trig.hand, -1, false)) EndAction(t, -1);
                bindingDisplay.Fired(i, t, false, true);
            } else if (b.gesture == Gesture::Hold && !s.fired && b.tapPassthrough)
                pulses.push_back({ trig.hand, trig.comp, MakeOv(trig), now + 0.08 });
            // Double-tap with a single-tap action: a short first tap waits for the window to pass (below).
            if (b.gesture == Gesture::DoubleTap && b.hasTapAction)
                s.singlePending = !s.fired && s.lastTap >= 0 && dur * 1000 <= b.doubleTapMs;
            EndB(i);
            continue;
        }
        if (b.gesture == Gesture::Hold && !s.fired && dur * 1000 >= b.holdMs) Fire(i);
    }
    // Double-tap bindings with a single-tap action: no second tap within the window = a single tap. It comes the
    // window's length late (it can't be known sooner); a long press or a double tap never runs it.
    for (int i = 0; i < (int)B.size(); i++) {
        BState& s = bs[i];
        if (!s.singlePending) continue;
        const Binding& b = B[i];
        if (s.lastTap < 0 || !b.hasTapAction || b.gesture != Gesture::DoubleTap) { s.singlePending = false; continue; }
        if (s.armed || (now - s.lastTap) * 1000 <= b.doubleTapMs) continue;
        s.singlePending = false;
        s.lastTap = -1;
        Action t = b.tapAction;
        if (t.mode == ActMode::Hold) t.mode = ActMode::Tap;
        Log("single tap '%s' (%s)", b.name.c_str(), b.chordText.c_str());
        if (RunAction(t, b.chord.back().hand, -1, false)) EndAction(t, -1);
        bindingDisplay.Fired(i, t, false, true);
    }
    // A double tap on a .touch input only counts touches that never become a real press:
    // pressing the button (e.g. B twice fast to loot) cancels it, so it can't open a wheel.
    // (Thumbrest and menu report touch and press as the same thing, so they're left alone.)
    for (int i = 0; i < (int)B.size(); i++) {
        const InputId& t = B[i].chord.back();
        if (B[i].gesture == Gesture::DoubleTap && t.feat == F_TOUCH && t.comp != C_THUMBREST && t.comp != C_MENU &&
            cur[t.hand][t.comp][F_PRESS])
            bs[i].lastTap = -1;
    }
    // New presses: arm the most specific matching bindings.
    std::vector<int> cand;
    for (int i = 0; i < (int)B.size(); i++) {
        const Binding& b = B[i];
        if (!b.enabled || bs[i].armed) continue;
        const InputId& trig = b.chord.back();
        if (!TrigPressed(i)) continue;
        if (wr.open && b.action.type != ActType::Wheel && b.action.type != ActType::Keyboard && b.action.type != ActType::Adjust) continue;
        if (kb.visible && b.action.type != ActType::Keyboard && b.action.type != ActType::Adjust)
            continue; // adjust: place the open keyboard
        if (menu.IsCapturingInput()) continue; // the press picks a button for a binding, it doesn't use one
        if (menu.PointingHand() == trig.hand && (trig.comp == C_TRIGGER || trig.comp == C_STICK) && b.action.type != ActType::Menu)
            continue; // the trigger and stick of the hand pointing at the menu work the menu
        if (!LayersOk(b)) continue;
        bool others = true;
        for (size_t k = 0; k + 1 < b.chord.size(); k++)
            if (!Down(b.chord[k])) others = false;
        if (others) cand.push_back(i);
    }
    // Group by trigger, keep max specificity per trigger.
    for (int i : cand) {
        const Binding& b = B[i];
        int spec = (int)(b.chord.size() + b.layers.size());
        bool best = true;
        for (int j : cand) {
            const Binding& o = B[j];
            if (o.chord.back() == b.chord.back() && (int)(o.chord.size() + o.layers.size()) > spec) best = false;
        }
        if (!best) continue;
        BState& s = bs[i];
        s.armed = true;
        s.armTime = now;
        s.fired = false;
        if (b.gesture == Gesture::Press || b.gesture == Gesture::WhileHeld)
            Fire(i);
        else if (b.gesture == Gesture::DoubleTap || b.gesture == Gesture::DoubleTapHold) {
            if (s.lastTap >= 0 && (now - s.lastTap) * 1000 <= b.doubleTapMs) {
                s.lastTap = -1;
                s.singlePending = false;
                Fire(i);
            } else
                s.lastTap = now;
        }
    }
}

Vec3 Engine::FingertipPos(int hand) const {
    const HandRaw& hr = fr.h[hand];
    const PointerStyle& P = prof->pointer;
    float inward = hand == 1 ? -P.tipInwardM : P.tipInwardM; // toward the middle: +x for the left hand, -x for the right
    return V(hr.aimPose.position) + Rotate(hr.aimPose.orientation, { inward, P.tipUpM, -P.tipForwardM });
}

Vec3 Engine::GrabPoint(int hand) const {
    const HandRaw& hr = fr.h[hand];
    return V(hr.aimValid ? hr.aimPose.position : hr.gripPose.position);
}

// Laser pointers: for each controller, the nearest pointable surface it is aimed at.
void Engine::UpdatePointers() {
    for (int h = 0; h < 2; h++) {
        PointerView& P = pointer[h];
        P.on = false;
        P.finger = false;
        P.dot = true;
        const HandRaw& hr = fr.h[h];
        if (!hr.aimValid || !fr.headValid) continue;
        Vec3 o = V(hr.aimPose.position), d = Rotate(hr.aimPose.orientation, { 0, 0, -1 });
        Vec3 eye = V(fr.head.position);
        // A quad standing along the ray, turned to face the eye (used by the beam and the finger).
        auto alongRay = [&](Vec3 mid, Vec3 fallbackN) {
            Vec3 toEye = eye - mid;
            toEye = toEye - d * Dot(toEye, d);
            Vec3 z = Len(toEye) > 1e-4f ? Norm(toEye) : fallbackN;
            return XrPosef{ QuatFromBasis(Cross(d, z), d, z), X(mid) };
        };
        float best = 1e9f;
        XrQuaternionf bestQ{ 0, 0, 0, 1 };
        // Ray against a square/rect surface (half sizes in metres, with a little margin).
        auto test = [&](const XrPosef& pose, float hw, float hh) {
            Vec3 c = V(pose.position), n = Rotate(pose.orientation, { 0, 0, 1 });
            float den = Dot(d, n);
            if (std::fabs(den) < 1e-4f) return;
            float t = Dot(c - o, n) / den;
            if (t <= 0.01f || t > 3.f || t >= best) return;
            Vec3 l = RotateInv(pose.orientation, (o + d * t) - c);
            if (std::fabs(l.x) > hw * 1.1f || std::fabs(l.y) > hh * 1.1f) return;
            best = t;
            bestQ = pose.orientation;
        };
        if (wr.open && h == wr.selHand && (prof->sel.method == SelectMethod::Point || prof->sel.method == SelectMethod::Both))
            test(wr.pose, prof->style.radius, prof->style.radius);
        if (kb.visible) test(kb.pose, kb.widthM / 2, kb.heightM / 2);
        if (screen.interactive && screen.hoverHand == h)
            test(screen.pose, screen.widthM / 2 * 1.2f, screen.widthM * screen.aspect / 2 * 1.2f);
        if (screenMirror.run_.uiHand == h && screen.pickOpen) test(screen.pickPose, screen.pickW / 2, screen.pickH / 2);
        if (screenMirror.run_.uiHand == h && screen.barVisible) test(screen.barPose, screen.barW / 2, screen.barH / 2);
        if (offView.open && h != offGrabHand) test(offView.pose, offView.w / 2, offView.h / 2);
        if (menuView.open && !kb.visible) test(menuView.pose, menuView.w / 2, menuView.h / 2);
        int panel = 1 - h; // a hand points at the panel on the other arm
        const WristView& wv = wrist[panel];
        bool wristUp = wv.visible && wv.pointedAt && grab.target != WristGrab(panel);
        float dPanel = wristUp ? Len(V(wv.pose.position) - o) : 1e9f;
        // The laser stays until the fingertip is close enough to take over (no gap where neither shows).
        bool pokeTookOver = wv.cursor && wv.touchDepth < WristView::kPokeTakeoverM;
        if (wristUp && prof->wrist[panel].press != PressMethod::Poke && !pokeTookOver) test(wv.pose, wv.sizeM / 2, wv.sizeM / 2);
        // Fingertip silhouette: where the poke tip is, so you can find your "finger" before it reaches the panel.
        // In Adjust mode both always show, so they can be grabbed and moved.
        if ((prof->pointer.finger && wristUp && dPanel < 0.5f) || adjust) { // on every panel: it also shows where the laser starts
            const float len = 0.028f;                                       // just the tip of the finger
            Vec3 tip = FingertipPos(h);                                     // the same point the wrist panels poke with
            P.finger = true;
            P.fingerLen = len;
            P.fingerW = 0.012f;
            P.fingerPose = alongRay(tip - d * (len * 0.5f), Rotate(wv.pose.orientation, { 0, 0, 1 }));
        }
        if (best > 1e8f) {
            // Guide laser: a wrist panel is up but this hand isn't aimed at it yet. Show a short beam
            // so the ray can be found and steered onto the panel. Hidden while the touch cursor shows.
            if (!(wristUp && prof->pointer.guide && prof->wrist[panel].press != PressMethod::Poke && !pokeTookOver && dPanel < 0.8f))
                continue;
            float len = std::clamp(dPanel * 1.3f, 0.12f, 0.6f);
            P.on = true;
            P.dot = false;
            P.beamPose = alongRay(o + d * (len * 0.5f), d * -1.f);
            P.beamLen = len;
            continue;
        }
        Vec3 hit = o + d * best;
        Vec3 n = Rotate(bestQ, { 0, 0, 1 });
        P.on = true;
        P.dotPose = { bestQ, X(hit + n * 0.003f) };
        P.dotSize = 0.008f + 0.006f * best;
        P.beamPose = alongRay((o + hit) * 0.5f, n);
        P.beamLen = best;
    }
}

void Engine::ComputeBlocks() {
    bool want[2][C_COUNT]{};
    for (int i = 0; i < (int)bs.size(); i++) {
        if (!bs[i].armed) continue;
        const Binding& b = prof->bindings[i];
        if (b.block == BindingBlock::Trigger) {
            auto& t = b.chord.back();
            want[t.hand][t.comp] = true;
        } else if (b.block == BindingBlock::All)
            for (auto& t : b.chord)
                want[t.hand][t.comp] = true;
    }
    if (wr.open) {
        const BlockWhileOpen m = prof->blockWhileOpen;
        if (m == BlockWhileOpen::All) {
            for (auto& h : want)
                for (auto& c : h)
                    c = true;
        } else if (m == BlockWhileOpen::Hand) {
            for (int c = 0; c < C_COUNT; c++)
                want[wr.selHand][c] = want[wr.openerHand][c] = true;
        } else if (m == BlockWhileOpen::Minimal) {
            want[wr.selHand][C_STICK] = true;
            if (prof->sel.confirmComp >= 0) want[wr.selHand][prof->sel.confirmComp] = true;
            if (prof->sel.cancelComp >= 0) want[wr.selHand][prof->sel.cancelComp] = true;
        }
    }
    if (kb.visible)
        for (auto& h : want)
            for (auto& c : h)
                c = true;
    if (dockAdjust) {
        want[0][C_GRIP] = want[1][C_GRIP] = true;
        if (grab.hand >= 0) want[grab.hand][C_STICK] = true;
    }
    if (adjust) { // the grips move things around; the grabbing hand's stick resizes
        want[0][C_GRIP] = want[1][C_GRIP] = true;
        if (grab.hand >= 0) want[grab.hand][C_STICK] = true;
    }
    if (screen.hoverHand >= 0) {
        int h = screen.hoverHand;
        want[h][C_TRIGGER] = want[h][C_BTN1] = want[h][C_STICK] = true;
    }
    if (screenMirror.run_.uiHand >= 0) want[screenMirror.run_.uiHand][C_TRIGGER] = true;
    if (offsetsPanel.run_.uiHand >= 0) want[offsetsPanel.run_.uiHand][C_TRIGGER] = want[offsetsPanel.run_.uiHand][C_STICK] = true;
    if (offsetsPanel.run_.grabArmed || offGrabHand >= 0) want[0][C_GRIP] = want[1][C_GRIP] = true; // grab-to-set uses the grips
    if (menu.PointingHand() >= 0) want[menu.PointingHand()][C_TRIGGER] = want[menu.PointingHand()][C_STICK] = true;
    // The in-headset menu (overview / editor) is open: nothing reaches the game, like the VR keyboard. Nobody walks
    // around or fights while editing their setup, and a stray stick or trigger would move or shoot in the game.
    if (menu.IsOpen() || menu.IsCapturingInput()) // (capturing: the press that picks a button for a binding)
        for (auto& h : want)
            for (auto& c : h)
                c = true;
    for (int h = 0; h < 2; h++) // the pressing (other) hand's trigger belongs to the panel while over a button
        if (wrist[h].visible && wrist[h].hover >= 0) want[1 - h][C_TRIGGER] = true;
    for (int h = 0; h < 2; h++) // the Vive's trackpad is our stick: the game's trackpad bindings go with it
        if (fr.h[h].kind == ControllerKind::Vive && want[h][C_STICK]) want[h][C_TRACKPAD] = true;
    for (int h = 0; h < 2; h++)
        for (int c = 0; c < C_COUNT; c++) {
            // Once blocked, stay blocked until the part is let go so the game never sees a half press.
            if (want[h][c])
                sticky[h][c] = true;
            else if (sticky[h][c] && !CompActive(h, c))
                sticky[h][c] = false;
            blockOut[h][c] = sticky[h][c];
        }
    for (auto& h : ovOut)
        for (auto& o : h)
            o = Override{};
    pulses.erase(std::remove_if(pulses.begin(), pulses.end(), [&](const Pulse& p) { return p.until < now; }), pulses.end());
    for (auto& p : pulses)
        ovOut[p.hand][p.comp] = p.o;
    for (auto& [k, o] : xrToggles)
        ovOut[k.first][k.second] = o;
    for (auto& [bi, ko] : xrHolds)
        ovOut[ko.first.first][ko.first.second] = ko.second;
}

// The virtual 360 pad shows every gamepad action that is on now. The pad is plugged in on first use only.
void Engine::UpdateGamepad() {
    padPulses.erase(std::remove_if(padPulses.begin(), padPulses.end(), [&](auto& p) { return p.second < now; }), padPulses.end());
    Gamepad::State s;
    for (auto& b : padToggles) Gamepad::Apply(b, s);
    for (auto& [bi, b] : padHolds) Gamepad::Apply(b, s);
    for (auto& [b, t] : padPulses) Gamepad::Apply(b, s);
    std::string err = Gamepad::Submit(s, true);
    if (!err.empty()) Toast(err, 6);
}

void Engine::UpdateStickFilters(const Frame& f) {
    double dt = stickFilterAt > 0 ? f.t - stickFilterAt : 0;
    stickFilterAt = f.t;
    for (int h = 0; h < 2; h++) {
        const HandRaw& r = f.h[h];
        stickX[h] = r.sx;
        stickY[h] = r.sy;
        if (prof) stickFilter[h].Update(r.sx, r.sy, r.st, r.sc, r.gripValid || r.aimValid, dt, prof->sticks[h]);
    }
    if (!prof || f.t - stickFilterLog < 30) return;
    stickFilterLog = f.t;
    for (int h = 0; h < 2; h++) {
        const StickMeasure& m = stickFilter[h].Measured();
        if (prof->sticks[h].Filters())
            Log("stick filter %s: %s, rests at %+.3f %+.3f, noise %.4f, dead zone %.3f, touch sensor %s", h ? "right" : "left",
                m.learned ? "learned" : "not learned yet", m.offX, m.offY, m.noise, m.dead, m.sensor ? "used" : "not used");
    }
}

void Engine::GameStick(int hand, float& x, float& y) const {
    StickShape s = prof->sticks[hand];
    // (our own reading is empty while the game's isn't: leave the game's stick alive)
    bool haveOurs = stickX[hand] != 0.f || stickY[hand] != 0.f || x * x + y * y < 0.05f * 0.05f;
    if (s.Filters() && haveOurs) {
        x = stickFilter[hand].X();
        y = stickFilter[hand].Y();
        if (s.driftFilter && s.autoDeadzone) s.innerDeadzone = 0; // the measured one is already in
    }
    ShapeStick(s, x, y);
}

void Engine::Update(const Frame& f) {
    UpdateStickFilters(f);
    if (!Active()) {
        memset(blockOut, 0, sizeof(blockOut));
        for (auto& h : ovOut)
            for (auto& o : h)
                o = Override{};
        return;
    }
    fr = f;
    for (int h = 0; h < 2; h++)
        if (prof->sticks[h].Filters()) { // bindings, wheels, scrolling: the clean stick too
            fr.h[h].sx = stickFilter[h].X();
            fr.h[h].sy = stickFilter[h].Y();
        }
    now = f.t;
    // Pointer correction: turn the aim ray down and move its start toward the index finger.
    // Done once here so the wheel, keyboard, wrist panels and lasers all use the same ray.
    {
        const PointerStyle& P = prof->pointer;
        for (int h = 0; h < 2; h++) {
            HandRaw& hr = fr.h[h];
            bool on = P.correction == LaserCorrection::Always || (P.correction == LaserCorrection::Auto && hr.touchCtl);
            if (!on || !hr.aimValid) continue;
            XrQuaternionf q = hr.aimPose.orientation;
            float a = -P.pitchDeg * 3.14159265f / 180.f * 0.5f; // about local +X; negative = down
            float s = std::sin(a), w = std::cos(a);
            XrQuaternionf r{ q.w * s + q.x * w, q.y * w + q.z * s, q.z * w - q.y * s, q.w * w - q.x * s }; // q * (s,0,0,w)
            Vec3 pos = V(hr.aimPose.position) + Rotate(q, { 0, -P.downM, 0 }) + Rotate(r, { 0, 0, -P.forwardM });
            hr.aimPose = { r, X(pos) };
        }
        // Steady the laser for shaky hands (wheel, keyboard, wrist buttons, screen mouse all use it).
        float dt = (float)std::clamp(f.t - lastNow, 0.0, 0.25);
        for (int h = 0; h < 2; h++) {
            HandRaw& hr = fr.h[h];
            if (!hr.aimValid) {
                aimSmooth[h].Reset();
                continue;
            }
            hr.aimPose = aimSmooth[h].Apply(hr.aimPose, dt, P.smoothing);
        }
    }
    ComputeDown();
    ProcessBindings();
    UpdateWheel();
    UpdateSetup();            // setup of positions (turns adjust mode on by itself)
    UpdateAdjustFingertips(); // first: a grip on a fingertip wins over the panels around it
    UpdateAdjustWheel();
    UpdateAdjustFade();
    keyboard.UpdatePlacing();
    keyboard.Update();
    wristPanels.Update(0);
    wristPanels.Update(1);
    screenMirror.Update(); // places a docked screen/keyboard too, before the screen takes the pointer
    keyboard.UpdateBar();
    offsetsPanel.Update();
    menu.Update();
    bindingDisplay.Update();
    ComputeBlocks();
    UpdateGamepad();
    UpdatePointers();
    UpdateGrabHints();
    UpdateCalibrationMarkers();
    lastNow = now;

    view.visible = wr.open;
    if (wr.open) {
        const Wheel* w = wr.stack.back();
        if (view.wheel != w || view.hovered != wr.hovered) {
            view.wheel = w;
            view.hovered = wr.hovered;
            Dirty();
        }
        std::string crumb;
        for (size_t i = 0; i < wr.stack.size(); i++)
            crumb += (i ? " > " : "") + wr.stack[i]->title;
        view.crumb = crumb;
        view.pose = wr.pose;
        std::vector<bool> on;
        for (auto& it : w->items)
            on.push_back(IsOn(it.action));
        if (on != view.on) {
            view.on = std::move(on);
            Dirty();
        }
        view.size = prof->style.radius * 2.f;
    }
}

bool Engine::OffsetPose(int hand, int kind, XrPosef& out) const {
    return offsetsPanel.OffsetPose(hand, kind, out);
}

void Engine::OffsetsAction(const Action& a) {
    offsetsPanel.OffsetsAction(a);
}

void Engine::ScreenAction(const Action& a) {
    screenMirror.ScreenAction(a);
}
