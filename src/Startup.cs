using System;
using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Threading;
using Microsoft.Win32;
using Forms = System.Windows.Forms;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        const string RunKey = @"Software\Microsoft\Windows\CurrentVersion\Run";
        const string RunName = "QuickNoteDesktop";
        const string UpdateSignal = @"Local\QuickNote.CharStar.ExitForUpdate";
        bool startHidden;
        string savedWindow;

        static int RequestUpdateExit()
        {
            System.Threading.EventWaitHandle signal;
            if (!System.Threading.EventWaitHandle.TryOpenExisting(UpdateSignal, out signal)) return 2;
            using (signal) return signal.Set() ? 0 : 1;
        }

        int RunWithUpdateSignal()
        {
            var dispatcher = Dispatcher.CurrentDispatcher;
            using (var update = new System.Threading.EventWaitHandle(false, System.Threading.EventResetMode.AutoReset, UpdateSignal))
            {
                var listener = System.Threading.ThreadPool.RegisterWaitForSingleObject(update, delegate
                {
                    dispatcher.BeginInvoke(new Action(Quit));
                }, null, -1, false);
                try { return Run(null); }
                finally { listener.Unregister(null); }
            }
        }

        static string StartupCommand
        {
            get { return "\"" + Forms.Application.ExecutablePath + "\" --startup"; }
        }

        static void SetStartup(RegistryKey key, bool enable)
        {
            if (enable) key.SetValue(RunName, StartupCommand, RegistryValueKind.String);
            else key.DeleteValue(RunName, false);
        }

        const string ApprovalKey = @"Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run";

        // Explorer owns this undocumented flag. Never change the user's Windows preference.
        static bool? DisabledByWindows(object value)
        {
            if (value == null) return false;
            var bytes = value as byte[];
            if (bytes == null || bytes.Length < 4) return null;
            switch (BitConverter.ToUInt32(bytes, 0))
            {
                case 2: case 6: return false;
                case 3: case 7: return true;
                default: return null;
            }
        }

        static bool MissingStartupFile(string command)
        {
            const string suffix = "\" --startup";
            if (string.IsNullOrEmpty(command) || command[0] != '"' || command.Length <= suffix.Length + 1 ||
                !command.EndsWith(suffix, StringComparison.OrdinalIgnoreCase)) return false;
            string path = command.Substring(1, command.Length - suffix.Length - 1);
            if (path.Length < 4 || path[1] != ':' || path[2] != '\\' || path.Contains("\"") ||
                !path.EndsWith(".exe", StringComparison.OrdinalIgnoreCase)) return false;
            var drive = new DriveInfo(path.Substring(0, 3));
            if (drive.DriveType != DriveType.Fixed || !drive.IsReady) return false;
            try { File.GetAttributes(path); }
            catch (FileNotFoundException) { return true; }
            catch (DirectoryNotFoundException) { return true; }
            return false;
        }

        static bool RepairStartup(RegistryKey key, string previous)
        {
            if (key == null || !MissingStartupFile(previous) ||
                !string.Equals(key.GetValue(RunName) as string, previous, StringComparison.Ordinal)) return false;
            SetStartup(key, true);
            return true;
        }

        void RefreshStartup(bool repair = false)
        {
            var button = ButtonByName("changeStartup");
            var fix = ButtonByName("repairStartup");
            fix.Visibility = Visibility.Collapsed;
            try
            {
                string command;
                using (var key = Registry.CurrentUser.OpenSubKey(RunKey))
                    command = key == null ? null : key.GetValue(RunName) as string;
                bool registered = command != null;
                bool here = string.Equals(command, StartupCommand, StringComparison.OrdinalIgnoreCase);
                if (repair && !isTest && registered && !here)
                {
                    using (var key = Registry.CurrentUser.OpenSubKey(RunKey, true))
                        here = RepairStartup(key, command);
                }
                button.IsEnabled = true;
                button.Tag = registered;
                button.Content = registered ? "移除自启动" : "启用自启动";
                fix.Visibility = registered && !here ? Visibility.Visible : Visibility.Collapsed;
                fix.ToolTip = command;
                var label = LabelByName("startupState");
                if (!registered)
                {
                    label.Text = "未启用。启用后登录 Windows 时静默启动到托盘。";
                    return;
                }
                bool? disabled;
                using (var key = Registry.CurrentUser.OpenSubKey(ApprovalKey))
                    disabled = DisabledByWindows(key == null ? null : key.GetValue(RunName));
                label.Text = (here ? "" : "启动项指向其他位置。") +
                    (disabled == true ? "Windows 已禁用此项，请在任务管理器的启动应用中启用。"
                    : disabled == null ? "已注册，系统启用状态请在任务管理器中确认。"
                    : here ? "已添加启动项，登录 Windows 时静默启动到托盘。" : "可改用本程序的路径。");
            }
            catch (Exception ex)
            {
                button.IsEnabled = false;
                LabelByName("startupState").Text = "无法检查启动项：" + ex.Message;
            }
        }

        void ChangeStartup(bool enable)
        {
            try
            {
                using (var key = Registry.CurrentUser.CreateSubKey(RunKey)) SetStartup(key, enable);
            }
            catch (Exception ex) { Error("无法修改启动项：" + ex.Message); }
            RefreshStartup();
        }

        static Rect FitWindow(Rect bounds, Rect work)
        {
            double w = Math.Min(work.Width, Math.Max(260, bounds.Width));
            double h = Math.Min(work.Height, Math.Max(140, bounds.Height));
            return new Rect(Math.Max(work.Left, Math.Min(bounds.Left, work.Right - w)),
                Math.Max(work.Top, Math.Min(bounds.Top, work.Bottom - h)), w, h);
        }

        string WindowPreference()
        {
            if (CheckByName("rememberWindow").IsChecked != true) return ":window=off";
            Rect bounds = window.RestoreBounds;
            if (bounds.IsEmpty) return savedWindow ?? ":window=";
            return ":window=" + bounds.ToString(CultureInfo.InvariantCulture) + "|" +
                (lastState == WindowState.Maximized ? "1" : "0") + "|" + (minimal ? "1" : "0");
        }

        static bool ParseWindow(string value, out Rect bounds, out bool maximized, out bool mini)
        {
            bounds = Rect.Empty;
            maximized = mini = false;
            if (value == null || !value.StartsWith(":window=", StringComparison.Ordinal)) return false;
            var fields = value.Substring(8).Split('|');
            if (fields.Length != 3) return false;
            var parts = fields[0].Split(',');
            if (parts.Length != 4) return false;
            var v = new double[4];
            for (int i = 0; i < 4; i++)
                if (!double.TryParse(parts[i], NumberStyles.Float, CultureInfo.InvariantCulture, out v[i]) ||
                    double.IsNaN(v[i]) || Math.Abs(v[i]) > 1000000) return false;
            if (v[2] <= 0 || v[3] <= 0) return false;
            bounds = new Rect(v[0], v[1], v[2], v[3]);
            maximized = fields[1] == "1";
            mini = fields[2] == "1";
            return true;
        }

        void BindStartup()
        {
            var remember = CheckByName("rememberWindow");
            remember.IsChecked = savedWindow != ":window=off";
            remember.Click += delegate { SaveSettings(); };
            Click("changeStartup", () => ChangeStartup(!(bool)ButtonByName("changeStartup").Tag));
            Click("repairStartup", () => ChangeStartup(true));
            settingsWindow.Activated += delegate
            {
                if (Get<System.Windows.Controls.RadioButton>("navStartup").IsChecked == true) RefreshStartup();
            };
            if (isTest) return;
            RefreshStartup(true);
            Rect bounds;
            bool full, mini;
            if (ParseWindow(savedWindow, out bounds, out full, out mini))
            {
                var matrix = PresentationSource.FromVisual(window).CompositionTarget.TransformToDevice;
                var center = matrix.Transform(new Point(bounds.Left + bounds.Width/2, bounds.Top + bounds.Height/2));
                var area = Forms.Screen.FromPoint(new System.Drawing.Point((int)center.X, (int)center.Y)).WorkingArea;
                matrix.Invert();
                var work = new Rect(matrix.Transform(new Point(area.Left, area.Top)), matrix.Transform(new Point(area.Right, area.Bottom)));
                var fit = FitWindow(bounds, work);
                window.Width = fit.Width;
                window.Height = fit.Height;
                window.Left = fit.Left;
                window.Top = fit.Top;
                if (full) window.WindowState = WindowState.Maximized;
                minimal = miniMenu.Checked = mini;
                UpdateChrome();
                LayoutDrawer(false);
            }
            var debounce = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(450) };
            debounce.Tick += delegate { debounce.Stop(); SaveSettings(); };
            EventHandler changed = delegate
            {
                debounce.Stop();
                if (remember.IsChecked == true) debounce.Start();
            };
            window.LocationChanged += changed;
            window.StateChanged += changed;
            window.SizeChanged += delegate { changed(null, EventArgs.Empty); };
            window.Closed += delegate { debounce.Stop(); };
            Application.Current.SessionEnding += (s, e) => { SaveSettings(); if (!Save()) e.Cancel = true; };
        }
    }
}
