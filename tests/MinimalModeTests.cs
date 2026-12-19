using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Animation;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        Rect WindowBounds()
        {
            return new Rect(window.Left, window.Top, window.ActualWidth, window.ActualHeight);
        }

        void TestMinimalMode()
        {
            ApplyTheme(0);
            var bounds = WindowBounds();
            string originalText = editor.Text;
            editor.CaretIndex = 3;
            ToggleSettings();
            Settle();
            Get<RadioButton>("navWindow").IsChecked = true;
            Settle();
            if (!ButtonByName("enterMinimal").IsVisible) throw new Exception("settings entry");
            ButtonByName("enterMinimal").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Settle();
            if (!minimal || !miniMenu.Checked || !lines.IsVisible || Get<Border>("normalHeader").IsVisible ||
                Get<Border>("editorFooter").IsVisible || Get<Border>("miniAlert").IsVisible ||
                editor.IsReadOnly || WindowBounds() != bounds || window.FindName("miniBar") != null)
                throw new Exception("mini layout");
            bool handled = false;
            WindowProc(handle, 0x312, new IntPtr(4), IntPtr.Zero, ref handled);
            if (handled || !minimal) throw new Exception("old hotkey still active");
            window.Width = 360;
            window.Height = 200;
            Settle();
            if (!Get<Border>("miniGrip").IsVisible || Get<Border>("miniGrip").ActualHeight < 14 ||
                Get<Grid>("body").TranslatePoint(new Point(), window).Y < 20) throw new Exception("mini grip");
            Snapshot("mini.png");
            CheckByName("numbers").IsChecked = CheckByName("wrap").IsChecked = false;
            ApplySettings();
            Settle();
            if (lines.IsVisible || editor.TextWrapping != TextWrapping.NoWrap) throw new Exception("mini editor settings");
            miniMenu.PerformClick();
            if (lines.IsVisible || editor.TextWrapping != TextWrapping.NoWrap) throw new Exception("shared settings");
            CheckByName("numbers").IsChecked = CheckByName("wrap").IsChecked = true;
            ApplySettings();
            miniMenu.PerformClick();
            Settle();
            if (!lines.IsVisible || editor.TextWrapping != TextWrapping.Wrap) throw new Exception("restore mini settings");
            SetDrawerOpen(true);
            Settle();
            if (!open || !search.IsVisible || !minimal) throw new Exception("mini drawer");
            SetDrawerOpen(false);
            var slide = (TranslateTransform)Get<Border>("drawer").RenderTransform;
            slide.BeginAnimation(TranslateTransform.XProperty, null);
            slide.X = -232;
            CheckByName("auto").IsChecked = false;
            editor.AppendText("！");
            Settle();
            if (!Get<Border>("miniAlert").IsVisible || LabelByName("miniMessage").Text != "待保存")
                throw new Exception("mini dirty state");
            editor.Text = originalText;
            editor.CaretIndex = 3;
            CheckByName("auto").IsChecked = true;
            Save();
            ChangePassMode(true);
            Settle();
            if (Get<Border>("miniAlert").IsVisible || !editor.IsReadOnly)
                throw new Exception("mini pass mode");
            Snapshot("mini-pass.png");
            ChangePassMode(false);
            var resized = WindowBounds();
            miniMenu.PerformClick();
            Settle();
            if (minimal || miniMenu.Checked || !lines.IsVisible || !Get<Border>("editorFooter").IsVisible ||
                editor.Text != originalText || editor.CaretIndex != 3 || resized != WindowBounds())
                throw new Exception("shared bounds");
            Snapshot("normal-small.png");
            window.Width = 260;
            window.Height = 140;
            Settle();
            var smallest = WindowBounds();
            miniMenu.PerformClick();
            Settle();
            if (!minimal || smallest != WindowBounds()) throw new Exception("tray entry");
            miniMenu.PerformClick();
            Settle();
            if (smallest != WindowBounds()) throw new Exception("tray return");
            Snapshot("normal-min.png");
            SetDrawerOpen(true);
            slide.BeginAnimation(TranslateTransform.XProperty, null);
            slide.X = 0;
            Settle();
            if (list.ActualHeight < 38) throw new Exception("compact note list");
            Snapshot("min-list.png");
            SetDrawerOpen(false);
            slide.BeginAnimation(TranslateTransform.XProperty, null);
            slide.X = -232;
            window.Width = bounds.Width;
            window.Height = bounds.Height;
            editor.CaretIndex = editor.Text.Length;
            Settle();
        }
    }
}
