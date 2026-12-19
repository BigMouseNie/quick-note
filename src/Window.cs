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
        bool open, loading, dirty, exit, isTest;
        Forms.NotifyIcon tray;
        DispatcherTimer timer = new DispatcherTimer
        {
            Interval = TimeSpan.FromMilliseconds(450)
        };
        UTF8Encoding utf = new UTF8Encoding(false, true);
        T Get<T>(string n)
        {
            return (T)(window.FindName(n) ?? settingsWindow.FindName(n));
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
            MessageBox.Show(SettingsOpen ? settingsWindow : window, msg, "QuickNote", MessageBoxButton.OK, MessageBoxImage.Warning);
        }

        void Status(string msg)
        {
            LabelByName("status").Text = msg;
            LabelByName("status").ToolTip = msg;
            UpdateMiniAlert();
        }

        void Show()
        {
            if (SettingsOpen) { settingsWindow.Activate(); return; }
            if (!ChangePassMode(false)) return;
            window.Show();
            RestoreIfMinimized();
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

        static readonly string[] Categories = { "Look", "Edit", "Window", "Keys", "Layout", "Startup" };

        void BindCategories()
        {
            foreach (var category in Categories)
            {
                Get<RadioButton>("nav" + category).Checked += delegate
                {
                    if (capture != null)
                    {
                        capture = null;
                        UpdateHotkeyLabel();
                    }
                    if (category == "Startup") RefreshStartup();
                    foreach (var page in Categories)
                        Get<UIElement>("page" + page).Visibility = page == category
                            ? Visibility.Visible : Visibility.Collapsed;
                    Get<ScrollViewer>("prefs").ScrollToHome();
                };
            }
        }

        void FitNarrowWindow()
        {
            bool shortWindow = window.ActualHeight < 200;
            SizeHeaderButtons();
            LabelByName("newHeading").Visibility = shortWindow ? Visibility.Collapsed : Visibility.Visible;
            Get<Border>("drawer").Padding = shortWindow ? new Thickness(6, 1, 6, 1) : new Thickness(10);
            DockPanel.SetDock(Get<DockPanel>("drawerTitle"), shortWindow ? Dock.Right : Dock.Top);
            LabelByName("hint").Visibility = shortWindow ? Visibility.Collapsed : Visibility.Visible;
            Get<Grid>("searchBar").Margin = new Thickness(0, 0, 0, shortWindow ? 2 : 9);
            Get<DockPanel>("drawerTitle").Margin = new Thickness(3, 0, 0, shortWindow ? 2 : 9);
            search.Padding = shortWindow ? new Thickness(30, 2, 6, 2) : new Thickness(30, 6, 6, 6);
        }

        void BindControls()
        {
            BindHeader();
            Click("pass", TogglePassMode);
            Click("menu", () => SetDrawerOpen(!open));
            Click("hide", Hide);
            Click("add", BeginNewNote);
            Click("confirmNew", ConfirmNewNote);
            Click("cancelNew", CancelNewNote);
            Get<TextBox>("newName").TextChanged += delegate { NewTip(null); };
            Click("pin", () =>
            {
                CheckByName("top").IsChecked = !window.Topmost;
                ApplySettings();
            });
            Click("settings", ToggleSettings);
            Click("back", ToggleSettings);
            Click("dir", () => System.Diagnostics.Process.Start("explorer.exe", "\"" + root + "\""));
            Click("quit", Quit);
            Click("hot", () => BeginShortcut("hot"));
            Click("passHot", () => BeginShortcut("passHot"));
            Click("drawerHot", () => BeginShortcut("drawerHot"));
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
            CreateSettingsWindow();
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
            BindStartup();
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
                if (!dirty) SaveSettings();
            };
            window.Closed += delegate
            {
                DisposeTray();
                if (passId != 0) UnregisterHotKey(handle, passId);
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
