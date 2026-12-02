using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Threading;

namespace OverviewPrototype;

// A key or combo ("Ctrl+S", "F5", "LMB") with Record key and a Mouse menu. Same names as the WinForms KeyBox.
// "+ Add another key" adds a key (recorded, from the keyboard picture or a mouse button) to the same box, so
// "LMB+X" can be built without typing; the line beside it says what gets pressed together.
public class KeyField : StackPanel
{
    public event Action Changed;
    readonly TextBox text = new() { Width = 200 };
    readonly Button rec = new() { Content = "Record key" };
    readonly Button mouse = new() { Content = "Mouse ▾" };
    readonly Button board = new() { Content = "⌨ Keyboard…" };
    readonly Button addKey = new() { Content = "+ Add another key ▾", Classes = { "link" } };
    readonly TextBlock together = new() { Foreground = Brush.Parse("#9AA4B2"), VerticalAlignment = VerticalAlignment.Center, TextWrapping = TextWrapping.Wrap, MaxWidth = 360 };
    bool recording;
    string appendTo; // while recording an added key: the keys that were in the box before (null = replace)
    string lastMod;
    static readonly IBrush Normal = Brush.Parse("#2A2F37"), Error = Brush.Parse("#5A2A2A"), Record = Brush.Parse("#2A4A6A");

    public KeyField()
    {
        Orientation = Orientation.Vertical;
        Spacing = 4;
        Children.Add(new StackPanel { Orientation = Orientation.Horizontal, Spacing = 6, Children = { text, rec, board, mouse } });
        Children.Add(new StackPanel { Orientation = Orientation.Horizontal, Spacing = 10, Children = { addKey, together } });
        ToolTip.SetTip(addKey, "Add one more key or mouse button to this one. They are all pressed together (e.g. Left click + X).");
        var addMenu = new MenuFlyout();
        var addRec = new MenuItem { Header = "Record a key (press it on your keyboard)" };
        addRec.Click += (s, e) => Dispatcher.UIThread.Post(() => StartRecording(Value), DispatcherPriority.Background); // after the menu has closed, so it keeps focus
        addMenu.Items.Add(addRec);
        var addBoard = new MenuItem { Header = "Pick it on the keyboard picture…" };
        addBoard.Click += async (s, e) =>
        {
            var k = await KeyboardPicker.Show(this, null);
            if (k != null) { text.Text = Join(Value, k); Changed?.Invoke(); }
        };
        addMenu.Items.Add(addBoard);
        addMenu.Items.Add(new Separator());
        ToolTip.SetTip(board, "Click the key on a keyboard picture (easy with a VR pointer).");
        board.Click += async (s, e) =>
        {
            var k = await KeyboardPicker.Show(this, text.Text);
            if (k != null) { text.Text = k; Changed?.Invoke(); }
        };
        text.TextChanged += (s, e) => { Check(); ShowTogether(); if (!recording) Changed?.Invoke(); };
        rec.Click += (s, e) => StartRecording(null);
        text.LostFocus += (s, e) => Stop();
        text.AddHandler(KeyDownEvent, OnKeyDown, Avalonia.Interactivity.RoutingStrategies.Tunnel);
        text.AddHandler(KeyUpEvent, OnKeyUp, Avalonia.Interactivity.RoutingStrategies.Tunnel);
        var menu = new MenuFlyout();
        foreach (var (code, name) in new[] { ("LMB", "Left click"), ("RMB", "Right click"), ("MMB", "Middle click"), ("Mouse4", "Mouse button 4"),
                                             ("Mouse5", "Mouse button 5"), ("WheelUp", "Scroll up"), ("WheelDown", "Scroll down") })
        {
            var item = new MenuItem { Header = name };
            item.Click += (s, e) => { text.Text = code; Changed?.Invoke(); };
            menu.Items.Add(item);
            var add = new MenuItem { Header = name };
            add.Click += (s, e) => { text.Text = Join(Value, code); Changed?.Invoke(); };
            addMenu.Items.Add(add);
        }
        mouse.Flyout = menu;
        addKey.Flyout = addMenu;
        ShowTogether();
    }

    public string Value { get => (text.Text ?? "").Trim(); set => text.Text = value ?? ""; }

    void StartRecording(string keepKeys)
    {
        appendTo = string.IsNullOrWhiteSpace(keepKeys) ? null : keepKeys;
        recording = true;
        lastMod = null;
        rec.Content = appendTo == null ? "Press a key..." : "Press the key to add...";
        text.Background = Record;
        text.Focus();
    }

    // "LMB" + "X" -> "LMB+X"; a key already in the box is not added twice.
    static string Join(string have, string add)
    {
        var parts = (have ?? "").Split('+', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries).ToList();
        foreach (var p in add.Split('+', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries))
            if (!parts.Contains(p, StringComparer.OrdinalIgnoreCase))
                parts.Add(p);
        return string.Join("+", parts);
    }

    static readonly Dictionary<string, string> Friendly = new(StringComparer.OrdinalIgnoreCase)
    {
        ["LMB"] = "Left click", ["RMB"] = "Right click", ["MMB"] = "Middle click", ["Mouse4"] = "Mouse button 4",
        ["Mouse5"] = "Mouse button 5", ["WheelUp"] = "Scroll up", ["WheelDown"] = "Scroll down",
    };

    // Says in words what a combo of two or more presses: "Pressed together: Left click + X".
    void ShowTogether()
    {
        var parts = Value.Split('+', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
        together.Text = parts.Length < 2 ? "" : "Pressed together: " + string.Join(" + ", parts.Select(p => Friendly.TryGetValue(p, out var f) ? f : p));
    }

    void Stop()
    {
        if (!recording)
            return;
        recording = false;
        appendTo = null;
        rec.Content = "Record key";
        Check();
    }

    void Check()
    {
        if (recording)
            return;
        var err = EditorApi.CheckKeys(text.Text ?? "", false);
        text.Background = err == null ? Normal : Error;
        ToolTip.SetTip(text, err == null ? null : "Unknown bind: " + err);
    }

    static bool IsModifier(Key k) => k is Key.LeftCtrl or Key.RightCtrl or Key.LeftShift or Key.RightShift or Key.LeftAlt or Key.RightAlt or Key.LWin or Key.RWin;

    static string ModName(Key k) => k switch
    {
        Key.LeftCtrl => "LCtrl", Key.RightCtrl => "RCtrl", Key.LeftShift => "LShift", Key.RightShift => "RShift",
        Key.LeftAlt => "LAlt", Key.RightAlt => "RAlt", _ => "Win",
    };

    void OnKeyDown(object sender, KeyEventArgs e)
    {
        if (!recording)
            return;
        e.Handled = true;
        if (IsModifier(e.Key))
        { lastMod = ModName(e.Key); return; } // alone if released with no other key
        lastMod = null;
        string name = KeyName(e.Key);
        if (name == null)
            return;
        var parts = new List<string>();
        if (e.KeyModifiers.HasFlag(KeyModifiers.Control)) parts.Add("Ctrl");
        if (e.KeyModifiers.HasFlag(KeyModifiers.Shift)) parts.Add("Shift");
        if (e.KeyModifiers.HasFlag(KeyModifiers.Alt)) parts.Add("Alt");
        parts.Add(name);
        text.Text = appendTo == null ? string.Join("+", parts) : Join(appendTo, string.Join("+", parts));
        Stop();
        Changed?.Invoke();
    }

    void OnKeyUp(object sender, KeyEventArgs e)
    {
        if (!recording)
            return;
        e.Handled = true;
        if (lastMod == null || !IsModifier(e.Key))
            return;
        text.Text = appendTo == null ? lastMod : Join(appendTo, lastMod);
        lastMod = null;
        Stop();
        Changed?.Invoke();
    }

    // The layer's key names (the same table as the WinForms KeyBox).
    static string KeyName(Key k)
    {
        if (k >= Key.A && k <= Key.Z) return k.ToString();
        if (k >= Key.D0 && k <= Key.D9) return ((int)(k - Key.D0)).ToString();
        if (k >= Key.F1 && k <= Key.F24) return k.ToString();
        if (k >= Key.NumPad0 && k <= Key.NumPad9) return "Num" + (int)(k - Key.NumPad0);
        return k switch
        {
            Key.Escape => "Esc", Key.Return => "Enter", Key.Space => "Space", Key.Tab => "Tab", Key.Back => "Backspace",
            Key.Delete => "Delete", Key.Insert => "Insert", Key.Home => "Home", Key.End => "End", Key.PageUp => "PageUp",
            Key.PageDown => "PageDown", Key.Up => "Up", Key.Down => "Down", Key.Left => "Left", Key.Right => "Right",
            Key.OemMinus => "minus", Key.OemPlus => "equals", Key.OemComma => "comma", Key.OemPeriod => "period",
            Key.OemQuestion => "slash", Key.OemSemicolon => "semicolon", Key.OemQuotes => "quote",
            Key.OemOpenBrackets => "lbracket", Key.OemCloseBrackets => "rbracket", Key.OemPipe => "backslash",
            Key.OemTilde => "grave", Key.Multiply => "NumMul", Key.Add => "NumAdd", Key.Subtract => "NumSub",
            Key.Divide => "NumDiv", Key.Decimal => "NumDec", Key.CapsLock => "CapsLock", Key.PrintScreen => "PrintScreen",
            Key.Pause => "Pause", Key.Scroll => "ScrollLock",
            _ => null,
        };
    }
}
