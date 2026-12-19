using System;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Threading;
using System.Runtime.InteropServices;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        void Snapshot(string path)
        {
            var target = SettingsOpen ? settingsWindow : window;
            var bmp = new System.Windows.Media.Imaging.RenderTargetBitmap((int)target.ActualWidth, (int)target.ActualHeight, 96, 96, PixelFormats.Pbgra32);
            bmp.Render(target);
            var enc = new System.Windows.Media.Imaging.PngBitmapEncoder();
            enc.Frames.Add(System.Windows.Media.Imaging.BitmapFrame.Create(bmp));
            using (var stream = File.Create(path))
                enc.Save(stream);
        }

        void TestOpacityWheel()
        {
            var slider = SliderByName("opacity");
            double previous = slider.Value, font = editor.FontSize, pass = SliderByName("passOpacity").Value;
            slider.Value = 98;
            AdjustOpacity(120);
            if (slider.Value != 100) throw new Exception("Opacity upper bound");
            AdjustOpacity(-240);
            AdjustOpacity(-60);
            if (slider.Value != 90) throw new Exception("Partial opacity wheel tick");
            AdjustOpacity(-60);
            if (slider.Value != 85 || LabelByName("alpha").Text != "85%" || File.ReadAllLines(config)[5] != "85")
                throw new Exception("Opacity wheel persistence");
            AdjustOpacity(-2400);
            if (slider.Value != 0 || editor.FontSize != font || SliderByName("passOpacity").Value != pass)
                throw new Exception("Opacity lower bound or unrelated change");
            slider.Value = previous;
        }

        void TestAlpha()
        {
            if ((GetWindowLong(handle, -20) & 0x80000) == 0)
                throw new Exception("Window not layered");
            foreach (int mode in Enumerable.Range(0, Titles.Length))
            {
                ApplyTheme(mode);
                window.UpdateLayout();
                if (ButtonByName("add").Background != window.Resources["Accent"] || Get<Border>("drawer").Background != window.Resources["Soft"])
                    throw new Exception("drawer theme " + mode);
                foreach (int value in new[]
                {
                    0,
                    50,
                    100
                }

                )
                {
                    SliderByName("opacity").Value = value;
                    window.UpdateLayout();
                    var bmp = new System.Windows.Media.Imaging.RenderTargetBitmap(650, 455, 96, 96, PixelFormats.Pbgra32);
                    bmp.Render(window);
                    byte[] pixel = new byte[4];
                    bmp.CopyPixels(new Int32Rect(320, 280, 1, 1), pixel, 4, 0);
                    if (Math.Abs(pixel[3] - value * 2.55) > 1.1)
                        throw new Exception("background alpha " + pixel[3] + " at " + value);
                    var text = new byte[240 * 72 * 4];
                    bmp.CopyPixels(new Int32Rect(60, 60, 240, 72), text, 960, 0);
                    if (!Enumerable.Range(0, text.Length / 4).Any(i => text[4 * i + 3] > 245))
                        throw new Exception("text alpha");
                }
            }

            ApplyTheme(0);
        }

        void Settle()
        {
            window.UpdateLayout();
            window.Dispatcher.Invoke(new Action(delegate
            {
            }), DispatcherPriority.ApplicationIdle);
        }

        uint ListPixel()
        {
            int width = (int)list.ActualWidth, height = (int)list.ActualHeight;
            var bmp = new System.Windows.Media.Imaging.RenderTargetBitmap(width, height, 96, 96, PixelFormats.Pbgra32);
            bmp.Render(list);
            byte[] pixel = new byte[4];
            bmp.CopyPixels(new Int32Rect(width / 2, height - 12, 1, 1), pixel, 4, 0);
            return BitConverter.ToUInt32(pixel, 0);
        }

        void TestDrawerColor()
        {
            string previous = current;
            for (int mode = 0; mode < Titles.Length; mode++)
            {
                ApplyTheme(mode);
                SetDrawerOpen(true);
                Settle();
                uint before = ListPixel();
                list.SelectedIndex = 1;
                LoadNote((string)list.SelectedItem);
                Settle();
                uint after = ListPixel();
                if (before != after || after != 0)
                    throw new Exception("list before " + before.ToString("X8") + " after " + after.ToString("X8"));
            }

            LoadNote(previous);
            ApplyTheme(7);
            Settle();
        }

        void TestHorizontal()
        {
            string previous = editor.Text;
            loading = true;
            if (CheckByName("wrap").IsChecked != true)
                throw new Exception("legacy wrap default");
            editor.Text = string.Join("\r\n", Enumerable.Range(1, 28).Select(i => i + "   " + string.Join("     ", Enumerable.Repeat("QuickNote   长文本预览   Windows", 6))));
            editor.CaretIndex = 0;
            editor.ScrollToHome();
            Settle();
            var view = (ScrollViewer)editor.Template.FindName("PART_ContentHost", editor);
            if (view.ComputedHorizontalScrollBarVisibility == Visibility.Visible)
                throw new Exception("wrap");
            CheckByName("wrap").IsChecked = false;
            ApplySettings();
            Settle();
            if (view.ComputedHorizontalScrollBarVisibility != Visibility.Visible || view.ScrollableWidth <= 0 || editor.LineCount != 28 || !File.ReadAllLines(config).Contains(":wrap=False"))
                throw new Exception("horizontal bar");
            editor.ScrollToHorizontalOffset(210);
            Settle();
            if (view.HorizontalOffset < 200 || lines.Children.Count == 0)
                throw new Exception("horizontal scroll");
            Snapshot("horizontal.png");
            CheckByName("wrap").IsChecked = true;
            ApplySettings();
            Settle();
            if (view.ComputedHorizontalScrollBarVisibility == Visibility.Visible || view.HorizontalOffset > 0)
                throw new Exception("wrap reset");
            editor.Text = previous;
            editor.CaretIndex = previous.Length;
            loading = false;
            Settle();
        }

        void TestScroll()
        {
            var previous = editor.Text;
            loading = true;
            editor.Text = string.Join("\r\n", Enumerable.Range(1, 80).Select(n => "第 " + n + " 行 · 滚动测试"));
            Settle();
            editor.ScrollToLine(40);
            Settle();
            int first = editor.GetFirstVisibleLineIndex();
            if (first <= 0)
                throw new Exception("scroll");
            ToggleSettings();
            ApplyTheme(6);
            Settle();
            ToggleSettings();
            Settle();
            if (lines.Children.Count == 0 || ((TextBlock)lines.Children[0]).Text != (first + 1).ToString())
                throw new Exception("scroll numbering");
            Snapshot("scroll.png");
            SetDrawerOpen(true);
            window.Width = 440;
            Settle();
            if (!Get<UIElement>("shade").IsVisible || Get<Grid>("body").Margin.Left > 0)
                throw new Exception("compact drawer");
            SetDrawerOpen(false);
            window.Width = 650;
            Settle();
            editor.Text = previous;
            editor.CaretIndex = previous.Length;
            editor.ScrollToHome();
            loading = false;
            Settle();
        }

        void TestNewNote()
        {
            SetDrawerOpen(false);
            string before = current, content = editor.Text;
            var files = ListNotes();
            BeginNewNote();
            var field = Get<TextBox>("newName");
            Settle();
            if (!open || !CreatingNote || field.SelectedText != field.Text || !files.SequenceEqual(ListNotes()))
                throw new Exception("new note should wait for confirmation");
            field.Text = "待取消";
            ButtonByName("cancelNew").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            if (CreatingNote || open || !files.SequenceEqual(ListNotes()) || current != before || editor.Text != content)
                throw new Exception("cancel new note");
            SetDrawerOpen(true);
            search.Text = "会议";
            ButtonByName("add").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            foreach (var invalid in new[] { " ", ".txt", "NUL", "a/b", "会议.txt" })
            {
                field.Text = invalid;
                ConfirmNewNote();
                if (!CreatingNote || current != before || !files.SequenceEqual(ListNotes()) || editor.Text != content)
                    throw new Exception("invalid note " + invalid);
            }
            CancelNewNote();
            if (!open || search.Text != "会议") throw new Exception("restore search");
            ButtonByName("add").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            field.Text = "项目安排";
            LayoutDrawer(false);
            Get<Border>("drawer").RenderTransform.BeginAnimation(System.Windows.Media.TranslateTransform.XProperty, null);
            ((TranslateTransform)Get<Border>("drawer").RenderTransform).X = 0;
            Settle();
            Snapshot("new-note.png");
            field.Text += ".TXT";
            ButtonByName("confirmNew").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            if (open || CreatingNote || current != "项目安排.txt" || !File.Exists(PathOf(current)) ||
                ListNotes().Length != files.Length + 1 || editor.Text.Length != 0)
                throw new Exception("create named note");
        }

        void TestThemeReturn()
        {
            for (int mode = 0; mode < Titles.Length; mode++)
            {
                ToggleSettings();
                ApplyTheme(mode);
                window.UpdateLayout();
                window.Dispatcher.Invoke(new Action(delegate
                {
                }), DispatcherPriority.ApplicationIdle);
                ToggleSettings();
                window.UpdateLayout();
                window.Dispatcher.Invoke(new Action(delegate
                {
                }), DispatcherPriority.ApplicationIdle);
                if (lines.Children.Count != 3)
                    throw new Exception("return from theme " + mode + " lines " + lines.Children.Count);
            }
        }

        void TestBackgroundRename()
        {
            SetDrawerOpen(true);
            var slide = (TranslateTransform)Get<Border>("drawer").RenderTransform;
            slide.BeginAnimation(TranslateTransform.XProperty, null);
            slide.X = 0;
            LayoutDrawer(false);
            Settle();
            string[] files = ListNotes();
            string target = files[1];
            string text = editor.Text;
            int caret = editor.CaretIndex;
            string contents = File.ReadAllText(PathOf(target));
            var row = (ListBoxItem)list.ItemContainerGenerator.ContainerFromItem(target);
            ApplyTheme(7);
            var more = (Button)row.Template.FindName("more", row);
            more.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            var menu = noteMenu;
            Settle();
            if (!menu.IsOpen || menu.Items.Count != 5) throw new Exception("note menu");
            var bmp = new System.Windows.Media.Imaging.RenderTargetBitmap((int)menu.ActualWidth, (int)menu.ActualHeight, 96, 96, PixelFormats.Pbgra32);
            bmp.Render(menu);
            var encoder = new System.Windows.Media.Imaging.PngBitmapEncoder();
            encoder.Frames.Add(System.Windows.Media.Imaging.BitmapFrame.Create(bmp));
            using (var output = File.Create("note-menu.png")) encoder.Save(output);
            ((MenuItem)menu.Items[0]).RaiseEvent(new RoutedEventArgs(MenuItem.ClickEvent));
            Settle();
            if (!open || name == null || !name.IsVisible || name.Text != Path.GetFileNameWithoutExtension(target))
                throw new Exception("inline editor");
            name.Text = "项目计划";
            Settle();
            Snapshot("rename.png");
            name.Text = current;
            bool refused = false;
            try { Rename(); }
            catch (Exception ex) { refused = ex.Message.Contains("同名"); }
            if (!refused || !File.Exists(PathOf(target))) throw new Exception("duplicate name");
            name.Text = "项目计划";
            ((Button)RowPart("confirm")).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Settle();
            if (!open || current != files[0] || editor.Text != text || editor.CaretIndex != caret ||
                ListNotes()[1] != "项目计划.txt" || File.Exists(PathOf(target)) ||
                File.ReadAllText(PathOf("项目计划.txt")) != contents) throw new Exception("background rename");
            search.Text = "项目";
            BeginRename("项目计划.txt");
            name.Text = "取消";
            CancelRename();
            if (File.Exists(PathOf("取消.txt")) || search.Text != "项目") throw new Exception("cancel rename");
            BeginRename("项目计划.txt");
            name.Text = target;
            Rename();
            search.Clear();
            SetDrawerOpen(false);
            slide.BeginAnimation(TranslateTransform.XProperty, null);
            slide.X = -232;
            LayoutDrawer(false);
            Settle();
        }

        void TestFonts()
        {
            var picker = Get<ComboBox>("fontPicker");
            if (picker.Items.Count > 6 || !picker.Items.Cast<FontChoice>().Any(c => c.Label == "Consolas"))
                throw new Exception("Curated font list");
            var initial = editor.FontFamily;
            var system = picker.Items.Cast<FontChoice>().First(c => c.Key.StartsWith("system:") && c.Family != initial);
            picker.SelectedItem = system;
            if (editor.FontFamily != system.Family || !File.ReadAllLines(config).Contains(":font=" + system.Key))
                throw new Exception("system font selection");
            var source = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Fonts), "consola.ttf");
            if (!File.Exists(source)) source = Directory.GetFiles(Path.GetDirectoryName(source), "*.ttf").First();
            ImportFont(source);
            ImportFont(source);
            var key = "file:" + Path.GetFileName(source);
            if (fontKey != key || !File.ReadAllLines(config).Contains(":font=" + key) ||
                Directory.GetFiles(PathOf("Fonts")).Length != 1) throw new Exception("font import");
            RefreshFonts("file:missing.ttf");
            if (editor.FontFamily != initial) throw new Exception("missing font fallback");
            ReadSettings();
            RefreshFonts(fontKey);
            GlyphTypeface glyph;
            if (fontKey != key || !new Typeface(editor.FontFamily, editor.FontStyle, editor.FontWeight, editor.FontStretch)
                .TryGetGlyphTypeface(out glyph) || !glyph.FontUri.LocalPath.StartsWith(PathOf("Fonts"), StringComparison.OrdinalIgnoreCase))
                throw new Exception("restoring workspace font");
            ToggleSettings();
            Settle();
            picker.IsDropDownOpen = true;
            Settle();
            if (!picker.IsDropDownOpen || picker.ItemContainerGenerator.ContainerFromIndex(1) == null)
                throw new Exception("font dropdown");
            picker.IsDropDownOpen = false;
            Settle();
            Snapshot("font-import.png");
            ToggleSettings();
            picker.SelectedIndex = 0;
            if (editor.FontFamily != initial) throw new Exception("font reset");
        }

        void TestFirstSettingsLayout()
        {
            // Run before any other test changes the window bounds.
            ButtonByName("settings").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Settle();
            Snapshot("settings-first.png");
            var nav = Get<Border>("navRail");
            var prefs = Get<ScrollViewer>("prefs");
            if (nav.ActualWidth != 96 || prefs.Padding.Left != 12 ||
                Get<ComboBox>("fontPicker").ActualWidth != 180 ||
                !Equals(ButtonByName("importFont").Content, "导入字体"))
                throw new Exception("First settings layout: navigation width " + nav.ActualWidth +
                    ", padding " + prefs.Padding.Left + ", import label " + ButtonByName("importFont").Content);

            double width = window.Width;
            window.Width = width - 1;
            Settle();
            window.Width = width;
            Settle();
            Snapshot("settings-resized.png");
            if (!File.ReadAllBytes("settings-first.png").SequenceEqual(File.ReadAllBytes("settings-resized.png")))
                throw new Exception("Settings layout changed after resizing back to startup dimensions");
            ButtonByName("back").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            Settle();
        }

        void Check()
        {
            using (var icon = LoadTrayIcon())
            using (var bitmap = icon.ToBitmap())
            {
                var cover = bitmap.GetPixel(bitmap.Width / 2, bitmap.Height / 5);
                if (bitmap.Width < 16 || cover.A < 230 || cover.B < 160 || cover.R > 110 ||
                    bitmap.GetPixel(0, 0).A != 0)
                    throw new Exception("tray icon");
                bitmap.Save("tray.png", System.Drawing.Imaging.ImageFormat.Png);
            }

            if (current != "旧笔记.txt" || theme != 4 || original != "旧内容")
                throw new Exception("migration");
            TestStartup();
            TestFirstSettingsLayout();
            TestFonts();
            var picker = Get<ComboBox>("themes");
            ToggleSettings();
            Settle();
            picker.IsDropDownOpen = true;
            Settle();
            var popup = picker.Template.FindName("PART_Popup", picker) as System.Windows.Controls.Primitives.Popup;
            if (popup == null || !popup.IsOpen || picker.Items.Count != Titles.Length || picker.ItemContainerGenerator.ContainerFromIndex(0) == null)
                throw new Exception("dropdown");
            picker.SelectedIndex = 3;
            picker.IsDropDownOpen = false;
            ToggleSettings();
            if (theme != 3 || File.ReadAllLines(config)[3] != "3")
                throw new Exception("theme selection");
            if (!RegisterShortcut(3, 78) && !RegisterShortcut(3, 119) && !RegisterShortcut(7, 134))
                throw new Exception("hotkey");
            editor.Text = "周五下午三点开会\r\n带上新版原型\r\n确认上线时间";
            Save();
            SetDrawerOpen(true);
            BeginRename();
            name.Text = "会议";
            Rename();
            TestNewNote();
            editor.Text = "另一篇";
            SetDrawerOpen(true);
            search.Text = "原型";
            if (list.Items.Count != 1)
                throw new Exception("search");
            LoadNote("会议.txt");
            if (editor.Text != "周五下午三点开会\r\n带上新版原型\r\n确认上线时间")
                throw new Exception("load");
            if (ListNotes()[0] != "会议.txt" || File.ReadAllLines(config)[9] != "会议.txt")
                throw new Exception("most recent");
            string second = ListNotes()[1];
            var stamp = File.GetLastWriteTimeUtc(PathOf(second));
            LoadNote(second);
            if (ListNotes()[0] != second || File.GetLastWriteTimeUtc(PathOf(second)) != stamp)
                throw new Exception("read only usage");
            LoadNote("会议.txt");
            if (ListNotes()[0] != current || ListNotes()[1] != second)
                throw new Exception("switch order");
            ApplyTheme(1);
            ToggleSettings();
            ToggleSettings();
            ApplyTheme(0);
            window.UpdateLayout();
            RenderLineNumbers();
            if (lines.Children.Count != 3)
                throw new Exception("lines " + lines.Children.Count);
            editor.Select(10, 4);
            Settle();
            if (LabelByName("position").Text != "第 2 行，第 1 列" ||
                LabelByName("totalLines").Text != "共 3 行" ||
                LabelByName("count").Text != "20 字  ·  已选 4 字")
                throw new Exception("status selection: " + LabelByName("position").Text + LabelByName("count").Text);
            Snapshot("selection.png");
            window.Width = 425;
            Settle();
            if (LabelByName("totalLines").IsVisible || LabelByName("status").ActualWidth < 56)
                throw new Exception("compact status");
            Snapshot("compact.png");
            window.Width = 650;
            editor.CaretIndex = editor.Text.Length;
            Settle();
            if (LabelByName("size").Text != "16 px" || LabelByName("alpha").Text != "100%")
                throw new Exception("status labels");
            ButtonByName("pin").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            if (window.Topmost || CheckByName("top").IsChecked == true)
                throw new Exception("unpin");
            Settle();
            Snapshot("unpinned.png");
            ButtonByName("pin").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            if (!window.Topmost || CheckByName("top").IsChecked != true)
                throw new Exception("pin");
            TestBackgroundRename();
            TestHeader();
            TestMinimalMode();
            TestPassThrough();
            TestThemeReturn();
            TestDrawerColor();
            TestHorizontal();
            TestScroll();
            editor.AppendText("。");
            var wait = new DispatcherTimer
            {
                Interval = TimeSpan.FromMilliseconds(850)
            };
            wait.Tick += delegate
            {
                wait.Stop();
                if (dirty || !File.ReadAllText(PathOf(current)).EndsWith("。"))
                    throw new Exception("autosave");
                SetDrawerOpen(false);
                ((TranslateTransform)Get<Border>("drawer").RenderTransform).BeginAnimation(TranslateTransform.XProperty, null);
                window.UpdateLayout();
                RenderLineNumbers();
                window.UpdateLayout();
                TestOpacityWheel();
                TestAlpha();
                ApplyTheme(0);
                window.UpdateLayout();
                Snapshot("preview.png");
                SetDrawerOpen(true);
                var slide = (TranslateTransform)Get<Border>("drawer").RenderTransform;
                slide.BeginAnimation(TranslateTransform.XProperty, null);
                slide.X = 0;
                LayoutDrawer(false);
                window.UpdateLayout();
                RenderLineNumbers();
                window.UpdateLayout();
                Snapshot("drawer.png");
                ApplyTheme(3);
                window.UpdateLayout();
                Snapshot("mint.png");
                ApplyTheme(7);
                window.UpdateLayout();
                Snapshot("violet.png");
                SetDrawerOpen(false);
                slide.BeginAnimation(TranslateTransform.XProperty, null);
                slide.X = -232;
                LayoutDrawer(false);
                ToggleSettings();
                ButtonByName("hot").Content = "Ctrl + Alt + N";
                ButtonByName("passHot").Content = "Ctrl + Alt + P";
                window.UpdateLayout();
                LabelByName("location").Text = @"D:\QuickNote\Workspace";
                window.UpdateLayout();
                foreach (var category in new[] { "Keys", "Startup", "Layout", "Window", "Edit", "Look" })
                {
                    Get<RadioButton>("nav" + category).IsChecked = true;
                    Settle();
                    if (!Get<UIElement>("page" + category).IsVisible || Get<ScrollViewer>("prefs").ScrollableHeight > 0)
                        throw new Exception("settings page " + category + " overflow " + Get<ScrollViewer>("prefs").ScrollableHeight);
                    Snapshot("settings-" + category + ".png");
                }
                Snapshot("settings.png");
                if (settingsWindow.Owner != window || settingsWindow.ResizeMode != ResizeMode.NoResize ||
                    !ButtonByName("back").IsVisible || !Get<UIElement>("editorFooter").IsVisible)
                    throw new Exception("settings layout");
                ApplyTheme(0);
                window.Width = 260;
                window.Height = 140;
                Settle();
                if (Math.Abs(settingsWindow.ActualWidth - 510) > 0.5 || Math.Abs(settingsWindow.ActualHeight - 375) > 0.5)
                    throw new Exception("Settings should have a fixed size");
                ToggleSettings();
                Settle();
                if (!ButtonByName("menu").IsVisible || !Get<UIElement>("editorFooter").IsVisible)
                    throw new Exception("return from settings");
                File.WriteAllText(PathOf(current), "external");
                editor.Text = "local";
                if (!Save() || File.ReadAllText(PathOf("会议.txt")) != "external")
                    throw new Exception("conflict");
                if (File.ReadAllText(PathOf(current)) != "local")
                    throw new Exception("conflict");
                dirty = false;
                exit = true;
                window.Close();
            };
            wait.Start();
        }

        internal static int TestMain()
        {
            var q = new QuickNote();
            try
            {
                var parent = Directory.CreateDirectory(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "run-" + Guid.NewGuid())).FullName;
                var legacy = Directory.CreateDirectory(Path.Combine(parent, "legacy")).FullName;
                File.WriteAllText(Path.Combine(legacy, "旧笔记.txt"), "旧内容");
                File.WriteAllLines(Path.Combine(legacy, "QuickNote.ini"), new[] { "旧笔记.txt", "3", "78", "4", "16", "100", "True", "True", "True" });
                q.root = WorkspaceFiles.Prepare(parent, legacy);
                File.WriteAllText(Path.Combine(legacy, "旧笔记.txt"), "原目录");
                if (File.ReadAllText(Path.Combine(WorkspaceFiles.Prepare(parent, legacy), "旧笔记.txt")) != "旧内容")
                    throw new Exception("workspace migration");
                return q.Run(q.Check);
            }
            catch (Exception ex)
            {
                File.WriteAllText("test-error.log", ex.ToString());
                return 1;
            }
        }
    }
}
