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
 * the refactor of output_my_aprs_data() / output_my_data() adds to
 * interface.c.
 *
 *   truncate_and_terminate_packet()
 *   is_kiss_port(), can_transmit_on_port(), can_send_tnc_commands()
 *   build_unproto_command(), build_aprs_header()
 *   classify_caller_path(), select_transmit_path()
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


/* ------------------------------------------------------------------ */
/* is_kiss_port / can_transmit_on_port / can_send_tnc_commands         */
/* ------------------------------------------------------------------ */

static int test_is_kiss_port(void)
{
  int t;

  h_reset();
  for (t = DEVICE_NONE; t <= DEVICE_SQL_DATABASE; t++)
  {
    int expect = (t == DEVICE_SERIAL_KISS_TNC || t == DEVICE_SERIAL_MKISS_TNC);

    h_add_port(0, t, DEVICE_UP, H_TX_ON);
    if (!is_kiss_port(0) != !expect)
    {
      fprintf(stderr, "FAIL: is_kiss_port(device_type %d) = %d, want %d\n",
              t, is_kiss_port(0), expect);
      return 1;
    }
  }
  TEST_PASS("is_kiss_port: true only for KISS and MKISS");
}

static int test_can_transmit_all_true(void)
{
  h_reset();
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_add_port(1, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  h_add_port(2, DEVICE_SERIAL_MKISS_TNC, DEVICE_UP, H_TX_ON);
  h_add_port(3, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  h_add_port(4, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);

  H_ASSERT_INT(1, can_transmit_on_port(0, 0), "serial TNC may transmit");
  H_ASSERT_INT(1, can_transmit_on_port(1, 0), "KISS may transmit");
  H_ASSERT_INT(1, can_transmit_on_port(2, 0), "MKISS may transmit");
  H_ASSERT_INT(1, can_transmit_on_port(3, 0), "AGWPE may transmit");
  H_ASSERT_INT(1, can_transmit_on_port(4, 0), "NET may transmit");
  TEST_PASS("can_transmit_on_port: true for every device type when all gates are open");
}

/* Each of the four conditions, false in turn, blocks transmit. */
static int test_can_transmit_each_condition(void)
{
  h_reset();

  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_DOWN, H_TX_ON);
  H_ASSERT_INT(0, can_transmit_on_port(0, 0), "port down");
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_ERROR, H_TX_ON);
  H_ASSERT_INT(0, can_transmit_on_port(0, 0), "port in error");

  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_OFF);
  H_ASSERT_INT(0, can_transmit_on_port(0, 0), "port transmit off");
  devices[0].transmit_data = 2;
  H_ASSERT_INT(0, can_transmit_on_port(0, 0), "transmit_data must be exactly 1");

  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  transmit_disable = 1;
  H_ASSERT_INT(0, can_transmit_on_port(0, 0), "global transmit_disable");
  transmit_disable = 0;

  H_ASSERT_INT(0, can_transmit_on_port(0, 1), "suppressed");
  H_ASSERT_INT(0, can_transmit_on_port(0, -1), "any non-zero suppressed");
  H_ASSERT_INT(1, can_transmit_on_port(0, 0), "all open again");
  TEST_PASS("can_transmit_on_port: each condition false in turn blocks transmit");
}

/* The helpers read no hidden state: posit_tx_disable matters only when
 * passed as `suppressed`. */
static int test_can_transmit_ignores_posit_tx_disable_global(void)
{
  h_reset();
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  posit_tx_disable = 1;
  H_ASSERT_INT(1, can_transmit_on_port(0, 0), "global not read");
  H_ASSERT_INT(1, can_send_tnc_commands(0, 0), "global not read (commands)");
  H_ASSERT_INT(0, can_transmit_on_port(0, posit_tx_disable), "passed in");
  posit_tx_disable = 0;
  TEST_PASS("can_transmit_on_port: posit_tx_disable applies only via suppressed");
}

static int test_can_send_tnc_commands_kiss(void)
{
  h_reset();
  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  h_add_port(1, DEVICE_SERIAL_MKISS_TNC, DEVICE_UP, H_TX_ON);
  h_add_port(2, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_add_port(3, DEVICE_SERIAL_TNC_HSP_GPS, DEVICE_UP, H_TX_ON);
  h_add_port(4, DEVICE_SERIAL_TNC_AUX_GPS, DEVICE_UP, H_TX_ON);
  h_add_port(5, DEVICE_AX25_TNC, DEVICE_UP, H_TX_ON);

  H_ASSERT_INT(0, can_send_tnc_commands(0, 0), "KISS takes no commands");
  H_ASSERT_INT(0, can_send_tnc_commands(1, 0), "MKISS takes no commands");
  H_ASSERT_INT(1, can_send_tnc_commands(2, 0), "serial TNC");
  H_ASSERT_INT(1, can_send_tnc_commands(3, 0), "HSP GPS TNC");
  H_ASSERT_INT(1, can_send_tnc_commands(4, 0), "AUX GPS TNC");
  H_ASSERT_INT(1, can_send_tnc_commands(5, 0), "AX.25 TNC");

  h_add_port(2, DEVICE_SERIAL_TNC, DEVICE_DOWN, H_TX_ON);
  H_ASSERT_INT(0, can_send_tnc_commands(2, 0), "TNC down");
  h_add_port(2, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_OFF);
  H_ASSERT_INT(0, can_send_tnc_commands(2, 0), "TNC transmit off");
  h_add_port(2, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  transmit_disable = 1;
  H_ASSERT_INT(0, can_send_tnc_commands(2, 0), "global transmit_disable");
  transmit_disable = 0;
  H_ASSERT_INT(0, can_send_tnc_commands(2, 1), "suppressed");
  TEST_PASS("can_send_tnc_commands: false for KISS/MKISS and whenever transmit is blocked");
}

/* ------------------------------------------------------------------ */
/* build_unproto_command / build_aprs_header                           */
/* ------------------------------------------------------------------ */

static int test_unproto_command(void)
{
  char buf[64];

  build_unproto_command(buf, sizeof(buf), "APZTST", "WIDE1-1,WIDE2-1");
  H_ASSERT_STR("\003UNPROTO APZTST VIA WIDE1-1,WIDE2-1\r", buf, "with a path");
  build_unproto_command(buf, sizeof(buf), "APZTST", "");
  H_ASSERT_STR("\003UNPROTO APZTST\r", buf, "empty path: no VIA");
  build_unproto_command(buf, 12, "APZTST", "WIDE1-1");
  H_ASSERT_STR("\003UNPROTO AP", buf, "truncated to the buffer");
  TEST_PASS("build_unproto_command: VIA only with a path");
}

static int test_aprs_header(void)
{
  char buf[64];

  build_aprs_header(buf, sizeof(buf), "N7ABC-9", "APZTST", "WIDE1-1,WIDE2-1");
  H_ASSERT_STR("N7ABC-9>APZTST,WIDE1-1,WIDE2-1:", buf, "with a path");
  build_aprs_header(buf, sizeof(buf), "N7ABC-9", "APZTST", "");
  H_ASSERT_STR("N7ABC-9>APZTST:", buf, "empty path: no comma");
  build_aprs_header(buf, 8, "N7ABC-9", "APZTST", "WIDE1-1");
  H_ASSERT_STR("N7ABC-9", buf, "truncated to the buffer");
  TEST_PASS("build_aprs_header: comma only with a path");
}


/* ------------------------------------------------------------------ */
/* classify_caller_path / select_transmit_path                         */
/* ------------------------------------------------------------------ */

static int test_classify_caller_path(void)
{
  H_ASSERT_INT(TX_PATH_NONE, classify_caller_path(NULL), "NULL");
  H_ASSERT_INT(TX_PATH_NONE, classify_caller_path(""), "empty");
  H_ASSERT_INT(TX_PATH_DIRECT, classify_caller_path("DIRECT PATH"), "DIRECT PATH");
  H_ASSERT_INT(TX_PATH_ROTATION, classify_caller_path("DEFAULT PATH"), "DEFAULT PATH");
  H_ASSERT_INT(TX_PATH_CUSTOM, classify_caller_path("WIDE2-2"), "custom");
  /* The keywords are prefixes, and case matters. */
  H_ASSERT_INT(TX_PATH_DIRECT, classify_caller_path("DIRECT PATHS"), "DIRECT PATH prefix");
  H_ASSERT_INT(TX_PATH_ROTATION, classify_caller_path("DEFAULT PATH,WIDE1-1"),
               "DEFAULT PATH prefix");
  H_ASSERT_INT(TX_PATH_CUSTOM, classify_caller_path("DIRECT"), "shorter than the keyword");
  H_ASSERT_INT(TX_PATH_CUSTOM, classify_caller_path("direct path"), "lower case");
  TEST_PASS("classify_caller_path: keywords are case-sensitive prefixes");
}

/* One port with a rotation path and an igate path. */
static void path_port(const char *igate)
{
  h_reset();
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", "WIDE2-2", NULL, igate);
}

static int test_select_path_caller_first(void)
{
  char out[64];

  path_port("WIDE2-1");
  H_ASSERT_INT(TX_PATH_CUSTOM, select_transmit_path(0, 1, "WIDE3-3", out, sizeof(out)),
               "custom beats igate");
  H_ASSERT_STR("WIDE3-3", out, "custom path");
  H_ASSERT_INT(0, devices[0].unprotonum, "custom: no rotation");

  strcpy(out, "junk");
  H_ASSERT_INT(TX_PATH_DIRECT, select_transmit_path(0, 1, "DIRECT PATH", out, sizeof(out)),
               "DIRECT beats igate");
  H_ASSERT_STR("", out, "DIRECT: empty path");
  H_ASSERT_INT(0, devices[0].unprotonum, "DIRECT: no rotation");

  H_ASSERT_INT(TX_PATH_ROTATION, select_transmit_path(0, 1, "DEFAULT PATH", out, sizeof(out)),
               "DEFAULT beats igate");
  H_ASSERT_STR("WIDE1-1,WIDE2-1", out, "DEFAULT: rotation path");
  H_ASSERT_INT(1, devices[0].unprotonum, "DEFAULT: rotation advanced");
  TEST_PASS("select_transmit_path: the caller's path beats the igate path");
}

static int test_select_path_igate_then_rotation(void)
{
  char out[64];

  path_port("WIDE2-1");
  H_ASSERT_INT(TX_PATH_IGATE, select_transmit_path(0, 1, NULL, out, sizeof(out)), "NULL");
  H_ASSERT_STR("WIDE2-1", out, "igate path");
  H_ASSERT_INT(TX_PATH_IGATE, select_transmit_path(0, 1, "", out, sizeof(out)), "empty");
  H_ASSERT_INT(0, devices[0].unprotonum, "igate: no rotation");

  H_ASSERT_INT(TX_PATH_ROTATION, select_transmit_path(0, 0, NULL, out, sizeof(out)),
               "igate not requested");
  H_ASSERT_STR("WIDE1-1,WIDE2-1", out, "first rotation path");
  H_ASSERT_INT(1, devices[0].unprotonum, "rotation advanced");

  path_port(NULL);
  devices[0].unprotonum = 1;
  H_ASSERT_INT(TX_PATH_ROTATION, select_transmit_path(0, 1, NULL, out, sizeof(out)),
               "igate requested but empty");
  H_ASSERT_STR("WIDE2-2", out, "second rotation path");
  TEST_PASS("select_transmit_path: igate path, else rotation");
}

/* path_out is a copy: a later rotation does not change it. */
static int test_select_path_copies(void)
{
  char first[64], second[64], small[8];

  path_port(NULL);
  select_transmit_path(0, 0, NULL, first, sizeof(first));
  select_transmit_path(0, 0, NULL, second, sizeof(second));
  H_ASSERT_STR("WIDE1-1,WIDE2-1", first, "first path kept");
  H_ASSERT_STR("WIDE2-2", second, "second path");

  select_transmit_path(0, 0, "WIDE3-3,WIDE2-1", small, sizeof(small));
  H_ASSERT_STR("WIDE3-3", small, "truncated to path_out_size");
  TEST_PASS("select_transmit_path: path_out is a bounded copy");
}

static int test_select_path_popups(void)
{
  char out[64];

  path_port("WIDE2-1");
  select_transmit_path(0, 1, NULL, out, sizeof(out));
  H_ASSERT_INT(0, h_popup_n, "sane igate path: no warning");

  path_port("WIDE7-7");
  select_transmit_path(0, 0, NULL, out, sizeof(out));
  H_ASSERT_INT(0, h_popup_n, "igate not requested: not checked");

  path_port("WIDE7-7");
  select_transmit_path(0, 1, "WIDE3-3", out, sizeof(out));
  H_ASSERT_INT(1, h_popup_n, "checked though the custom path wins");
  H_ASSERT_STR("WPUPCFT046", h_popup[0].a, "igate warning");

  path_port("WIDE7-7");
  h_set_paths(0, "WIDE7-7", NULL, NULL, "WIDE7-7");
  select_transmit_path(0, 1, "DEFAULT PATH", out, sizeof(out));
  H_ASSERT_INT(2, h_popup_n, "igate and rotation warnings");
  H_ASSERT_STR("WPUPCFT046", h_popup[0].a, "igate warning first");
  H_ASSERT_STR("WPUPCFT045", h_popup[1].a, "rotation warning second");
  TEST_PASS("select_transmit_path: warnings and their order");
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
    {"is_kiss_port", test_is_kiss_port},
    {"can_transmit_all_true", test_can_transmit_all_true},
    {"can_transmit_each_condition", test_can_transmit_each_condition},
    {"can_transmit_ignores_posit_tx_disable_global", test_can_transmit_ignores_posit_tx_disable_global},
    {"can_send_tnc_commands_kiss", test_can_send_tnc_commands_kiss},
    {"unproto_command", test_unproto_command},
    {"aprs_header", test_aprs_header},
    {"classify_caller_path", test_classify_caller_path},
    {"select_path_caller_first", test_select_path_caller_first},
    {"select_path_igate_then_rotation", test_select_path_igate_then_rotation},
    {"select_path_copies", test_select_path_copies},
    {"select_path_popups", test_select_path_popups},
    {NULL, NULL}
  };

  return h_run(tests, argc, argv);
}
