using System;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using Forms = System.Windows.Forms;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        const int PassHotkey = 3;
        const int ExtendedStyle = -20;
        const int Transparent = 0x20;
        const int NoActivate = 0x08000000;
        const int PassFlags = Transparent | NoActivate;
        bool passing, passRegistered, previousReadOnly;
        int previousFlags;
        Forms.ToolStripMenuItem passMenu;

        [DllImport("user32.dll", EntryPoint = "GetWindowLongW")]
        static extern int GetWindowLong(IntPtr hwnd, int index);

        [DllImport("user32.dll", EntryPoint = "SetWindowLongW", SetLastError = true)]
        static extern int SetWindowLong(IntPtr hwnd, int index, int value);

        void RegisterPassKey()
        {
            if (!passRegistered)
                passRegistered = RegisterHotKey(handle, PassHotkey, 0x4003, 0x50);
            ButtonByName("pass").ToolTip = passRegistered
                ? "鼠标穿透  Ctrl + Alt + P\n再次按快捷键或点击托盘图标恢复"
                : "鼠标穿透（Ctrl + Alt + P 已被占用）\n点击托盘图标恢复";
        }

        bool ChangePassMode(bool enabled)
        {
            if (enabled == passing) return true;
            if (enabled)
            {
                if (!Save()) return false;
                if (open || Get<UIElement>("prefs").IsVisible) SetDrawerOpen(false);
                previousReadOnly = editor.IsReadOnly;
                previousFlags = GetWindowLong(handle, ExtendedStyle) & PassFlags;
            }

            // WPF already creates a layered window. Change only the two input flags.
            int style = GetWindowLong(handle, ExtendedStyle);
            int flags = enabled ? PassFlags : previousFlags;
            SetWindowLong(handle, ExtendedStyle, (style & ~PassFlags) | flags);
            if ((GetWindowLong(handle, ExtendedStyle) & PassFlags) != flags)
            {
                SetWindowLong(handle, ExtendedStyle, style);
                Error("无法切换鼠标穿透。请从托盘退出并重新启动 QuickNote。");
                return false;
            }

            passing = enabled;
            editor.IsReadOnly = enabled || previousReadOnly;
            if (enabled) Keyboard.ClearFocus();
            window.Topmost = enabled || CheckByName("top").IsChecked == true;
            SetBackground();
            LabelByName("alpha").Text = BackgroundPercent + "%";
            foreach (string n in new[] { "menu", "pin", "settings", "hide" })
                Get<UIElement>(n).Visibility = enabled ? Visibility.Collapsed : Visibility.Visible;
            var hint = LabelByName("passHint");
            hint.Text = passRegistered ? "穿透中 · Ctrl + Alt + P 恢复" : "穿透中 · 点击托盘图标恢复";
            hint.Visibility = enabled ? Visibility.Visible : Visibility.Collapsed;
            UpdateMiniAlert();
            ButtonByName("pass").SetResourceReference(Control.ForegroundProperty, enabled ? "Accent" : "Ink");
            if (passMenu != null) passMenu.Text = enabled ? "解除鼠标穿透" : "开启鼠标穿透";
            if (tray != null) tray.Text = enabled ? "QuickNote · 点击解除鼠标穿透" : "QuickNote";
            return true;
        }

        double BackgroundPercent
        {
            get
            {
                return passing && CheckByName("overrideOpacity").IsChecked == true
                    ? SliderByName("passOpacity").Value
                    : SliderByName("opacity").Value;
            }
        }

        void TogglePassMode()
        {
            if (passing) { Show(); return; }
            if (!window.IsEnabled) return;
            if (!window.IsVisible || window.WindowState == WindowState.Minimized)
            {
                window.ShowActivated = false;
                window.WindowState = WindowState.Normal;
                window.Show();
                window.ShowActivated = true;
            }
            ChangePassMode(true);
        }
    }
}
