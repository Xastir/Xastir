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

#ifndef __XASTIR_DIALOG_PLACE_UTILS_H
#define __XASTIR_DIALOG_PLACE_UTILS_H

// Pure (no X server needed) helpers used to keep dialogs on a
// visible monitor.

// A monitor or other rectangle, in root-window coordinates.
typedef struct
{
  int x, y, w, h;
} dp_rect_t;

// Decoration allowance used when clamping/fitting a dialog against a
// monitor: "top" is room for the title bar, "side" is room for the
// left/right window-manager borders.  Measured experimentally on one
// Linux window manager; your mileage may vary based on window
// manager and fonts selected.
#define DP_DECORATION_TOP  27
#define DP_DECORATION_SIDE 6

// Height of the main window beyond its map area (menu and status bars).
// The configured screen height is that of the map area only.
#define DP_MAIN_WINDOW_EXTRA_HEIGHT 60

// How much of a dialog whose size isn't known yet is kept on the
// monitor, in each direction.
#define DP_MIN_VISIBLE 50

// A main window wider or taller than these limits is treated as the
// replacement size when working out how far dialogs cascade.
#define DP_GARBAGE_WIDTH_LIMIT   1280
#define DP_GARBAGE_HEIGHT_LIMIT  1024
#define DP_GARBAGE_WIDTH_REPLACEMENT   640
#define DP_GARBAGE_HEIGHT_REPLACEMENT  480

// The functions below are documented where they are defined, in
// dialog_place_utils.c.

// Find the monitor containing, or nearest to, a point.
int dp_monitor_for_point(const dp_rect_t *mons, int n, int x, int y);

// Work out where the next cascaded dialog goes.
void dp_cascade(dp_rect_t main_win, int fixed_startup,
                int *last_x, int *last_y, int *out_x, int *out_y);

// Move a dialog so that it lies inside a monitor.
void dp_clamp(dp_rect_t mon, int top, int side,
              int w, int h, int *x, int *y);

// Work out a dialog's size on a monitor.
int dp_fit(dp_rect_t mon, int form_w, int form_h,
           int *w, int *h, int *max_w, int *max_h);

// Work out the main window's startup size.
void dp_startup_size(dp_rect_t mon, int first_start,
                      int saved_w, int saved_h,
                      int min_w, int min_h,
                      int top, int side,
                      int *out_w, int *out_h);

#endif // __XASTIR_DIALOG_PLACE_UTILS_H
