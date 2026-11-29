#include "binding_display.h"
#include "engine.h"
#include "menu_pages.h"
#include <algorithm>

namespace {
constexpr double kFlashSec = 0.4; // a row stays lit this long after a quick press
constexpr float kMetresPerPx = 0.00024f;
constexpr float kCharPx = 12.5f; // about, at the labels' text size
constexpr int kGroupRows[3] = { 10, 5, 5 };
constexpr float kAnchorSteadying = 0.5f;
constexpr float kLookDeg = 25.f, kLookAwayDeg = 32.f;
constexpr float kPi = 3.14159265f;

int GroupOf(const InputId& i) {
    return i.comp == C_TRIGGER ? 1 : i.comp == C_GRIP ? 2 : 0;
}

std::string Shorten(const std::string& s, size_t max) {
    return s.size() > max ? s.substr(0, max - 3) + "..." : s;
}

const char* GestureText(Gesture g) {
    switch (g) {
    case Gesture::Press:
        return "";
    case Gesture::Tap:
        return "tap";
    case Gesture::Hold:
        return "hold";
    case Gesture::DoubleTap:
        return "double-tap";
    case Gesture::WhileHeld:
        return "while held";
    case Gesture::DoubleTapHold:
        return "double-tap hold";
    }
    return "";
}

// "Right thumbstick: up" -> "Thumbstick: up"
std::string WithoutHand(const std::string& words) {
    size_t space = words.find(' ');
    if (space == std::string::npos) return words;
    std::string s = words.substr(space + 1);
    if (!s.empty()) s[0] = (char)toupper((unsigned char)s[0]);
    return s;
}
} // namespace

void BindingDisplay::ProfileChanged() {
    const BindingDisplayStyle& S = e.prof->bindingDisplay;
    // switched in the headset: kept over a reload, unless the profile's own choice changed
    if (!started_ || S.labels != startLabels_) labels.on = S.labels;
    if (!started_ || S.presses != startPresses_) presses.on = S.presses;
    started_ = true;
    startLabels_ = S.labels;
    startPresses_ = S.presses;
    BindingsChanged();
}

void BindingDisplay::BindingsChanged() {
    labels.holds.clear();
    presses.holds.clear();
    litUntil_.clear();
    shortLitUntil_.clear();
    rebuild_[0] = rebuild_[1] = true;
    for (PressRow& r : feed.rows) {
        r.binding = -1;
        if (r.state != PressState::Held) continue;
        r.state = PressState::Sent;
        r.until = e.now + e.prof->bindingDisplay.seconds;
    }
    feed.version++;
}

// ---------------------------------------------------------------- words

std::string BindingDisplay::Does(const Action& a) const {
    switch (a.type) {
    case ActType::Key:
        return a.keys.empty() ? "no key set" : a.keys;
    case ActType::Sequence:
        return Shorten(a.steps, 40);
    case ActType::XrInput:
        return "game's " + MenuPages::InputWords(a.target);
    case ActType::Gamepad:
        return "360 pad " + a.pad;
    case ActType::Wheel: {
        auto w = e.prof->wheels.find(a.wheel);
        bool hasTitle = w != e.prof->wheels.end() && !w->second.title.empty();
        return "Wheel: " + (hasTitle ? w->second.title : a.wheel);
    }
    case ActType::Layer:
        return a.layer + " mode";
    case ActType::None:
        return "off in the game";
    default:
        return MenuPages::ActionWords(a);
    }
}

std::string BindingDisplay::InputText(const Binding& b, bool withHand, bool shortPress) const {
    const InputId& trigger = b.chord.back();
    std::string s;
    for (size_t i = 0; i + 1 < b.chord.size(); i++) {
        const InputId& held = b.chord[i];
        std::string part = WithoutHand(MenuPages::InputWords(held));
        s += (held.hand == trigger.hand ? "" : held.hand == 0 ? "L " : "R ") + part + " + ";
    }
    std::string words = MenuPages::InputWords(trigger);
    s += withHand ? words : WithoutHand(words);
    std::string how = !shortPress ? GestureText(b.gesture) : b.gesture == Gesture::DoubleTap ? "tap" : "short";
    if (!how.empty()) s += ", " + how;
    return s;
}

// ---------------------------------------------------------------- what the engine ran

void BindingDisplay::AddPress(PressRow row) {
    row.until = e.now + e.prof->bindingDisplay.seconds;
    auto same = [&](const PressRow& r) { return r.source == row.source && r.does == row.does; };
    if (!feed.rows.empty() && same(feed.rows.back())) { // again: counted, not listed again
        row.times = feed.rows.back().times + 1;
        feed.rows.back() = row;
    } else {
        feed.rows.push_back(row);
    }
    if ((int)feed.rows.size() > PressFeedView::kRows) feed.rows.erase(feed.rows.begin());
    feed.version++;
}

void BindingDisplay::Fired(int binding, const Action& a, bool held, bool shortPress) {
    (shortPress ? shortLitUntil_ : litUntil_)[binding] = e.now + kFlashSec;
    bool isOwnSwitch = a.type == ActType::BindingLabels || a.type == ActType::PressFeed;
    if (isOwnSwitch || !presses.On()) return;
    PressRow r;
    r.source = InputText(e.prof->bindings[binding], true, shortPress);
    r.does = Does(a);
    r.binding = binding;
    r.state = held ? PressState::Held : a.mode != ActMode::Toggle ? PressState::Sent : e.IsOn(a) ? PressState::On : PressState::Off;
    AddPress(r);
}

void BindingDisplay::Released(int binding) {
    for (PressRow& r : feed.rows) {
        if (r.binding != binding || r.state != PressState::Held) continue;
        r.state = PressState::Sent;
        r.until = e.now + e.prof->bindingDisplay.seconds;
        feed.version++;
    }
}

void BindingDisplay::Pressed(const std::string& source, const Action& a) {
    bool isOwnSwitch = a.type == ActType::BindingLabels || a.type == ActType::PressFeed;
    if (isOwnSwitch || !presses.On()) return;
    PressRow r;
    r.source = source;
    r.does = Does(a);
    r.state = a.mode != ActMode::Toggle ? PressState::Sent : e.IsOn(a) ? PressState::On : PressState::Off;
    AddPress(r);
}

// ---------------------------------------------------------------- labels around the controllers

std::vector<BindingDisplay::RowKey> BindingDisplay::RowsNow(int hand) const {
    std::vector<RowKey> rows;
    auto flashing = [&](const std::map<int, double>& until, int i) {
        auto it = until.find(i);
        return it != until.end() && e.now < it->second;
    };
    const auto& all = e.prof->bindings;
    for (int i = 0; i < (int)all.size() && i < (int)e.bs.size(); i++) {
        const Binding& b = all[i];
        if (!b.enabled || b.chord.empty() || b.chord.back().hand != hand || !e.LayersOk(b)) continue;
        RowKey k;
        k.binding = i;
        k.lit = e.bs[i].needEnd || flashing(litUntil_, i);
        k.on = b.action.mode == ActMode::Toggle && e.IsOn(b.action);
        rows.push_back(k);
        bool hasShortPress = b.hasTapAction && (b.gesture == Gesture::Hold || b.gesture == Gesture::DoubleTap);
        if (!hasShortPress) continue;
        RowKey t;
        t.binding = i;
        t.shortPress = true;
        t.lit = flashing(shortLitUntil_, i);
        t.on = b.tapAction.mode == ActMode::Toggle && e.IsOn(b.tapAction);
        rows.push_back(t);
    }
    return rows;
}

void BindingDisplay::BuildCards(int hand, const std::vector<RowKey>& rows) {
    BindingLabelsView& v = labelView[hand];
    v.cards.clear();
    int y = 0;
    for (int group = 0; group < 3; group++) {
        BindingLabelCard card;
        std::vector<BindingLabelRow> all;
        for (const RowKey& k : rows) {
            const Binding& b = e.prof->bindings[k.binding];
            if (GroupOf(b.chord.back()) != group) continue;
            const Action& a = k.shortPress ? b.tapAction : b.action;
            all.push_back({ InputText(b, false, k.shortPress), Does(a), k.lit, k.on });
        }
        if (all.empty()) continue;
        int most = kGroupRows[group];
        int more = (int)all.size() > most ? (int)all.size() - (most - 1) : 0;
        if (more) {
            all.resize(most - 1);
            all.push_back({ "+ " + std::to_string(more) + " more", "", false, false });
        }
        size_t inputChars = 0, doesChars = 0;
        for (const BindingLabelRow& r : all) {
            inputChars = std::max(inputChars, r.input.size());
            doesChars = std::max(doesChars, r.does.size());
        }
        card.inputW = std::min((int)(inputChars * kCharPx) + 16, 300);
        card.w = std::min(card.inputW + (int)(doesChars * kCharPx) + 24 + 2 * kPadPx, v.texW);
        card.h = (int)all.size() * kRowPx + 2 * kPadPx;
        card.y = y;
        y += card.h + kCardGapPx;
        float scale = kMetresPerPx * e.prof->bindingDisplay.size;
        card.size = { card.w * scale, card.h * scale };
        card.rows = std::move(all);
        card.group = group;
        v.cards.push_back(std::move(card));
    }
    v.texH = y <= 256 ? 256 : y <= 512 ? 512 : 1024;
    v.version++;
}

// Around the controller as seen from the eyes: thumb buttons above it, trigger and grip on the outside.
void BindingDisplay::PlaceCards(int hand, const XrPosef& grip) {
    Vec3 centre = V(grip.position);
    XrQuaternionf facing = BillboardTo(centre, V(e.fr.head.position));
    Vec3 up = Rotate(facing, { 0, 1, 0 });
    Vec3 outward = Rotate(facing, { hand == 1 ? 1.f : -1.f, 0, 0 });
    for (BindingLabelCard& c : labelView[hand].cards) {
        float out, high;
        switch (c.group) {
        case 0:
            out = 0.03f - c.size.width / 2;
            high = 0.075f + c.size.height / 2;
            break;
        case 1:
            out = 0.06f + c.size.width / 2;
            high = 0.01f + c.size.height / 2;
            break;
        default:
            out = 0.06f + c.size.width / 2;
            high = -0.01f - c.size.height / 2;
            break;
        }
        c.pose = { facing, X(centre + outward * out + up * high) };
    }
}

bool BindingDisplay::LooksAt(int hand, bool shownNow) const {
    Vec3 to = Norm(V(e.fr.h[hand].gripPose.position) - V(e.fr.head.position));
    Vec3 gaze = Rotate(e.fr.head.orientation, { 0, 0, -1 });
    return Dot(gaze, to) >= std::cos((shownNow ? kLookAwayDeg : kLookDeg) * kPi / 180.f);
}

void BindingDisplay::UpdateLabels(int hand) {
    BindingLabelsView& v = labelView[hand];
    const HandRaw& hr = e.fr.h[hand];
    bool tracked = hr.gripValid && e.fr.headValid;
    bool wanted = labels.On() && tracked && !e.menuView.open; // the menu shows the bindings itself
    if (wanted && e.prof->bindingDisplay.when == LabelsWhen::Look) wanted = LooksAt(hand, v.show);
    if (!wanted) {
        v.show = false;
        steady_[hand].Reset();
        return;
    }
    auto rows = RowsNow(hand);
    if (rebuild_[hand] || rows != shown_[hand]) {
        BuildCards(hand, rows);
        rebuild_[hand] = false;
        shown_[hand] = std::move(rows);
    }
    v.show = !v.cards.empty();
    float dt = (float)std::clamp(e.now - e.lastNow, 0.0, 0.25);
    PlaceCards(hand, steady_[hand].Apply(hr.gripPose, dt, kAnchorSteadying));
}

// ---------------------------------------------------------------- presses on the wrist panels

void BindingDisplay::UpdateFeed() {
    const BindingDisplayStyle& S = e.prof->bindingDisplay;
    if (!presses.On() && !feed.rows.empty()) {
        feed.rows.clear();
        feed.version++;
    }
    size_t before = feed.rows.size();
    feed.rows.erase(std::remove_if(feed.rows.begin(), feed.rows.end(),
                                   [&](const PressRow& r) { return r.state != PressState::Held && e.now >= r.until; }),
                    feed.rows.end());
    if (feed.rows.size() != before) feed.version++;
    for (int h = 0; h < 2; h++) {
        feed.show[h] = false;
        if (feed.rows.empty() || !e.prof->wrist[h].enabled) continue;
        XrPosef pose;
        Vec3 normal;
        bool panelShown = e.wrist[h].visible;
        if (panelShown) {
            pose = e.wrist[h].pose;
            normal = Rotate(pose.orientation, { 0, 0, 1 });
        } else {
            bool alsoWithoutPanel = S.where == PressesWhere::Wrist && e.fr.headValid;
            if (!alsoWithoutPanel || !e.wristPanels.PoseNow(h, pose, normal)) continue;
        }
        if (!panelShown && Dot(normal, V(e.fr.head.position) - V(pose.position)) <= 0.f) continue; // seen from behind
        float panel = e.prof->wrist[h].size;
        float w = std::max(panel, 0.12f) * S.size, height = w * PressFeedView::kH / PressFeedView::kW;
        Vec3 up = Rotate(pose.orientation, { 0, 1, 0 });
        float lift = panelShown ? panel / 2 + height / 2 + 0.006f : 0.f;
        feed.pose[h] = { pose.orientation, X(V(pose.position) + up * lift) };
        feed.size[h] = { w, height };
        feed.show[h] = true;
    }
}

void BindingDisplay::Update() {
    UpdateLabels(0);
    UpdateLabels(1);
    UpdateFeed();
}
