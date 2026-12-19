using System;
using System.Linq;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Threading;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        [DllImport("user32.dll")]
        static extern IntPtr WindowFromPoint(System.Drawing.Point point);

        void PassFrame()
        {
            Settle();
            var frame = new DispatcherFrame();
            var delay = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(95) };
            delay.Tick += delegate { delay.Stop(); frame.Continue = false; };
            delay.Start();
            Dispatcher.PushFrame(frame);
        }

        void TestNativePassThrough()
        {
            var lower = new Window
            {
                Left = 10, Top = 10, Width = 160, Height = 140,
                ShowActivated = false, ShowInTaskbar = false, Topmost = true,
                WindowStyle = WindowStyle.None, Background = Brushes.DarkSlateBlue
            };
            double x = window.Left, y = window.Top;
            try
            {
                window.Topmost = false;
                lower.Show();
                window.Left = 10;
                window.Top = 10;
                window.Topmost = true;
                PassFrame();
                var origin = window.PointToScreen(new Point(90, 90));
                var point = new System.Drawing.Point((int)origin.X, (int)origin.Y);
                if (WindowFromPoint(point) != handle) throw new Exception("initial hit");
                ChangePassMode(true);
                PassFrame();
                if (WindowFromPoint(point) != new WindowInteropHelper(lower).Handle)
                    throw new Exception("lower window not receiving hit");
                ChangePassMode(false);
                PassFrame();
                if (WindowFromPoint(point) != handle) throw new Exception("restored hit");
            }
            finally
            {
                window.Left = x;
                window.Top = y;
                lower.Close();
            }
        }

        void TestPassThrough()
        {
            RegisterPassKey();
            int showId = id;
            BeginShortcut("passHot");
            FinishShortcut(7, 132);
            if (passId == 0 || passKey != 132 || passModifiers != 7 || id != showId ||
                !System.IO.File.ReadAllLines(config).Contains(":passKey=7,132"))
                throw new Exception("Pass shortcut assignment");
            int previous = passId;
            if (RegisterShortcut(modifiers, key, true) || previous != passId || passKey != 132)
                throw new Exception("Shortcut conflict lost original binding");
            BeginShortcut("passHot");
            FinishShortcut(7, 133);
            if (passId == previous || id != showId || passKey != 133)
                throw new Exception("Independent hotkey replacement");
            passKey = 80;
            passModifiers = 3;
            ReadSettings();
            if (passModifiers != 7 || passKey != 133 ||
                !ButtonByName("pass").ToolTip.ToString().Contains(ShortcutLabel(7, 133)))
                throw new Exception("Saved pass shortcut");
            if (Environment.GetEnvironmentVariable("QUICKNOTE_TEST_DESKTOP") == "1")
                TestNativePassThrough();
            CheckByName("top").IsChecked = false;
            SliderByName("opacity").Value = 83;
            ApplySettings();
            int flags = GetWindowLong(handle, ExtendedStyle);
            ButtonByName("pass").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Settle();
            if (!passing || !window.Topmost || !editor.IsReadOnly ||
                (GetWindowLong(handle, ExtendedStyle) & PassFlags) != PassFlags ||
                BackgroundPercent != 30 || SliderByName("opacity").Value != 83)
                throw new Exception("pass mode activation");
            if (!LabelByName("passHint").Text.Contains(ShortcutLabel(passModifiers, passKey)))
                throw new Exception("Stale pass shortcut hint");
            Snapshot("pass.png");
            bool handled = false;
            WindowProc(handle, 0x312, new IntPtr(id), IntPtr.Zero, ref handled);
            Settle();
            if (!handled || passing || editor.IsReadOnly || !window.IsVisible || window.Topmost ||
                BackgroundPercent != 83 || (GetWindowLong(handle, ExtendedStyle) & PassFlags) != (flags & PassFlags))
                throw new Exception("pass mode restore");
            SliderByName("opacity").Value = 15;
            var useOverride = CheckByName("overrideOpacity");
            var slider = SliderByName("passOpacity");
            slider.Value = 64;
            TogglePassMode();
            if (BackgroundPercent != 64 || LabelByName("alpha").Text != "64%")
                throw new Exception("custom pass opacity");
            ChangePassMode(false);
            if (BackgroundPercent != 15) throw new Exception("normal opacity changed");
            useOverride.IsChecked = false;
            ApplySettings();
            if (slider.IsEnabled || !System.IO.File.ReadAllLines(config).Contains(":overrideOpacity=False") ||
                !System.IO.File.ReadAllLines(config).Contains(":passOpacity=64"))
                throw new Exception("pass opacity preference");
            TogglePassMode();
            if (BackgroundPercent != 15) throw new Exception("low opacity");
            if (passId != 0)
                WindowProc(handle, 0x312, new IntPtr(passId), IntPtr.Zero, ref handled);
            else TogglePassMode();
            if (passing) throw new Exception("toggle pass");
            useOverride.IsChecked = true;
            slider.Value = 30;
            CheckByName("top").IsChecked = true;
            SliderByName("opacity").Value = 100;
            ApplySettings();
        }
    }
}
