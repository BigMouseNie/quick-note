using System;
using System.Linq;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Runtime.InteropServices;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        [DllImport("user32.dll")]
        static extern bool RegisterHotKey(IntPtr h, int id, int modifiers, int key);
        [DllImport("user32.dll")]
        static extern bool UnregisterHotKey(IntPtr h, int id);
        [DllImport("user32.dll")]
        static extern bool SetForegroundWindow(IntPtr h);
        int passModifiers = 3, passKey = 80, passId;
        int drawerModifiers = 2, drawerKey = 66;
        string capture;

        static bool ValidDrawerKey(int m, int k)
        {
            // Keep search, note actions and common editor commands available.
            return ValidShortcut(m, k) && (m != 2 || !"ACFNSVXYZ".Contains((char)k)) &&
                !(m == 1 && (k == 115 || k == 32));
        }

        void UpdateDrawerLabel()
        {
            string label = ShortcutLabel(drawerModifiers, drawerKey);
            ButtonByName("drawerHot").Content = label;
            ButtonByName("menu").ToolTip = (open ? "收起笔记管理  " : "展开笔记管理  ") + label;
        }

        static bool ValidShortcut(int m, int k)
        {
            return (m & 3) != 0 && (m & ~15) == 0 &&
                ((k >= 65 && k <= 90) || (k >= 48 && k <= 57) || (k >= 112 && k <= 135) || k == 32);
        }

        static string ShortcutLabel(int m, int k)
        {
            return new KeyGestureConverter().ConvertToString(
                new KeyGesture(KeyInterop.KeyFromVirtualKey(k), (ModifierKeys)m));
        }

        void UpdateHotkeyLabel()
        {
            UpdateDrawerLabel();
            string show = ShortcutLabel(modifiers, key);
            string pass = ShortcutLabel(passModifiers, passKey);
            ButtonByName("hot").Content = (id == 0 ? "未注册 · " : "") + show;
            ButtonByName("passHot").Content = (passId == 0 ? "未注册 · " : "") + pass;
            ButtonByName("pass").ToolTip = passId != 0
                ? "鼠标穿透  " + pass + "\n再次按快捷键或点击托盘图标恢复"
                : "鼠标穿透（" + pass + " 未注册）\n点击托盘图标恢复";
            if (passMenu != null) passMenu.ShortcutKeyDisplayString = passId != 0 ? pass : "";
            if (showMenu != null) showMenu.ShortcutKeyDisplayString = id != 0 ? show : "";
        }

        void BeginShortcut(string button)
        {
            UpdateHotkeyLabel();
            capture = button;
            ButtonByName(button).Content = "按新组合键 · Esc 取消";
        }

        void FinishShortcut(int m, int k)
        {
            bool drawer = capture == "drawerHot";
            bool pass = capture == "passHot";
            capture = null;
            bool duplicate = (!pass && m == passModifiers && k == passKey) ||
                ((pass || drawer) && m == modifiers && k == key) ||
                (!drawer && m == drawerModifiers && k == drawerKey);
            UpdateHotkeyLabel();
            if (duplicate)
                Error("这个组合已用于其他快捷键，请换一个组合。");
            else if (drawer)
            {
                if (!ValidDrawerKey(m, k)) { Error("此组合已保留给搜索、编辑或窗口操作。"); return; }
                drawerModifiers = m;
                drawerKey = k;
                SaveSettings();
            }
            else if (!RegisterShortcut(m, k, pass))
                Error("快捷键已被占用或系统不允许使用，请换一个组合。");
            else
                SaveSettings();
            UpdateHotkeyLabel();
        }

        bool RegisterShortcut(int m, int k, bool pass = false)
        {
            if (!ValidShortcut(m, k)) return false;
            int old = pass ? passId : id;
            if (old != 0 && (pass ? passModifiers == m && passKey == k : modifiers == m && key == k))
                return true;
            // Reserve the replacement before releasing the working shortcut.
            int first = pass ? 3 : 1;
            int next = old == first ? first + 1 : first;
            if (!RegisterHotKey(handle, next, m | 0x4000, k)) return false;
            if (old != 0) UnregisterHotKey(handle, old);
            if (pass) { passId = next; passModifiers = m; passKey = k; }
            else { id = next; modifiers = m; key = k; }
            return true;
        }

        void RegisterPassKey()
        {
            RegisterShortcut(passModifiers, passKey, true);
            UpdateHotkeyLabel();
        }

        IntPtr WindowProc(IntPtr hwnd, int msg, IntPtr wp, IntPtr lp, ref bool handled)
        {
            if (msg == 0x312 && SettingsOpen)
            {
                handled = true;
                settingsWindow.Activate();
                // Registered combinations arrive as WM_HOTKEY instead of PreviewKeyDown.
                if (capture != null && wp.ToInt32() == id && id != 0) FinishShortcut(modifiers, key);
                else if (capture != null && wp.ToInt32() == passId && passId != 0) FinishShortcut(passModifiers, passKey);
                return IntPtr.Zero;
            }
            if (msg == 0x312 && wp.ToInt32() == passId && passId != 0)
            {
                handled = true;
                TogglePassMode();
            }
            else if (msg == 0x312 && id != 0 && wp.ToInt32() == id)
            {
                handled = true;
                if (!passing && window.IsVisible && window.IsActive)
                    Hide();
                else
                    Show();
            }

            if (msg == 26 && theme == 2)
                ApplyTheme(2);
            return IntPtr.Zero;
        }

        bool HandleDrawerShortcut(int modifiersPressed, Key pressed, bool repeat)
        {
            bool searchKey = modifiersPressed == (int)ModifierKeys.Control && pressed == Key.F;
            if (!searchKey && (modifiersPressed != drawerModifiers || KeyInterop.VirtualKeyFromKey(pressed) != drawerKey))
                return false;
            if (!repeat) SetDrawerOpen(!open);
            return true;
        }

        void Keys(object sender, KeyEventArgs e)
        {
            if (passing)
            {
                if (e.Key == Key.Escape) Show();
                e.Handled = true;
                return;
            }
            Key k = e.Key == Key.System ? e.SystemKey : e.Key;
            if (dragTile != null)
            {
                if (k == Key.Escape) CancelLayoutDrag();
                e.Handled = true;
                return;
            }
            int m = (int)Keyboard.Modifiers;
            if (Get<ComboBox>("themes").IsDropDownOpen || Get<ComboBox>("fontPicker").IsDropDownOpen)
                return;
            if (capture != null)
            {
                e.Handled = true;
                int vk = KeyInterop.VirtualKeyFromKey(k);
                if (k == Key.Escape)
                {
                    capture = null;
                    UpdateHotkeyLabel();
                }
                else if (ValidShortcut(m, vk)) FinishShortcut(m, vk);
                else if (k != Key.LeftCtrl && k != Key.RightCtrl && k != Key.LeftAlt && k != Key.RightAlt &&
                    k != Key.LeftShift && k != Key.RightShift && k != Key.LWin && k != Key.RWin)
                    ButtonByName(capture).Content = "请加 Ctrl 或 Alt";
                return;
            }

            if (SettingsOpen)
            {
                if (k == Key.Escape) { e.Handled = true; CloseSettings(); }
                return;
            }
            if (m == 2 && k == Key.Tab)
            {
                var f = cycle ?? (cycle = ListNotes());
                if (f.Length > 0)
                    LoadNote(f[(Array.IndexOf(f, current) + 1) % f.Length]);
            }
            else if (m == 2 && k == Key.N)
                BeginNewNote();
            else if (m == 2 && k == Key.S)
                Save();
            else if (HandleDrawerShortcut(m, k, e.IsRepeat))
            {
                e.Handled = true;
                return;
            }
            else if (k == Key.Escape)
            {
                if (CreatingNote) CancelNewNote();
                else if (renameRow != null)
                {
                    CancelRename();
                    search.Focus();
                }
                else if (open)
                    SetDrawerOpen(false);
                else
                    Hide();
            }
            else if (k == Key.F2)
            {
                if (!open)
                    SetDrawerOpen(true);
                BeginRename();
            }
            else if (k == Key.Enter && CreatingNote && Get<TextBox>("newName").IsKeyboardFocused)
                ConfirmNewNote();
            else if (k == Key.Enter && renameRow != null && name.IsKeyboardFocused)
                Rename();
            else if (k == Key.Enter && open && (search.IsFocused || list.IsKeyboardFocusWithin))
            {
                if (list.Items.Count > 0)
                    LoadNote((string)(list.SelectedItem ?? list.Items[0]));
            }
            else
                return;
            e.Handled = true;
        }
    }
}
