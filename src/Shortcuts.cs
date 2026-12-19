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
        void UpdateHotkeyLabel()
        {
            ButtonByName("hot").Content = (id == 0 ? "未注册 · " : "") + new KeyGestureConverter().ConvertToString(new KeyGesture(KeyInterop.KeyFromVirtualKey(key), (ModifierKeys)modifiers));
        }

        bool RegisterShortcut(int m, int k)
        {
            if (id != 0 && modifiers == m && key == k)
                return true;
            int next = id == 1 ? 2 : 1;
            if (!RegisterHotKey(handle, next, m | 0x4000, k))
                return false;
            if (id != 0)
                UnregisterHotKey(handle, id);
            id = next;
            modifiers = m;
            key = k;
            return true;
        }

        IntPtr WindowProc(IntPtr hwnd, int msg, IntPtr wp, IntPtr lp, ref bool handled)
        {
            if (msg == 0x312 && wp.ToInt32() == PassHotkey && passRegistered)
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

        void Keys(object sender, KeyEventArgs e)
        {
            if (passing)
            {
                if (e.Key == Key.Escape) Show();
                e.Handled = true;
                return;
            }
            Key k = e.Key == Key.System ? e.SystemKey : e.Key;
            int m = (int)Keyboard.Modifiers;
            if (Get<ComboBox>("themes").IsDropDownOpen || Get<ComboBox>("fontPicker").IsDropDownOpen)
                return;
            if (capture)
            {
                e.Handled = true;
                if (k != Key.Escape)
                {
                    if ((m & 3) == 0 || !((k >= Key.A && k <= Key.Z) || (k >= Key.F1 && k <= Key.F12) || (k >= Key.D0 && k <= Key.D9) || k == Key.Space))
                        return;
                    if (!RegisterShortcut(m, KeyInterop.VirtualKeyFromKey(k)))
                        Error("快捷键已被占用，请换一个组合。");
                    else RegisterPassKey();
                }

                capture = false;
                UpdateHotkeyLabel();
                SaveSettings();
                return;
            }

            if (m == 2 && k == Key.Tab)
            {
                var f = cycle ?? (cycle = ListNotes());
                if (f.Length > 0)
                    LoadNote(f[(Array.IndexOf(f, current) + 1) % f.Length]);
            }
            else if (m == 2 && k == Key.B)
                SetDrawerOpen(!open);
            else if (m == 2 && k == Key.N)
                NewNote();
            else if (m == 2 && k == Key.S)
                Save();
            else if (m == 2 && k == Key.F)
                SetDrawerOpen(true);
            else if (k == Key.Escape)
            {
                if (renameRow != null)
                {
                    CancelRename();
                    search.Focus();
                }
                else if (open || Get<UIElement>("prefs").IsVisible)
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
