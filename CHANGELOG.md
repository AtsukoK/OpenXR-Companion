# Changelog

## v0.3.6 (2026-12-21)

### New
- **Vulkan games show the wheels and panels:** wheels, wrist panels, the keyboard, the in-headset menu and the screen mirror now appear in Vulkan OpenXR games too (for example games run in an emulator). Before, those games only got the bindings. The headset mirror window is still D3D11 only.

### Fixed
- **Headset mirror stays sharp after making its window bigger or full screen:** the window used to keep drawing at its starting size (1280x720) and only stretched that picture.

### Improved
- **Sharper headset mirror when the window is smaller than the headset picture:** a crisper shrink filter (also in Light mode, which before used a plain average).
- **New Sharpness setting** (Settings > Headset mirror, 0 = off): sharpens edges in the game's picture for recordings; the wheel and panels are not sharpened.
- **The editor has its own icon** (taskbar, main window and dialogs).

## v0.3.5 (2026-12-05)

### Improved
- **In-headset keyboard has the missing keys:** Esc sits on the F-key row, ` / ~ is added, and a new row has Home, End, Page Up / Down, Insert, Print Screen, Pause, Scroll Lock, Win and Menu.
- **Picking a key from the keyboard in the in-headset menu** also offers the numpad (Num 0-9, Num ., + - x /, Num Enter, Num Lock), right Shift / Ctrl / Alt and F13-F24.
- **Easier to read on the menu:** the keyboard there has a solid backing, solid keys and an outline, and the menu behind it is dimmed more.

## v0.3.4 (2026-12-02)

### New
- **Stick drift filter** (per stick, off by default): learns where the stick rests while you don't touch it (the thumb sensor on Touch, Index and Steam Frame controllers; a still stick on others) and takes that out, with a dead zone just big enough for that stick. Every edge is still a full push. For the game and for your bindings, wheels and scrolling. Thumb off the stick = no push at all.
- **Steady the stick** (per stick, off by default): smooths small trembling while you push; quick moves stay quick.
  - Both are in the stick options of the editor and the in-headset menu (Sticks > Drift and jitter), which shows the drift, the measured dead zone and what the game gets, live.
- **Steady aim master switch**: the Steady aim action has a new way to work, *Press: allow / block steady aim*. While blocked, no steady aim button turns it on; it starts allowed each time the game starts.

### Improved
- **Key combos are easier to build**: under the Key field, **+ Record another key** and **+ Add from keyboard / mouse…** add a key to the same box (for example Left click + X, pressed together, as many as you like). A line lists the keys pressed together, each with a ✕ to remove it. The **⌨ Keyboard / mouse…** picture replaces the separate Mouse menu (it has all the mouse buttons).
- **Recording the headset mirror window**: screen recorders like ShadowPlay sometimes caught the window half-drawn (the top striped, the picture repeated). The window is now drawn in a way Windows always puts together itself.

## v0.3.3 (2026-11-30)

### New
- **Steady aim** (optional): extra steady hands and guns for scopes and long shots. A new action for any button, touch, combo, wheel item or panel button, held or on / off. Settings > Controller offsets has its strength and adds it to a button in one click; the game still gets that button, so it can share the one you aim or hold your breath with. The in-headset menu has both strengths under More settings.

- **Show my bindings**: small cards float around each controller with your own bindings that work right now (not the game's controls; they follow your modes). A row lights up while it fires. Always, or only while you look at the controller.
- **Show my presses**: a strip above the wrist panels with your last presses (controller bindings, panel buttons, wheel items) and the key the game was sent; held ones stay lit, toggles say ON / off.
  - Both can start on (Settings > Show my bindings, also in the in-headset menu) and both are actions for any button, wheel item or panel button, switched or held. Off by default.

- **Wrist panels can always show** (per arm, off by default): the panel stays on your arm and only hides when you see it from behind, like the screen mirror. The laser and fingertip show, and buttons answer, only while your other hand points at or near it. A trigger you're already holding stays with the game. It keeps its page when you turn the arm over and back. Wrist panels > Panel settings > When it shows, or in the in-headset menu.

### Improved
- **Clicking on the screen mirror**: let go of the trigger quickly and it's a click on the spot you pointed at, even with a shaky hand; hold it longer (0.3 s, adjustable) or move clearly and it's a hold or a drag. Double-clicks land on one spot.
- **The screen mirror always gets the input**: scrolling brings the window under the laser to the front like clicking does, also with the headset mirror window always on top of it or while the game holds the mouse. A drag keeps going across the button bar and wrist panels; whichever is in front gets the laser.
- **Calibrating is one step**: grab and move, resize with the stick, click Done adjusting. The step-by-step walk-through and the "when it shows" step are gone.
- **Name tags while calibrating** over the wrist panels and the screen mirror, always facing you, so you can find one that's turned away.
- **Steady wrist panels**: on by default (0.5, per arm, in Panel settings and the in-headset menu). The screen mirror is steadied at 0.5 by default too.
- New profiles show the wrist panels within 50° (was 35° / 20°), and steadying of the game's hands and steady aim start at 0.
- **Calibrating**: the grab ring sits where the controller's laser starts, and that is now the point that grabs (it was in the palm).
- **Steady the game's hands**: much less shake left at the same setting, with no more lag. Games that read each hand twice per frame (most Unity games) got the second, newer pose with its shake still in it; every pose is steadied now. Back and forth shake no longer counts as moving, and tremor is filtered twice as steeply.

### Updating
- Your own profiles keep the values they have; the new defaults are for new profiles and settings that were never saved. To get them: steadying of the panels and the screen at 0.5, "view" angles at 50.
- A profile that uses the new actions (steady aim, show my bindings, show my presses) is not read by older versions.

## v0.3.2 (2026-11-26)

### New
- **Modes** (previously called layers), with their own tab in the left bar: a mode changes what some buttons do while it's on (Combat mode: Y presses K). Per mode: a colour, what turns it on (one click adds a wrist panel button, a wheel item or a controller button), and a table of what changes. "+ Change a button in this mode" copies the button's normal binding into the mode for you. Modes are picked from a list everywhere (or "+ New mode").
  - **Turning a mode on turns the other modes off**, so one is on at a time. Tick "Can be on together with other modes" to keep the old behaviour for a mode. Held modes stay on top while held.
  - **In the game**: a small coloured badge on the wrist panels and the wheel shows the mode that's on, plus a message and a buzz when it changes. The in-headset editor shows "Mode now" and has a Modes tile to switch them.
- **"This may need your attention"**: the editor points out bindings that probably don't do what you expect (short presses getting past a binding that keeps a button from the game, two bindings on the same press, a double-tap the game also gets, a stick click that pauses movement, a mode nothing turns on, a button your controller doesn't have, Xbox 360 buttons without ViGEmBus). The setting glows, with a one-click fix or "Looks right". Also on the Overview, in All bindings and in the in-headset editor.
- **Single tap on double-tap bindings** (off by default): a single tap can do its own thing; it comes a moment late, once the double-tap time has passed.
- **"The button's own game action"** as a choice for what a binding does (e.g. a double-tap's single tap keeps the game's normal action).
- **Calibrating**: a ring at each hand shows where the grip grabs; it turns green with "Grip: Wrist panel / Wheel / Screen / Keyboard" when something is in reach (and that thing glows, with a short buzz).
- **When the wrist panels show**: a new step in the guided setup (also in the in-headset wrist panel settings, "Try it and set it by hand"): the panels show and hide as in the game, the angles are shown live, and clicking a thumbstick sets them from how you hold your arm.

### Changed
- The binding page explains each setting under its name, and says what "Game also gets the button" means for that button.
- On / Off switches instead of check marks; All bindings shows square mode tags (COMBAT MODE ONLY, OFF IN COMBAT) and a Show: Modes view.
- The Overview's "Other bindings" card shows the first 6 (a long list stretched every card).

### Updating
Profiles with two or more toggled layers: they now turn each other off. Tick "Can be on together" on a mode (Modes tab) for the old behaviour.

## v0.3.1 (2026-11-25)

### New
- **Click instead of searching dropdowns** in the desktop editor (handy with a VR pointer on the screen mirror):
  - **⌨ Keyboard…** next to every *Record key*: a whole keyboard plus the mouse buttons to click. Click Ctrl / Shift / Alt / Win first for a combo. Macros get **⌨ Add a key…**.
  - **🎮 Pick…** next to every controller button: both controllers as pictures, click a part, then how (press, touch, push up...). It opens on your own controller; another controller, or a button yours doesn't have, is pointed out.
  - The dropdowns and *Record key* are still there.
- **Xbox 360 controller emulation (optional)**: a new action, *Press an Xbox 360 button*, for games that read a 360 pad (Fallout: New Vegas, flat games on the screen mirror). Pick the button on a picture of the pad. It needs the free [ViGEmBus](https://github.com/nefarius/ViGEmBus/releases/latest) driver; without it nothing else changes, the editor shows where to get it and the headset says so once. Buttons, triggers and stick directions are on/off (a stick direction pushes the stick all the way).
- **Short press on a Hold binding**: a binding that works on *Hold* can do something else on a quick press (a key, another button...), instead of passing the tap to the game.
- **The in-headset editor works more like the desktop one**: each button lists every binding with on/off switches, + Add / Swap with / Reset to default, all binding details (name, combo, blocking, tap times, layers, short press), **Save now**, and a bigger panel.

### Fixed
- The desktop editor picks up changes saved from the headset (it reloads them when you have nothing unsaved, and warns otherwise).

## v0.3.0 (2026-11-25)

The new editor. Everything from the 0.2.14 - 0.2.16 experimental line is in it too.

### New
- **A new editor**, rebuilt from scratch: sharp at any Windows scaling, a Size slider (Ctrl + / Ctrl -), opens maximized the first time and remembers its size. The old README is kept in `docs/README-v0.2.13-winforms.md`.
- **Guided setup of your menu positions**: a card on the Overview ("Set up your menu positions at the start of the next game?"), on for a new install. At the start of the next game, a card in the headset walks through placing the wrist panels, wheel, screen mirror, VR keyboard and fingertips (A = next, B = skip), saves to your own profile and switches itself off.
- **Getting started guide** on the Overview: plays by itself, walks through every button of the default panels with animations.
- **Tutorials page** in the left bar; **How you press** (laser, touch or both) at the top of the Wheels and Wrist panels pages, for everything at once or each separately.
- **Stick options**: *Ignore pushes outside the zones* (with a direction zone, diagonals give the game nothing, so a jump on right-stick up never turns) and *Game: ignore small pushes below (%)*. Also in the headset (stick > Directions). All off by default.
- **In the editor**: Settings > Headset mirror page, the headset mirror switch on the toolbar, a colour picker, drag ≡ to reorder lists, Duplicate / Delete for bindings and wheels, All on / All off per controller, Open folder and Logs buttons, + Add page from... for wrist panels.
- **One-click updater** in the new editor.

### Changed
- **New default profile**: the same wrist panel on both arms, with every configuration menu (Calibrate Menu Positions, Controller offsets, VR mirror to Desktop, the in-headset editor) and hand-placed positions. Only the standard default.json changes; your own profiles keep theirs.
- **A key on a controller button acts like the real key**: held while you hold the button (at least the tap time). On wheels and wrist panels a key is still one quick press. In the editor: *Press* and *Toggle*.
- **The in-headset menu keeps all controller input from the game** while it is open.
- **Controller presets** (and the first-start controller question) also work on profiles whose wheels aren't named "right" / "left".
- "Open the download page" opens the exact release on offer.

### Updating from v0.2.15 or older
The old editor's updater may say "The update didn't finish" after installing this version. It did finish: start the editor again and the new one opens.

## Unreleased (experimental, before v0.3.0)

### Changed
- **Default left wrist panel**: the Screen options page (and its button on More) is gone, it was cluttered. Monitor on the first page still shows / hides the screen, and the screen's own button bar switches monitors, windows and frame rates. Only the standard default.json changes; your own profiles keep their pages.

## v0.2.16-experimental (2026-11-24)

An experimental build from the `experimental` branch. The stable release stays v0.2.13.

### Fixed
- **One-click update**: after installing the new files, the editor showed "The update didn't finish ... your current version is unchanged" and then an error (FileNotFoundException), although the update had worked. From this version on the update restarts cleanly, and if a restart ever fails it says the update is in and to start the editor again. Updating *to* this version from v0.2.14 / v0.2.15 can still show those two messages once: the update still works, just start the editor again.

## v0.2.15-experimental (2026-11-24)

An experimental build from the `experimental` branch. The stable release stays v0.2.13.

### Fixed
- **Editor at 150 % / 175 % Windows scaling**: the list on the left, the Overview's Turn on / Turn off buttons, the tip bar and its "Show me this page" button, and the Controllers page's top row no longer cut off their text.
- **Small and narrow windows**: the Overview shows one column of cards when two don't fit, and the Controllers page's text wraps instead of running off the edge.

### Changed
- **Controller pictures**: the button tags grow to use the free space beside the controllers, so they are easier to read on wide windows.
- The editor always starts with the list folded into the icon bar (» opens the full list).
- The game stick log now writes a 10-second summary per stick (reads, pushes, and how many the direction zone straightened), to help with stick reports.

## v0.2.14-experimental (2026-11-23)

An experimental build from the `experimental` branch: new and only lightly tested. The stable release stays v0.2.13.

### New
- **In-game menu home**: the headset menu opens on big tiles: Controllers, Radial wheels, Wrist panels, Sticks, All bindings and More settings.
- **Wheels in the headset**: every wheel shown as it looks in the game. Point at a slice to change that button: its label (typed on the VR keyboard), what it does (a key, mouse or controller button, a sub-wheel or a new wheel, the VR keyboard, desktop screen, headset mirror, offsets, adjust mode, back, close), move, duplicate, delete. Add buttons and wheels, rename and delete wheels, see what opens a wheel and add a button that opens it. Wheel look and picking: where it shows, size, text size, stick or laser, which hand, deadzone, what the game's buttons do while it is open.
- **Wrist panels in the headset**: each forearm's panel and pages shown as their button grid. Turn a panel on or off, show the other arm's buttons, add, rename, delete and reorder pages and buttons, pick the page shown first, columns, size, side of the arm, poke or point, and when it shows.
- **More settings in the headset**: laser steadying, the fingertip near wrist panels, the short guide laser, vibration and its strength, messages, controller offsets, adjust mode, headset mirror.
- **Binding sheet** in the editor and the headset: 1 How, 2 Button, 3 What happens, with Details; How sets whether the game also gets the button.
- **Tutorials** in the editor: a full tour, "How do I..." tours and a tour of each page.
- Experimental builds look for experimental (prerelease) updates.
- **Full squeeze / Full pull**: the click at the end of the Steam Frame's dual-stage grips and triggers (and the Index trigger) can be bound on its own. The Frame's grips can also be bound to touch.
- The **Index trackpad** and the **WMR touchpad** can be bound: press, touch, and swipes (up / down / left / right). The Steam Frame's X / Y, bumpers and D-pad can be bound to touch, like A / B.
- **Controller configuration overview** is now the first page of the in-game menu: both controllers from above and from the side, with a tag on every button showing its name and what it does: your bindings, or else the game's own controls under the game's own names (read from the game's actions). Point at a tag to open that button's page: what the game does with it and every way to use it (press, quick tap, hold, double-tap, touch, stick directions), assigned or not. **Edit bindings**, **Test controllers** and the sticks are under it. The overview panel is wider than the other pages.
- In-game bindings: pick what a binding does on the VR keyboard: a key (with Ctrl / Alt / Shift), a mouse button or the wheel, or **Controller button** (the game sees another controller button). Works for bindings made in the editor too.
- Clearer wording on a binding's page: Enabled, Input, Activation, Gesture, Action, Key / Button behavior (Tap, Hold, Toggle), Pass input to game.
- **Steam Frame controllers** as their own controller, with their own picture in the editor and the headset: right A / B / X / Y and Menu, left D-pad and View, and both bumpers can all be bound. SteamVR normally shows the Frame to games as Index controllers, where those buttons can't be read, so there is a new opt-in setting (**Use all the Steam Frame's buttons**, on the Controller buttons page when Steam Frame is picked). With it on, OpenXR Companion asks SteamVR for the Frame controller itself and gives it the game's own bindings moved onto the Frame (left X / Y or A / B on D-pad down / up, the menu on View / Menu). Games that support the Frame themselves keep their own bindings. Off by default; your SteamVR binding changes for a game are not used while it is on.
- Every controller picture is now drawn upright from slightly behind its buttons, so the handle and grip show, and the face buttons carry their letters (A, B, X, Y, the menu's three lines).
- **In-game settings menu**: a panel in the headset (like SteamVR's dashboard) to change your bindings and sticks without taking the headset off. Switch bindings on or off, pick their button by pressing it, choose press or touch and when it fires, type their key on the VR keyboard, add and delete bindings, and set stick deadzones and direction zones. Live pictures: **Test controllers** shows both controllers as you press, touch and push; the bindings pages show their controller live, and the stick pages the stick with its zones and what the game sees. Opens from **Settings** on the left wrist panel's More page, or any button with the new **In-game settings menu** action. Saved to the profile.
- **Controller buttons pages**: Right / Left controller in the editor now show a picture of your controller, outlined from real controller models (Quest 3 / 3S, Quest 2 / Rift S, Quest Pro, Pico 4, Valve Index and Index-style, Vive wands, Windows Mixed Reality, HP Reverb G2). Click a button to see what pressing it, touching it or pushing the stick does, and change it: **press a key**, **act as another of the game's buttons** (like SteamVR's remapping), **turn it off in the game**, or anything else. These are ordinary bindings, listed under the controller. **Only when held for a moment** makes a choice start only when you hold the button, while a quick tap still reaches the game as a normal press.

- **Stick options** per hand, on the thumbstick of the controller pages (all off unless you set them): **inner and outer deadzones** for what the game sees from the stick, and a **direction zone** so pushing forward and leaning a little sideways doesn't also fire your left / right bindings.
- **Double flick**: a new way to use a button or stick direction, double-tap and hold (`double_tap_hold`). For example sprint: flick the stick forward twice and keep it pushed to hold Shift.

### Changed
- The built-in profile no longer has the switched-off "Quick save (shift + A)" and "Quick load (shift + hold B)" examples. Quick save and quick load stay on the wrist panel and the wheel.

### Fixed
- **Direction zone**: straightens the game's own stick too (pushing up and a little right is a plain up, so a jump on up doesn't also turn). It now also works when the game reads both sticks through one action and the sticks have different settings, and for games that read a stick direction as on / off (snap turn).
- Choices made in the headset menu that open a wheel, the VR keyboard, the desktop screen or the menu were not saved to the profile.
- Wrist panels and the keyboard now redraw after a profile reload.
- Quest 3 / Pro controllers were drawn as Quest 2 in the headset.
- **HP Reverb G2**: bindings on its X / Y / A / B buttons now work. They were read as on the first WMR controllers, which have no such buttons.

## v0.2.13 (2026-11-22)

### Fixed
- **Games could crash at startup when another OpenXR layer sits in front of OpenXR Companion** (seen with Cheeky foveated DLSS in Bannerlord). That layer asked us for a function before our own setup had run, and we passed the call on to nothing. We now answer "not available" until we are set up.

### Changed
- **Headset mirror: head camera smoothing is off by default** (also in the default preset, "Centred where you look"). Turn it on under Headset mirror if you want it; the strength stays at 0.5. Your own saved choice is kept.

## v0.2.12 (2026-11-22)

### New
- **Headset mirror presets**: one dropdown sets zoom, head camera smoothing, centre, edge margin and one or both eyes together (Centred where you look, the default; Centred with smoothing's own room; Wide: both eyes; Original; Exact headset view). Change anything afterwards and it shows Custom.
- **Both eyes** in the headset mirror's Eye choice: the view centres on where that eye looks, and the other eye fills in the nose side, where one eye's picture ends in a black strip. Far things line up; close things on that side can look a little doubled.
- **Head camera smoothing** (was "Steady the picture") is now an on/off switch with its own strength, kept while it is off.
- **Centre the view on** where the eye looks (new default) or the middle of the picture (the old way), an **Edge margin** to keep the black strip out, and **Smoothing makes its own room** (off by default) for smoothing that always works fully at low zoom.
- **Picture: Light / Full** for the headset mirror. Light (default) draws straight from the game's picture and costs about half as much GPU time; Full is the old copy with mipmaps.
- The headset mirror shows the game's **flat menu screens** (for example TTWVR's theater menus and loading screens) when the game shows no VR view, and black instead of leftover garbage when there is nothing.

### Changed
- **Headset mirror full screen**: maximizing (button or title double-click) now covers the whole monitor, taskbar included; double-click the picture to go in and out of full screen.
- The headset mirror is centred on where you look. On Quest that sits toward the nose, so the old view was a little off to one side.
- Zoom means the same with smoothing on or off: 1 is the whole eye picture.
- The headset mirror is sharper when the window is a bit smaller than the headset picture.
- **The screen mirror is sharper in 32-bit games** (Fallout / TTWVR): a 1920-wide monitor is shown at full size instead of half (the automatic limit is 1920 in every game now, and a picture is only halved when it is over 1.5 times the limit).
- Code cleanup: long functions split into named steps, graphics objects that free themselves, named constants in the editor. Nothing changes in how the app works.

### Fixed
- **Keys from your menus (quick load and so on) could go to the headset mirror window** instead of the game after you clicked or moved the mirror. The mirror is never taken for the game any more and hands focus straight back.
- The headset mirror's settings file kept numbers like 1.399999976 for 1.4.

## v0.2.11 (2026-11-21)

### New
- **SteamVR and Steam Frame support**: controllers without a built-in table (Steam Frame and other new controllers) get the menus' bindings from the inputs the game itself uses on them. Choose Index-style controllers for the Steam Frame.
- **Calibrate the poking fingertip**: in Adjust / Calibrate Positions both fingertips show; grab one with the other hand and put it where your real fingertip is. Also as numbers in Settings > Pointing (forward, up, toward the middle).
- A message in the headset when the menus get no controller input (for example SteamVR using saved bindings for the game), with what to do.

### Changed
- The laser near wrist panels stays until your fingertip is about 3.5 cm away, instead of disappearing early.
- The fingertip shown near wrist panels is smaller: just the tip.
- The controller choice in the editor preselects the controllers you use now (it always showed Meta Quest first).
- The logs show the controller type of each hand and whether the menus receive input, to help with new headsets.

## v0.2.10 (2026-11-21)

### Changed
- **Better optimized and better organized code.** The layer and the editor were restructured: each feature in its own class and file, named settings instead of loose text, one statement per line. Nothing changes in how the app works.

## v0.2.9 (2026-11-20)

### Fixed
- **Smoother in D3D12 games**: menus, toasts and the screen mirror no longer make the game wait for the GPU each time they redraw.
- Less work on the game's threads: the layer no longer holds its lock while the frame is shown, looks up its settings folder only once, and the screen mirror hands frames over without copying them.
- Profiles and settings are saved safely (written to a temp file, then swapped in), in the layer and the editor, so a crash can't leave a half-written profile.
- **Grab to set** (Controller offsets) cancels itself after 5 seconds without a grip, so a stray press can't hold your grips back or change your offsets later.
- The editor no longer rewrites the selected profile on every refresh (which made a running game reload and close open menus).
- The "your defaults were moved" notice was written to the wrong place and never shown.
- Editor, dark mode: key and steps boxes turned white while typing or recording a key, making the text unreadable.
- The layer logs tracking changes and sudden jumps of the hands, to help find tracking problems.
- **Steadying of the game's hands is safer.** A controller that loses tracking (or switches to hand tracking) is no longer steadied toward a stale or zero position, which could pull a hand or a body IK out of shape for a moment. When a game reads the hands at two times in one frame, both reads now get the same steadying instead of one raw and one steadied.

### New
- **Adjust the VR keyboard any time**: an **Adjust keyboard** button on the bar under the keyboard (and a **Move** key on the keys) lets you grab the keyboard with a grip and place it, without Adjust mode. The stick changes its size; **Done adjusting** saves it.
- **Use the mirrored screen while the keyboard is open**: point at the screen to move the mouse and click, and point at the keys to type, one hand each if you like.
- **Dock the screen and the keyboard together** for easier typing into a mirrored window: a bar under the VR keyboard has **Dock screen above keys** (the screen sits just above the keyboard and moves with it), **Dock keys under screen** (the keyboard follows the screen), **Adjust dock** (grab the docked one with a grip and put it where you like; the stick sizes the docked screen) and **Close keyboard**. The choice and the spot are saved with the profile (also in Settings > VR keyboard).
- **The profile you select in the editor is the one your games use**, always (it used to be a profile named after the game, else default.json). A running game switches within a second. If nothing is selected, the old order applies: the game's own profile, then `user_defaults.json`, then `default.json`.
- **One-click updates**: the editor's orange **Update available** button now downloads the new release from GitHub, checks it against GitHub's SHA-256 checksum, keeps the current version in `_previous_version`, swaps the files (even while the editor or a game has them open) and restarts. Profiles and settings aren't touched. Falls back to the download page if the folder can't be written.
- **Standard and your own defaults**: `default.json` is now the standard profile and is refreshed with every release, so new defaults reach everyone. Your changes go to `user_defaults.json` (created the first time you save changes to the standard; if you already have one, saving changes to the standard warns you and makes a new profile, `user_defaults 2.json`, instead of replacing yours; or when the headset saves offsets, placement or a screen choice), which becomes the selected profile. **An existing `default.json` with your edits is kept as `user_defaults.json`** automatically, once.
- **Headset mirror: Always on top** (Settings > Headset mirror). The mirror window also never takes focus from the game any more, even when you click, move or resize it.
- **Experimental features**, hidden behind Settings > Advanced > Show experimental features, with motion sickness warnings:
  - **Head smoothing** steadies the direction the game renders from, for using the headset as a camera. "For recording" (the headset still corrects to your real head) or "In the headset too". Strength 0 to 100: a heavy camera that smooths every movement the same way and eases into and out of turns (about 0.12 s of lag per step). Off by default, asks to confirm, and switches itself off whenever a game starts unless "Keep it on" is ticked.

### Changed
- **The VR keyboard can be placed by hand**: in Adjust / Calibrate Positions, open it with its Keyboard button, grab it with a grip and put it anywhere (the stick changes its width). It then opens in that spot, turned to wherever you face. Settings > VR keyboard > Placed by hand goes back to the numbers. The default spot is unchanged.
- **Adjust / Calibrate Positions** no longer brings out a wheel that is set to appear in front of you (it floated in your face). Open it with its usual button if you want to place it.
- **Wheel pages in the editor** now show what opens the wheel (buttons, wheel items, wrist buttons) and where it appears, with a **Change...** button to that setting.
- **Adjust / Calibrate Positions**: the wheel turns see-through so it no longer blocks the wrist panels or the screen you are placing. It becomes solid again when a hand comes near it to grab it, and fades further while you hold something else.
- **Overview page**: the on/off checkboxes are now green **ON** / red **OFF** buttons, each with how to open the feature in the headset in plain words ("Double-tap Right Thumbrest"). Wrist panel cards say how to bring them up, the keyboard card lists the wheel and wrist buttons that open it, and a new **Tools on your menus** card shows where the Adjust, Screen, Controller offsets and Headset mirror buttons are.

- Editor: more space between settings rows, and the Controller offsets sliders line up (units and 0 buttons in one column).

### Fixed
- The Controller offsets panel in the headset now faces your eyes; it used to lean its top toward you.
- Editor: scrolling the page with the mouse wheel no longer changes a dropdown, number box or slider that passes under the mouse; the page scrolls instead.
- Editor: the Overview page no longer turns light after a switch is clicked in dark mode.
- Editor: links (such as "+ add another button") were dark blue on dark and hard to read in dark mode.

### Docs
- README restructured (feature table at the top, quick start, then one section per feature, then reference) with new editor screenshots in dark mode. Sections for the headset mirror, controller offsets, steadying, the new default wrist panel, the editor's Settings pages and dark mode, experimental features, and the missing actions (`page`, `keyboard`, `adjust`, `screen`, `controller_offsets`, `headset_mirror`).

## v0.2.8 (2026-11-20)

### New
- **New default left wrist panel** with the screen and calibration tools close at hand: Quick save, Pause, **Monitor** (screen on your wrist), Keyboard and More; under More: Quick load, Reload profile, **Calibrate Positions**, **Controller offsets**, **Headset mirror** and **Screen options** (place, monitor, window, frame rate). Smaller panel, placed a little further up the arm. Only new profiles get it; yours stays as it is (or add the buttons in the editor).

### Fixed
- **Headset mirror with steadying on no longer shows the picture's edges.** The crop leaves some room around it, and the steadied view never trails far enough to run past the edge of the game's picture.
- Headset mirror is sharper: smooth shrinking when the window is smaller than the eye picture, and a sharper stretch when it is bigger.
- The mirrored screen is hidden when seen from behind.

## v0.2.7 (2026-11-19)

### New
- **Editor redesign**: Settings is split into short pages in the list (General, Wheel look and picking, Pointing, VR keyboard, Screen mirror, Controller offsets, Headset mirror, Advanced); each section sits in a card tagged **Saved with profile** or **Applies straight away**; help moved behind (i) icons (hover or click); content centred; the search box finds settings too and highlights the matching rows.
- **Dark mode** for the editor, **on by default**: Dark, Light or Auto (follows Windows) from the button on the right of the toolbar, with a dark title bar and scrollbars.
- **Faster, calmer editor**: pages open 2-3x faster and appear in one go (no controls popping in one by one), the list no longer flickers, and it stays scrolled where it was when you move or drag items.
- "Created by Atsuko" in the editor's status bar.
- **Headset mirror**: a desktop window showing what the headset shows, **including the wheel, wrist panels, mirrored screen, lasers and messages** (the game's own mirror can't show those, they're added after the game). Good for recording or streaming (capture the window in OBS) or for someone watching. One switch, always first on the editor's toolbar; also an action `headset_mirror` for wheels and wrist panels (the default left wrist panel has it under More). Closing the window turns it off. Settings > Headset mirror: eye (right by default), zoom (fills the window), **steady the picture** (irons small head shakes out of the window like a camera stabiliser, on at 0.5 by default) and a frame rate cap. Never holds the game up. D3D11 games for now.

## v0.2.6 (2026-11-19)

### Renamed: OpenXR Hand Menus is now **OpenXR Companion**
- It does a lot more than menus now. The layer, the editor (`OpenXRCompanionEditor.exe`) and the settings folder (`%LOCALAPPDATA%\OpenXRCompanion`) have the new name. **Your profiles are copied over by themselves** the first time either one runs.
- **Click Install layer once** in the new editor: it registers the new layer and removes the old one, so the two never run together.

### New
- **Controller offsets for the game** (new Settings section and action `controller_offsets`): turn and move the controllers the *game* sees (its hands, guns and its own laser), for games whose hands point too low on Quest controllers or that have no pitch setting. Pitch, yaw, roll and up/down, left/right, forward/back, for both hands mirrored or each hand on its own, for the grip and aim poses together or apart. Works in any OpenXR game; each game's profile keeps its own numbers, and one tick turns it off.
  - **In the headset**: a panel with + / - buttons (hold to repeat, or point at a row and push the stick like a slider), the value in the middle resets it, **Grab to set** (hold grip, turn the controller until it feels right, let go: the game's hand holds still while you turn), Reset hand / Reset all, step size and on/off. Changes save by themselves.
  - **Steady the game's hands** (off by default): the same steadying as below, applied to the hands and guns in the game.
  - The default left wrist panel has a **Controller offsets** button under More.
- **Steadying for shaky hands** (off by default): **Settings > Screen mirror > Steady the screen** keeps a screen on your wrist (or following your view) still while you look at it, and **Settings > Pointing > Steady the laser** smooths the laser and the mouse on the mirrored screen. Both hold still through small shakes but follow straight away when you really move (a one-euro filter). 0.5 is a good start.

## v0.2.5 (2026-11-18)

### New
- **Screen mirror: show a desktop monitor in VR**, on either wrist, in front of you, or following your view. Works with every monitor (numbered left to right) and in 32-bit games.
- **Frame rate cap you choose** (Settings > Screen mirror), from a few frames a second up to as fast as the headset, plus a list of rates a button steps through while playing.
- **New action "screen"**: show / hide it (optionally at a set place and monitor), next / previous monitor, next frame rate, move it to the next place. All of them work while playing, from a wheel or a wrist panel.
- **Adjust positions moves the screen too**: it shows while adjusting, grip to move, stick to resize, saved when you finish.
- **Place anything anywhere by grabbing it**: in Adjust positions the wheel, both wrist panels and the screen keep exactly the position and angle you leave them at (x, y, z, tilted or turned any way), relative to the hand, arm or head they belong to. Settings shows "Placed by hand" with a button to go back to the numbers. (Replaces turning wrist panels with the stick.)
- **Mirror one window instead of a whole monitor** (a browser, Discord, a video player...), like SteamVR or Discord let you pick. It shows even when other windows cover it. Pick it in Settings > Screen mirror, give a button a window name (e.g. "chrome"), or flip through open windows with the new "next window" / "previous window" buttons while playing. Clicking on a mirrored window brings it to the front first.
- **Button bar on the mirror**: point at the screen and a bar appears under it: **Choose...** (a list of every monitor and open window to pick from with the laser, 12 per page), **Frame rate**, **Move**, **Keyboard** (opens the VR keyboard and brings the mirrored window to the front so typing goes there) and **Hide**. A "choose" screen action opens the same list from a wheel or wrist button.
- **Bar: Move... is a list** (left wrist, right wrist, in front, following view) with Cancel; new **Adjust** button (the bar turns into "Done adjusting" while you move things); the bar is 30% smaller by default and has a size setting (Settings > Screen mirror > Button bar size).
- **The screen remembers your pick**: it starts on a monitor, and whatever monitor or window you pick in the headset (Choose..., next monitor/window) is saved as the default for next time. A window comes back by its exact title if it's still open, otherwise the same program.
- Saving positions or a screen pick from the headset no longer reloads the profile (which closed open menus).
- **Use the desktop from VR**: point at the mirrored screen and the mouse follows; trigger = left click (hold to drag), A / X = right click, stick up/down = scroll. The game gets its window back when you point away. Both can be switched off in Settings > Screen mirror.
- The built-in default profile has the buttons on the left wrist panel under More > Screen.

## v0.2.4 (2026-11-18)

### Changed
- **Install layer now also installs the 32-bit layer** (for Fallout: New Vegas / Fallout 3 with TTWVR) in the same admin prompt, and **Uninstall layer** removes both. The toolbar shows whether the 32-bit layer is installed too. Running the scripts in `x86` by hand still works.

## v0.2.3 (2026-11-18)

### New
- **32-bit build for 32-bit OpenXR games**, such as Fallout: New Vegas, Fallout 3 and Tale of Two Wastelands with TTWVR. It is in the zip's `x86` folder with its own `install.ps1` / `uninstall.ps1` (run as admin), because 32-bit layers are registered in a separate place that the editor's Install layer button doesn't cover. See "32-bit games" in the README.

## v0.2.2 (2026-11-17)

### New
- **Aim correction for Touch controllers.** Quest/Rift Touch controllers point a little high. The laser, wheel, keyboard and wrist panels now use a corrected aim (tilted down 15°, set in Settings > Pointing). It applies automatically when a Touch controller profile is detected, and can be set to always or off.
- **Guide laser.** While a wrist panel is open and your other hand isn't aimed at it, a short beam shows where that hand points.
- **Fingertip.** A see-through fingertip shows along the pointer when you are close to any wrist panel, including point-only panels, so you can see where you'll touch.

### Changed
- The laser no longer disappears when you get close to a wrist panel. It now hands over to the touch cursor only once the cursor is shown, which also fixes point-only panels losing the laser up close.
- The touch cursor appears from a little further away (8 cm instead of 6 cm).

## v0.2.1 (2026-11-11)

### New
- **Update check.** On start the editor checks GitHub for a newer release and shows an orange "Update available" button that opens the releases page. Turn it off in Settings > General > Updates.

### Changed
- The editor's wrist preview now fits the hand and panel at any angle and centres the panel by its real height.
- The default right wrist panel now mirrors the left one.

## v0.2.0 (2026-11-10)

### New
- **Adjust mode.** A new "Adjust positions" action (in the right wheel under More..., and on the left wrist panel's More page). While it's on, the main wheel and both wrist panels stay visible. Grab one with your other hand's grip and move it. While holding it, push the stick up or down to resize it, and left or right to turn a wrist panel. Use Adjust positions again to save. Your grips don't reach the game while adjusting.
- **Laser pointers.** A beam and a dot show where a controller is aiming at the wheel, the VR keyboard or a wrist panel. Close to a wrist panel the beam hides and the touch ring takes over.
- **Touch ring on wrist panels.** A ring shows where your other controller will touch the panel. It shrinks as you get closer and turns into a solid dot on contact.
- **Controller choice on first start.** The editor asks which controllers you use and picks the buttons that open the wheels:
  - Quest, Rift and Pico: double-tap the thumbrest
  - Index, Pimax and Bigscreen: double-click the thumbstick
  - WMR, HP Reverb and Vive: hold the menu button
  You can change it later with the new **Controllers** button.
- **F1 to F12** on the VR keyboard.
- **Custom angle** for wrist panel text, set in the editor or by turning the panel in adjust mode. The editor also has a **Sideways** setting.

### Changed
- **The project is now called OpenXR Hand Menus.** Settings move from `%LOCALAPPDATA%\VRRadialOverlay` to `%LOCALAPPDATA%\OpenXRHandMenus`, and are copied across automatically on first start. Click **Install layer** once after updating.
- **New default placement:**
  - The wheel opens in front of your face, 0.70 m away.
  - Pick wheel items with the stick or the pointer.
  - The wrist panels are smaller and mirrored on both arms.
  - Wrist panels respond to both poking and pointing with the trigger.
- The editor reloads a profile when it changes on disk (for example after adjust mode). If you have unsaved changes, it asks first.
- If the editor can't find the layer files next to it, it now explains to extract the whole zip first.

### Fixed
- A double tap on a touch input no longer fires when the button is really pressed twice (for example, pressing B twice quickly to loot).
- The release zip now extracts correctly with every unzip tool.

## v0.1.0 (2026-11-10)
- First test build: radial wheels, wrist panels, VR keyboard, button combos, layers, macros and controller remaps, plus the profile editor with a guided tour.
