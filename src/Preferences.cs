using System;
using System.IO;
using System.Linq;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        void SaveSettings()
        {
            try
            {
                // Preserve the nine positional fields used by earlier releases.
                var fields = new[]
                {
                    current, modifiers.ToString(), key.ToString(), theme.ToString(),
                    SliderByName("font").Value.ToString(), SliderByName("opacity").Value.ToString(),
                    CheckByName("top").IsChecked.ToString(), CheckByName("numbers").IsChecked.ToString(),
                    CheckByName("auto").IsChecked.ToString()
                };
                var values = fields.Concat(recent).Concat(new[]
                {
                    WindowPreference(),
                    ":drawerKey=" + drawerModifiers + "," + drawerKey,
                    ":passKey=" + passModifiers + "," + passKey,
                    ":header=" + HeaderLayout,
                    ":wrap=" + CheckByName("wrap").IsChecked,
                    ":font=" + fontKey,
                    ":overrideOpacity=" + CheckByName("overrideOpacity").IsChecked,
                    ":passOpacity=" + SliderByName("passOpacity").Value
                });
                WorkspaceFiles.Write(config, string.Join(Environment.NewLine, values) + Environment.NewLine, utf);
                LabelByName("settingsStatus").Text = "更改即时生效";
            }
            catch
            {
                LabelByName("settingsStatus").Text = "设置未保存";
                Status("设置未保存");
            }
        }

        string ReadSettings()
        {
            string last = "";
            SliderByName("font").Value = 16;
            SliderByName("opacity").Value = 100;
            CheckByName("overrideOpacity").IsChecked = true;
            SliderByName("passOpacity").Value = 30;
            CheckByName("top").IsChecked = CheckByName("numbers").IsChecked = CheckByName("auto").IsChecked = CheckByName("wrap").IsChecked = true;
            if (File.Exists(config))
                try
                {
                    var a = File.ReadAllLines(config);
                    last = a[0];
                    savedWindow = a.Skip(9).FirstOrDefault(n => n.StartsWith(":window=", StringComparison.Ordinal));
                    modifiers = int.Parse(a[1]);
                    key = int.Parse(a[2]);
                    if (!ValidShortcut(modifiers, key)) { modifiers = 3; key = 78; }
                    const string passPrefix = ":passKey=";
                    var pair = a.Skip(9).FirstOrDefault(n => n.StartsWith(passPrefix, StringComparison.Ordinal));
                    var parts = pair == null ? new string[0] : pair.Substring(passPrefix.Length).Split(',');
                    int m, k;
                    if (parts.Length == 2 && int.TryParse(parts[0], out m) && int.TryParse(parts[1], out k) && ValidShortcut(m, k))
                    {
                        passModifiers = m;
                        passKey = k;
                    }
                    const string drawerPrefix = ":drawerKey=";
                    var drawer = a.Skip(9).FirstOrDefault(n => n.StartsWith(drawerPrefix, StringComparison.Ordinal));
                    parts = drawer == null ? new string[0] : drawer.Substring(drawerPrefix.Length).Split(',');
                    if (parts.Length == 2 && int.TryParse(parts[0], out m) && int.TryParse(parts[1], out k) &&
                        ValidDrawerKey(m, k) && !(m == modifiers && k == key) && !(m == passModifiers && k == passKey))
                    {
                        drawerModifiers = m;
                        drawerKey = k;
                    }
                    theme = int.Parse(a[3]);
                    SliderByName("font").Value = int.Parse(a[4]);
                    SliderByName("opacity").Value = int.Parse(a[5]);
                    CheckByName("top").IsChecked = bool.Parse(a[6]);
                    CheckByName("numbers").IsChecked = bool.Parse(a[7]);
                    CheckByName("auto").IsChecked = bool.Parse(a[8]);
                    CheckByName("wrap").IsChecked = !a.Skip(9).Contains(":wrap=False");
                    CheckByName("overrideOpacity").IsChecked = !a.Skip(9).Contains(":overrideOpacity=False");
                    const string prefix = ":passOpacity=";
                    var saved = a.Skip(9).FirstOrDefault(n => n.StartsWith(prefix, StringComparison.Ordinal));
                    int percent;
                    // Preserve the previous effective value when upgrading older workspaces.
                    SliderByName("passOpacity").Value = saved != null &&
                        int.TryParse(saved.Substring(prefix.Length), out percent) && percent >= 0 && percent <= 100
                        ? percent : Math.Min(30, SliderByName("opacity").Value);
                    const string headerPrefix = ":header=";
                    var header = a.Skip(9).FirstOrDefault(n => n.StartsWith(headerPrefix, StringComparison.Ordinal));
                    if (header != null) ReadHeader(header.Substring(headerPrefix.Length));
                    var savedFont = a.Skip(9).FirstOrDefault(n => n.StartsWith(":font="));
                    if (savedFont != null) fontKey = savedFont.Substring(6);
                    recent.Clear();
                    recent.AddRange(a.Skip(9).Where(n => !string.IsNullOrWhiteSpace(n) && !n.StartsWith(":")).Distinct(StringComparer.OrdinalIgnoreCase));
                }
                catch
                {
                    modifiers = 3;
                    key = 78;
                }

            return last;
        }
    }
}
