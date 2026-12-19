using System;
using System.IO;
using System.Linq;
using System.Windows;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        string PathOf(string file)
        {
            return Path.Combine(root, file);
        }

        bool Save()
        {
            timer.Stop();
            if (!dirty)
                return true;
            try
            {
                string file = PathOf(current);
                if (!File.Exists(file) || File.ReadAllText(file, utf) != original)
                {
                    file = PathOf("恢复-" + Guid.NewGuid().ToString("N").Substring(0, 10) + ".txt");
                    using (var stream = File.Open(file, FileMode.CreateNew))
                    using (var writer = new StreamWriter(stream, utf))
                        writer.Write(editor.Text);
                    current = Path.GetFileName(file);
                    LabelByName("title").Text = current;
                    MarkRecent();
                    original = editor.Text;
                    dirty = false;
                    Status("外部文件变更 · 已另存副本");
                    if (!isTest)
                        MessageBox.Show(window, "原文件已变更或移走，当前内容已另存为 " + current, "QuickNote");
                    return true;
                }

                WorkspaceFiles.Write(file, editor.Text, utf);
                original = editor.Text;
                dirty = false;
                Status("✓  已保存到本地");
                return true;
            }
            catch (Exception ex)
            {
                Status("保存失败 · Ctrl+S 重试");
                Error(ex.Message);
                return false;
            }
        }

        void LoadNote(string file)
        {
            if (!Save())
                return;
            try
            {
                string data = File.ReadAllText(PathOf(file), utf);
                loading = true;
                editor.IsReadOnly = false;
                current = file;
                original = data;
                editor.IsUndoEnabled = false;
                editor.Text = data;
                editor.IsUndoEnabled = true;
                editor.CaretIndex = editor.Text.Length;
                editor.ScrollToEnd();
                editor.ScrollToHorizontalOffset(0);
                loading = false;
                LabelByName("title").Text = file;
                Status("✓  已保存到本地");
                SetDrawerOpen(false);
                MarkRecent();
            }
            catch (Exception ex)
            {
                loading = false;
                Error(ex.Message);
            }
        }

        void NewNote()
        {
            if (!Save())
                return;
            try
            {
                string n = "未命名.txt";
                int i = 1;
                while (File.Exists(PathOf(n)))
                    n = "未命名 " + (++i) + ".txt";
                using (File.Open(PathOf(n), FileMode.CreateNew))
                {
                }

                LoadNote(n);
            }
            catch (Exception ex)
            {
                Error(ex.Message);
            }
        }

        readonly System.Collections.Generic.List<string> recent = new System.Collections.Generic.List<string>();
        string[] cycle;
        void MarkRecent(string previous = null)
        {
            recent.RemoveAll(n => string.Equals(n, current, StringComparison.OrdinalIgnoreCase) || string.Equals(n, previous, StringComparison.OrdinalIgnoreCase));
            recent.Insert(0, current);
            SaveSettings();
        }

        string[] ListNotes()
        {
            var order = recent.Select((n, i) => new { n, i }).ToDictionary(x => x.n, x => x.i, StringComparer.OrdinalIgnoreCase);
            return Directory.GetFiles(root, "*.txt")
                .Where(f => Path.GetExtension(f).Equals(".txt", StringComparison.OrdinalIgnoreCase))
                .Select(Path.GetFileName)
                .OrderBy(n => order.ContainsKey(n) ? order[n] : int.MaxValue)
                .ThenByDescending(n => File.GetLastWriteTimeUtc(PathOf(n)))
                .ThenBy(n => n, StringComparer.OrdinalIgnoreCase)
                .ToArray();
        }

        bool Match(string f, string q)
        {
            if (f.IndexOf(q, StringComparison.OrdinalIgnoreCase) >= 0)
                return true;
            try
            {
                return (f == current ? editor.Text : File.ReadAllText(PathOf(f), utf)).IndexOf(q, StringComparison.OrdinalIgnoreCase) >= 0;
            }
            catch
            {
                return false;
            }
        }

        void RefreshNotes(string reveal = null)
        {
            CancelRename();
            try
            {
                string q = search.Text.Trim();
                var items = ListNotes().Where(f => Match(f, q)).ToArray();
                list.ItemsSource = items;
                list.SelectedItem = current;
                if (items.Length > 0)
                    list.ScrollIntoView(reveal != null && items.Contains(reveal) ? reveal : items[0]);
                Get<UIElement>("placeholder").Visibility = search.Text.Length == 0 ? Visibility.Visible : Visibility.Collapsed;
                LabelByName("hint").Text = q == "" ? "本地笔记  " + items.Length : "结果  " + items.Length;
            }
            catch (Exception ex)
            {
                Error(ex.Message);
            }
        }
    }
}
