using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        // Keep the first three IDs compatible with existing settings.
        static readonly string[] Titles =
        {
            "晴空白",
            "石墨黑",
            "跟随系统",
            "薄荷绿",
            "樱花粉",
            "暖羊皮",
            "深海蓝",
            "暮光紫",
            "松林夜"
        };
        // Paper, text, drawer, divider, secondary text, accent, selection, text on accent, overlay.
        static readonly string[] Palettes =
        {
            "FFFFFF 192333 F4F7FC DBE4F0 586880 095FCF E1EDFF FFFFFF 250F2346",
            "202329 ECF1FA 292D35 404854 B0BDCF 91BCFF 303F59 10213A 66060910",
            null,
            "F5FCF9 14362F E5F5EF C3E2D5 456A60 00745B C8EDDF FFFFFF 2C123B32",
            "FFF9FB 442538 FBEAF1 EBCFDB 80566A AC3266 FAD3E4 FFFFFF 2943182D",
            "FFF8E8 402E1B F7EBD3 E6D4B6 786044 965212 F5DFB4 FFFFFF 304F341A",
            "101E32 E4F4FF 162942 284863 9EBFD9 62D5FF 1C415D 07283B 77030C1B",
            "241D34 F6EFFF 312642 4D4064 C6B4DC CDA6FF 493462 2B123C 70130922",
            "132721 E6F6EB 1A342B 305444 A7C7B9 76E0AA 234D3D 0B3021 7207130E"
        };
        static SolidColorBrush Paint(string hex)
        {
            return new SolidColorBrush((Color)ColorConverter.ConvertFromString("#" + hex));
        }

        static string[] Palette(int index)
        {
            if (index == 2)
                index = Convert.ToInt32(Microsoft.Win32.Registry.GetValue(@"HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize", "AppsUseLightTheme", 1)) == 0 ? 1 : 0;
            return Palettes[index].Split(' ');
        }

        void BuildThemes()
        {
            var picker = Get<ComboBox>("themes");
            picker.ItemsSource = Titles;
            picker.SelectionChanged += delegate
            {
                if (picker.SelectedIndex >= 0 && picker.SelectedIndex != theme)
                {
                    ApplyTheme(picker.SelectedIndex);
                    SaveSettings();
                }
            };
        }

        void ApplyTheme(int value)
        {
            theme = value >= 0 && value < Titles.Length ? value : 0;
            var colors = Palette(theme);
            int i = 0;
            foreach (string k in "Paper Ink Soft Rule Muted Accent Tint OnAccent Scrim".Split(' '))
                window.Resources[k] = Paint(colors[i++]);
            Get<ComboBox>("themes").SelectedIndex = theme;
            SetBackground();
            QueueLineNumbers();
        }

        void SetBackground()
        {
            var color = ((SolidColorBrush)window.Resources["Paper"]).Color;
            // Alpha zero passes mouse input through a layered window, including editor clicks.
            color.A = (byte)Math.Max(1, Math.Round(255 * BackgroundPercent / 100));
            Get<Border>("surface").Background = new SolidColorBrush(color);
        }

        void ApplySettings()
        {
            window.Topmost = CheckByName("top").IsChecked == true;
            ButtonByName("pin").SetResourceReference(Control.ForegroundProperty, window.Topmost ? "Accent" : "Ink");
            Get<System.Windows.Shapes.Path>("pinHead").SetResourceReference(System.Windows.Shapes.Shape.FillProperty, window.Topmost ? "Accent" : "EmptyFill");
            ButtonByName("pin").ToolTip = window.Topmost ? "已置顶，点击取消" : "点击置顶";
            System.Windows.Automation.AutomationProperties.SetName(ButtonByName("pin"), window.Topmost ? "取消窗口置顶" : "窗口置顶");
            lines.Visibility = CheckByName("numbers").IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
            bool wrap = CheckByName("wrap").IsChecked == true;
            editor.TextWrapping = wrap ? TextWrapping.Wrap : TextWrapping.NoWrap;
            editor.HorizontalScrollBarVisibility = wrap ? ScrollBarVisibility.Disabled : ScrollBarVisibility.Auto;
            editor.FontSize = SliderByName("font").Value;
            LabelByName("fontPreview").FontSize = editor.FontSize;
            SetBackground();
            LabelByName("size").Text = LabelByName("pixels").Text = editor.FontSize + " px";
            LabelByName("alpha").Text = LabelByName("percent").Text = SliderByName("opacity").Value + "%";
            var passSlider = SliderByName("passOpacity");
            passSlider.IsEnabled = CheckByName("overrideOpacity").IsChecked == true;
            passSlider.Opacity = passSlider.IsEnabled ? 1 : 0.35;
            LabelByName("passPercent").Text = passSlider.IsEnabled ? passSlider.Value + "%" : "不变";
            if (dirty && CheckByName("auto").IsChecked == true)
                timer.Start();
            else
                timer.Stop();
            QueueLineNumbers();
            SaveSettings();
        }
    }
}
