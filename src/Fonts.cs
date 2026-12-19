using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Windows.Controls;
using System.Windows.Media;
using Microsoft.Win32;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        sealed class FontChoice
        {
            internal string Key;
            internal string Label;
            internal FontFamily Family;
            public override string ToString() { return Label; }
        }

        string fontKey = "";
        bool loadingFonts;

        static FontChoice LocalFont(string file)
        {
            var uri = new Uri(file);
            var glyph = new GlyphTypeface(uri);
            string family;
            if (!glyph.FamilyNames.TryGetValue(CultureInfo.GetCultureInfo("en-US"), out family))
                family = glyph.FamilyNames.Values.First();
            string label;
            if (!glyph.FamilyNames.TryGetValue(CultureInfo.GetCultureInfo("zh-CN"), out label))
                label = family;
            var font = new FontFamily(uri.AbsoluteUri + "#" + family);
            GlyphTypeface resolved;
            if (!new Typeface(font, glyph.Style, glyph.Weight, glyph.Stretch).TryGetGlyphTypeface(out resolved)
                || !file.Equals(resolved.FontUri.LocalPath, StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("无法加载此字体。");
            return new FontChoice { Key = "file:" + Path.GetFileName(file), Label = label + " · 导入", Family = font };
        }

        static bool IsFont(string path)
        {
            string extension = Path.GetExtension(path).ToLowerInvariant();
            return extension == ".ttf" || extension == ".otf";
        }

        void BindFonts()
        {
            var picker = Get<ComboBox>("fontPicker");
            RefreshFonts(fontKey);
            picker.SelectionChanged += delegate
            {
                if (loadingFonts || picker.SelectedIndex < 0) return;
                SelectFont((FontChoice)picker.SelectedItem);
                SaveSettings();
            };
            Click("importFont", delegate
            {
                var dialog = new OpenFileDialog
                {
                    Title = "导入正文字体",
                    Filter = "字体文件 (*.ttf, *.otf)|*.ttf;*.otf",
                    CheckFileExists = true
                };
                if (dialog.ShowDialog(settingsWindow) != true) return;
                try { ImportFont(dialog.FileName); }
                catch (Exception ex) { Error("导入失败，请选择有效的 TTF 或 OTF 文件。\n" + ex.Message); }
            });
        }

        void SelectFont(FontChoice choice)
        {
            fontKey = choice.Key;
            editor.FontFamily = choice.Family;
            LabelByName("fontPreview").FontFamily = choice.Family;
            QueueLineNumbers();
        }

        void RefreshFonts(string key)
        {
            var choices = new List<FontChoice>();
            var installed = Fonts.SystemFontFamilies.ToLookup(f => f.Source, StringComparer.OrdinalIgnoreCase);
            string[] families = { "Microsoft YaHei", "SimSun", "FangSong" };
            string[] labels = { "微软雅黑", "宋体", "仿宋" };
            for (int i = 0; i < families.Length; i++)
            {
                var family = installed[families[i]].FirstOrDefault();
                if (family != null)
                    choices.Add(new FontChoice { Key = "system:" + family.Source, Label = labels[i], Family = family });
            }
            if (choices.Count == 0)
                choices.Add(new FontChoice { Key = "", Label = "系统默认", Family = window.FontFamily });
            // Older Windows installations may not have Cascadia.
            foreach (var face in new[] { "Consolas", "Cascadia Code", "Cascadia Mono", "Courier New", "Lucida Console" }
                .Where(installed.Contains).Take(3))
                choices.Add(new FontChoice { Key = "system:" + face, Label = face, Family = installed[face].First() });
            string directory = PathOf("Fonts");
            if (Directory.Exists(directory))
            {
                foreach (var file in Directory.GetFiles(directory).Where(IsFont))
                {
                    try { choices.Add(LocalFont(file)); }
                    catch (Exception) { /* A missing or damaged font must not block opening notes. */ }
                }
            }
            var picker = Get<ComboBox>("fontPicker");
            loadingFonts = true;
            try
            {
                picker.ItemsSource = choices;
                var selected = choices.FirstOrDefault(c => c.Key == key) ?? choices[0];
                picker.SelectedItem = selected;
                SelectFont(selected);
            }
            finally { loadingFonts = false; }
        }

        void ImportFont(string source)
        {
            if (!IsFont(source)) throw new InvalidDataException("不支持该扩展名。");
            var glyph = new GlyphTypeface(new Uri(source));
            if (glyph.GlyphCount == 0) throw new InvalidDataException("字体文件无效。");
            string directory = Directory.CreateDirectory(PathOf("Fonts")).FullName;
            string file = Path.Combine(directory, Path.GetFileName(source));
            if (File.Exists(file))
            {
                if (!source.Equals(file, StringComparison.OrdinalIgnoreCase) &&
                    !File.ReadAllBytes(source).SequenceEqual(File.ReadAllBytes(file)))
                    throw new IOException("已有同名的不同字体，请给导入文件改名。");
            }
            else File.Copy(source, file);
            var choice = LocalFont(file);
            RefreshFonts(choice.Key);
            SaveSettings();
        }
    }
}
