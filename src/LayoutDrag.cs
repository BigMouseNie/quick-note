using System;
using System.Linq;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;

namespace QuickNoteDesktop
{
    internal sealed partial class QuickNote
    {
        Button dragTile;
        Point dragOrigin;
        int highlightedZone = -1;

        void BindLayoutDrag()
        {
            var page = Get<StackPanel>("pageLayout");
            page.IsVisibleChanged += delegate { if (!page.IsVisible) CancelLayoutDrag(); };
            settingsWindow.Deactivated += delegate { CancelLayoutDrag(); };
            settingsWindow.PreviewMouseMove += (s, e) =>
            {
                if (dragTile == null) return;
                if (e.LeftButton != MouseButtonState.Pressed) { CancelLayoutDrag(); return; }
                UpdateLayoutDrag(e.GetPosition(Get<Canvas>("dragLayer")));
                e.Handled = true;
            };
            settingsWindow.PreviewMouseLeftButtonUp += (s, e) =>
            {
                if (dragTile == null) return;
                e.Handled = true;
                FinishLayoutDrag(e.GetPosition(Get<Canvas>("dragLayer")));
            };
            settingsWindow.LostMouseCapture += delegate
            {
                if (!settingsWindow.IsMouseCaptured) CancelLayoutDrag();
            };
        }

        Button LayoutTile(string name, bool preview = false)
        {
            var content = new StackPanel();
            content.Children.Add(HeaderIcon(name));
            if (!preview) content.Children.Add(new TextBlock { Text = HeaderNames[name], FontSize = 11,
                Margin = new Thickness(0, 3, 0, 0), HorizontalAlignment = HorizontalAlignment.Center });
            var tile = new Button { Tag = name, Content = content, Padding = new Thickness(0),
                Width = preview ? 26 : 52, Height = preview ? 24 : 38, Focusable = !preview,
                Cursor = Cursors.SizeAll, ToolTip = HeaderNames[name] + " · 拖动调整位置" };
            AutomationProperties.SetName(tile, HeaderNames[name]);
            tile.PreviewMouseLeftButtonDown += (s, e) =>
            {
                e.Handled = true;
                tile.Focus();
                if (!settingsWindow.CaptureMouse()) return;
                dragTile = tile;
                dragOrigin = e.GetPosition(Get<Canvas>("dragLayer"));
            };
            tile.KeyDown += (s, e) =>
            {
                int side = Array.FindIndex(headerGroups, g => g.Contains(name));
                int index = headerGroups[side].IndexOf(name);
                if (e.Key == Key.Left) MoveTile(name, side, Math.Max(0, index - 1));
                else if (e.Key == Key.Right) MoveTile(name, side, Math.Min(headerGroups[side].Count, index + 2));
                else if (e.Key == Key.Up && side > 0) MoveTile(name, side - 1, headerGroups[side - 1].Count);
                else if (e.Key == Key.Down && side < 2) MoveTile(name, side + 1, headerGroups[side + 1].Count);
                else return;
                e.Handled = true;
            };
            return tile;
        }

        // The insertion slot is measured before removing the source tile.
        void MoveTile(string name, int side, int slot)
        {
            var source = headerGroups.Single(g => g.Contains(name));
            var target = headerGroups[side];
            int index = source.IndexOf(name);
            if (source == target && index < slot) slot--;
            if (source == target && index == slot) return;
            source.RemoveAt(index);
            target.Insert(slot, name);
            ApplyHeader(true);
            ((Button)Get<StackPanel>("slots" + side).Children[slot]).Focus();
        }

        int DropSide(Point point, out int slot)
        {
            slot = 0;
            var layer = Get<Canvas>("dragLayer");
            if (!new Rect(layer.RenderSize).Contains(point)) return -1;
            var preview = Get<Border>("previewBar");
            Point local = layer.TranslatePoint(point, preview);
            bool onPreview = new Rect(preview.RenderSize).Contains(local);
            int side = -1;
            if (onPreview) side = local.X < preview.ActualWidth / 2 ? 0 : 1;
            else
            {
                for (int i = 0; i < 3; i++)
                {
                    var zone = Get<Border>("zone" + i);
                    if (new Rect(new Size(zone.ActualWidth, zone.ActualHeight)).Contains(layer.TranslatePoint(point, zone)))
                    {
                        side = i;
                        break;
                    }
                }
            }
            if (side < 0) return -1;
            var slots = Get<StackPanel>(onPreview ? (side == 0 ? "previewLeft" : "previewRight") : "slots" + side);
            double x = layer.TranslatePoint(point, slots).X;
            double edge = 0;
            foreach (Button tile in slots.Children)
            {
                if (x < edge + tile.ActualWidth / 2) break;
                edge += tile.ActualWidth;
                slot++;
            }
            var mark = Get<Border>("dropMark");
            mark.Height = onPreview ? 22 : 32;
            Point pos = slots.TranslatePoint(new Point(edge, onPreview ? 1 : 3), layer);
            Canvas.SetLeft(mark, pos.X - 1.5);
            Canvas.SetTop(mark, pos.Y);
            return side;
        }

        void UpdateLayoutDrag(Point point)
        {
            if (dragTile == null) return;
            var layer = Get<Canvas>("dragLayer");
            var ghost = Get<Border>("dragGhost");
            if (layer.Visibility != Visibility.Visible)
            {
                if (Math.Abs(point.X - dragOrigin.X) < SystemParameters.MinimumHorizontalDragDistance &&
                    Math.Abs(point.Y - dragOrigin.Y) < SystemParameters.MinimumVerticalDragDistance) return;
                dragTile.Opacity = 0.35;
                ghost.Child = HeaderIcon((string)dragTile.Tag);
                layer.Visibility = Visibility.Visible;
            }
            Canvas.SetLeft(ghost, point.X - 18);
            Canvas.SetTop(ghost, point.Y - 29);
            int slot;
            HighlightZone(DropSide(point, out slot));
        }

        void HighlightZone(int side)
        {
            if (highlightedZone == side) return;
            highlightedZone = side;
            for (int i = 0; i < 3; i++)
                Get<Border>("zone" + i).SetResourceReference(Border.BorderBrushProperty, side == i ? "Accent" : "Rule");
            Get<Border>("dropMark").Visibility = side >= 0 ? Visibility.Visible : Visibility.Collapsed;
        }

        void FinishLayoutDrag(Point point)
        {
            string name = (string)dragTile.Tag;
            int slot = 0;
            int side = Get<Canvas>("dragLayer").IsVisible ? DropSide(point, out slot) : -1;
            CancelLayoutDrag();
            if (side >= 0) MoveTile(name, side, slot);
        }

        void CancelLayoutDrag()
        {
            if (dragTile == null) return;
            var tile = dragTile;
            dragTile = null;
            tile.Opacity = 1;
            settingsWindow.ReleaseMouseCapture();
            Get<Canvas>("dragLayer").Visibility = Visibility.Hidden;
            HighlightZone(-1);
        }
    }
}
