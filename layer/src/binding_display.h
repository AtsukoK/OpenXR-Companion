#pragma once
// Shows the player's own bindings in the game (never the game's own controls), in two ways:
// - labels: small cards that float around each controller with the bindings that work right now (switched on, and
//   their mode is on); a row lights up while its binding fires.
// - presses: a strip above the wrist panels with what was pressed last and what the game was sent for it.
// Both are switched by an action (any button, wheel item or panel button) and can start on (the profile).
#include "config.h"
#include <set>

class Engine;

// Something an action switches: on / off for good, or on while the controller buttons bound to it are held.
struct HeldSwitch {
    bool on = false;
    std::set<int> holds; // bindings holding it on
    bool On() const { return on || !holds.empty(); }
};

struct BindingLabelRow {
    std::string input; // "A, hold", "L grip + Trigger"
    std::string does;  // "F5", "Wheel: Items"
    bool lit = false;  // firing now
    bool on = false;   // its toggle is on
};
struct BindingLabelCard {
    int group = 0; // 0 thumb buttons, 1 trigger, 2 grip
    std::vector<BindingLabelRow> rows;
    int x = 0, y = 0, w = 0, h = 0; // its part of the hand's picture, pixels
    int inputW = 0;                 // the first column
    XrPosef pose{ { 0, 0, 0, 1 }, { 0, 0, 0 } };
    XrExtent2Df size{ 0, 0 };
};
struct BindingLabelsView { // one hand
    bool show = false;
    std::vector<BindingLabelCard> cards; // thumb buttons, trigger, grip: those with bindings
    int texW = 600, texH = 256;
    uint64_t version = 0;
};

enum class PressState { Held, Sent, On, Off };
struct PressRow {
    std::string source; // "Right thumbrest, hold", "Panel: Map", "Wheel: Heal"
    std::string does;
    PressState state = PressState::Sent;
    int times = 1; // pressed this often in a row
    int binding = -1;
    double until = 0; // not while held
};
struct PressFeedView {
    bool show[2]{};
    XrPosef pose[2]{ { { 0, 0, 0, 1 }, { 0, 0, 0 } }, { { 0, 0, 0, 1 }, { 0, 0, 0 } } };
    XrExtent2Df size[2]{};
    std::vector<PressRow> rows; // oldest first
    uint64_t version = 0;
    static constexpr int kW = 600, kH = 204, kRows = 4;
};

class BindingDisplay {
public:
    explicit BindingDisplay(Engine& engine) : e(engine) {}

    HeldSwitch labels, presses;
    BindingLabelsView labelView[2];
    PressFeedView feed;

    void ProfileChanged();  // a profile was (re)loaded: its start values, unless they are what they were
    void BindingsChanged(); // the bindings were edited: what refers to them by number is forgotten
    void Update();

    // What the engine ran, for the feed and for lighting up rows.
    void Fired(int binding, const Action& a, bool held, bool shortPress);
    void Released(int binding);
    void Pressed(const std::string& source, const Action& a); // a wheel item or panel button

    static constexpr int kRowPx = 44, kPadPx = 14, kCardGapPx = 8;

private:
    struct RowKey { // what a row shows depends on this (and on the bindings)
        int binding = 0;
        bool shortPress = false, lit = false, on = false;
        bool operator==(const RowKey& o) const {
            return binding == o.binding && shortPress == o.shortPress && lit == o.lit && on == o.on;
        }
    };
    void UpdateLabels(int hand);
    void UpdateFeed();
    std::vector<RowKey> RowsNow(int hand) const;
    void BuildCards(int hand, const std::vector<RowKey>& rows);
    void PlaceCards(int hand, const XrPosef& grip);
    bool LooksAt(int hand, bool shownNow) const;
    void AddPress(PressRow row);
    std::string Does(const Action& a) const;
    std::string InputText(const Binding& b, bool withHand, bool shortPress) const;

    Engine& e;
    bool started_ = false, startLabels_ = false, startPresses_ = false;
    bool rebuild_[2]{ true, true };
    std::vector<RowKey> shown_[2];
    PoseSmoother steady_[2]; // shaky hands: the cards stay readable
    std::map<int, double> litUntil_, shortLitUntil_; // a moment after firing
};
