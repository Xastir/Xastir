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

#include <stdio.h>
#include <string.h>

#include "string_assembly_utils.h"
#include "tests/test_framework.h"

static int test_message_log(void)
{
  char output[64];
  xastir_format_message_log(output, sizeof(output), "N0CALL", "W1AW",
                             "WIDE1-1", "hello");
  TEST_ASSERT_STR_EQ("N0CALL>W1AW,WIDE1-1:hello", output,
                     "message log format");
  TEST_PASS("message log format");
}

static int test_view_message(void)
{
  char output[64];
  xastir_format_view_message(output, sizeof(output), "N0CALL", "W1AW",
                             "K7ABC", "hello", " world");
  TEST_ASSERT_STR_EQ("N0CALL to W1AW via:K7ABC\thello world\n", output,
                     "view message format");
  TEST_PASS("view message format");
}

static int test_truncation(void)
{
  struct
  {
    char output[8];
    char sentinel;
  } buffer;

  memset(&buffer, 0, sizeof(buffer));
  buffer.sentinel = 'X';
  xastir_format_message_log(buffer.output, sizeof(buffer.output),
                             "N0CALL", "W1AW", "WIDE1-1", "hello");
  TEST_ASSERT(buffer.sentinel == 'X', "truncation does not overwrite sentinel");
  TEST_ASSERT(buffer.output[sizeof(buffer.output) - 1] == '\0',
              "truncation remains NUL terminated");
  TEST_PASS("bounded truncation");
}

int main(int argc, char **argv)
{
  if (argc != 2)
  {
    return 2;
  }
  if (strcmp(argv[1], "message_log") == 0)
  {
    return test_message_log();
  }
  if (strcmp(argv[1], "view_message") == 0)
  {
    return test_view_message();
  }
  if (strcmp(argv[1], "truncation") == 0)
  {
    return test_truncation();
  }
  return 2;
}
