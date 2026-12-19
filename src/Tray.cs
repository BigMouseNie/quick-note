using Forms = System.Windows.Forms;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        System.Drawing.Icon trayIcon;
        System.Drawing.Icon LoadTrayIcon()
        {
            var size = Forms.SystemInformation.SmallIconSize;
            using (var stream = typeof(QuickNote).Assembly.GetManifestResourceStream("QuickNote.ico"))
            using (var icon = new System.Drawing.Icon(stream, size))
            {
                return (System.Drawing.Icon)icon.Clone();
            }
        }

        void EnableTray()
        {
            trayIcon = LoadTrayIcon();
            tray = new Forms.NotifyIcon
            {
                Icon = trayIcon,
                Text = "QuickNote"
            };
            tray.MouseClick += (s, e) =>
            {
                if (e.Button == Forms.MouseButtons.Left)
                    Show();
            };
            var ctx = new Forms.ContextMenuStrip();
            ctx.Items.Add("显示笔记", null, delegate
            {
                Show();
            });
            passMenu = new Forms.ToolStripMenuItem("开启鼠标穿透");
            passMenu.Click += delegate { TogglePassMode(); };
            ctx.Items.Add(passMenu);
            ctx.Items.Add(miniMenu);
            ctx.Items.Add("退出", null, delegate
            {
                exit = true;
                window.Close();
            });
            tray.ContextMenuStrip = ctx;
            tray.Visible = true;
            if (!RegisterShortcut(modifiers, key))
                Error("全局快捷键被占用，请点击齿轮重新设置。");
            RegisterPassKey();
        }

        void DisposeTray()
        {
            if (tray == null)
                return;
            tray.Visible = false;
            tray.ContextMenuStrip.Dispose();
            tray.Dispose();
            trayIcon.Dispose();
        }
    }
}
