using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Layout;
using Avalonia.Media;

namespace OverviewPrototype;

// A key or combo ("Ctrl+S", "F5", "LMB") with Record key and the keyboard / mouse picture. Same names as the WinForms KeyBox.
// The "+" buttons add a key (recorded, or from the picture, which has the mouse buttons too) to the same box, so
// "LMB+X" can be built without typing; the line under them says what gets pressed together.
public class KeyField : StackPanel
{
    public event Action Changed;
    readonly TextBox text = new() { Width = 200 };
    readonly Button rec = new() { Content = "Record key" };
    readonly Button board = new() { Content = "⌨ Keyboard / mouse…" };
    readonly Button addRec = new() { Content = "+ Record another key" };
    readonly Button addBoard = new() { Content = "+ Add from keyboard / mouse…" };
    readonly WrapPanel together = new() { MaxWidth = 460 }; // "Pressed together:" + one button per key, its ✕ removes that key
    bool recording;
    string appendTo; // while recording an added key: the keys that were in the box before (null = replace)
    string lastMod;
    static readonly IBrush Normal = Brush.Parse("#2A2F37"), Error = Brush.Parse("#5A2A2A"), Record = Brush.Parse("#2A4A6A");

    public KeyField()
    {
        Orientation = Orientation.Vertical;
        Spacing = 4;
        Children.Add(new StackPanel { Orientation = Orientation.Horizontal, Spacing = 6, Children = { text, rec, board } });
        Children.Add(new StackPanel { Orientation = Orientation.Horizontal, Spacing = 6, Children = { addRec, addBoard } });
        Children.Add(together);
        ToolTip.SetTip(board, "Click the key or mouse button on a keyboard picture (easy with a VR pointer).");
        ToolTip.SetTip(addRec, "Press one more key on your keyboard; it is added to the keys above. They are all pressed together.");
        ToolTip.SetTip(addBoard, "Pick one more key or mouse button on the picture; it is added to the keys above. They are all pressed together (e.g. Left click + X).");
        board.Click += async (s, e) =>
        {
            var k = await KeyboardPicker.Show(this, text.Text);
            if (k != null) { text.Text = k; Changed?.Invoke(); }
        };
        addRec.Click += (s, e) => StartRecording(Value);
        addBoard.Click += async (s, e) =>
        {
            var k = await KeyboardPicker.Show(this, null);
            if (k != null) { text.Text = Join(Value, k); Changed?.Invoke(); }
        };
        text.TextChanged += (s, e) => { Check(); ShowTogether(); if (!recording) Changed?.Invoke(); };
        rec.Click += (s, e) => StartRecording(null);
        text.LostFocus += (s, e) => Stop();
        text.AddHandler(KeyDownEvent, OnKeyDown, Avalonia.Interactivity.RoutingStrategies.Tunnel);
        text.AddHandler(KeyUpEvent, OnKeyUp, Avalonia.Interactivity.RoutingStrategies.Tunnel);
        ShowTogether();
    }

    public string Value { get => (text.Text ?? "").Trim(); set => text.Text = value ?? ""; }

    void StartRecording(string keepKeys)
    {
        appendTo = string.IsNullOrWhiteSpace(keepKeys) ? null : keepKeys;
        recording = true;
        lastMod = null;
        rec.Content = "Press a key...";
        if (appendTo != null) addRec.Content = "Press the key to add...";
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

    // Says in words what a combo of two or more presses ("Pressed together: Left click ✕  X ✕"); a key's button removes it.
    void ShowTogether()
    {
        together.Children.Clear();
        var parts = Value.Split('+', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
        together.IsVisible = parts.Length >= 2;
        if (parts.Length < 2)
            return;
        together.Children.Add(new TextBlock { Text = "Pressed together:", Foreground = Brush.Parse("#9AA4B2"), VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 6, 4) });
        foreach (var p in parts)
        {
            string name = Friendly.TryGetValue(p, out var f) ? f : p;
            var x = new Button { Content = name + "  ✕", Margin = new Thickness(0, 0, 6, 4), Padding = new Thickness(8, 2) };
            ToolTip.SetTip(x, "Remove " + name + " from the keys");
            string key = p;
            x.Click += (s, e) =>
            {
                var left = Value.Split('+', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries)
                                .Where(k => !string.Equals(k, key, StringComparison.OrdinalIgnoreCase));
                text.Text = string.Join("+", left); // TextChanged redraws this line and saves
            };
            together.Children.Add(x);
        }
    }

    void Stop()
    {
        if (!recording)
            return;
        recording = false;
        appendTo = null;
        rec.Content = "Record key";
        addRec.Content = "+ Record another key";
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
