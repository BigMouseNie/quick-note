using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using Forms = System.Windows.Forms;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        bool minimal;
        Forms.ToolStripMenuItem miniMenu;

        void BindMinimalMode()
        {
            Click("enterMinimal", () => { CloseSettings(); if (!minimal) ToggleMinimal(); });
            Get<Border>("miniGrip").MouseLeftButtonDown += delegate
            {
                if (minimal && !passing) window.DragMove();
            };
            miniMenu = new Forms.ToolStripMenuItem("极简模式");
            miniMenu.Click += delegate { ToggleMinimal(); };
            window.PreviewMouseLeftButtonDown += (s, e) =>
            {
                if (!minimal || passing || open || SettingsOpen || Keyboard.Modifiers != ModifierKeys.Alt) return;
                e.Handled = true;
                window.DragMove();
            };
        }

        void UpdateMiniAlert()
        {
            string message = LabelByName("status").Text;
            if (message.StartsWith("✓") || (message == "待保存" && CheckByName("auto").IsChecked == true))
                message = "";
            bool compact = minimal;
            bool visible = compact && !string.IsNullOrEmpty(message);
            Get<RowDefinition>("footerRow").Height = new GridLength(!compact ? 24 : visible ? 21 : 0);
            Get<Border>("miniAlert").Visibility = visible ? Visibility.Visible : Visibility.Collapsed;
            LabelByName("miniMessage").Text = message;
        }

        void UpdateChrome()
        {
            bool compact = minimal;
            Get<RowDefinition>("titleRow").Height = new GridLength(compact ? 16 : 34);
            Get<Border>("miniGrip").Visibility = compact ? Visibility.Visible : Visibility.Collapsed;
            Get<Border>("normalHeader").Visibility = compact ? Visibility.Collapsed : Visibility.Visible;
            Get<Border>("editorFooter").Visibility = !minimal ? Visibility.Visible : Visibility.Collapsed;
            ButtonByName("enterMinimal").Content = minimal ? "返回极简模式" : "进入极简模式";
            UpdateMiniAlert();
        }

        void ToggleMinimal()
        {
            if (SettingsOpen || !window.IsEnabled) return;
            if (!window.IsVisible || window.WindowState == WindowState.Minimized) Show();
            if (!passing) SetDrawerOpen(false);
            minimal = !minimal;
            miniMenu.Checked = minimal;
            UpdateChrome();
            SaveSettings();
            LayoutDrawer(false);
            QueueLineNumbers();
            if (!passing) editor.Focus();
        }
    }
}
