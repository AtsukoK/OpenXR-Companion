#pragma once
// The in-game settings menu: what a page holds (the model), what the overlay draws (the view) and where each
// clickable part sits (the layout, shared by drawing and pointing so they always agree).
//
// A page is a list of rows. Each row knows how to show and change its own value through small functions, so a
// page can be built straight from the profile and its edits go straight back into it. To add a part of the app to
// the menu: write a page builder (menu_pages.cpp) and link to it from the home page.
#include "stick_filter.h"
#include "common.h"
#include "controller_art.h"
#include "config.h"
#include <functional>
#include <string>
#include <vector>

enum class MenuRowKind {
    Heading, // a small title between groups of rows
    Note,    // a line of text, nothing to press
    Link,    // opens another page (or a panel)
    Button,  // does something once
    Toggle,  // on / off
    Number,  // a value with - and + (the stick moves it too)
    Choice,  // one of a few options, < and > step through them
    Live,    // a live picture (a controller with what is pressed now, a stick with its zones), several rows tall
    Overview, // both controllers from above and the side, a tag on each part: what it does (pressing a tag opens it)
    Bar,      // a row of big buttons side by side
    Tiles,    // a grid of big buttons, each with a title and a line under it (the hub pages); optionally a small picture
    Preview,  // a wheel or wrist page drawn as it looks in the game (point at a button to open it), big buttons beside it
};

// One part's tag on the overview: the part's name and what it does.
struct MenuTag {
    int hand = 0, comp = 0;
    std::string title;              // the part: "A", "Trigger"
    std::vector<std::string> lines; // what it does: "Jump", "Hold: Left click"
    std::vector<int> lineKinds;     // per line: 0 the game's own control, 1 the player's binding, 2 nothing, 3 how a binding fires
    bool operator==(const MenuTag& o) const {
        return hand == o.hand && comp == o.comp && title == o.title && lines == o.lines && lineKinds == o.lineKinds;
    }
};

// What a Live row shows.
enum class LiveKind {
    Controller,      // one controller from above: pressed / touched parts light up, the stick dot moves, trigger and grip bars
    BothControllers, // left and right side by side
    Stick,           // one stick to scale: deadzones, direction zones, where the stick is and what the game sees
};

struct MenuRow {
    MenuRowKind kind = MenuRowKind::Note;
    std::string label;
    std::string detail; // a second, smaller line: help or what it does now
    bool isDanger = false; // Button: something that can't be undone (shown in red)
    bool isWarn = false;   // "may need your attention": amber

    std::function<void()> press;      // Link, Button
    std::function<bool()> isOn;       // Toggle
    std::function<void(bool)> setOn;  // Toggle
    std::function<float()> value;     // Number
    std::function<void(float)> set;   // Number
    float min = 0, max = 1, step = 1; // Number
    int decimals = 0;                 // Number
    std::string unit;                 // Number: "%", "°"...
    std::string atMin;                // Number: shown instead of the minimum ("off")
    float scale = 1;                  // Number: shown = value * scale (a 0..1 share shown as %)
    std::vector<std::string> options; // Choice
    std::function<int()> chosen;      // Choice
    std::function<void(int)> choose;  // Choice
    LiveKind live = LiveKind::Controller; // Live
    int liveHand = 1;                     // Live: 0 left, 1 right
    int span = 1;                         // rows of height it takes (Live rows are taller)
    std::vector<MenuTag> tags;                      // Overview
    std::function<void(int hand, int comp)> openTag; // Overview: a tag was pressed
    std::vector<std::string> items;                 // Bar: the buttons' labels
    std::vector<std::function<void()>> itemPress;   // Bar / Tiles: what each does
    std::vector<std::string> itemDetails;           // Tiles: the line under each title
    int cols = 2;                                   // Tiles: per row
    std::vector<Wheel> previews;  // Preview: the wheel or page (one); Tiles: a small picture per tile (no items: none)
    bool previewWrist = false;    // drawn as a wrist panel grid instead of a wheel
    int previewCols = 3;          // wrist panel columns
    std::function<void(int item)> openItem; // Preview: a button in the picture was pressed
    int previewSelected = -1;               // Preview: this button drawn lit (the one being edited)

    static MenuRow Heading(std::string label);
    static MenuRow Note(std::string label, std::string detail = "");
    static MenuRow Link(std::string label, std::string detail, std::function<void()> open);
    static MenuRow Button(std::string label, std::string detail, std::function<void()> press);
    static MenuRow Toggle(std::string label, std::string detail, std::function<bool()> isOn, std::function<void(bool)> setOn);
    static MenuRow Number(std::string label, std::string detail, std::function<float()> value, std::function<void(float)> set, float min,
                          float max, float step);
    static MenuRow Choice(std::string label, std::string detail, std::vector<std::string> options, std::function<int()> chosen,
                          std::function<void(int)> choose);
    static MenuRow Live(LiveKind what, int hand, int span);
    static MenuRow Overview(std::vector<MenuTag> tags, std::function<void(int, int)> open, int span);
    static MenuRow Bar(std::vector<std::string> items, std::vector<std::function<void()>> presses);
    // A grid of big buttons; span = rows of height it takes.
    // A wheel (or wrist page) as it looks, its buttons pressable; side = big buttons on its right.
    static MenuRow Preview(Wheel w, bool wrist, int cols, std::function<void(int)> openItem, std::vector<std::string> side,
                           std::vector<std::function<void()>> sidePress, int span);
    static MenuRow Tiles(std::vector<std::string> titles, std::vector<std::string> details, std::vector<std::function<void()>> presses,
                         int cols, int span);

    // The value as shown on the right ("12 %", "off", "Hold", "ON").
    std::string ValueText() const;
};

struct MenuPage {
    std::string title;
    std::vector<MenuRow> rows;
    float width = 0; // metres at scale 1; 0 = the usual width (the overview is wider)
    float scale = 1;    // the whole page bigger (same look, same pixels per design unit)
    float distance = 0; // metres from the eyes; 0 = the usual 0.6
    bool stickFree = false; // the sticks are being tested here: they don't scroll the page or change values
    int shownRows = 0;      // rows shown at once; 0 = the big list panel (kMenuListRows)
};
constexpr float kMenuWidth = 0.5f, kMenuHeight = 0.56f; // the usual panel size, metres
constexpr float kMenuDistance = 0.75f;                  // the usual distance from the eyes (a big panel, a bit further)
constexpr int kMenuListRows = 12;                       // list pages: a large panel like SteamVR's bindings, little scrolling
constexpr float kMenuListWidth = 0.72f;                 // list pages' width, metres
// The panel's height for this many rows, as a share of kMenuHeight (8 rows = 1): header and footer keep their size.
inline float MenuHeightFactor(int rows) { return 0.22f + rows * (0.78f / 8.f); }
using MenuPageBuilder = std::function<MenuPage()>;

// ---------------------------------------------------------------- what the overlay draws
struct MenuViewRow {
    MenuRowKind kind = MenuRowKind::Note;
    std::string label, detail, value;
    bool isOn = false;            // Toggle
    bool canLess = false, canMore = false; // Number / Choice: - and + can still change it
    bool isDanger = false;
    bool isWarn = false;
    float fraction = -1;
    LiveKind live = LiveKind::Controller;
    int liveHand = 1, span = 1;                   // Number: where the value sits between its min and max (0..1), for the slider
    std::vector<MenuTag> tags;      // Overview
    std::vector<std::string> items; // Bar / Tiles
    std::vector<std::string> itemDetails; // Tiles
    int cols = 2;                         // Tiles
    std::vector<Wheel> previews;          // Preview / Tiles (see MenuRow)
    bool previewWrist = false;
    int previewCols = 3;
    int previewSelected = -1;
    std::string previewSig;               // what the pictures show, to tell when they changed
    int PreviewCount() const { return previews.empty() ? 0 : (int)previews[0].items.size(); }
};

// The parts of the panel that can be pointed at.
enum class MenuPart { None, Row, Less, More, Back, Close, ScrollUp, ScrollDown };

struct MenuHit {
    MenuPart part = MenuPart::None;
    int row = -1; // index into MenuView::rows (Row / Less / More)
    int sub = -1; // Overview: the tag; Bar: the button
    bool operator==(const MenuHit& o) const { return part == o.part && row == o.row && sub == o.sub; }
    bool operator!=(const MenuHit& o) const { return !(*this == o); }
};

// One hand's controller right now, for Live rows (copied from the engine a few times a second while shown).
struct LiveHand {
    ControllerKind kind = ControllerKind::Unknown;
    bool press[C_COUNT]{}, touch[C_COUNT]{};
    float trigger = 0, grip = 0, stickX = 0, stickY = 0;
    float cleanX = 0, cleanY = 0, gameX = 0, gameY = 0; // after the stick filter; what the game gets
    StickMeasure measure;                               // the stick's drift and jitter
    StickShape shape; // this hand's stick options
    bool operator==(const LiveHand& o) const;
};

struct MenuView {
    bool open = false;
    XrPosef pose{ { 0, 0, 0, 1 }, { 0, 0, 0 } };
    float w = 0.5f, h = 0.56f; // metres
    float scale = 1;           // the page drawn bigger: w / scale is its design width
    bool stickFree = false;    // the sticks are being tested: they don't scroll (the footer says so)
    bool covered = false;      // the keyboard lies on it: drawn dimmed behind the keys
    std::string title;
    std::string status; // a line at the bottom: what to do now ("Press the button you want...")
    bool canBack = false;
    std::vector<MenuViewRow> rows;
    int first = 0;             // the first row shown (scrolled)
    static constexpr int kVisibleRows = 8; // the rows of the small (scaled-up) pages: overview, home tiles
    int visibleRows = kVisibleRows;        // rows this page shows at once (list pages: more, on a taller panel)
    MenuHit hover, pressed;
    LiveHand live[2];
    float stickOn = 0.7f; // where a stick direction counts as pushed
    uint64_t version = 0;
};

// The largest `first` that still fills the panel (rows can be taller than one slot).
int MenuMaxFirst(const MenuView& view);

// One clickable box, in panel coordinates (u right, v down, both 0..1).
struct MenuBox {
    float x, y, w, h;
    MenuHit hit;
    bool Contains(float u, float v) const { return u >= x && u < x + w && v >= y && v < y + h; }
};

// Where everything sits on the panel: the header (back, title, close), the visible rows and their - / +, the
// scroll arrows and the status line. Rows are drawn in the order given.
void MenuLayout(const MenuView& view, std::vector<MenuBox>& out);
// A Preview row's parts: the picture, a box per button in it (sub = item), and the side buttons (sub = items + k).
struct PreviewPlaces {
    MenuBox pic{};
    std::vector<MenuBox> items, side;
};
void PreviewLayout(const MenuView& view, const MenuViewRow& row, int rowIndex, float y, float h, PreviewPlaces& out);
// The fixed areas, for drawing: header and status bands (v from / to).
constexpr float kMenuHeaderH = 0.12f, kMenuFooterH = 0.1f;
// How much narrower (in u) a square part is on this panel than on the usual one (1 on the usual panel).
float MenuSquareScale(const MenuView& view);

// Where the overview's parts sit (u, v on the panel): each hand's two pictures and the tags, each tag with the
// point on the picture its line goes to (ax < 0: no line, the part isn't drawn). Shared by drawing and pointing.
struct OverviewTagPlace {
    MenuBox box;
    float ax = -1, ay = -1;
    int tag = -1;
};
struct OverviewPlaces {
    MenuBox top[2], side[2]; // the view from above and from the side, per hand (w 0: none)
    MenuBox caption[2];      // "Left: Quest 3 controller"
    std::vector<OverviewTagPlace> tags;
};
void OverviewLayout(const MenuView& view, const MenuViewRow& row, float y, float h, OverviewPlaces& out);
// The centre of a part in a controller picture box (u, v), from the outlines (or the simple drawings). False when
// the part isn't in that view.
bool PartCentre(ControllerKind kind, int hand, int comp, bool side, const MenuBox& pic, float aspect, float& u, float& v);
