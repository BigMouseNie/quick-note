using System;
using System.IO;
using System.Windows;
using System.Windows.Markup;
using System.Windows.Threading;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        [STAThread]
        static int Main(string[] args)
        {
            if (Array.IndexOf(args, "--exit-for-update") >= 0) return RequestUpdateExit();
            bool background = Array.IndexOf(args, "--startup") >= 0;
            bool first;
            // Preserve the original mutex so upgrades cannot run two writers at once.
            using (var mutex = new System.Threading.Mutex(true, @"Local\QuickNote.CharStar", out first))
            {
                if (!first)
                {
                    if (!background) MessageBox.Show("QuickNote 已在运行，请点击托盘图标。");
                    return 0;
                }

                try
                {
                    var q = new QuickNote { startHidden = background };
                    q.root = WorkspaceFiles.Prepare(AppDomain.CurrentDomain.BaseDirectory, Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "QuickNote", "Notes"));
                    return q.RunWithUpdateSignal();
                }
                catch (Exception ex)
                {
                    MessageBox.Show(ex.Message, "QuickNote");
                    return 1;
                }
            }
        }

        int Run(Action onReady)
        {
            isTest = onReady != null;
            var app = new Application();
            using (var stream = typeof(QuickNote).Assembly.GetManifestResourceStream("Main.xaml"))
                window = (Window)XamlReader.Load(stream);
            if (!isTest) window.Opacity = 0;
            if (startHidden) window.ShowActivated = false;
            window.Loaded += delegate
            {
                InitializeWindow();
                if (startHidden) window.Hide();
                window.Opacity = 1;
                if (onReady != null)
                    window.Dispatcher.BeginInvoke(onReady, DispatcherPriority.ApplicationIdle);
            };
            if (isTest)
            {
                window.ShowActivated = false;
                window.ShowInTaskbar = false;
                window.WindowStartupLocation = WindowStartupLocation.Manual;
                window.Left = -10000;
            }

            return app.Run(window);
        }
    }
}
