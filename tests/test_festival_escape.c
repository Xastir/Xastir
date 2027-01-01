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
 * Look at the README for more information about the program.
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "festival_escape.h"
#include "tests/test_framework.h"

// Verify that Festival string metacharacters are preserved and escaped,
// including when either character is the final input byte.
static int test_quotes_and_backslashes(void)
{
  char *escaped;

  escaped = festival_escape_text("say \"hello\" and \\");
  TEST_ASSERT(escaped != NULL, "escaping quoted text succeeds");
  TEST_ASSERT_STR_EQ("say \\\"hello\\\" and \\\\",
                     escaped,
                     "quotes and backslashes are escaped");
  free(escaped);

  escaped = festival_escape_text("trailing\"");
  TEST_ASSERT(escaped != NULL, "trailing quote escaping succeeds");
  TEST_ASSERT_STR_EQ("trailing\\\"", escaped,
                     "trailing quote remains escaped");
  free(escaped);

  escaped = festival_escape_text("trailing\\");
  TEST_ASSERT(escaped != NULL, "trailing backslash escaping succeeds");
  TEST_ASSERT_STR_EQ("trailing\\\\", escaped,
                     "trailing backslash remains escaped");
  free(escaped);

  TEST_PASS("Festival quote and backslash escaping");
}

// Verify that existing dash speech expansion and empty inputs remain stable.
static int test_dash_and_empty_input(void)
{
  char *escaped;

  escaped = festival_escape_text("left-right");
  TEST_ASSERT(escaped != NULL, "dash expansion succeeds");
  TEST_ASSERT_STR_EQ("left,dash,right", escaped,
                     "dash is expanded for speech");
  free(escaped);

  escaped = festival_escape_text("");
  TEST_ASSERT(escaped != NULL, "empty input succeeds");
  TEST_ASSERT_STR_EQ("", escaped, "empty input remains empty");
  free(escaped);

  escaped = festival_escape_text(NULL);
  TEST_ASSERT(escaped != NULL, "NULL input succeeds");
  TEST_ASSERT_STR_EQ("", escaped, "NULL input becomes empty");
  free(escaped);

  TEST_PASS("Festival dash and empty input handling");
}

int main(int argc, char **argv)
{
  if (argc != 2)
  {
    return 2;
  }
  if (strcmp(argv[1], "escaping") == 0)
  {
    return test_quotes_and_backslashes();
  }
  if (strcmp(argv[1], "empty_input") == 0)
  {
    return test_dash_and_empty_input();
  }
  return 2;
}
