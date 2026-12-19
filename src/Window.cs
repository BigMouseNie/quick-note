using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Threading;
using Forms = System.Windows.Forms;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        Window window;
        TextBox editor, search;
        ListBox list;
        Canvas lines;
        IntPtr handle;
        int modifiers = 3, key = 78, id = 0, theme;
        string root, current = "", original = "", config;
        bool open, loading, dirty, capture, exit, isTest;
        Forms.NotifyIcon tray;
        DispatcherTimer timer = new DispatcherTimer
        {
            Interval = TimeSpan.FromMilliseconds(450)
        };
        UTF8Encoding utf = new UTF8Encoding(false, true);
        T Get<T>(string n)
        {
            return (T)window.FindName(n);
        }

        Button ButtonByName(string n)
        {
            return Get<Button>(n);
        }

        CheckBox CheckByName(string n)
        {
            return Get<CheckBox>(n);
        }

        Slider SliderByName(string n)
        {
            return Get<Slider>(n);
        }

        TextBlock LabelByName(string n)
        {
            return Get<TextBlock>(n);
        }

        void Click(string n, Action a)
        {
            ButtonByName(n).Click += delegate
            {
                a();
            };
        }

        void Error(string msg)
        {
            if (isTest)
                throw new Exception(msg);
            MessageBox.Show(window, msg, "QuickNote", MessageBoxButton.OK, MessageBoxImage.Warning);
        }

        void Status(string msg)
        {
            LabelByName("status").Text = msg;
            LabelByName("status").ToolTip = msg;
            UpdateMiniAlert();
        }

        void Show()
        {
            if (!ChangePassMode(false)) return;
            window.Show();
            window.WindowState = WindowState.Normal;
            SetForegroundWindow(handle);
            window.Activate();
            SetDrawerOpen(false);
        }

        void Hide()
        {
            if (ChangePassMode(false) && Save())
            {
                SetDrawerOpen(false);
                window.Hide();
            }
        }

        void SetSettingsVisible(bool show)
        {
            var settingsVisibility = show ? Visibility.Visible : Visibility.Collapsed;
            var editorVisibility = show ? Visibility.Collapsed : Visibility.Visible;
            foreach (string control in new[] { "back", "settingsTitle", "settingsLayout", "settingsFooter" })
                Get<UIElement>(control).Visibility = settingsVisibility;
            foreach (string control in new[] { "menu", "title", "settings", "editorFooter", "pass" })
                Get<UIElement>(control).Visibility = editorVisibility;
            Get<UIElement>("body").Visibility = show ? Visibility.Hidden : Visibility.Visible;
            if (minimal) Get<UIElement>("editorFooter").Visibility = Visibility.Collapsed;
        }

        void ToggleSettings()
        {
            bool vis = Get<UIElement>("prefs").IsVisible;
            SetDrawerOpen(false);
            UpdateHotkeyLabel();
            if (!vis)
            {
                SetSettingsVisible(true);
                Get<ScrollViewer>("prefs").ScrollToHome();
                ButtonByName("back").Focus();
            }
        }

        static readonly string[] Categories = { "Look", "Edit", "Window" };

        void BindCategories()
        {
            foreach (var category in Categories)
            {
                Get<RadioButton>("nav" + category).Checked += delegate
                {
                    if (capture)
                    {
                        capture = false;
                        UpdateHotkeyLabel();
                    }
                    foreach (var page in Categories)
                        Get<UIElement>("page" + page).Visibility = page == category
                            ? Visibility.Visible : Visibility.Collapsed;
                    Get<ScrollViewer>("prefs").ScrollToHome();
                };
            }
        }

        void FitNarrowWindow()
        {
            double width = window.ActualWidth;
            bool tabs = width < 540;
            bool shortWindow = window.ActualHeight < 200;
            var rail = Get<Border>("navRail");
            DockPanel.SetDock(rail, tabs ? Dock.Top : Dock.Left);
            rail.Width = tabs ? double.NaN : 128;
            rail.BorderThickness = tabs ? new Thickness(0, 0, 0, 1) : new Thickness(0, 0, 1, 0);
            rail.Padding = tabs ? new Thickness(0) : new Thickness(7, 12, 7, 0);
            Get<System.Windows.Controls.Primitives.UniformGrid>("categories").Columns = tabs ? 3 : 1;
            bool narrow = width < 425;
            Get<ScrollViewer>("prefs").Padding = narrow ? new Thickness(7, 6, 7, 10) : new Thickness(20, 16, 20, 16);
            if (shortWindow)
                Get<ScrollViewer>("prefs").Padding = new Thickness(7, 0, 7, 0);
            foreach (var category in Categories)
                Get<RadioButton>("nav" + category).Padding = new Thickness(6, shortWindow ? 2 : 7, 6, shortWindow ? 2 : 7);
            LabelByName("fontLabel").Width = narrow ? 62 : 84;
            LabelByName("keyLabel").Width = narrow ? 80 : 122;
            ButtonByName("hot").MinWidth = narrow ? 0 : 180;
            ButtonByName("hot").Padding = new Thickness(narrow ? 2 : 9, 4, narrow ? 2 : 9, 4);
            ButtonByName("hot").FontSize = narrow ? 12 : 14;
            ButtonByName("importFont").Content = width < 340 ? "导入" : "导入字体";
            Get<ComboBox>("fontPicker").Width = narrow ? Math.Min(180, width - (width < 340 ? 171 : 200)) : 180;
            Get<ComboBox>("themes").Width = narrow ? Math.Min(180, width - 164) : 180;

            Get<Border>("drawer").Padding = shortWindow ? new Thickness(6, 1, 6, 1) : new Thickness(10);
            DockPanel.SetDock(Get<DockPanel>("drawerTitle"), shortWindow ? Dock.Right : Dock.Top);
            LabelByName("hint").Visibility = shortWindow ? Visibility.Collapsed : Visibility.Visible;
            Get<Grid>("searchBar").Margin = new Thickness(0, 0, 0, shortWindow ? 2 : 9);
            Get<DockPanel>("drawerTitle").Margin = new Thickness(3, 0, 0, shortWindow ? 2 : 9);
            search.Padding = shortWindow ? new Thickness(30, 2, 6, 2) : new Thickness(30, 6, 6, 6);
        }

        void BindControls()
        {
            Click("pass", TogglePassMode);
            Click("menu", () => SetDrawerOpen(!open));
            Click("hide", Hide);
            Click("add", NewNote);
            Click("pin", () =>
            {
                CheckByName("top").IsChecked = !window.Topmost;
                ApplySettings();
            });
            Click("settings", ToggleSettings);
            Click("back", ToggleSettings);
            Click("dir", () => System.Diagnostics.Process.Start("explorer.exe", "\"" + root + "\""));
            Click("quit", () =>
            {
                exit = true;
                window.Close();
            });
            Click("hot", () =>
            {
                capture = true;
                ButtonByName("hot").Content = "按新组合键 · Esc 取消";
            });
            BuildThemes();
            BindFonts();
            foreach (string n in new[]
            {
                "top",
                "auto",
                "numbers",
                "overrideOpacity",
                "wrap"
            }

            )
                CheckByName(n).Click += delegate
                {
                    ApplySettings();
                };
            foreach (string n in new[]
            {
                "opacity",
                "passOpacity",
                "font"
            }

            )
                SliderByName(n).ValueChanged += delegate
                {
                    ApplySettings();
                };
            Get<UIElement>("shade").MouseLeftButtonDown += delegate
            {
                SetDrawerOpen(false);
            };
            Get<UIElement>("header").MouseLeftButtonDown += delegate
            {
                window.DragMove();
            };
            search.TextChanged += delegate
            {
                RefreshNotes();
            };
            BindNoteActions();
            window.SizeChanged += delegate
            {
                UpdatePosition();
                FitNarrowWindow();
                LayoutDrawer(false);
            };
            window.PreviewKeyUp += (s, e) =>
            {
                if (e.Key == Key.LeftCtrl || e.Key == Key.RightCtrl)
                    cycle = null;
            };
            window.Deactivated += delegate
            {
                cycle = null;
            };
            window.PreviewKeyDown += Keys;
            window.IsVisibleChanged += delegate
            {
                QueueLineNumbers();
            };
        }

        void InitializeWindow()
        {
            handle = new WindowInteropHelper(window).Handle;
            HwndSource.FromHwnd(handle).AddHook(WindowProc);
            editor = Get<TextBox>("editor");
            search = Get<TextBox>("search");
            list = Get<ListBox>("list");
            lines = Get<Canvas>("lines");
            Directory.CreateDirectory(root);
            config = PathOf("QuickNote.ini");
            LabelByName("location").Text = root;
            LabelByName("location").ToolTip = root;
            string last = ReadSettings();
            BindCategories();
            BindControls();
            // Loaded runs after the initial SizeChanged event. Seed the same layout before first use.
            FitNarrowWindow();
            BindMinimalMode();
            BindEditor();
            if (!isTest)
                EnableTray();
            window.Closing += (s, e) =>
            {
                if (!ChangePassMode(false) || !Save())
                {
                    e.Cancel = true;
                    exit = false;
                }
                else if (!exit)
                {
                    e.Cancel = true;
                    window.Hide();
                }
            };
            window.Closed += delegate
            {
                DisposeTray();
                if (passRegistered) UnregisterHotKey(handle, PassHotkey);
                if (id != 0)
                    UnregisterHotKey(handle, id);
            };
            ApplyTheme(theme);
            var files = ListNotes();
            if (files.Length == 0)
                NewNote();
            else
                LoadNote(files.Contains(last) ? last : files[0]);
            if (current == "")
                editor.IsReadOnly = true;
            ApplySettings();
            editor.Focus();
        }
    }
}
