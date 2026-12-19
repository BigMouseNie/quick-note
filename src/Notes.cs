using System;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Controls;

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

        bool closeDrawerOnCancel;
        bool CreatingNote { get { return Get<StackPanel>("newBar").Visibility == Visibility.Visible; } }

        string SuggestedName()
        {
            string stem = "未命名";
            int i = 1;
            while (File.Exists(PathOf(stem + ".txt")) || Directory.Exists(PathOf(stem + ".txt")))
                stem = "未命名 " + (++i);
            return stem;
        }

        void BeginNewNote()
        {
            var field = Get<TextBox>("newName");
            if (CreatingNote) { field.Focus(); return; }
            closeDrawerOnCancel = !open;
            if (!open) SetDrawerOpen(true);
            CancelRename();
            Get<DockPanel>("browseBar").Visibility = Visibility.Collapsed;
            Get<StackPanel>("newBar").Visibility = Visibility.Visible;
            field.Text = SuggestedName();
            NewTip(null);
            field.Focus();
            field.SelectAll();
        }

        void NewTip(string error)
        {
            var tip = LabelByName("newTip");
            tip.Text = error ?? "按 Enter 创建，Esc 取消";
            tip.SetResourceReference(TextBlock.ForegroundProperty, error == null ? "Muted" : "Accent");
        }

        void EndNewNote()
        {
            Get<StackPanel>("newBar").Visibility = Visibility.Collapsed;
            Get<DockPanel>("browseBar").Visibility = Visibility.Visible;
        }

        void CancelNewNote()
        {
            if (closeDrawerOnCancel) SetDrawerOpen(false);
            else { EndNewNote(); search.Focus(); }
        }

        void ConfirmNewNote()
        {
            if (!CreatingNote) return;
            var field = Get<TextBox>("newName");
            string stem = field.Text.Trim();
            if (stem.EndsWith(".txt", StringComparison.OrdinalIgnoreCase))
                stem = stem.Substring(0, stem.Length - 4).Trim();
            if (stem.Length == 0 || stem.EndsWith(".") || stem.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0 ||
                System.Text.RegularExpressions.Regex.IsMatch(stem.Split('.')[0].TrimEnd().ToUpperInvariant(),
                    @"^(CON|PRN|AUX|NUL|COM[1-9¹²³]|LPT[1-9¹²³]|CONIN\$|CONOUT\$)$"))
            {
                NewTip("请输入有效的笔记名称");
                field.Focus();
                return;
            }
            if (PathOf(stem + ".txt").Length >= 260)
            {
                NewTip("名称过长，请缩短后再试");
                field.Focus();
                return;
            }
            CreateNote(stem + ".txt");
        }

        // Startup and deletion of the last note still need a usable blank editor.
        void NewNote()
        {
            CreateNote(SuggestedName() + ".txt");
        }

        void CreateNote(string file)
        {
            if (!Save()) return;
            try
            {
                using (File.Open(PathOf(file), FileMode.CreateNew)) { }
                cycle = null;
                LoadNote(file);
            }
            catch (Exception ex)
            {
                if (CreatingNote && (File.Exists(PathOf(file)) || Directory.Exists(PathOf(file))))
                {
                    NewTip("已有同名笔记，请换个名称");
                    Get<TextBox>("newName").Focus();
                }
                else Error(ex.Message);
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
