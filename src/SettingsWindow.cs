using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Markup;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        Window settingsWindow;
        bool SettingsOpen { get { return settingsWindow != null && settingsWindow.IsVisible; } }

        void CreateSettingsWindow()
        {
            // Both windows use the same live theme brushes and control templates.
            Application.Current.Resources.MergedDictionaries.Add(window.Resources);
            using (var stream = typeof(QuickNote).Assembly.GetManifestResourceStream("Settings.xaml"))
                settingsWindow = (Window)XamlReader.Load(stream);
            settingsWindow.Owner = window;
            settingsWindow.PreviewKeyDown += Keys;
            settingsWindow.Closing += (s, e) =>
            {
                if (exit) return;
                e.Cancel = true;
                CloseSettings();
            };
            Get<DockPanel>("settingsHeader").MouseLeftButtonDown += (s,e) =>
            {
                if (e.LeftButton == MouseButtonState.Pressed) settingsWindow.DragMove();
            };
            settingsWindow.ContentRendered += delegate { ButtonByName("back").Focus(); };
            if (isTest)
            {
                settingsWindow.ShowActivated = false;
                settingsWindow.Left = -10000;
            }
        }

        static Point SettingsPosition(Rect owner, Size size, Rect work)
        {
            double x = owner.Left + (owner.Width - size.Width) / 2;
            double y = owner.Top + (owner.Height - size.Height) / 2;
            return new Point(Math.Max(work.Left, Math.Min(x, work.Right - size.Width)),
                Math.Max(work.Top, Math.Min(y, work.Bottom - size.Height)));
        }

        void PositionSettings()
        {
            // Use the current on-screen bounds even when the owner is maximized.
            var transform = PresentationSource.FromVisual(window).CompositionTarget.TransformFromDevice;
            var origin = transform.Transform(window.PointToScreen(new Point()));
            var screen = System.Windows.Forms.Screen.FromHandle(handle).WorkingArea;
            var work = new Rect(transform.Transform(new Point(screen.Left, screen.Top)),
                transform.Transform(new Point(screen.Right, screen.Bottom)));
            var position = SettingsPosition(new Rect(origin, window.RenderSize),
                new Size(settingsWindow.Width, settingsWindow.Height), work);
            settingsWindow.Left = position.X;
            settingsWindow.Top = position.Y;
        }

        void ToggleSettings()
        {
            if (SettingsOpen) { CloseSettings(); return; }
            SetDrawerOpen(false);
            UpdateHotkeyLabel();
            Get<ScrollViewer>("prefs").ScrollToHome();
            ButtonByName("enterMinimal").Content = minimal ? "返回极简模式" : "进入极简模式";
            settingsWindow.Topmost = window.Topmost;
            if (isTest) settingsWindow.Show();
            else
            {
                PositionSettings();
                settingsWindow.ShowDialog();
            }
        }

        void CloseSettings()
        {
            CancelLayoutDrag();
            capture = null;
            settingsWindow.Hide();
            editor.Focus();
            QueueLineNumbers();
        }

        void Quit()
        {
            if (SettingsOpen) CloseSettings();
            exit = true;
            window.Close();
        }
    }
}
