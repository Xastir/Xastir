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

/*
 * Tests for the default font sets in font_defaults_utils.c.
 */

#include <stdio.h>
#include <string.h>

#include "xastir.h"
#include "font_defaults_utils.h"
#include "tests/test_framework.h"

int test_bitmap(void)
{
  int i;

  TEST_ASSERT(strcmp(default_font_name(FONT_SYSTEM, FONT_AA_NONE), "fixed") == 0, "menu font");
  TEST_ASSERT(strcmp(default_font_name(FONT_STATION, FONT_AA_NONE), "fixed") == 0, "station font");
  TEST_ASSERT(strcmp(default_font_name(FONT_TINY, FONT_AA_NONE),
                     "-adobe-helvetica-medium-r-normal--8-*-*-*-*-*-iso8859-1") == 0, "tiny map font");
  for (i = 0; i < FONT_MAX; i++)
  {
    TEST_ASSERT(strstr(default_font_name(i, FONT_AA_NONE), ":size=") == NULL, "should be a core X font");
  }
  TEST_PASS("font_defaults: bitmap set is the original core X fonts");
}

int test_antialiased(void)
{
  int i;

  for (i = 0; i < FONT_MAX; i++)
  {
    int is_aa = strstr(default_font_name(i, FONT_AA_MAP | FONT_AA_MENU), ":size=") != NULL;

    TEST_ASSERT(is_aa == (i != FONT_ATV_ID), "wrong kind of font");
  }
  TEST_PASS("font_defaults: antialiased set covers all but the ATV ID");
}

int test_partial(void)
{
  TEST_ASSERT(strcmp(default_font_name(FONT_SYSTEM, FONT_AA_MAP), "fixed") == 0, "menu needs Xft");
  TEST_ASSERT(strstr(default_font_name(FONT_STATION, FONT_AA_MAP), ":size=") != NULL, "station needs Cairo");
  TEST_ASSERT(strstr(default_font_name(FONT_SYSTEM, FONT_AA_MENU), ":size=") != NULL, "menu needs Xft");
  TEST_ASSERT(strcmp(default_font_name(FONT_STATION, FONT_AA_MENU), "fixed") == 0, "station needs Cairo");
  TEST_PASS("font_defaults: map and menu fonts are independent");
}

int test_out_of_range(void)
{
  TEST_ASSERT(strcmp(default_font_name(-1, FONT_AA_MAP), "fixed") == 0, "below range");
  TEST_ASSERT(strcmp(default_font_name(FONT_MAX, FONT_AA_MAP), "fixed") == 0, "above range");
  TEST_PASS("font_defaults: unknown font gives fixed");
}

typedef struct
{
  const char *name;
  int (*func)(void);
} test_case_t;

int main(int argc, char *argv[])
{
  test_case_t tests[] =
  {
    {"bitmap", test_bitmap},
    {"antialiased", test_antialiased},
    {"partial", test_partial},
    {"out_of_range", test_out_of_range},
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
