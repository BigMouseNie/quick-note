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
        static int Main()
        {
            bool first;
            // Preserve the original mutex so upgrades cannot run two writers at once.
            using (var mutex = new System.Threading.Mutex(true, @"Local\QuickNote.CharStar", out first))
            {
                if (!first)
                {
                    MessageBox.Show("QuickNote 已在运行，请点击托盘图标。");
                    return 0;
                }

                try
                {
                    var q = new QuickNote();
                    q.root = WorkspaceFiles.Prepare(AppDomain.CurrentDomain.BaseDirectory, Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "QuickNote", "Notes"));
                    return q.Run(null);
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
            window.Loaded += delegate
            {
                InitializeWindow();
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
