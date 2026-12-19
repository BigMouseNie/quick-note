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
            Click("enterMinimal", ToggleMinimal);
            Get<Border>("miniGrip").MouseLeftButtonDown += delegate
            {
                if (minimal && !passing) window.DragMove();
            };
            miniMenu = new Forms.ToolStripMenuItem("极简模式");
            miniMenu.Click += delegate { ToggleMinimal(); };
            window.PreviewMouseLeftButtonDown += (s, e) =>
            {
                if (!minimal || passing || open || Keyboard.Modifiers != ModifierKeys.Alt) return;
                e.Handled = true;
                window.DragMove();
            };
        }

        void UpdateMiniAlert()
        {
            string message = LabelByName("status").Text;
            if (message.StartsWith("✓") || (message == "待保存" && CheckByName("auto").IsChecked == true))
                message = "";
            bool visible = minimal && !string.IsNullOrEmpty(message);
            Get<RowDefinition>("footerRow").Height = new GridLength(!minimal ? 24 : visible ? 21 : 0);
            Get<Border>("miniAlert").Visibility = visible ? Visibility.Visible : Visibility.Collapsed;
            LabelByName("miniMessage").Text = message;
        }

        void ToggleMinimal()
        {
            if (!window.IsEnabled) return;
            if (!window.IsVisible || window.WindowState == WindowState.Minimized) Show();
            if (!passing) SetDrawerOpen(false);
            minimal = !minimal;
            Get<RowDefinition>("titleRow").Height = new GridLength(minimal ? 16 : 34);
            Get<Border>("miniGrip").Visibility = minimal ? Visibility.Visible : Visibility.Collapsed;
            var chrome = minimal ? Visibility.Collapsed : Visibility.Visible;
            Get<Border>("normalHeader").Visibility = chrome;
            Get<Border>("editorFooter").Visibility = chrome;
            miniMenu.Checked = minimal;
            UpdateMiniAlert();
            LayoutDrawer(false);
            QueueLineNumbers();
            if (!passing) editor.Focus();
        }
    }
}
