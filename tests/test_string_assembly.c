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

// Verify the reusable fixed-width decimal formatter at its valid boundaries
// and its failure boundaries.
static int test_fixed_width_helpers(void)
{
  char output[8];
  char exact_output[4];
  char one_byte_output[1] = {'X'};

  TEST_ASSERT(xastir_format_three_digit_number(output, sizeof(output), 0),
              "zero should format");
  TEST_ASSERT_STR_EQ("000", output, "zero-padded zero");
  TEST_ASSERT(xastir_format_three_digit_number(output, sizeof(output), 999),
              "999 should format");
  TEST_ASSERT_STR_EQ("999", output, "zero-padded upper boundary");
  TEST_ASSERT(!xastir_format_three_digit_number(output, sizeof(output), 1000),
              "1000 should be rejected");
  TEST_ASSERT_STR_EQ("", output, "failed number format should clear output");
  TEST_ASSERT(xastir_format_aprs_temperature(output, sizeof(output), 0),
              "zero temperature should format");
  TEST_ASSERT_STR_EQ("000", output, "zero temperature");
  TEST_ASSERT(xastir_format_aprs_temperature(output, sizeof(output), 999),
              "maximum positive temperature should format");
  TEST_ASSERT_STR_EQ("999", output, "maximum positive temperature");
  TEST_ASSERT(xastir_format_aprs_temperature(output, sizeof(output), -1),
              "negative temperature should format");
  TEST_ASSERT_STR_EQ("-01", output, "negative temperature");
  TEST_ASSERT(xastir_format_aprs_temperature(output, sizeof(output), -99),
              "minimum negative temperature should format");
  TEST_ASSERT_STR_EQ("-99", output, "minimum negative temperature");
  TEST_ASSERT(xastir_format_aprs_temperature(exact_output,
                                             sizeof(exact_output),
                                             -1),
              "exact-fit temperature should format");
  TEST_ASSERT_STR_EQ("-01", exact_output,
                     "exact-fit negative temperature");
  TEST_ASSERT(!xastir_format_aprs_temperature(output, sizeof(output), -100),
              "temperatures below APRS range should be rejected");
  TEST_ASSERT_STR_EQ("", output, "failed temperature format should clear output");
  TEST_ASSERT(!xastir_format_aprs_temperature(output, sizeof(output), 1000),
              "temperatures above APRS range should be rejected");
  TEST_ASSERT_STR_EQ("", output, "failed high temperature should clear output");
  xastir_copy_string_prefix(output, 4, "abcdef");
  TEST_ASSERT_STR_EQ("abc", output, "prefix helper should truncate explicitly");
  TEST_ASSERT(xastir_copy_string_prefix(exact_output, sizeof(exact_output),
                                        "abc") == 3,
              "prefix helper should report an exact-fit copy");
  TEST_ASSERT_STR_EQ("abc", exact_output,
                     "prefix helper should preserve an exact-fit string");
  TEST_ASSERT(xastir_copy_string_prefix(one_byte_output,
                                        sizeof(one_byte_output),
                                        "abc") == 0,
              "one-byte prefix destination should copy no characters");
  TEST_ASSERT(one_byte_output[0] == '\0',
              "one-byte prefix destination should remain terminated");
  TEST_ASSERT(xastir_append_string_prefix(one_byte_output,
                                          sizeof(one_byte_output),
                                          "abc") == 0,
              "one-byte append destination should append no characters");
  TEST_ASSERT(one_byte_output[0] == '\0',
              "one-byte append destination should remain terminated");
  xastir_copy_string_prefix(output, sizeof(output), "ab");
  xastir_append_string_prefix(output, sizeof(output), "cdefghi");
  TEST_ASSERT_STR_EQ("abcdefg", output, "append helper should bound output");
  TEST_PASS("fixed-width string helpers");
}

// Pin the display strings used by map labels, course text, and help lines
// before replacing their warning-prone assembly calls.
static int test_display_assembly_behavior(void)
{
  char expected[32];
  char actual[32];

  snprintf(expected, sizeof(expected), "%s%s%s", "LAT", " ", "LON");
  xastir_copy_string_prefix(actual, sizeof(actual), "LAT");
  xastir_append_string_prefix(actual, sizeof(actual), " ");
  xastir_append_string_prefix(actual, sizeof(actual), "LON");
  TEST_ASSERT_STR_EQ(expected, actual, "map label assembly");

  snprintf(expected, sizeof(expected), "%s%s%s", "zone", " east", " north");
  xastir_copy_string_prefix(actual, sizeof(actual), "zone");
  xastir_append_string_prefix(actual, sizeof(actual), " east");
  xastir_append_string_prefix(actual, sizeof(actual), " north");
  TEST_ASSERT_STR_EQ(expected, actual, "grid label assembly");

  snprintf(expected, sizeof(expected), "%s%s", "123", "\xB0");
  xastir_copy_string_prefix(actual, sizeof(actual), "123");
  xastir_append_string_prefix(actual, sizeof(actual), "\xB0");
  TEST_ASSERT_STR_EQ(expected, actual, "course display assembly");

  snprintf(expected, sizeof(expected), "%s\n", "help");
  xastir_copy_string_prefix(actual, sizeof(actual), "help");
  xastir_append_string_prefix(actual, sizeof(actual), "\n");
  TEST_ASSERT_STR_EQ(expected, actual, "help line assembly");
  TEST_PASS("display assembly behavior");
}

// Pin the current bounded-format behavior for protocol and option fields
// before changing those call sites to reject incomplete results.
static int test_checked_assembly_behavior(void)
{
  char output[32] = "";
  char small_output[8] = "";
  char exact_path[15] = "";

  TEST_ASSERT(xastir_copy_string_checked(output, sizeof(output), "abcdef"),
              "fitting copy succeeds");
  TEST_ASSERT_STR_EQ("abcdef", output, "fitting copy is preserved");
  TEST_ASSERT(!xastir_copy_string_checked(small_output, sizeof(small_output),
                                          "abcdefgh"),
              "overlong copy fails");
  TEST_ASSERT_STR_EQ("", small_output,
                     "overlong copy clears the destination");
  TEST_ASSERT(xastir_copy_string_checked(output, sizeof(output), "abc"),
              "short copy succeeds");
  TEST_ASSERT(xastir_append_string_checked(output, sizeof(output), "def"),
              "fitting append succeeds");
  TEST_ASSERT_STR_EQ("abcdef", output, "fitting append is preserved");
  TEST_ASSERT(xastir_copy_string_checked(small_output, sizeof(small_output),
                                         "abcdef"),
              "small fitting copy succeeds");
  TEST_ASSERT(!xastir_append_string_checked(small_output, sizeof(small_output),
                                            "ghi"),
              "overlong append fails");
  TEST_ASSERT_STR_EQ("", small_output,
                     "overlong append clears the destination");
  TEST_ASSERT(xastir_join_path_checked(output, sizeof(output), "/tmp/x",
                                       "map.log"),
              "fitting path join succeeds");
  TEST_ASSERT_STR_EQ("/tmp/x/map.log", output, "fitting path join is preserved");
  TEST_ASSERT(xastir_join_path_checked(exact_path, sizeof(exact_path), "/tmp/x",
                                       "map.log"),
              "exact-fit path join succeeds");
  TEST_ASSERT_STR_EQ("/tmp/x/map.log", exact_path,
                     "exact-fit path join is preserved");
  TEST_ASSERT(!xastir_join_path_checked(small_output, sizeof(small_output),
                                        "/tmp/x", "overlong-name"),
              "overlong path join fails");
  TEST_ASSERT_STR_EQ("", small_output,
                     "overlong path join clears the destination");
  TEST_ASSERT(xastir_join_path_checked(output, sizeof(output), "/tmp/x/",
                                       "map.log"),
              "path join avoids duplicate separators");
  TEST_ASSERT_STR_EQ("/tmp/x/map.log", output,
                     "path join preserves an existing separator");
  {
    const char *parts[] = {"convert", " ", "input.xpm", " ", "output.ps"};

    TEST_ASSERT(xastir_assemble_strings_checked(output, sizeof(output), parts,
                                                sizeof(parts) / sizeof(parts[0])),
                "fitting string assembly succeeds");
    TEST_ASSERT_STR_EQ("convert input.xpm output.ps", output,
                       "fitting string assembly is preserved");
    TEST_ASSERT(!xastir_assemble_strings_checked(small_output,
                                                 sizeof(small_output),
                                                 parts,
                                                 sizeof(parts) / sizeof(parts[0])),
                "overlong string assembly fails");
    TEST_ASSERT_STR_EQ("", small_output,
                       "overlong string assembly clears the destination");
  }
  TEST_PASS("checked assembly behavior");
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
  if (strcmp(argv[1], "fixed_width") == 0)
  {
    return test_fixed_width_helpers();
  }
  if (strcmp(argv[1], "display_behavior") == 0)
  {
    return test_display_assembly_behavior();
  }
  if (strcmp(argv[1], "checked_behavior") == 0)
  {
    return test_checked_assembly_behavior();
  }
  return 2;
}
