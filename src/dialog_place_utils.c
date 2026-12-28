/*
 *
 * XASTIR, Amateur Station Tracking and Information Reporting
 * Copyright (C) 1999,2000  Frank Giannandrea
 * Copyright (C) 2000-2026 The Xastir Group
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
 *
 * Look at the README for more information on the program.
 */

#ifdef HAVE_CONFIG_H
  #include "config.h"
#endif  // HAVE_CONFIG_H

#include "dialog_place_utils.h"

// Find the monitor that contains a point, or failing that the monitor
// whose closest edge is nearest to it.
//
// Arguments:
//   mons  array of monitor rectangles, in root-window coordinates
//   n     number of entries in mons
//   x, y  the point to look up; may be off every monitor
//
// Returns the index into mons of the chosen monitor, or -1 if n is
// zero or less.
//
int dp_monitor_for_point(const dp_rect_t *mons, int n, int x, int y)
{
  int i;
  int best = -1;
  long best_dist = 0;

  if (n <= 0)
  {
    return(-1);
  }

  // First choice: a monitor that actually contains the point.
  for (i = 0; i < n; i++)
  {
    if (x >= mons[i].x && x < mons[i].x + mons[i].w
        && y >= mons[i].y && y < mons[i].y + mons[i].h)
    {
      return(i);
    }
  }

  // No monitor contains it (off all monitors, in a gap between
  // them, or a garbage position): pick the one nearest to it,
  // measured to its closest edge.
  for (i = 0; i < n; i++)
  {
    long dx = 0;
    long dy = 0;
    long dist;

    if (x < mons[i].x)
    {
      dx = mons[i].x - x;
    }
    else if (x >= mons[i].x + mons[i].w)
    {
      dx = x - (mons[i].x + mons[i].w - 1);
    }

    if (y < mons[i].y)
    {
      dy = mons[i].y - y;
    }
    else if (y >= mons[i].y + mons[i].h)
    {
      dy = y - (mons[i].y + mons[i].h - 1);
    }

    dist = (dx * dx) + (dy * dy);

    if (best == -1 || dist < best_dist)
    {
      best = i;
      best_dist = dist;
    }
  }

  return(best);
}



// Work out where the next dialog goes. Each dialog is offset a little
// down and right of the previous one, starting over near the main
// window's corner once the offsets have travelled too far. The result
// is not checked against any monitor; see dp_clamp().
//
// Arguments:
//   main_win        main window position and size
//   fixed_startup   nonzero to put the dialog at the main window's
//                   top-left corner instead of the cascaded position
//   last_x, last_y  in: position of the previous cascade step
//                   out: position of this step (updated even when
//                   fixed_startup is set)
//   out_x, out_y    out: position to give the dialog
//
// Returns nothing.
//
void dp_cascade(dp_rect_t main_win, int fixed_startup,
                int *last_x, int *last_y, int *out_x, int *out_y)
{
  int x = main_win.x;
  int y = main_win.y;
  int wd = main_win.w;
  int ht = main_win.h;
  int max_x, max_y;

  // An implausibly large main window size would let the cascade run a
  // very long way, so substitute a modest one.
  if (wd > DP_GARBAGE_WIDTH_LIMIT)
  {
    wd = DP_GARBAGE_WIDTH_REPLACEMENT;
  }

  if (ht > DP_GARBAGE_HEIGHT_LIMIT)
  {
    ht = DP_GARBAGE_HEIGHT_REPLACEMENT;
  }

  max_x = x + wd - (wd / 5);
  max_y = y + ht / 3;

  // Check for proper values for last stored position
  if (   (*last_x < x)
         || (*last_y < y)
         || (*last_x > max_x)
         || (*last_y > max_y) )
  {
    *last_x = x + 20;  // Go to initial position again
    *last_y = y + 30;  // Go to initial position again
  }
  else
  {
    *last_x += 10;     // Increment slightly for next dialog
    *last_y += 20;     // Increment slightly for next dialog
  }

  if ((*last_y + 50) > max_y)
  {
    *last_x = x + 20;  // Go to initial position again
    *last_y = y + 30;  // Go to initial position again
  }

  if ((*last_x + 50) > max_x)
  {
    *last_x = x + 20;  // Go to initial position again
    *last_y = y + 30;  // Go to initial position again
  }

  if (fixed_startup)
  {
    *out_x = x;
    *out_y = y;
  }
  else
  {
    *out_x = *last_x;
    *out_y = *last_y;
  }
}



// Move a dialog so that it lies inside a monitor, leaving room for the
// window manager's title bar and borders. A window manager may take a
// requested position to be that of the frame or of the contents, so room
// is left both above the position and below the contents. A dialog that
// already fits is not moved. One too big for the monitor is put at the
// monitor's top-left corner, inside the same margins.
//
// Arguments:
//   mon   the monitor to keep the dialog on
//   top   pixels of title bar to allow for, at the top and bottom edges
//   side  pixels to leave inside the left and right edges (borders)
//   w, h  dialog size; pass 0, 0 if it isn't known yet. Sizes under
//         DP_MIN_VISIBLE are treated as DP_MIN_VISIBLE.
//   x, y  in: requested position, out: adjusted position
//
// Returns nothing.
//
void dp_clamp(dp_rect_t mon, int top, int side,
              int w, int h, int *x, int *y)
{
  int min_x = mon.x + side;
  int min_y = mon.y + top;
  int max_x, max_y;

  // Keep part of the dialog showing even when its size isn't known.
  if (w < DP_MIN_VISIBLE)
  {
    w = DP_MIN_VISIBLE;
  }

  if (h < DP_MIN_VISIBLE)
  {
    h = DP_MIN_VISIBLE;
  }

  max_x = mon.x + mon.w - w - side;
  max_y = mon.y + mon.h - h - top;

  // Dialog too big for mon even with no margin at all: pin to the
  // corner, still leaving room for the title bar/borders so it can
  // be grabbed and moved.
  if (max_x < min_x)
  {
    max_x = min_x;
  }

  if (max_y < min_y)
  {
    max_y = min_y;
  }

  if (*x < min_x)
  {
    *x = min_x;
  }
  else if (*x > max_x)
  {
    *x = max_x;
  }

  if (*y < min_y)
  {
    *y = min_y;
  }
  else if (*y > max_y)
  {
    *y = max_y;
  }
}



// Work out a dialog's size from the size of its form, shrinking any
// dimension that doesn't fit the monitor (which brings up the
// scrollbars).
//
// Arguments:
//   mon             the monitor the dialog has to fit on
//   form_w, form_h  size of the dialog's form, without decorations
//   w, h            out: size to give the dialog
//   max_w, max_h    out: maximum size to give the dialog
//
// Returns the number of dimensions that had to shrink (0, 1 or 2). If
// nonzero, the caller should move the dialog to the monitor's corner.
//
int dp_fit(dp_rect_t mon, int form_w, int form_h,
           int *w, int *h, int *max_w, int *max_h)
{
  int set_to_origin = 0;

  // Find smaller of the two heights:
  // If dialog height is larger than mon, make smaller which also
  // activates the scrollbars.
  if ( (form_h + 10 + 2 * DP_DECORATION_TOP) > mon.h)
  {
    *h = mon.h - 2 * DP_DECORATION_TOP;
    set_to_origin++;
  }
  else      // Dialog fits within mon.
  {
    *h = form_h + 10;
  }

  // Find smaller of the two widths:
  // If dialog width is larger than mon, make smaller which also
  // activates the scrollbars.
  if ( (form_w + 10 + 2 * DP_DECORATION_SIDE) > mon.w)
  {
    *w = mon.w - 2 * DP_DECORATION_SIDE;
    set_to_origin++;
  }
  else      // Dialog fits within mon.
  {
    *w = form_w + 10;
  }

  *max_w = form_w + 10;
  *max_h = form_h + 10;

  return(set_to_origin);
}



// Work out the main window's startup size. On first start it is 70% of
// the monitor, but no smaller than min_w x min_h. Otherwise it is the
// saved size, reduced only where the window wouldn't fit the monitor.
// Heights are those of the map area; the whole window is
// DP_MAIN_WINDOW_EXTRA_HEIGHT taller.
//
// Arguments:
//   mon               the monitor the window should fit on
//   first_start       nonzero if no size has been chosen yet
//   saved_w, saved_h  size from the configuration (unused on first
//                     start)
//   min_w, min_h      minimum size (used only on first start)
//   top, side         decoration allowance subtracted when reducing a
//                     saved size
//   out_w, out_h      out: size to give the main window
//
// Returns nothing.
//
void dp_startup_size(dp_rect_t mon, int first_start,
                      int saved_w, int saved_h,
                      int min_w, int min_h,
                      int top, int side,
                      int *out_w, int *out_h)
{
  if (first_start)
  {
    *out_w = (int)(mon.w * 0.70);
    *out_h = (int)(mon.h * 0.70);

    if (*out_w < min_w)
    {
      *out_w = min_w;
    }

    if (*out_h < min_h)
    {
      *out_h = min_h;
    }
  }
  else
  {
    *out_w = saved_w;
    *out_h = saved_h;

    // Only shrink a saved size that no longer fits the current
    // monitor (for example, saved on a larger external monitor that
    // isn't connected this time).
    if ( (*out_w + side) > mon.w)
    {
      *out_w = mon.w - side;
    }

    if ( (*out_h + DP_MAIN_WINDOW_EXTRA_HEIGHT + top) > mon.h)
    {
      *out_h = mon.h - DP_MAIN_WINDOW_EXTRA_HEIGHT - top;
    }
  }
}
