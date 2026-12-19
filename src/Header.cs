using System;
using System.Collections.Generic;
using System.Linq;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        const string DefaultHeader = "menu|pass,pin,settings,minimize,maximize,hide";
        static readonly Dictionary<string, string> HeaderNames = new Dictionary<string, string>
        {
            { "menu", "笔记管理" }, { "pass", "鼠标穿透" }, { "pin", "置顶" },
            { "settings", "设置" }, { "minimize", "最小化" }, { "maximize", "最大化" }, { "hide", "关闭" }
        };
        static readonly string[] HeaderPanels = { "leftActions", "rightActions" };
        List<string>[] headerGroups = ParseHeader(DefaultHeader);
        WindowState lastState = WindowState.Normal;

        string HeaderLayout
        {
            get { return string.Join(",", headerGroups[0]) + "|" + string.Join(",", headerGroups[1]); }
        }

        static List<string>[] ParseHeader(string layout)
        {
            var groups = layout.Split('|').Select(part =>
                part.Split(new[] { ',' }, StringSplitOptions.RemoveEmptyEntries).ToList()).ToArray();
            var visible = groups.SelectMany(g => g).ToList();
            if (groups.Length != 2 || visible.Distinct().Count() != visible.Count ||
                visible.Any(n => !HeaderNames.ContainsKey(n))) return null;
            return new[] { groups[0], groups[1], HeaderNames.Keys.Except(visible).ToList() };
        }

        void ReadHeader(string layout)
        {
            headerGroups = ParseHeader(layout) ?? ParseHeader(DefaultHeader);
        }

        void RestoreIfMinimized()
        {
            if (window.WindowState == WindowState.Minimized) window.WindowState = lastState;
        }

        void OpenTraySettings()
        {
            if (SettingsOpen) { settingsWindow.Activate(); return; }
            if (!window.IsEnabled || !ChangePassMode(false)) return;
            Show();
            ToggleSettings();
        }

        void BindHeader()
        {
            Click("minimize", () => window.WindowState = WindowState.Minimized);
            Click("maximize", () => window.WindowState = window.WindowState == WindowState.Maximized
                ? WindowState.Normal : WindowState.Maximized);
            window.StateChanged += delegate
            {
                if (window.WindowState == WindowState.Minimized) return;
                lastState = window.WindowState;
                bool full = lastState == WindowState.Maximized;
                var button = ButtonByName("maximize");
                button.Content = full ? "\uE923" : "\uE922";
                button.ToolTip = full ? "还原" : "最大化";
                AutomationProperties.SetName(button, (string)button.ToolTip);
            };
            Click("resetHeader", () => { ReadHeader(DefaultHeader); ApplyHeader(true); });
            BindLayoutDrag();
            ApplyHeader(false);
        }

        void SizeHeaderButtons()
        {
            int count = headerGroups[0].Count + headerGroups[1].Count;
            double width = Math.Min(34, Math.Max(24, Math.Floor((window.ActualWidth - 88) / Math.Max(1, count))));
            foreach (string name in HeaderNames.Keys) ButtonByName(name).Width = width;
        }

        void UpdateHeaderButtons()
        {
            foreach (string name in HeaderNames.Keys)
            {
                bool show = !headerGroups[2].Contains(name) && (!passing || name == "pass");
                ButtonByName(name).Visibility = show ? Visibility.Visible : Visibility.Collapsed;
            }
        }

        void ApplyHeader(bool save)
        {
            CancelLayoutDrag();
            foreach (string panel in HeaderPanels) Get<StackPanel>(panel).Children.Clear();
            for (int side = 0; side < headerGroups.Length; side++)
            {
                var group = headerGroups[side];
                var slots = Get<StackPanel>("slots" + side);
                slots.Children.Clear();
                Get<TextBlock>("empty" + side).Visibility = group.Count == 0 ? Visibility.Visible : Visibility.Collapsed;
                var preview = side == 2 ? null : Get<StackPanel>(side == 0 ? "previewLeft" : "previewRight");
                if (preview != null) preview.Children.Clear();
                foreach (string name in group)
                {
                    // Keep hidden controls in the visual tree so theme resources still resolve.
                    Get<StackPanel>(HeaderPanels[side == 2 ? 0 : side]).Children.Add(ButtonByName(name));
                    if (preview != null) preview.Children.Add(LayoutTile(name, true));
                    slots.Children.Add(LayoutTile(name));
                }
            }
            SizeHeaderButtons();
            UpdateHeaderButtons();
            if (save) SaveSettings();
        }

        FrameworkElement HeaderIcon(string name)
        {
            if (name == "menu" || name == "pass" || name == "pin")
            {
                var icon = new System.Windows.Shapes.Path
                {
                    Data = Geometry.Parse(name == "menu" ? "M1,2 H15 V14 H1 Z M6,2 V14" :
                        name == "pass" ? "M2,1 L15,7 L9,8.5 L7,15 Z M10,10 L15,15" :
                        "M4,1 H12 L11,2 V7 L13.5,9.5 V10 H2.5 V9.5 L5,7 V2 Z M8,10 V15.5"),
                    Width = 14, Height = 14, Margin = new Thickness(4,0,4,0),
                    Stretch = Stretch.Uniform, StrokeThickness = 1.2, StrokeLineJoin = PenLineJoin.Round,
                    VerticalAlignment = VerticalAlignment.Center, ToolTip = HeaderNames[name]
                };
                icon.SetResourceReference(System.Windows.Shapes.Shape.StrokeProperty, "Ink");
                if (name == "pin")
                {
                    icon.RenderTransformOrigin = new Point(0.5, 0.5);
                    icon.RenderTransform = new RotateTransform(40);
                }
                return icon;
            }
            string glyph = name == "maximize" ? "\uE922" : (string)ButtonByName(name).Content;
            return new TextBlock { Text = glyph, FontFamily = new FontFamily("Segoe MDL2 Assets"),
                Width = 22, FontSize = 13, TextAlignment = TextAlignment.Center,
                VerticalAlignment = VerticalAlignment.Center, ToolTip = HeaderNames[name] };
        }
    }
}
