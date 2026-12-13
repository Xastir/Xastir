/*
 *
 * XASTIR, Amateur Station Tracking and Information Reporting
 * Copyright (C) 2025-2026 The Xastir Group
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

/*
 * Test program for the pure dialog-placement helpers in
 * dialog_place_utils.c (no X server needed).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tests/test_framework.h"
#include "dialog_place_utils.h"

// A single 1280x1024 monitor at the origin.
static const dp_rect_t SMALL_SCREEN = {0, 0, 1280, 1024};

// Two monitors of different sizes: a smaller one below and to the left
// of a larger one, leaving gaps above the first and below the second.
static const dp_rect_t TWO_MONITORS[2] =
{
  {1440, 0,   1920, 1050},   // monitor 0: larger, right
  {0,    618, 1440, 870},    // monitor 1: smaller, lower left
};

/* ---------------------- dp_monitor_for_point ---------------------- */

// An empty monitor list gives -1.
int test_monitor_for_point_no_monitors(void)
{
  TEST_ASSERT(dp_monitor_for_point(NULL, 0, 100, 100) == -1,
              "n == 0 must return -1");
  TEST_PASS("dp_monitor_for_point: n == 0 returns -1");
}

// A point on the only monitor selects it.
int test_monitor_for_point_single_monitor_contains(void)
{
  TEST_ASSERT(dp_monitor_for_point(&SMALL_SCREEN, 1, 640, 512) == 0,
              "point inside the only monitor should return it");
  TEST_PASS("dp_monitor_for_point: single monitor containing the point");
}

// With two monitors, the one holding the point is selected.
int test_monitor_for_point_picks_containing_monitor(void)
{
  TEST_ASSERT(dp_monitor_for_point(TWO_MONITORS, 2, 1720, 109) == 0,
              "point inside monitor 0 should return monitor 0");
  TEST_ASSERT(dp_monitor_for_point(TWO_MONITORS, 2, 320, 640) == 1,
              "point inside monitor 1 should return monitor 1");
  TEST_PASS("dp_monitor_for_point: picks the monitor that contains the point");
}

// A point in a gap between monitors selects the nearest one.
int test_monitor_for_point_nearest_when_in_gap(void)
{
  int idx = dp_monitor_for_point(TWO_MONITORS, 2, 320, 139);

  TEST_ASSERT(idx == 1, "point in a gap between monitors should pick the nearest one");
  TEST_PASS("dp_monitor_for_point: nearest monitor when the point is in a gap");
}

// A far negative point still selects the nearest monitor.
int test_monitor_for_point_nearest_off_all_monitors(void)
{
  int idx = dp_monitor_for_point(TWO_MONITORS, 2, -5000, -5000);

  TEST_ASSERT(idx == 1, "negative/garbage position should still pick a real monitor (the nearest)");
  TEST_PASS("dp_monitor_for_point: nearest monitor for a negative/garbage position");
}

/* -------------------------- dp_cascade ----------------------------- */

// The first dialog goes to the main window corner + (20, 30).
int test_cascade_first_call_resets(void)
{
  int last_x = 0;
  int last_y = 0;
  int out_x, out_y;
  dp_rect_t main_win = {100, 100, 800, 600};

  dp_cascade(main_win, 0, &last_x, &last_y, &out_x, &out_y);

  TEST_ASSERT(out_x == 120, "first dialog goes to main_win.x + 20");
  TEST_ASSERT(out_y == 130, "first dialog goes to main_win.y + 30");
  TEST_ASSERT(last_x == 120 && last_y == 130, "cascade state is updated");
  TEST_PASS("dp_cascade: first call resets to main window + (20, 30)");
}

// Later dialogs step by (10, 20), then start over.
int test_cascade_advances_then_wraps(void)
{
  int last_x = 0;
  int last_y = 0;
  int out_x, out_y;
  dp_rect_t main_win = {100, 100, 800, 600};
  int i;

  // max_x = 100 + 800 - 160 = 740; max_y = 100 + 200 = 300.
  // Each call should step +10/+20 until it would come within 50 of
  // the limit, then reset back to (120, 130).
  dp_cascade(main_win, 0, &last_x, &last_y, &out_x, &out_y);   // (120, 130)
  TEST_ASSERT(out_x == 120 && out_y == 130, "call 1: initial position");

  dp_cascade(main_win, 0, &last_x, &last_y, &out_x, &out_y);   // (130, 150)
  TEST_ASSERT(out_x == 130 && out_y == 150, "call 2: one cascade step");

  // Keep stepping until the wrap: last_y reaches 250 on call 7
  // (130 + 6*20), and 250+50 > 300, so call 8 wraps back to
  // (120, 130).
  for (i = 0; i < 6; i++)
  {
    dp_cascade(main_win, 0, &last_x, &last_y, &out_x, &out_y);
  }
  // After 8 total calls, this is the one that wraps back to (120, 130).
  TEST_ASSERT(out_x == 120 && out_y == 130, "cascade wraps back to the initial position");
  TEST_PASS("dp_cascade: steps down/right, then wraps back to the start");
}

// With fixed_startup, the main window's corner is returned.
int test_cascade_fixed_startup_uses_main_window_corner(void)
{
  int last_x = 0;
  int last_y = 0;
  int out_x, out_y;
  dp_rect_t main_win = {1720, 109, 800, 600};

  dp_cascade(main_win, 1, &last_x, &last_y, &out_x, &out_y);

  TEST_ASSERT(out_x == main_win.x, "FIXED_DIALOG_STARTUP: dialog x is the main window's x");
  TEST_ASSERT(out_y == main_win.y, "FIXED_DIALOG_STARTUP: dialog y is the main window's y");
  TEST_PASS("dp_cascade: fixed_startup returns the main window's corner");
}

// A huge main window size cascades the same as 640x480.
int test_cascade_garbage_width_height_replaced(void)
{
  int last_x = 0;
  int last_y = 0;
  int out_x, out_y;
  dp_rect_t garbage_size = {0, 0, 65535, 65535};
  dp_rect_t replaced_size = {0, 0, DP_GARBAGE_WIDTH_REPLACEMENT, DP_GARBAGE_HEIGHT_REPLACEMENT};
  int last_x2 = 0;
  int last_y2 = 0;
  int out_x2, out_y2;

  dp_cascade(garbage_size, 0, &last_x, &last_y, &out_x, &out_y);
  dp_cascade(replaced_size, 0, &last_x2, &last_y2, &out_x2, &out_y2);

  TEST_ASSERT(out_x == out_x2 && out_y == out_y2,
              "a garbage width/height must give the same result as the 640x480 replacement");
  TEST_PASS("dp_cascade: oversized main window treated as 640x480");
}

/* --------------------------- dp_clamp ------------------------------ */

// A dialog already on the monitor is not moved.
int test_clamp_already_inside_unchanged(void)
{
  int x = 320;
  int y = 230;

  dp_clamp(SMALL_SCREEN, DP_DECORATION_TOP, DP_DECORATION_SIDE, 600, 400, &x, &y);

  TEST_ASSERT(x == 320 && y == 230, "a position already inside the monitor must not move");
  TEST_PASS("dp_clamp: position already on the monitor is left unchanged");
}

// A dialog above the monitor is moved fully onto it.
int test_clamp_pulls_onto_monitor(void)
{
  int x = 320;
  int y = 139;
  dp_rect_t small_mon = TWO_MONITORS[1];

  dp_clamp(small_mon, DP_DECORATION_TOP, DP_DECORATION_SIDE, 621, 478, &x, &y);

  TEST_ASSERT(x >= small_mon.x + DP_DECORATION_SIDE, "x must respect the left/side margin");
  TEST_ASSERT(y >= small_mon.y + DP_DECORATION_TOP, "y must leave room for the title bar");
  TEST_ASSERT(x + 621 <= small_mon.x + small_mon.w, "dialog must not run off the right edge");
  TEST_ASSERT(y + 478 + DP_DECORATION_TOP <= small_mon.y + small_mon.h,
              "the dialog and its title bar must not run off the bottom edge");
  TEST_PASS("dp_clamp: a position off all monitors is pulled onto the nearest one");
}

// A negative position is moved onto the monitor.
int test_clamp_negative_position(void)
{
  int x = -32768;
  int y = -200;

  dp_clamp(SMALL_SCREEN, DP_DECORATION_TOP, DP_DECORATION_SIDE, 600, 400, &x, &y);

  TEST_ASSERT(x >= SMALL_SCREEN.x && x + 600 <= SMALL_SCREEN.x + SMALL_SCREEN.w,
              "negative x must be clamped onto the monitor");
  TEST_ASSERT(y >= SMALL_SCREEN.y && y + 400 <= SMALL_SCREEN.y + SMALL_SCREEN.h,
              "negative y must be clamped onto the monitor");
  TEST_PASS("dp_clamp: a negative/garbage position is clamped onto a monitor");
}

// An oversized dialog is put at the corner, inside the margins.
int test_clamp_dialog_bigger_than_monitor_pinned_with_margin(void)
{
  int x = 0;
  int y = 0;

  dp_clamp(SMALL_SCREEN, DP_DECORATION_TOP, DP_DECORATION_SIDE, 2000, 2000, &x, &y);

  TEST_ASSERT(x == SMALL_SCREEN.x + DP_DECORATION_SIDE, "oversized dialog x pinned at side margin");
  TEST_ASSERT(y == SMALL_SCREEN.y + DP_DECORATION_TOP, "oversized dialog y pinned at top margin");
  TEST_PASS("dp_clamp: oversized dialog pinned to the corner with decoration margin");
}

/* ---------------------------- dp_fit -------------------------------- */

// A dialog of unknown size asked for below and right of the monitor is
// left with part of it showing.
int test_clamp_unknown_size_stays_visible(void)
{
  int x = 5000;
  int y = 5000;

  dp_clamp(SMALL_SCREEN, DP_DECORATION_TOP, DP_DECORATION_SIDE, 0, 0, &x, &y);

  TEST_ASSERT(x == SMALL_SCREEN.w - DP_MIN_VISIBLE - DP_DECORATION_SIDE,
              "x must leave part of the dialog on the monitor");
  TEST_ASSERT(y == SMALL_SCREEN.h - DP_MIN_VISIBLE - DP_DECORATION_TOP,
              "y must leave part of the dialog on the monitor");
  TEST_PASS("dp_clamp: a dialog of unknown size stays visible");
}

// A dialog of any height, shrunk and then clamped, leaves the frame on
// the monitor whether its position is that of the frame or the contents.
int test_fit_then_clamp_keeps_frame_on_monitor(void)
{
  int form_h;

  for (form_h = 900; form_h <= 1100; form_h++)
  {
    int w, h, max_w, max_h;
    int x = 5000;
    int y = 5000;

    dp_fit(SMALL_SCREEN, 600, form_h, &w, &h, &max_w, &max_h);
    dp_clamp(SMALL_SCREEN, DP_DECORATION_TOP, DP_DECORATION_SIDE, w, h, &x, &y);

    TEST_ASSERT(y >= DP_DECORATION_TOP, "room above for a title bar");
    TEST_ASSERT(y + h + DP_DECORATION_TOP <= SMALL_SCREEN.h,
                "room below for a frame starting at the position");
  }
  TEST_PASS("dp_fit/dp_clamp: the whole frame stays on the monitor");
}

// A dialog that fits gets the form size + 10 and isn't shrunk.
int test_fit_small_dialog_unchanged(void)
{
  int w, h, max_w, max_h;
  int shrunk = dp_fit(SMALL_SCREEN, 600, 400, &w, &h, &max_w, &max_h);

  TEST_ASSERT(!shrunk, "a dialog that fits must not be reported as shrunk");
  TEST_ASSERT(w == 610 && h == 410, "size is form size + 10, with no shrinking");
  TEST_ASSERT(max_w == 610 && max_h == 410, "max size equals form size + 10");
  TEST_PASS("dp_fit: a dialog that fits gets the form size + 10");
}

// An oversized dialog is shrunk in both dimensions.
int test_fit_shrinks_oversized_dialog(void)
{
  int w, h, max_w, max_h;
  int shrunk = dp_fit(SMALL_SCREEN, 2000, 2000, &w, &h, &max_w, &max_h);

  TEST_ASSERT(shrunk, "an oversized dialog must be reported as shrunk");
  TEST_ASSERT(w == (SMALL_SCREEN.w - 2 * DP_DECORATION_SIDE), "width leaves room for the frame");
  TEST_ASSERT(h == (SMALL_SCREEN.h - 2 * DP_DECORATION_TOP), "height leaves room for the frame");
  TEST_ASSERT(max_w == 2010 && max_h == 2010, "max size is still the original form size + 10");
  TEST_PASS("dp_fit: oversized dialog shrinks in both dimensions");
}

// Only the dimension that does not fit is shrunk.
int test_fit_shrinks_only_the_oversized_dimension(void)
{
  int w, h, max_w, max_h;
  int shrunk = dp_fit(SMALL_SCREEN, 2000, 400, &w, &h, &max_w, &max_h);

  TEST_ASSERT(shrunk, "width-only overflow must still be reported as shrunk");
  TEST_ASSERT(w == (SMALL_SCREEN.w - 2 * DP_DECORATION_SIDE), "width shrinks");
  TEST_ASSERT(h == 410, "height is untouched when it already fits");
  TEST_PASS("dp_fit: shrinks only the dimension that doesn't fit");
}

/* ------------------------- dp_startup_size --------------------------- */

// First start sizes the window to 70% of the monitor.
int test_startup_size_first_start_uses_70_percent(void)
{
  int w, h;

  dp_startup_size(SMALL_SCREEN, 1, 590, 420, 590, 420,
                   DP_DECORATION_TOP, DP_DECORATION_SIDE, &w, &h);

  TEST_ASSERT(w == 896, "70%% of 1280 is 896");
  TEST_ASSERT(h == 716, "70%% of 1024 is 716 (truncated)");
  TEST_PASS("dp_startup_size: first start on a 1280x1024 monitor uses 70%");
}

// First start on a small monitor uses the minimum size.
int test_startup_size_first_start_enforces_minimum(void)
{
  int w, h;
  dp_rect_t tiny = {0, 0, 800, 480};

  dp_startup_size(tiny, 1, 590, 420, 590, 420,
                   DP_DECORATION_TOP, DP_DECORATION_SIDE, &w, &h);

  TEST_ASSERT(w == 590, "70%% of 800 (560) is below the minimum, so 590 is used");
  TEST_ASSERT(h == 420, "70%% of 480 (336) is below the minimum, so 420 is used");
  TEST_PASS("dp_startup_size: first start on a tiny monitor enforces the minimum");
}

// A saved size that fits is kept.
int test_startup_size_saved_that_fits_unchanged(void)
{
  int w, h;

  dp_startup_size(SMALL_SCREEN, 0, 900, 700, 590, 420,
                   DP_DECORATION_TOP, DP_DECORATION_SIDE, &w, &h);

  TEST_ASSERT(w == 900 && h == 700, "a saved size that fits the monitor is left alone");
  TEST_PASS("dp_startup_size: saved size that fits is unchanged");
}

// A saved size too big for the monitor is reduced.
int test_startup_size_saved_too_big_shrinks_to_monitor(void)
{
  int w, h;
  dp_rect_t small_mon = TWO_MONITORS[1];

  dp_startup_size(small_mon, 0, 1920, 1050, 590, 420,
                   DP_DECORATION_TOP, DP_DECORATION_SIDE, &w, &h);

  TEST_ASSERT(w == small_mon.w - DP_DECORATION_SIDE, "saved width too big for the monitor is reduced to fit");
  TEST_ASSERT(h + DP_MAIN_WINDOW_EXTRA_HEIGHT + DP_DECORATION_TOP == small_mon.h,
              "the whole window, not just the map area, must fit the monitor");
  TEST_PASS("dp_startup_size: saved size too big for the current monitor is reduced");
}

typedef struct
{
  const char *name;
  int (*func)(void);
} test_case_t;

// Run the single test named on the command line.
//
// Arguments:
//   argc  argument count
//   argv  argv[1] is the name of the test to run
//
// Returns the test's result (0 pass, 1 fail), or 1 if no test name or
// an unknown one was given.
int main(int argc, char *argv[])
{
  test_case_t tests[] =
  {
    {"fit_then_clamp_keeps_frame_on_monitor", test_fit_then_clamp_keeps_frame_on_monitor},
    {"clamp_unknown_size_stays_visible", test_clamp_unknown_size_stays_visible},
    {"monitor_for_point_no_monitors", test_monitor_for_point_no_monitors},
    {"monitor_for_point_single_monitor_contains", test_monitor_for_point_single_monitor_contains},
    {"monitor_for_point_picks_containing_monitor", test_monitor_for_point_picks_containing_monitor},
    {"monitor_for_point_nearest_when_in_gap", test_monitor_for_point_nearest_when_in_gap},
    {"monitor_for_point_nearest_off_all_monitors", test_monitor_for_point_nearest_off_all_monitors},
    {"cascade_first_call_resets", test_cascade_first_call_resets},
    {"cascade_advances_then_wraps", test_cascade_advances_then_wraps},
    {"cascade_fixed_startup_uses_main_window_corner", test_cascade_fixed_startup_uses_main_window_corner},
    {"cascade_garbage_width_height_replaced", test_cascade_garbage_width_height_replaced},
    {"clamp_already_inside_unchanged", test_clamp_already_inside_unchanged},
    {"clamp_pulls_onto_monitor", test_clamp_pulls_onto_monitor},
    {"clamp_negative_position", test_clamp_negative_position},
    {"clamp_dialog_bigger_than_monitor_pinned_with_margin", test_clamp_dialog_bigger_than_monitor_pinned_with_margin},
    {"fit_small_dialog_unchanged", test_fit_small_dialog_unchanged},
    {"fit_shrinks_oversized_dialog", test_fit_shrinks_oversized_dialog},
    {"fit_shrinks_only_the_oversized_dimension", test_fit_shrinks_only_the_oversized_dimension},
    {"startup_size_first_start_uses_70_percent", test_startup_size_first_start_uses_70_percent},
    {"startup_size_first_start_enforces_minimum", test_startup_size_first_start_enforces_minimum},
    {"startup_size_saved_that_fits_unchanged", test_startup_size_saved_that_fits_unchanged},
    {"startup_size_saved_too_big_shrinks_to_monitor", test_startup_size_saved_too_big_shrinks_to_monitor},
    {NULL, NULL}
  };

  if (argc < 2)
  {
    fprintf(stderr, "Usage: %s <test name>\n", argv[0]);
    fprintf(stderr, "Available tests: \n");
    for (int i = 0; tests[i].name != NULL; i++)
    {
      fprintf(stderr, "  %s\n", tests[i].name);
    }
    return 1;
  }

  const char *test_name = argv[1];

  for (int i = 0; tests[i].name != NULL; i++)
  {
    if (strcmp(test_name, tests[i].name) == 0)
    {
      return tests[i].func();
    }
  }

  fprintf(stderr, "Unknown test: %s\n", test_name);
  return 1;
}
