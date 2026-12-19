using System;
using System.Linq;
using System.Windows;
using System.Windows.Controls;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        void PressLayoutTile(Button tile)
        {
            var down = new System.Windows.Input.MouseButtonEventArgs(System.Windows.Input.Mouse.PrimaryDevice,
                Environment.TickCount, System.Windows.Input.MouseButton.Left)
                { RoutedEvent = UIElement.PreviewMouseLeftButtonDownEvent };
            tile.RaiseEvent(down);
            if (dragTile != tile || !settingsWindow.IsMouseCaptured)
                throw new Exception("Settings mouse capture failed");
        }

        void DragHeader(string name, int side, double x)
        {
            Settle();
            int from = Array.FindIndex(headerGroups, g => g.Contains(name));
            var tile = Get<StackPanel>("slots" + from).Children.Cast<Button>().Single(b => (string)b.Tag == name);
            PressLayoutTile(tile);
            var layer = Get<Canvas>("dragLayer");
            dragOrigin = dragTile.TranslatePoint(new Point(10,10), layer);
            var point = Get<StackPanel>("slots" + side).TranslatePoint(new Point(x, 20), layer);
            UpdateLayoutDrag(point);
            window.UpdateLayout();
            if (!Get<Border>("dropMark").IsVisible) throw new Exception("Missing insertion marker " + name + point + " layer " + layer.RenderSize);
            FinishLayoutDrag(point);
        }

        [System.Runtime.InteropServices.DllImport("user32.dll")]
        static extern bool IsWindowEnabled(IntPtr hwnd);

        void TestSettingsModal()
        {
            bool locked = false;
            settingsWindow.Dispatcher.BeginInvoke(new Action(delegate
            {
                locked = SettingsOpen && !IsWindowEnabled(handle);
                CloseSettings();
            }), System.Windows.Threading.DispatcherPriority.ApplicationIdle);
            settingsWindow.ShowDialog();
            settingsWindow.Dispatcher.BeginInvoke(new Action(delegate
            {
                locked = locked && !IsWindowEnabled(handle);
                settingsWindow.Close();
            }), System.Windows.Threading.DispatcherPriority.ApplicationIdle);
            settingsWindow.ShowDialog();
            if (!locked || !IsWindowEnabled(handle)) throw new Exception("Settings owner lock");
        }

        void TestHeader()
        {
            var work = new Rect(-1920, 0, 1920, 1040);
            var size = new Size(510, 375);
            if (SettingsPosition(new Rect(-1200, 300, 650, 455), size, work) != new Point(-1130, 340) ||
                SettingsPosition(new Rect(-1920, 0, 260, 140), size, work) != new Point(-1920, 0) ||
                SettingsPosition(new Rect(-260, 900, 260, 140), size, work) != new Point(-510, 665))
                throw new Exception("Settings position " + size + " " + SettingsPosition(new Rect(-1200, 300, 650, 455), size, work));
            TestSettingsModal();
            double width = window.Width, height = window.Height;
            window.Width = 650;
            window.Height = 455;
            ToggleSettings();
            Get<RadioButton>("navLayout").IsChecked = true;
            Settle();
            Snapshot("header-layout.png");
            if (HeaderNames.Keys.Any(n => Window.GetWindow(ButtonByName(n)) == settingsWindow) || !ButtonByName("back").IsVisible)
                throw new Exception("Settings must only show the close button");
            PressLayoutTile((Button)Get<StackPanel>("previewLeft").Children[0]);
            dragOrigin = new Point();
            UpdateLayoutDrag(new Point(100, 100));
            FinishLayoutDrag(new Point(-10, -10));
            if (dragTile != null || HeaderLayout != DefaultHeader || Get<Canvas>("dragLayer").IsVisible)
                throw new Exception("Cancel outside header groups");
            var layer = Get<Canvas>("dragLayer");
            PressLayoutTile((Button)Get<StackPanel>("previewLeft").Children[0]);
            dragOrigin = new Point();
            var hidden = Get<Border>("zone2").TranslatePoint(new Point(30, 20), layer);
            UpdateLayoutDrag(hidden);
            FinishLayoutDrag(hidden);
            Settle();
            if (!headerGroups[2].Contains("menu") || settingsWindow.IsMouseCaptured)
                throw new Exception("Preview to hidden");
            PressLayoutTile((Button)Get<StackPanel>("slots2").Children[0]);
            dragOrigin = hidden;
            var left = Get<Border>("previewBar").TranslatePoint(new Point(15, 15), layer);
            UpdateLayoutDrag(left);
            FinishLayoutDrag(left);
            if (HeaderLayout != DefaultHeader) throw new Exception("Hidden to preview");
            DragHeader("settings", 2, 15);
            DragHeader("pin", 0, 100);
            DragHeader("pin", 0, 1);
            DragHeader("pin", 0, 120);
            DragHeader("pin", 0, 1);
            string expected = "pin,menu|pass,minimize,maximize,hide";
            if (HeaderLayout != expected) throw new Exception("Header order " + HeaderLayout);
            ReadHeader(DefaultHeader);
            ReadSettings();
            if (HeaderLayout != expected) throw new Exception("Header persistence");
            ToggleSettings();
            ChangePassMode(true);
            ChangePassMode(false);
            Settle();
            if (ButtonByName("settings").IsVisible || !ButtonByName("menu").IsVisible ||
                ButtonByName("pin").TranslatePoint(new Point(),window).X >= ButtonByName("menu").TranslatePoint(new Point(),window).X)
                throw new Exception("Header after pass");
            ToggleMinimal();
            OpenTraySettings();
            Settle();
            if (!ButtonByName("back").IsVisible || !Get<UIElement>("pageLayout").IsVisible)
                throw new Exception("Tray settings");
            ToggleSettings();
            Settle();
            if (!minimal || Get<Border>("normalHeader").IsVisible) throw new Exception("Return to minimal");
            ToggleMinimal();
            window.Width = 260;
            OpenTraySettings();
            Settle();
            Snapshot("header-small.png");
            foreach (string name in HeaderNames.Keys)
                if (!headerGroups[0].Contains(name)) DragHeader(name, 0, 195);
            Settle();
            Snapshot("header-full-left.png");
            ButtonByName("back").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Settle();
            Snapshot("header-left.png");
            if (LabelByName("title").ActualWidth < 48 || HeaderNames.Keys.Any(n => !ButtonByName(n).IsVisible))
                throw new Exception("Tight header");
            ReadHeader("|");
            ApplyHeader(true);
            OpenTraySettings();
            ButtonByName("resetHeader").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            ToggleSettings();
            if (HeaderLayout != DefaultHeader || !ButtonByName("settings").IsVisible) throw new Exception("Reset header");
            ButtonByName("maximize").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Settle();
            if (window.WindowState != WindowState.Maximized || (string)ButtonByName("maximize").ToolTip != "还原")
                throw new Exception("Maximize");
            ButtonByName("minimize").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Settle();
            if (window.WindowState != WindowState.Minimized) throw new Exception("Minimize");
            Show();
            Settle();
            if (window.WindowState != WindowState.Maximized) throw new Exception("Restore maximized");
            ButtonByName("maximize").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Settle();
            if (window.WindowState != WindowState.Normal) throw new Exception("Restore normal");
            window.Width = width;
            window.Height = height;
            Get<RadioButton>("navLook").IsChecked = true;
            Settle();
        }
    }
}
