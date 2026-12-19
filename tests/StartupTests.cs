using System;
using System.Windows;
using System.Windows.Input;
using Microsoft.Win32;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        void TestStartup()
        {
            if (!HandleDrawerShortcut(2, Key.B, false) || !open ||
                !HandleDrawerShortcut(2, Key.B, false) || open ||
                !HandleDrawerShortcut(2, Key.F, false) || !open ||
                !HandleDrawerShortcut(2, Key.F, true) || !open ||
                !HandleDrawerShortcut(2, Key.F, false) || open)
                throw new Exception("Search drawer toggle");
            BeginShortcut("drawerHot");
            FinishShortcut(6, 77);
            drawerModifiers = 2;
            drawerKey = 66;
            ReadSettings();
            if (ValidDrawerKey(2, 70) || ValidDrawerKey(2, 83) ||
                HandleDrawerShortcut(2, Key.B, false) || !HandleDrawerShortcut(6, Key.M, false) || !open ||
                !HandleDrawerShortcut(2, Key.F, false) || open ||
                !ButtonByName("menu").ToolTip.ToString().Contains(ShortcutLabel(6, 77)))
                throw new Exception("Drawer key persistence");
            BeginShortcut("drawerHot");
            FinishShortcut(2, 66);
            Rect bounds;
            bool full, mini;
            if (!ParseWindow(WindowPreference(), out bounds, out full, out mini) || full || mini ||
                !ParseWindow(":window=-500,40,650,455|1|1", out bounds, out full, out mini) || !full || !mini ||
                FitWindow(bounds, new Rect(0,0,1024,768)) != new Rect(0,40,650,455) ||
                ParseWindow(":window=NaN,0,800,400|0|0", out bounds, out full, out mini))
                throw new Exception("window restore");
            CheckByName("rememberWindow").IsChecked = false;
            if (WindowPreference() != ":window=off") throw new Exception("memory off");
            CheckByName("rememberWindow").IsChecked = true;
            string path = @"Software\QuickNote.Test." + Guid.NewGuid().ToString("N");
            using (var scratch = Registry.CurrentUser.CreateSubKey(path))
            {
                scratch.SetValue("other", "keep");
                string missing = "\"" + System.IO.Path.Combine(root, "absent", "QuickNote.exe") + "\" --startup";
                if (RepairStartup(scratch, missing)) throw new Exception("Recreated removed registration");
                scratch.SetValue(RunName, missing);
                if (!RepairStartup(scratch, missing) || RepairStartup(scratch, StartupCommand))
                    throw new Exception("Startup repair");
                if (DisabledByWindows(new byte[] {3,0,0,0}) != true ||
                    DisabledByWindows(new byte[] {7,0,0,0}) != true ||
                    DisabledByWindows(new byte[] {2,0,0,0}) != false ||
                    DisabledByWindows(null) != false || DisabledByWindows(new byte[] {99,0,0,0}) != null)
                    throw new Exception("Startup approval");
                SetStartup(scratch, true);
                if ((string)scratch.GetValue(RunName) != StartupCommand || !StartupCommand.EndsWith("\" --startup"))
                    throw new Exception("startup command");
                SetStartup(scratch, false);
                if (scratch.GetValue(RunName) != null || (string)scratch.GetValue("other") != "keep")
                    throw new Exception("startup removal");
            }
            Registry.CurrentUser.DeleteSubKey(path);
        }
    }
}
