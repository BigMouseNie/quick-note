using System;
using System.IO;

using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Media;
using Microsoft.VisualBasic.FileIO;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        ListBoxItem renameRow;
        TextBox name;
        ContextMenu noteMenu;

        void BindNoteActions()
        {
            list.AddHandler(Button.ClickEvent, new RoutedEventHandler(OnNoteAction));
            list.PreviewMouseRightButtonDown += (sender, e) =>
            {
                var row = ItemsControl.ContainerFromElement(list, e.OriginalSource as DependencyObject) as ListBoxItem;
                if (row == null || row == renameRow) return;
                e.Handled = true;
                ShowNoteMenu(row, true);
            };
        }

        void OnNoteAction(object sender, RoutedEventArgs e)
        {
            var button = e.OriginalSource as Button;
            if (button == null) return;
            var row = ItemsControl.ContainerFromElement(list, button) as ListBoxItem;
            if (row == null) return;
            e.Handled = true;
            switch (button.Tag as string)
            {
                case "open": LoadNote((string)row.Content); break;
                case "more": ShowNoteMenu(row, false); break;
                case "confirm": Rename(); break;
                case "cancel": CancelRename(); search.Focus(); break;
            }
        }

        ContextMenu ShowNoteMenu(ListBoxItem row, bool atMouse)
        {
            EndNewNote();
            CancelRename();
            string target = (string)row.Content;
            var menu = new ContextMenu
            {
                Template = (ControlTemplate)window.Resources["NoteMenu"],
                PlacementTarget = row,
                Placement = atMouse ? PlacementMode.MousePoint : PlacementMode.Bottom,
                Background = (Brush)window.Resources["Paper"],
                Foreground = (Brush)window.Resources["Ink"],
                BorderBrush = (Brush)window.Resources["Rule"],
                FontFamily = window.FontFamily,
                FontSize = 13,
                MinWidth = 146
            };
            AddAction(menu, "重命名", "\uE70F", () => BeginRename(target));
            AddAction(menu, "创建副本", "\uE8C8", () => DuplicateNote(target));
            AddAction(menu, "打开文件位置", "\uE8B7", () =>
                System.Diagnostics.Process.Start("explorer.exe", "/select,\"" + PathOf(target) + "\""));
            menu.Items.Add(new Separator());
            AddAction(menu, "删除", "\uE74D", () => DeleteNote(target));
            noteMenu = menu;
            menu.Closed += delegate { if (noteMenu == menu) noteMenu = null; };
            menu.IsOpen = true;
            return menu;
        }

        void AddAction(ContextMenu menu, string title, string glyph, Action action)
        {
            var item = new MenuItem
            {
                Template = (ControlTemplate)window.Resources["NoteCommand"],
                Background = (Brush)window.Resources["Tint"],
                Foreground = (Brush)window.Resources["Ink"],
                Header = title,
                Icon = new TextBlock { Text = glyph, FontFamily = new FontFamily("Segoe MDL2 Assets") }
            };
            item.Click += delegate
            {
                menu.IsOpen = false;
                try { action(); }
                catch (Exception ex) { Error(ex.Message); }
            };
            menu.Items.Add(item);
        }

        void CancelRename()
        {
            if (renameRow == null) return;
            RowPart("display").Visibility = Visibility.Visible;
            RowPart("editing").Visibility = Visibility.Collapsed;
            renameRow = null;
            name = null;
        }

        FrameworkElement RowPart(string part)
        {
            return (FrameworkElement)renameRow.Template.FindName(part, renameRow);
        }

        void BeginRename(string target = null)
        {
            EndNewNote();
            CancelRename();
            target = target ?? current;
            if (!list.Items.Contains(target)) search.Clear();
            if (!list.Items.Contains(target)) return;
            list.ScrollIntoView(target);
            list.UpdateLayout();
            renameRow = (ListBoxItem)list.ItemContainerGenerator.ContainerFromItem(target);
            if (renameRow == null) return;
            renameRow.ApplyTemplate();
            RowPart("display").Visibility = Visibility.Collapsed;
            RowPart("editing").Visibility = Visibility.Visible;
            name = (TextBox)RowPart("inlineName");
            name.Text = Path.GetFileNameWithoutExtension(target);
            name.Focus();
            name.SelectAll();
        }

        void Rename()
        {
            if (renameRow == null) return;
            string target = (string)renameRow.Content;
            string stem = name.Text.Trim();
            if (stem.EndsWith(".txt", StringComparison.OrdinalIgnoreCase))
                stem = stem.Substring(0, stem.Length - 4).Trim();
            if (stem.Length == 0 || stem.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0 || stem.EndsWith("."))
            {
                Error("请输入有效的笔记名称");
                return;
            }

            string next = stem + ".txt";
            if (next == target) { CancelRename(); search.Focus(); return; }
            if (!next.Equals(target, StringComparison.OrdinalIgnoreCase) && File.Exists(PathOf(next)))
            {
                Error("已经有同名笔记，请换一个名称。");
                return;
            }
            // Never reload the editor or mark a background note as recently opened.
            try { File.Move(PathOf(target), PathOf(next)); }
            catch (Exception ex) { Error(ex.Message); return; }
            if (current == target)
            {
                current = next;
                LabelByName("title").Text = next;
            }
            var comparison = StringComparison.OrdinalIgnoreCase;
            recent.RemoveAll(n => n.Equals(next, comparison) && !n.Equals(target, comparison));
            int index = recent.FindIndex(n => n.Equals(target, comparison));
            if (index >= 0) recent[index] = next;
            cycle = null;
            SaveSettings();
            RefreshNotes(next);
            search.Focus();
        }

        void DuplicateNote(string target)
        {
            string stem = Path.GetFileNameWithoutExtension(target) + " - 副本";
            string copy = stem + ".txt";
            for (int i = 2; File.Exists(PathOf(copy)); i++)
                copy = stem + " " + i + ".txt";
            if (target == current)
            {
                using (var stream = File.Open(PathOf(copy), FileMode.CreateNew))
                using (var writer = new StreamWriter(stream, utf))
                    writer.Write(editor.Text);
            }
            else File.Copy(PathOf(target), PathOf(copy));
            cycle = null;
            RefreshNotes(copy);
        }

        void DeleteNote(string target)
        {
            if (MessageBox.Show(window, "确定将「" + target + "」移到回收站吗？", "删除笔记",
                MessageBoxButton.YesNo, MessageBoxImage.Warning, MessageBoxResult.No) != MessageBoxResult.Yes) return;
            if (target == current && (!Save() || current != target)) return;
            FileSystem.DeleteFile(PathOf(target), UIOption.OnlyErrorDialogs, RecycleOption.SendToRecycleBin);
            if (File.Exists(PathOf(target))) return;
            recent.RemoveAll(n => n.Equals(target, StringComparison.OrdinalIgnoreCase));
            cycle = null;
            if (current == target)
            {
                var files = ListNotes();
                if (files.Length == 0) NewNote();
                else LoadNote(files[0]);
                SetDrawerOpen(true);
            }
            else
            {
                SaveSettings();
                RefreshNotes();
            }
        }
    }
}
