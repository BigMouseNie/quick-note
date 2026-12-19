using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Threading;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        void LayoutDrawer(bool animate)
        {
            var body = Get<Grid>("body");
            bool side = !minimal && open && window.ActualWidth >= 545;
            Get<UIElement>("shade").Visibility = open && !side ? Visibility.Visible : Visibility.Collapsed;
            var margin = new Thickness(side ? Get<Border>("drawer").Width : 0, minimal ? 3 : 10, 0, 5);
            var from = body.Margin;
            body.BeginAnimation(FrameworkElement.MarginProperty, null);
            body.Margin = margin;
            if (animate && !from.Equals(margin))
                body.BeginAnimation(FrameworkElement.MarginProperty, new ThicknessAnimation(from, margin, TimeSpan.FromMilliseconds(215)) { EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut }, FillBehavior = FillBehavior.Stop });
        }

        void SetDrawerOpen(bool show)
        {
            EndNewNote();
            open = show;
            var drawer = Get<Border>("drawer");
            // Disabling the ListBox makes its Windows template paint an opaque background.
            ButtonByName("menu").SetResourceReference(Control.ForegroundProperty, show ? "Accent" : "Ink");
            UpdateDrawerLabel();
            drawer.IsHitTestVisible = show;
            KeyboardNavigation.SetTabNavigation(drawer, show ? KeyboardNavigationMode.Continue : KeyboardNavigationMode.None);
            capture = null;
            if (noteMenu != null) noteMenu.IsOpen = false;
            CancelRename();
            LayoutDrawer(true);
            var t = (TranslateTransform)Get<Border>("drawer").RenderTransform;
            t.BeginAnimation(TranslateTransform.XProperty, new DoubleAnimation(t.X, show ? 0 : -Get<Border>("drawer").Width, TimeSpan.FromMilliseconds(215)) { EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut } });
            if (show)
            {
                search.Clear();
                RefreshNotes();
                search.Focus();
            }
            else
                editor.Focus();
        }

        void RenderLineNumbers()
        {
            if (!lines.IsVisible || editor.LineCount < 1)
                return;
            int first = editor.GetFirstVisibleLineIndex(), last = editor.GetLastVisibleLineIndex();
            if (first < 0 || last < first)
                return;
            lines.Children.Clear();
            var viewport = editor.Template.FindName("PART_ContentHost", editor) as ScrollViewer;
            lines.Height = viewport == null ? double.NaN : viewport.ViewportHeight;
            lines.VerticalAlignment = VerticalAlignment.Top;
            string text = editor.Text;
            int num = LogicalLine(editor.GetCharacterIndexFromLineIndex(first)) + 1;
            lines.Width = Math.Max(42, (num + last - first).ToString().Length * editor.FontSize * .65 + 16);
            for (int i = first; i <= last; i++)
            {
                int p = editor.GetCharacterIndexFromLineIndex(i);
                if (p < 0 || (p > 0 && text[p - 1] != '\n'))
                    continue;
                Rect r = editor.GetRectFromCharacterIndex(p);
                if (r.IsEmpty)
                    continue;
                var label = new TextBlock
                {
                    Text = (num++).ToString(),
                    FontSize = editor.FontSize
                };
                label.SetResourceReference(TextBlock.ForegroundProperty, "Muted");
                Canvas.SetRight(label, 10);
                Canvas.SetTop(label, r.Top);
                lines.Children.Add(label);
            }
        }

        bool redrawPending;
        void QueueLineNumbers()
        {
            if (redrawPending || !lines.IsVisible)
                return;
            redrawPending = true;
            window.Dispatcher.BeginInvoke(new Action(delegate
            {
                redrawPending = false;
                RenderLineNumbers();
            }), DispatcherPriority.Loaded);
        }

        // Use hard line breaks for both the gutter and status bar, even when wrapping.
        readonly List<int> lineStarts = new List<int> { 0 };
        int wordCount;

        int LogicalLine(int offset)
        {
            int index = lineStarts.BinarySearch(offset);
            return index >= 0 ? index : Math.Max(0, ~index - 1);
        }

        void UpdateDocumentStats()
        {
            string text = editor.Text;
            lineStarts.Clear();
            lineStarts.Add(0);
            wordCount = 0;
            for (int i = 0; i < text.Length; i++)
            {
                if (text[i] == '\n')
                    lineStarts.Add(i + 1);
                if (!char.IsWhiteSpace(text[i]) && !char.IsLowSurrogate(text[i]))
                    wordCount++;
            }
            LabelByName("totalLines").Text = "共 " + lineStarts.Count + " 行";
            UpdatePosition();
        }

        void UpdatePosition()
        {
            int offset = editor.CaretIndex;
            int row = LogicalLine(offset);
            int column = offset - lineStarts[row] + 1;
            bool compact = window.ActualWidth < 540;
            LabelByName("position").Visibility = window.ActualWidth < 400 ? Visibility.Collapsed : Visibility.Visible;
            Get<UIElement>("appearanceInfo").Visibility = window.ActualWidth < 320 ? Visibility.Collapsed : Visibility.Visible;
            LabelByName("position").Text = compact
                ? (row + 1) + " 行 " + column + " 列"
                : "第 " + (row + 1) + " 行，第 " + column + " 列";
            LabelByName("totalLines").Visibility = compact ? Visibility.Collapsed : Visibility.Visible;
            string count = wordCount + " 字";
            if (editor.SelectionLength > 0)
            {
                int selected = 0;
                foreach (char c in editor.SelectedText)
                    if (!char.IsWhiteSpace(c) && !char.IsLowSurrogate(c))
                        selected++;
                count = compact ? selected + " / " + count : count + "  ·  已选 " + selected + " 字";
            }
            LabelByName("count").Text = count;
        }

        int opacityWheelDelta;

        void AdjustOpacity(int delta)
        {
            // Accumulate partial wheel ticks from precision touchpads.
            opacityWheelDelta += delta;
            int ticks = opacityWheelDelta / Mouse.MouseWheelDeltaForOneLine;
            opacityWheelDelta %= Mouse.MouseWheelDeltaForOneLine;
            if (ticks == 0) return;
            var slider = SliderByName("opacity");
            slider.Value = Math.Max(slider.Minimum, Math.Min(slider.Maximum, slider.Value + ticks * 5));
        }

        void BindEditor()
        {
            editor.PreviewMouseWheel += (s, e) =>
            {
                if (Keyboard.Modifiers == ModifierKeys.Shift && editor.TextWrapping == TextWrapping.NoWrap)
                {
                    editor.ScrollToHorizontalOffset(Math.Max(0, editor.HorizontalOffset - e.Delta * editor.FontSize / 30.0));
                    e.Handled = true;
                }
                else if (Keyboard.Modifiers == ModifierKeys.Control)
                {
                    AdjustOpacity(e.Delta);
                    e.Handled = true;
                }
            };
            timer.Tick += delegate
            {
                Save();
            };
            editor.TextChanged += delegate
            {
                UpdateDocumentStats();
                QueueLineNumbers();
                if (loading)
                    return;
                dirty = true;
                Status("待保存");
                timer.Stop();
                if (CheckByName("auto").IsChecked == true)
                    timer.Start();
            };
            lines.IsVisibleChanged += delegate
            {
                QueueLineNumbers();
            };
            editor.SizeChanged += delegate
            {
                QueueLineNumbers();
            };
            editor.AddHandler(ScrollViewer.ScrollChangedEvent, new ScrollChangedEventHandler(delegate
            {
                QueueLineNumbers();
            }));
            editor.SelectionChanged += delegate { UpdatePosition(); };
            UpdateDocumentStats();
        }
    }
}
