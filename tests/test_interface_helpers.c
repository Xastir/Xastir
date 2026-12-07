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
 * test_interface_helpers.c - Unit tests for the transmit helpers that
 * the refactor of output_my_aprs_data() / output_my_data() (#241) adds to
 * interface.c.
 *
 *   truncate_and_terminate_packet()
 *
 * The wire-level suites (test_output_my_aprs_data, test_interface_encoders)
 * check each limit through the real transmit paths.  These tests check the
 * helper's own contract, including the edge cases those paths never reach.
 */

#include "interface_harness.h"


/* ------------------------------------------------------------------ */
/* truncate_and_terminate_packet                                       */
/* ------------------------------------------------------------------ */

#define CANARY 'Z'

/*
 * Run the helper on a copy of `in` held in a buffer of exactly info_size
 * bytes, followed by canary bytes, and check the result and that nothing
 * past info_size was written.
 */
static int trunc_case(const char *in, size_t info_size, size_t max_len,
                      const char *expect, const char *msg)
{
  char buf[64];
  size_t i;

  if (info_size + 8 > sizeof(buf) || strlen(in) >= info_size)
  {
    fprintf(stderr, "FAIL: %s\n  bad test case\n", msg);
    return 1;
  }

  memset(buf, CANARY, sizeof(buf));
  memcpy(buf, in, strlen(in) + 1);

  truncate_and_terminate_packet(buf, info_size, max_len);

  H_ASSERT_STR(expect, buf, msg);
  for (i = info_size; i < sizeof(buf); i++)
  {
    if (buf[i] != CANARY)
    {
      fprintf(stderr, "FAIL: %s\n  wrote past info_size at offset %zu\n", msg, i);
      return 1;
    }
  }
  return 0;
}

static int test_trunc_shorter_than_limit(void)
{
  if (trunc_case("abc", 32, 10, "abc\r", "3 chars, limit 10")) return 1;
  if (trunc_case("abcdefghi", 32, 10, "abcdefghi\r", "limit-1 chars, limit 10")) return 1;
  TEST_PASS("truncate_and_terminate_packet: shorter than limit -> unchanged + CR");
}

static int test_trunc_at_limit(void)
{
  if (trunc_case("abcdefghij", 32, 10, "abcdefghij\r", "10 chars, limit 10")) return 1;
  TEST_PASS("truncate_and_terminate_packet: exactly at limit -> unchanged + CR");
}

static int test_trunc_over_limit(void)
{
  if (trunc_case("abcdefghijk", 32, 10, "abcdefghij\r", "limit+1 chars, limit 10")) return 1;
  if (trunc_case("abcdefghijklmnopqrst", 32, 10, "abcdefghij\r", "20 chars, limit 10")) return 1;
  TEST_PASS("truncate_and_terminate_packet: over limit -> cut to limit + CR");
}

static int test_trunc_empty(void)
{
  if (trunc_case("", 32, 10, "\r", "empty info")) return 1;
  if (trunc_case("abc", 32, 0, "\r", "limit 0")) return 1;
  TEST_PASS("truncate_and_terminate_packet: empty info or limit 0 -> just CR");
}

/*
 * The code this helper replaced appended the '\r' with
 * strncat(info, "\r", info_size - strlen(info) - 1): when the buffer is
 * already full the '\r' is dropped rather than overflowing.  Pin that.
 */
static int test_trunc_full_buffer(void)
{
  /* room for exactly one more character */
  if (trunc_case("abcde", 7, 10, "abcde\r", "one byte free -> CR fits")) return 1;
  /* no room: strlen == info_size - 1 */
  if (trunc_case("abcde", 6, 10, "abcde", "buffer full -> CR dropped")) return 1;
  /* full buffer, but truncation makes room */
  if (trunc_case("abcde", 6, 3, "abc\r", "buffer full, cut to 3 -> CR fits")) return 1;
  TEST_PASS("truncate_and_terminate_packet: full buffer drops CR, never overflows");
}

static int test_trunc_null_or_zero_size(void)
{
  char buf[4] = {CANARY, CANARY, CANARY, CANARY};

  truncate_and_terminate_packet(NULL, 16, 10);   /* must not crash */
  truncate_and_terminate_packet(buf, 0, 10);     /* must not touch buf */
  H_ASSERT_INT(CANARY, buf[0], "size 0 leaves buffer alone");
  TEST_PASS("truncate_and_terminate_packet: NULL / size 0 are no-ops");
}

/*
 * The posit limits are part of the wire format the regression suite pins;
 * pin the constants too, so a change to one is a deliberate edit here.
 * Source: [APRS101 ch.8, ch.9] (see test_interface_encoders.c,
 * fixed_position_truncation, for the derivation of 63 / 54).
 */
static int test_posit_limit_constants(void)
{
  H_ASSERT_INT(61, APRS_MAX_POSIT_TS_COMPRESSED_LEN, "timestamped, compressed");
  H_ASSERT_INT(70, APRS_MAX_POSIT_TS_UNCOMPRESSED_LEN, "timestamped, uncompressed");
  H_ASSERT_INT(54, APRS_MAX_FIXED_COMPRESSED_LEN, "fixed, compressed");
  H_ASSERT_INT(63, APRS_MAX_FIXED_UNCOMPRESSED_LEN, "fixed, uncompressed");
  H_ASSERT_INT(256, APRS_MAX_PACKET_DATA_LEN, "WX, no timestamp");
  TEST_PASS("posit length limits unchanged");
}


int main(int argc, char *argv[])
{
  static const h_test_t tests[] =
  {
    {"trunc_shorter_than_limit", test_trunc_shorter_than_limit},
    {"trunc_at_limit", test_trunc_at_limit},
    {"trunc_over_limit", test_trunc_over_limit},
    {"trunc_empty", test_trunc_empty},
    {"trunc_full_buffer", test_trunc_full_buffer},
    {"trunc_null_or_zero_size", test_trunc_null_or_zero_size},
    {"posit_limit_constants", test_posit_limit_constants},
    {NULL, NULL}
  };

  return h_run(tests, argc, argv);
}
