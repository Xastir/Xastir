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
 * test_output_my_aprs_data.c - Regression tests for output_my_aprs_data(),
 * the function that transmits our own position beacon.
 *
 * Every test asserts the EXACT bytes placed in the port's transmit buffer
 * (TNC commands, TNC2 lines, KISS/AX.25 frames, AGWPE frames) and runs the
 * info field through the independent APRS validator in aprs_wire.c.
 *
 * Fixed inputs (see interface_harness.c):
 *   clock    2026-03-05 07:08:09 UTC, local TZ EST5 (02:08:09)
 *   station  N7ABC-9, 4722.938N 12244.177W, symbol "/>", comment "Test"
 *   tocall   APZTST (altnet)
 *
 * Tests whose names start with "quirk_" pin CURRENT behavior that is
 * questionable or inconsistent.  They exist so the refactor cannot change
 * it by accident; if a change is intentional, update the test on purpose.
 */

#include <math.h>
#include "interface_harness.h"

#define NET_HDR   H_CALL ">" H_TOCALL ",TCPIP*:"
#define POS_U     "4722.94N/12244.18W>"
#define POS_C     "/6RF_/L&x>   "         /* compressed, no csT */
#define LAT_LO    (47.0 + 22.94 / 60.0)
#define LON_LO    (-(122.0 + 44.18 / 60.0))
#define LAT_HI    (47.0 + 22.938 / 60.0)
#define LON_HI    (-(122.0 + 44.177 / 60.0))
#define WX_REST   "g010t072r000p000P000h55b10132"
#define WX        "090/005" WX_REST
#define WX_POS_C  "/6RF_/L&x_76C"         /* compressed, wind 090/005 in cs */

static aprs_pos_t P;


/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

/* NET_STREAM: header + info + CR, then a separate LF write */
/*
 * Verifies: APRS-IS line format: SRC>DEST,TCPIP*:info followed by CR LF, with
 *           TCPIP* marking a packet originated by an APRS-IS client. The info
 *           field passes the strict APRS position validator.
 * Source:   [APRSIS] (Connecting, q construct), [APRS101 ch.5-9].
 */
static int expect_net(int port, const char *info)
{
  char exp[1200];

  snprintf(exp, sizeof(exp), "%s%s\r\n", NET_HDR, info);
  if (h_wire_eq(port, exp, -1, "NET_STREAM wire"))
  {
    return 1;
  }
  H_ASSERT_POSIT(info, &P, "info field passes APRS validator");
  return 0;
}

/* Command-mode TNC: MYCALL, UNPROTO, CONV, then the info line */
/*
 * Verifies: TNC-2 command mode: Ctrl-C (0x03) enters command mode, then MYCALL
 *           <call>, UNPROTO <tocall> VIA <path> and CONV. Each command and the
 *           info line end in CR.
 * Source:   [TNC2], [APRS101 ch.4] (tocall and path).
 */
static int expect_tnc(int port, const char *path, const char *info)
{
  char exp[1200];

  snprintf(exp, sizeof(exp), "\x03MYCALL %s\r\x03UNPROTO %s VIA %s\r\x03""CONV\r%s\r",
           H_CALL, H_TOCALL, path, info);
  if (h_wire_eq(port, exp, -1, "TNC command-mode wire"))
  {
    return 1;
  }
  H_ASSERT_POSIT(info, &P, "info field passes APRS validator");
  return 0;
}

/* KISS: exactly one AX.25 UI frame; info carries the trailing CR */
/*
 * Verifies: Exactly one valid KISS-framed AX.25 UI frame with the expected
 *           address field, and an info field (CR included) that passes the
 *           APRS validator.
 * Source:   [AX25 §3.12, §3.4, §4.3.3.6], [APRS101 ch.3], [KISS].
 */
static int expect_kiss(int port, const char *header, const char *info)
{
  ax25_frame_t f[4];
  char hdr[200], want[1200];

  if (h_wire_kiss(port, f, 4) != 1)
  {
    fprintf(stderr, "FAIL: expected exactly one KISS frame on port %d\n", port);
    return 1;
  }
  ax25_header_str(&f[0], hdr, sizeof(hdr));
  H_ASSERT_STR(header, hdr, "AX.25 address field");
  snprintf(want, sizeof(want), "%s\r", info);
  H_ASSERT_MEM(want, (int)strlen(want), f[0].info, f[0].info_len, "AX.25 info field");
  H_ASSERT_POSIT(info, &P, "info field passes APRS validator");
  return 0;
}

/* AGWPE: exactly one 'V' frame; info without the CR */
/*
 * Verifies: Exactly one valid AGWPE 'V' frame: radio port, PID 0xF0, From/To,
 *           via slots and info (without CR) that passes the APRS validator.
 * Source:   [AGWPE], [AX25 §3.4].
 */
static int expect_agwpe(int port, const char *vias, const char *info)
{
  agwpe_frame_t f[4];
  unsigned char raw[4096];
  char got[200] = "";
  int i;

  if (h_wire_agwpe(port, f, 4, raw, sizeof(raw)) != 1)
  {
    fprintf(stderr, "FAIL: expected exactly one AGWPE frame on port %d\n", port);
    return 1;
  }
  H_ASSERT_INT('V', f[0].kind, "AGWPE frame kind");
  H_ASSERT_INT(atoi(devices[port].device_host_filter_string) - 1, f[0].radio_port,
               "AGWPE radio port (configured port number - 1)");
  H_ASSERT_INT(0xF0, f[0].pid, "AGWPE PID");
  H_ASSERT_STR(H_CALL, f[0].from, "AGWPE From");
  H_ASSERT_STR(H_TOCALL, f[0].to, "AGWPE To");
  for (i = 0; i < f[0].nvia; i++)
  {
    if (i)
    {
      strcat(got, ",");
    }
    strcat(got, f[0].via[i]);
  }
  H_ASSERT_STR(vias, got, "AGWPE via list");
  H_ASSERT_MEM(info, (int)strlen(info), f[0].info, f[0].info_len, "AGWPE info");
  H_ASSERT_POSIT(info, &P, "info field passes APRS validator");
  return 0;
}

static int near(double a, double b, double tol)
{
  return fabs(a - b) <= tol;
}

static int wire_empty(int port)
{
  unsigned char b[16];
  return h_wire(port, b, sizeof(b)) == 0;
}


/* ------------------------------------------------------------------ */
/* Station types x encoding (NET_STREAM)                               */
/* ------------------------------------------------------------------ */

/*
 * Verifies: '!' = position without timestamp and without messaging. Latitude
 *           is the 8-character ddmm.hhN, longitude the 9-character dddmm.hhW,
 *           the symbol table identifier sits between them and the symbol code
 *           follows the longitude. Positions are given to 0.01 minute.
 * Source:   [APRS101 ch.5, ch.6, ch.8], [APRSIS].
 */
static int test_fixed_uncompressed(void)
{
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!" POS_U "Test")) return 1;
  H_ASSERT_INT('!', P.dti, "DTI");
  TEST_ASSERT(!P.has_ts && !P.compressed, "no timestamp, uncompressed");
  TEST_ASSERT(near(P.lat, LAT_LO, 1e-9) && near(P.lon, LON_LO, 1e-9), "lat/lon rounded to 0.01'");
  TEST_ASSERT(P.sym_table == '/' && P.sym_code == '>', "symbol");
  H_ASSERT_STR("Test", P.comment, "comment");
  TEST_PASS("type 0 fixed, uncompressed");
}

/*
 * Verifies: Compressed position: symbol table, YYYY and XXXX in base-91,
 *           symbol code, then csT. When c is a space the csT bytes carry no
 *           data.
 * Source:   [APRS101 ch.9].
 */
static int test_fixed_compressed(void)
{
  transmit_compressed_posit = 1;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!" POS_C "Test")) return 1;
  TEST_ASSERT(P.compressed && P.cs_kind == 0, "compressed, csT unused");
  TEST_ASSERT(near(P.lat, LAT_HI, 1e-5) && near(P.lon, LON_HI, 1e-5),
              "compressed uses high-res position");
  TEST_PASS("type 0 fixed, compressed");
}

/*
 * Verifies: Timestamped report: DTI '@', then a 7-character DHM timestamp
 *           ending '/' (local time), then the position, then the 7-byte
 *           CSE/SPD extension 'ccc/sss'.
 * Source:   [APRS101 ch.5, ch.6, ch.7, ch.8].
 * Note:     '@' declares messaging capability; see
 *           quirk_timestamp_ignores_message_type.
 */
static int test_mobile_local_uncompressed(void)
{
  output_station_type = OUTPUT_STATION_TYPE_MOBILE_LOCAL;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "@050208/" POS_U "000/000Test")) return 1;
  TEST_ASSERT(P.ts_kind == '/' && P.ts1 == 5 && P.ts2 == 2 && P.ts3 == 8, "local DHM 05 02:08");
  TEST_ASSERT(P.has_cse_spd && P.course == 0 && P.speed == 0, "CSE/SPD always present");
  TEST_PASS("type 1 mobile local DHM, uncompressed");
}

/*
 * Verifies: The timestamp comes before the 13-byte compressed position.
 * Source:   [APRS101 ch.6, ch.9].
 */
static int test_mobile_local_compressed(void)
{
  output_station_type = OUTPUT_STATION_TYPE_MOBILE_LOCAL;
  transmit_compressed_posit = 1;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "@050208/" POS_C "Test")) return 1;
  TEST_PASS("type 1 mobile local DHM, compressed");
}

/*
 * Verifies: DHM timestamp ending 'z' is day, hour and minute in UTC, each 2
 *           digits zero padded.
 * Source:   [APRS101 ch.6].
 */
static int test_mobile_zulu_dhm_uncompressed(void)
{
  output_station_type = OUTPUT_STATION_TYPE_MOBILE_ZULU;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "@050708z" POS_U "000/000Test")) return 1;
  TEST_ASSERT(P.ts_kind == 'z' && P.ts1 == 5 && P.ts2 == 7 && P.ts3 == 8, "zulu DHM 05 07:08");
  TEST_PASS("type 2 mobile zulu DHM, uncompressed");
}

/*
 * Verifies: DHM zulu timestamp before a compressed position.
 * Source:   [APRS101 ch.6, ch.9].
 */
static int test_mobile_zulu_dhm_compressed(void)
{
  output_station_type = OUTPUT_STATION_TYPE_MOBILE_ZULU;
  transmit_compressed_posit = 1;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "@050708z" POS_C "Test")) return 1;
  TEST_PASS("type 2 mobile zulu DHM, compressed");
}

/*
 * Verifies: HMS timestamp ending 'h' is hour, minute and second in UTC.
 * Source:   [APRS101 ch.6].
 */
static int test_mobile_zulu_hms_uncompressed(void)
{
  output_station_type = OUTPUT_STATION_TYPE_MOBILE_ZULU_SECONDS;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "@070809h" POS_U "000/000Test")) return 1;
  TEST_ASSERT(P.ts_kind == 'h' && P.ts1 == 7 && P.ts2 == 8 && P.ts3 == 9, "zulu HMS 07:08:09");
  TEST_PASS("type 3 mobile zulu HMS, uncompressed");
}

/*
 * Verifies: HMS timestamp before a compressed position.
 * Source:   [APRS101 ch.6, ch.9].
 */
static int test_mobile_zulu_hms_compressed(void)
{
  output_station_type = OUTPUT_STATION_TYPE_MOBILE_ZULU_SECONDS;
  transmit_compressed_posit = 1;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "@070809h" POS_C "Test")) return 1;
  TEST_PASS("type 3 mobile zulu HMS, compressed");
}

/*
 * Verifies: Complete weather report with position: weather symbol '_', wind
 *           direction and speed in the CSE/SPD slot ('ddd/sss') right after
 *           the position, then gXXX tXXX rXXX pXXX PXXX hXX bXXXXX.
 * Source:   [APRS101 ch.12].
 */
static int test_wx_uncompressed(void)
{
  output_station_type = OUTPUT_STATION_TYPE_WEATHER;
  my_symbol = '_';
  h_set_wx(WX, h_clock() - 600);
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!4722.94N/12244.18W_" WX)) return 1;
  TEST_ASSERT(P.sym_code == '_' && P.has_cse_spd && P.course == 90 && P.speed == 5,
              "wind direction/speed in the CSE/SPD slot");
  TEST_ASSERT(h_wx_calls >= 1, "wx_tx_data1 consulted");
  TEST_PASS("type 4 position + WX, uncompressed (no comment)");
}

/*
 * Verifies: Field order of a compressed weather posit: position with the wind
 *           (converted from mph to knots) in the cs bytes, then the weather
 *           text from the gust field on.
 * Source:   [APRS101 ch.9, ch.12].
 */
static int test_wx_compressed(void)
{
  output_station_type = OUTPUT_STATION_TYPE_WEATHER;
  transmit_compressed_posit = 1;
  my_symbol = '_';
  h_set_wx(WX, h_clock() - 600);
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!" WX_POS_C WX_REST)) return 1;
  TEST_PASS("type 4 position + WX, compressed");
}

/*
 * Verifies: In a complete weather report with a compressed position, the
 * wind direction and speed are in the compressed cs bytes, and the weather
 * text right after csT starts with the gust field ('g'), not with
 * "ddd/sss".
 * Source: [APRS101 ch.12] (Complete Weather Report Format with compressed
 * lat/long: wind direction and speed are in the cs bytes), [APRS101 ch.9]
 * (cs encoding: c = dir/4 + 33, s = log(speed+1)/log(1.08) + 33).
 */
static int test_wx_compressed_wind_in_cs(void)
{
  unsigned char wire[600];
  char line[600], *info;
  int n;

  output_station_type = OUTPUT_STATION_TYPE_WEATHER;
  transmit_compressed_posit = 1;
  my_symbol = '_';
  h_set_wx(WX, h_clock() - 600);              /* wind 090 deg, 5 */
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();

  /* wx_compressed asserts the exact bytes.  Here, strip the APRS-IS header
   * and decode the info field into P. */
  n = h_wire(0, wire, (int)sizeof(wire) - 1);
  wire[n] = '\0';
  snprintf(line, sizeof(line), "%s", (char *)wire);
  TEST_ASSERT(strncmp(line, NET_HDR, strlen(NET_HDR)) == 0, "APRS-IS header");
  info = line + strlen(NET_HDR);
  info[strcspn(info, "\r\n")] = '\0';
  H_ASSERT_POSIT(info, &P, "info field passes APRS validator");

  TEST_ASSERT(P.compressed && P.sym_code == '_', "compressed weather posit");
  if (P.cs_kind != 1)
  {
    fprintf(stderr, "FAIL: cs bytes are '%c%c' (no course/speed data); "
            "APRS101 ch.12 puts the wind direction/speed there\n", P.cs_c, P.cs_s);
    return 1;
  }
  TEST_ASSERT(P.cs_course >= 88 && P.cs_course <= 92, "cs course = wind direction 090");
  TEST_ASSERT(P.cs_speed > 3.0 && P.cs_speed < 7.0, "cs speed = wind speed 5");
  H_ASSERT_STR("g010t072r000p000P000h55b10132", P.comment,
               "weather text after csT starts at the gust field");
  TEST_PASS("compressed weather posit carries the wind in cs");
}

/*
 * Verifies: The wind, not the station's own motion or PHG, is in the cs bytes
 *           of a compressed weather posit.
 * Source:   [APRS101 ch.9, ch.12].
 */
static int test_wx_compressed_ignores_motion_and_phg(void)
{
  output_station_type = OUTPUT_STATION_TYPE_WEATHER;
  transmit_compressed_posit = 1;
  my_symbol = '_';
  my_last_course = 180;
  my_last_speed = 55;
  snprintf(my_phg, sizeof(my_phg), "PHG5132");
  h_set_wx(WX, h_clock() - 600);
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!" WX_POS_C WX_REST)) return 1;
  TEST_PASS("compressed WX posit carries the wind, not our motion or PHG");
}

/*
 * Verifies: Calm wind (000/000) is sent as direction 0, speed 0. A blank csT
 *           would mean that there is no wind data.
 * Source:   [APRS101 ch.9, ch.12].
 */
static int test_wx_compressed_calm(void)
{
  output_station_type = OUTPUT_STATION_TYPE_WEATHER;
  transmit_compressed_posit = 1;
  my_symbol = '_';
  h_set_wx("000/000" WX_REST, h_clock() - 600);
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!/6RF_/L&x_!!C" WX_REST)) return 1;
  TEST_ASSERT(P.cs_kind == 1 && P.cs_course == 0 && near(P.cs_speed, 0.0, 1e-9),
              "cs holds direction 0, speed 0");
  TEST_PASS("compressed WX posit with calm wind");
}

/*
 * Verifies: With unknown wind (".../...") csT is blank, also when the station
 *           is moving.
 * Source:   [APRS101 ch.9] (c is a space: csT carries no data).
 */
static int test_wx_compressed_unknown_wind(void)
{
  output_station_type = OUTPUT_STATION_TYPE_WEATHER;
  transmit_compressed_posit = 1;
  my_symbol = '_';
  my_last_course = 180;
  my_last_speed = 55;
  h_set_wx(".../..." WX_REST, h_clock() - 600);
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!/6RF_/L&x_   " WX_REST)) return 1;
  TEST_PASS("compressed WX posit with unknown wind");
}

/*
 * Verifies: Station type 4 with no weather data sends the plain fixed-station
 *           posit ('!', position, comment).
 * Source:   Xastir behavior (no spec rule).
 */
static int test_wx_none_falls_back_fixed(void)
{
  output_station_type = OUTPUT_STATION_TYPE_WEATHER;
  h_set_wx("", 0);
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!" POS_U "Test")) return 1;
  TEST_PASS("type 4 without WX data falls back to fixed format");
}

/*
 * Verifies: Weather report with position and timestamp: '@', a DHM zulu
 *           timestamp, the position with '_', then the weather data.
 * Source:   [APRS101 ch.6, ch.12].
 * Note:     Using the weather sample time as the timestamp is Xastir's choice.
 */
static int test_wx_zulu_uncompressed(void)
{
  output_station_type = OUTPUT_STATION_TYPE_WEATHER_ZULU;
  my_symbol = '_';
  h_set_wx(WX, h_clock() - 3600);          /* WX sample time, not now */
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "@050608z4722.94N/12244.18W_" WX)) return 1;
  TEST_ASSERT(P.ts2 == 6 && P.ts3 == 8, "timestamp is the WX sample time (06:08z)");
  TEST_PASS("type 5 zulu DHM + WX, uncompressed");
}

/*
 * Verifies: Timestamped compressed weather posit field order.
 * Source:   [APRS101 ch.6, ch.9, ch.12].
 */
static int test_wx_zulu_compressed(void)
{
  output_station_type = OUTPUT_STATION_TYPE_WEATHER_ZULU;
  transmit_compressed_posit = 1;
  my_symbol = '_';
  h_set_wx(WX, h_clock() - 3600);
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "@050608z" WX_POS_C WX_REST)) return 1;
  TEST_PASS("type 5 zulu DHM + WX, compressed");
}

/*
 * Verifies: Station type 5 with no weather data sends the plain fixed-station
 *           posit, with no timestamp.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_wx_zulu_none_falls_back_fixed(void)
{
  output_station_type = OUTPUT_STATION_TYPE_WEATHER_ZULU;
  h_set_wx("", 0);
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!" POS_U "Test")) return 1;
  TEST_PASS("type 5 without WX data falls back to fixed format");
}

/*
 * Verifies: '=' = position without timestamp, with APRS messaging.
 * Source:   [APRS101 ch.5].
 */
static int test_message_capable_equals(void)
{
  aprs_station_message_type = '=';
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "=" POS_U "Test")) return 1;
  TEST_PASS("messaging-capable station uses '='");
}

/*
 * Verifies: A weather report without a timestamp also uses '=' when the
 *           station is messaging-capable.
 * Source:   [APRS101 ch.5, ch.12].
 */
static int test_wx_message_capable_equals(void)
{
  aprs_station_message_type = '=';
  output_station_type = OUTPUT_STATION_TYPE_WEATHER;
  my_symbol = '_';
  h_set_wx(WX, h_clock() - 600);
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "=4722.94N/12244.18W_" WX)) return 1;
  TEST_PASS("messaging-capable weather station uses '='");
}

/*
 * Verifies: Data Type Identifier for timestamped reports.
 * Source:   [APRS101 ch.5] ('/' without messaging, '@' with messaging).
 * Note:     QUIRK: Xastir always uses '@'.
 */
static int test_quirk_timestamp_ignores_message_type(void)
{
  /* APRS101: '/' = timestamped without messaging, '@' = with messaging.
   * Xastir always sends '@' for timestamped posits, even when configured
   * as non-messaging ('!'). */
  aprs_station_message_type = '!';
  output_station_type = OUTPUT_STATION_TYPE_MOBILE_ZULU;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "@050708z" POS_U "000/000Test")) return 1;
  TEST_PASS("QUIRK: timestamped posits always use '@'");
}

/*
 * Verifies: The AX.25 destination is the software's tocall (APX... for
 *           Xastir), not a station callsign.
 * Source:   [APRS101 ch.4] (generic APRS destination callsigns / software
 *           tocalls).
 */
static int test_altnet_off_uses_real_tocall(void)
{
  char exp[256];

  altnet = 0;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  snprintf(exp, sizeof(exp), "%s>%s,TCPIP*:!" POS_U "Test\r\n", H_CALL, XASTIR_TOCALL);
  H_ASSERT_WIRE(0, exp, "real XASTIR_TOCALL destination");
  TEST_PASS("altnet off -> destination is XASTIR_TOCALL");
}


/* ------------------------------------------------------------------ */
/* Device types                                                        */
/* ------------------------------------------------------------------ */

/*
 * Verifies: Command-mode TNC sequence: 0x03 MYCALL, 0x03 UNPROTO <tocall> VIA
 *           <path>, 0x03 CONV, then the info line. Each ends in CR.
 * Source:   [TNC2], [APRS101 ch.4].
 */
static int test_dev_serial_tnc(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_tnc(0, "WIDE1-1,WIDE2-1", "!" POS_U "Test")) return 1;
  TEST_PASS("SERIAL_TNC: MYCALL, UNPROTO, CONV, posit");
}

/*
 * Verifies: Same TNC-2 command sequence on a TNC with an auxiliary GPS port.
 * Source:   [TNC2].
 */
static int test_dev_aux_gps(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC_AUX_GPS, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_tnc(0, "WIDE1-1,WIDE2-1", "!" POS_U "Test")) return 1;
  TEST_PASS("SERIAL_TNC_AUX_GPS behaves as a command-mode TNC");
}

/*
 * Verifies: Same TNC-2 command sequence. DTR selects the TNC on a HSP (shared
 *           GPS/TNC) cable.
 * Source:   [TNC2].
 * Note:     The DTR switching is Xastir/HSP-cable behavior.
 */
static int test_dev_hsp_gps(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC_HSP_GPS, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_tnc(0, "WIDE1-1,WIDE2-1", "!" POS_U "Test")) return 1;
  H_ASSERT_INT(0, port_data[0].dtr, "DTR dropped to talk to the TNC");
  TEST_PASS("SERIAL_TNC_HSP_GPS drops DTR then behaves as a TNC");
}

/*
 * Verifies: The converse command follows UNPROTO in the TNC-2 sequence. Its
 *           spelling comes from the port configuration.
 * Source:   [TNC2] (CONVERS / CONV / K).
 */
static int test_dev_custom_converse(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  snprintf(devices[0].device_converse_string, sizeof(devices[0].device_converse_string), "K");
  output_my_aprs_data();
  H_ASSERT_WIRE(0, "\x03MYCALL " H_CALL "\r\x03UNPROTO " H_TOCALL " VIA WIDE1-1,WIDE2-1\r"
                "\x03K\r!" POS_U "Test\r", "configured converse command");
  TEST_PASS("TNC converse command comes from the port config");
}

/*
 * Verifies: One KISS frame carrying a UI frame from N7ABC-9 to the tocall via
 *           the unproto path. No TNC commands.
 * Source:   [AX25 §3.12, §3.4, §4.3.3.6], [APRS101 ch.3], [KISS].
 */
static int test_dev_kiss(void)
{
  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_kiss(0, H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1", "!" POS_U "Test")) return 1;
  TEST_PASS("SERIAL_KISS_TNC: single AX.25 UI frame, no TNC commands");
}

/*
 * Verifies: Multi-port KISS uses the same framing. The command byte's high
 *           nibble is the TNC port, 0 here.
 * Source:   [KISS] (command byte: port in high nibble, command 0 = data).
 */
static int test_dev_mkiss(void)
{
  h_add_port(0, DEVICE_SERIAL_MKISS_TNC, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  /* Note: KISS command byte is always 0x00 (port 0), even for MKISS */
  if (expect_kiss(0, H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1", "!" POS_U "Test")) return 1;
  TEST_PASS("SERIAL_MKISS_TNC: same frame as KISS on KISS port 0");
}

/*
 * Verifies: One AGWPE 'V' frame carrying the path as vias.
 * Source:   [AGWPE].
 */
static int test_dev_agwpe(void)
{
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_agwpe(0, "WIDE1-1,WIDE2-1", "!" POS_U "Test")) return 1;
  TEST_PASS("NET_AGWPE: one 'V' frame with path as vias");
}

/*
 * Verifies: On a kernel AX.25 port the TNC commands and the posit go to
 *           data_out_ax25(), not the ring buffer. MYCALL sets ui_call and
 *           bytes_output counts all four strings.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_dev_ax25_kernel(void)
{
  size_t sent = strlen("\x03MYCALL " H_CALL "\r") +
                strlen("\x03UNPROTO " H_TOCALL " VIA WIDE1-1,WIDE2-1\r") +
                strlen("\x03""CONV\r") + strlen("!" POS_U "Test\r");

  h_add_port(0, DEVICE_AX25_TNC, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  TEST_ASSERT(wire_empty(0), "kernel AX.25 port never uses the ring buffer");
  H_ASSERT_STR(H_CALL, port_data[0].ui_call, "MYCALL parsed into ui_call");
  H_ASSERT_INT((long)sent, (long)port_data[0].bytes_output, "all four strings passed to the socket layer");
  TEST_PASS("AX25_TNC: commands and posit routed to data_out_ax25");
}

/*
 * Verifies: GPS, gpsd and weather-station ports are never sent a posit or shown
 *           a display line.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_dev_non_tnc_ignored(void)
{
  h_add_port(0, DEVICE_SERIAL_GPS, DEVICE_UP, H_TX_ON);
  h_add_port(1, DEVICE_NET_GPSD, DEVICE_UP, H_TX_ON);
  h_add_port(2, DEVICE_SERIAL_WX, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  TEST_ASSERT(wire_empty(0) && wire_empty(1) && wire_empty(2), "nothing sent to GPS/WX ports");
  H_ASSERT_INT(0, h_display_n, "nothing displayed");
  TEST_PASS("non-transmitting device types get nothing");
}


/* ------------------------------------------------------------------ */
/* Position field encoding                                             */
/* ------------------------------------------------------------------ */

/*
 * Verifies: Hemisphere letters: S for south latitude, E for east longitude.
 * Source:   [APRS101 ch.6].
 */
static int test_pos_south_east(void)
{
  snprintf(my_lat, sizeof(my_lat), "3352.123S");
  snprintf(my_long, sizeof(my_long), "15112.456E");
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!3352.12S/15112.46E>Test")) return 1;
  TEST_ASSERT(P.lat < 0 && P.lon > 0, "south / east signs");
  TEST_PASS("southern / eastern hemisphere, uncompressed");
}

/*
 * Verifies: Base-91 compression: YYYY = 380926 x (90 - lat) and XXXX = 190463
 *           x (180 + lon). Decoding the bytes gives back the high-resolution
 *           input.
 * Source:   [APRS101 ch.9].
 */
static int test_pos_south_east_compressed(void)
{
  transmit_compressed_posit = 1;
  snprintf(my_lat, sizeof(my_lat), "3352.123S");
  snprintf(my_long, sizeof(my_long), "15112.456E");
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!/_XxItagO>   Test")) return 1;
  TEST_ASSERT(near(P.lat, -(33 + 52.123 / 60), 1e-5) && near(P.lon, 151 + 12.456 / 60, 1e-5),
              "compressed decodes to input");
  TEST_PASS("southern / eastern hemisphere, compressed");
}

/*
 * Verifies: Fixed-width fields: latitude degrees are 2 digits and longitude
 *           degrees 3 digits, zero padded.
 * Source:   [APRS101 ch.6].
 */
static int test_pos_zero_padded(void)
{
  snprintf(my_lat, sizeof(my_lat), "0512.340N");
  snprintf(my_long, sizeof(my_long), "00712.340E");
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!0512.34N/00712.34E>Test")) return 1;
  TEST_PASS("single-digit degrees are zero padded (8/9 char fields)");
}

/*
 * Verifies: Uncompressed positions carry hundredths of a minute.
 * Source:   [APRS101 ch.6].
 * Note:     How Xastir rounds its 0.001' internal position is its own choice.
 */
static int test_pos_round_down(void)
{
  snprintf(my_lat, sizeof(my_lat), "4722.934N");
  snprintf(my_long, sizeof(my_long), "12244.171W");
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!4722.93N/12244.17W>Test")) return 1;
  TEST_PASS("high-res minutes round down to 0.01'");
}

/*
 * Verifies: Rounding never produces 60.00 minutes; the carry goes into the
 *           degrees.
 * Source:   [APRS101 ch.6] (minutes 00-59.99).
 */
static int test_pos_minute_carry(void)
{
  snprintf(my_lat, sizeof(my_lat), "4759.996N");
  snprintf(my_long, sizeof(my_long), "12259.999W");
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!4800.00N/12300.00W>Test")) return 1;
  TEST_PASS("rounding 59.996' carries into degrees");
}

/*
 * Verifies: Symbol table identifier backslash selects the alternate table. It sits
 *           between latitude and longitude.
 * Source:   [APRS101 ch.8, ch.20].
 */
static int test_pos_alternate_table(void)
{
  my_group = '\\';
  my_symbol = 'k';
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!4722.94N\\12244.18WkTest")) return 1;
  TEST_ASSERT(P.sym_table == '\\' && P.sym_code == 'k', "alternate table symbol");
  TEST_PASS("alternate symbol table");
}

/*
 * Verifies: A numeric overlay character replaces the alternate table
 *           identifier.
 * Source:   [APRS101 ch.20].
 */
static int test_pos_overlay(void)
{
  my_group = '3';
  my_symbol = '#';
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!4722.94N312244.18W#Test")) return 1;
  TEST_PASS("numeric overlay, uncompressed");
}

/*
 * Verifies: In the compressed format, overlay digits 0-9 become the letters
 *           a-j.
 * Source:   [APRS101 ch.9].
 */
static int test_pos_overlay_compressed(void)
{
  transmit_compressed_posit = 1;
  my_group = '3';
  my_symbol = '#';
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!d6RF_/L&x#   Test")) return 1;
  H_ASSERT_INT('d', P.sym_table, "overlay 3 -> 'd' in compressed format");
  TEST_PASS("numeric overlay maps 0-9 -> a-j when compressed");
}

static int amb_case(int amb, const char *info)
{
  position_amb_chars = amb;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, info)) return 1;
  if (!transmit_compressed_posit)
  {
    H_ASSERT_INT(amb, P.ambiguity, "validator counts the blanked digits");
  }
  return 0;
}

/*
 * Verifies: Position ambiguity replaces the rightmost 1-4 digits of both
 *           latitude and longitude with spaces, keeping the '.' and the
 *           hemisphere letter.
 * Source:   [APRS101 ch.6].
 */
static int test_ambiguity_uncompressed(void)
{
  if (amb_case(1, "!4722.9 N/12244.1 W>Test")) return 1;
  h_reset();
  if (amb_case(2, "!4722.  N/12244.  W>Test")) return 1;
  h_reset();
  if (amb_case(3, "!472 .  N/1224 .  W>Test")) return 1;
  h_reset();
  if (amb_case(4, "!47  .  N/122  .  W>Test")) return 1;
  TEST_PASS("position ambiguity 1-4 blanks digits with spaces");
}

/*
 * Verifies: A compressed position stays a valid 13-byte base-91 field when
 *           ambiguity is on.
 * Source:   [APRS101 ch.9].
 * Note:     APRS101 defines no ambiguity for compressed reports. Zeroing the
 *           digits before compressing is Xastir practice.
 */
static int test_ambiguity_compressed(void)
{
  transmit_compressed_posit = 1;
  if (amb_case(1, "!/6RI@/L)[>   Test")) return 1;
  h_reset();
  transmit_compressed_posit = 1;
  if (amb_case(2, "!/6S--/L-->   Test")) return 1;
  h_reset();
  transmit_compressed_posit = 1;
  if (amb_case(3, "!/6T]]/M]]>   Test")) return 1;
  h_reset();
  transmit_compressed_posit = 1;
  if (amb_case(4, "!/6d!!/]!!>   Test")) return 1;
  TEST_PASS("position ambiguity 1-4 zeroes digits before compression");
}


/* ------------------------------------------------------------------ */
/* Data extensions                                                     */
/* ------------------------------------------------------------------ */

/*
 * Verifies: The PHGphgd extension is exactly 7 bytes, placed right after the
 *           position and before the comment.
 * Source:   [APRS101 ch.7, ch.8].
 */
static int test_phg_fixed(void)
{
  snprintf(my_phg, sizeof(my_phg), "PHG5132");
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!" POS_U "PHG5132Test")) return 1;
  TEST_ASSERT(P.has_phg && strcmp(P.phg, "PHG5132") == 0, "PHG extension after position");
  TEST_PASS("PHG data extension on fixed posit");
}

/*
 * Verifies: A malformed PHG (not 7 bytes) is not sent as a data extension.
 * Source:   [APRS101 ch.7].
 * Note:     Dropping it rather than fixing it is Xastir's choice.
 */
static int test_phg_too_short_dropped(void)
{
  snprintf(my_phg, sizeof(my_phg), "PHG51");
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!" POS_U "Test")) return 1;
  TEST_PASS("PHG shorter than 6 chars is not sent");
}

/*
 * Verifies: A report carries at most one data extension. Moving-station
 *           formats use the slot for CSE/SPD.
 * Source:   [APRS101 ch.7, ch.8].
 */
static int test_phg_not_on_mobile(void)
{
  snprintf(my_phg, sizeof(my_phg), "PHG5132");
  output_station_type = OUTPUT_STATION_TYPE_MOBILE_ZULU;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "@050708z" POS_U "000/000Test")) return 1;
  TEST_PASS("mobile formats carry CSE/SPD, not PHG");
}

/*
 * Verifies: In compressed reports, c = '{' makes s a radio range: range = 2 x
 *           1.08^(s-33) miles.
 * Source:   [APRS101 ch.9].
 * Note:     Converting PHG to that range is Xastir's choice.
 */
static int test_phg_compressed_range(void)
{
  snprintf(my_phg, sizeof(my_phg), "PHG5132");
  transmit_compressed_posit = 1;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!/6RF_/L&x>{3CTest")) return 1;
  TEST_ASSERT(P.cs_kind == 2 && near(P.cs_range, 7.99, 0.05), "csT encodes radio range ~8 mi");
  TEST_PASS("compressed PHG becomes csT range");
}

/*
 * Verifies: CSE/SPD extension 'ccc/sss': course in degrees and speed in knots,
 *           each 3 digits zero padded, right after the position.
 * Source:   [APRS101 ch.7].
 */
static int test_course_speed_uncompressed(void)
{
  output_station_type = OUTPUT_STATION_TYPE_MOBILE_ZULU;
  my_last_course = 90;
  my_last_speed = 36;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "@050708z" POS_U "090/036Test")) return 1;
  TEST_ASSERT(P.course == 90 && P.speed == 36, "CSE/SPD values");
  TEST_PASS("course/speed extension, uncompressed");
}

/*
 * Verifies: Due north is sent as 360, since 000 means course unknown.
 * Source:   [APRS101 ch.7].
 */
static int test_course_360(void)
{
  output_station_type = OUTPUT_STATION_TYPE_MOBILE_ZULU;
  my_last_course = 360;
  my_last_speed = 10;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "@050708z" POS_U "360/010Test")) return 1;
  TEST_PASS("course 360 sent as 360");
}

/*
 * Verifies: Compressed course/speed: c = course/4 + 33, s =
 *           log(speed+1)/log(1.08) + 33 (knots).
 * Source:   [APRS101 ch.9].
 */
static int test_course_speed_compressed(void)
{
  output_station_type = OUTPUT_STATION_TYPE_MOBILE_ZULU;
  transmit_compressed_posit = 1;
  my_last_course = 90;
  my_last_speed = 36;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "@050708z/6RF_/L&x>7PCTest")) return 1;
  TEST_ASSERT(P.cs_kind == 1 && P.cs_course == 88 && near(P.cs_speed, 36.0, 1.5),
              "csT course 88 (4 deg steps), speed ~36 kt");
  TEST_PASS("course/speed in compressed csT");
}

/*
 * Verifies: A fixed station's posit has no course/speed uncompressed, but the
 *           compressed form encodes them in cs.
 * Source:   Xastir behavior. Pins quirk Q2 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_fixed_compressed_keeps_course(void)
{
  /* Uncompressed fixed posits drop course/speed, but compress_posit()
   * always encodes it, so a fixed compressed posit carries it. */
  my_last_course = 90;
  my_last_speed = 36;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!" POS_U "Test")) return 1;
  h_reset();
  my_last_course = 90;
  my_last_speed = 36;
  transmit_compressed_posit = 1;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!/6RF_/L&x>7PCTest")) return 1;
  TEST_PASS("QUIRK: fixed posit drops CSE/SPD uncompressed, keeps it compressed");
}

/*
 * Verifies: Altitude is '/A=aaaaaa' (6 digits, feet) in the comment. With a
 *           PHG extension the comment, and so /A=, starts after the extension.
 * Source:   [APRS101 ch.6, ch.7].
 */
static int test_altitude_fixed_with_phg(void)
{
  snprintf(my_phg, sizeof(my_phg), "PHG5132");
  my_last_altitude = 1234;
  my_last_altitude_time = h_clock();
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!" POS_U "PHG5132/A=001234Test")) return 1;
  TEST_ASSERT(P.has_alt && P.alt_ft == 1234, "altitude parsed");
  TEST_PASS("fixed: PHG, then /A=, then comment");
}

/*
 * Verifies: /A= comes after the CSE/SPD extension, at the start of the
 *           comment.
 * Source:   [APRS101 ch.6, ch.7].
 */
static int test_altitude_mobile(void)
{
  output_station_type = OUTPUT_STATION_TYPE_MOBILE_ZULU_SECONDS;
  my_last_altitude = 1234;
  my_last_altitude_time = h_clock();
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "@070809h" POS_U "000/000/A=001234Test")) return 1;
  TEST_PASS("mobile: CSE/SPD, then /A=, then comment");
}

/*
 * Verifies: Negative altitude keeps the 6-character width: '-' plus 5 digits.
 * Source:   [APRS101 ch.6] (/A=aaaaaa, feet).
 * Note:     The spec does not define negative values; this format is common
 *           practice and is what parsers such as aprslib accept.
 */
static int test_altitude_negative(void)
{
  my_last_altitude = -50;
  my_last_altitude_time = h_clock();
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!" POS_U "/A=-00050Test")) return 1;
  TEST_ASSERT(P.alt_ft == -50, "negative altitude");
  TEST_PASS("negative altitude is /A=-00050");
}

/*
 * Verifies: No /A= altitude is added when my_last_altitude_time is 0, even
 *           if an altitude value is set.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_altitude_absent_without_time(void)
{
  my_last_altitude = 1234;
  my_last_altitude_time = 0;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!" POS_U "Test")) return 1;
  TEST_PASS("no altitude when altitude time is unset");
}

/*
 * Verifies: Altitude handling in compressed reports.
 * Source:   [APRS101 ch.9] (altitude may go in csT, or as /A= in the comment).
 * Note:     QUIRK: Xastir sends neither.
 */
static int test_quirk_compressed_drops_altitude(void)
{
  transmit_compressed_posit = 1;
  my_last_altitude = 1234;
  my_last_altitude_time = h_clock();
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!" POS_C "Test")) return 1;
  TEST_PASS("QUIRK: compressed posits never carry /A= altitude");
}


/* ------------------------------------------------------------------ */
/* Truncation                                                          */
/* ------------------------------------------------------------------ */

/* Send with a comment of 'clen' letters; expect info == prefix + comment
 * truncated to 'max' total characters. */
static int trunc_case(const char *prefix, int clen, int max)
{
  char info[600];
  int i;

  for (i = 0; i < clen; i++)
  {
    my_comment[i] = (char)('A' + i % 26);
  }
  my_comment[clen] = '\0';
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  snprintf(info, sizeof(info), "%s%s", prefix, my_comment);
  if ((int)strlen(info) > max)
  {
    info[max] = '\0';
  }
  if (expect_net(0, info)) return 1;
  H_ASSERT_INT((int)strlen(info), P.info_len, "info length");
  return 0;
}

static int trunc_boundaries(OutputStationType type, int compressed, const char *prefix, int max);

/*
 * Verifies: Uncompressed report without timestamp: at most 63 characters (DTI
 *           + 19 + 43 comment). Tested one below, at, and one above.
 * Source:   [APRS101 ch.8].
 */
static int test_trunc_fixed_uncompressed(void)
{
  if (trunc_boundaries(OUTPUT_STATION_TYPE_FIXED, 0, "!" POS_U, APRS_SPEC_FIXED_UNCOMP_MAX)) return 1;
  TEST_PASS("fixed uncompressed info capped at 63");
}

/*
 * Verifies: Compressed report without timestamp: at most 54 characters (DTI +
 *           13 + 40 comment).
 * Source:   [APRS101 ch.9].
 */
static int test_trunc_fixed_compressed(void)
{
  if (trunc_boundaries(OUTPUT_STATION_TYPE_FIXED, 1, "!" POS_C, APRS_SPEC_FIXED_COMP_MAX)) return 1;
  TEST_PASS("fixed compressed info capped at 54");
}

/* For one station type and encoding, check comments that make the info
 * field one short of, exactly at, and one over the limit. */
static int trunc_boundaries(OutputStationType type, int compressed, const char *prefix, int max)
{
  int room = max - (int)strlen(prefix);
  int d;

  for (d = -1; d <= 1; d++)
  {
    h_reset();
    output_station_type = type;
    transmit_compressed_posit = compressed;
    if (trunc_case(prefix, room + d, max))
    {
      fprintf(stderr, "  (station type %d, %scompressed, comment %d)\n",
              type, compressed ? "" : "un", room + d);
      return 1;
    }
  }
  return 0;
}

/*
 * Verifies: Timestamped uncompressed report: at most 70 characters (DTI + 7
 *           timestamp + 19 + 7 CSE/SPD + 36 comment), for station types 1-3.
 * Source:   [APRS101 ch.6, ch.7, ch.8].
 */
static int test_trunc_mobile_uncompressed(void)
{
  if (trunc_boundaries(OUTPUT_STATION_TYPE_MOBILE_LOCAL, 0, "@050208/" POS_U "000/000", APRS_SPEC_TS_UNCOMP_MAX)) return 1;
  if (trunc_boundaries(OUTPUT_STATION_TYPE_MOBILE_ZULU, 0, "@050708z" POS_U "000/000", APRS_SPEC_TS_UNCOMP_MAX)) return 1;
  if (trunc_boundaries(OUTPUT_STATION_TYPE_MOBILE_ZULU_SECONDS, 0, "@070809h" POS_U "000/000", APRS_SPEC_TS_UNCOMP_MAX)) return 1;
  TEST_PASS("timestamped uncompressed info capped at 70 (types 1-3)");
}

/*
 * Verifies: Timestamped compressed report: at most 61 characters (DTI + 7
 *           timestamp + 13 + 40 comment).
 * Source:   [APRS101 ch.6, ch.9].
 */
static int test_trunc_mobile_compressed(void)
{
  if (trunc_boundaries(OUTPUT_STATION_TYPE_MOBILE_LOCAL, 1, "@050208/" POS_C, APRS_SPEC_TS_COMP_MAX)) return 1;
  if (trunc_boundaries(OUTPUT_STATION_TYPE_MOBILE_ZULU, 1, "@050708z" POS_C, APRS_SPEC_TS_COMP_MAX)) return 1;
  if (trunc_boundaries(OUTPUT_STATION_TYPE_MOBILE_ZULU_SECONDS, 1, "@070809h" POS_C, APRS_SPEC_TS_COMP_MAX)) return 1;
  TEST_PASS("timestamped compressed info capped at 61 (types 1-3)");
}

/*
 * Verifies: Weather data after the position is not limited to the position-
 *           comment length.
 * Source:   [APRS101 ch.12].
 */
static int test_wx_long_not_truncated(void)
{
  char wx[200], info[400];

  memset(wx, 'x', 199);
  wx[199] = '\0';
  memcpy(wx, WX, strlen(WX));
  output_station_type = OUTPUT_STATION_TYPE_WEATHER;
  my_symbol = '_';
  h_set_wx(wx, h_clock());
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  snprintf(info, sizeof(info), "!4722.94N/12244.18W_%s", wx);
  if (expect_net(0, info)) return 1;
  H_ASSERT_INT(1 + 19 + 199, P.info_len, "full WX string kept");
  TEST_PASS("type 4 WX posit is not cut at the posit limits");
}

/*
 * Verifies: Weather data after a compressed position is not limited to the
 *           compressed position-comment length (54). With the longest
 *           weather string Xastir can hold (199 characters, wx_data[200])
 *           the info field is 1 + 13 + 192 = 206 characters, all sent. The
 *           first 7 characters, the wind, move into the cs bytes.
 * Source:   [APRS101 ch.9, ch.12].
 * Note:     The 256-character cap in the code cannot be reached: wx_data
 *           limits the info field to 219 (uncompressed) or 206 (compressed).
 */
static int test_wx_long_compressed_not_truncated(void)
{
  char wx[200], info[400];

  memset(wx, 'x', 199);
  wx[199] = '\0';
  memcpy(wx, WX, strlen(WX));
  output_station_type = OUTPUT_STATION_TYPE_WEATHER;
  transmit_compressed_posit = 1;
  my_symbol = '_';
  h_set_wx(wx, h_clock());
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  snprintf(info, sizeof(info), "!" WX_POS_C "%s", wx + 7);
  if (expect_net(0, info)) return 1;
  H_ASSERT_INT(1 + 13 + 192, P.info_len, "full WX string kept");
  TEST_PASS("type 4 compressed WX posit is not cut at the posit limits");
}

/*
 * Verifies: Length handling of timestamped weather reports.
 * Source:   [APRS101 ch.12] (no position-comment limit applies to weather
 *           data).
 * Note:     QUIRK: Xastir truncates type 5 at 70.
 */
static int test_quirk_wx_zulu_truncated_at_70(void)
{
  /* Type 5 reuses the timestamped-posit limit (70), which chops a long
   * weather report. */
  char wx[100], info[200];

  snprintf(wx, sizeof(wx), "%s%s", WX, "s000L1234#456F7890");
  output_station_type = OUTPUT_STATION_TYPE_WEATHER_ZULU;
  my_symbol = '_';
  h_set_wx(wx, h_clock());
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  snprintf(info, sizeof(info), "@050708z4722.94N/12244.18W_%s", wx);
  info[70] = '\0';
  if (expect_net(0, info)) return 1;
  TEST_PASS("QUIRK: type 5 WX posit truncated to 70 chars");
}

/*
 * Verifies: Length handling of timestamped compressed weather reports.
 * Source:   [APRS101 ch.12].
 * Note:     QUIRK: Xastir truncates at 61.
 */
static int test_quirk_wx_zulu_compressed_truncated_at_61(void)
{
  char wx[100], info[200];

  snprintf(wx, sizeof(wx), "%s", WX "s000L1234#456F7890");
  output_station_type = OUTPUT_STATION_TYPE_WEATHER_ZULU;
  transmit_compressed_posit = 1;
  my_symbol = '_';
  h_set_wx(wx, h_clock());
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  snprintf(info, sizeof(info), "@050708z" WX_POS_C "%s", wx + 7);
  info[61] = '\0';
  if (expect_net(0, info)) return 1;
  TEST_PASS("QUIRK: type 5 compressed WX posit truncated to 61 chars");
}


/* ------------------------------------------------------------------ */
/* Gates and emergency mode                                            */
/* ------------------------------------------------------------------ */

/*
 * Verifies: Global transmit_disable: no bytes on any port, and no display
 *           line, log line, x_spider copy or popup. The path rotation does
 *           not advance.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_gate_transmit_disable(void)
{
  transmit_disable = 1;
  log_net_data = 1;
  log_tnc_data = 1;
  enable_server_port = 1;
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_add_port(1, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  TEST_ASSERT(wire_empty(0) && wire_empty(1), "no bytes on any port");
  H_ASSERT_INT(0, h_display_n + h_log_n + h_spider_len + h_popup_n,
               "no display, log, x_spider or popup");
  H_ASSERT_INT(0, devices[0].unprotonum, "path rotation untouched");
  TEST_PASS("global transmit disable sends and logs nothing");
}

/*
 * Verifies: An emergency beacon with transmit disabled sends nothing and raises
 *           the POPEM00035/POPEM00047 warning.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_gate_transmit_disable_emergency(void)
{
  transmit_disable = 1;
  emergency_beacon = 1;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  TEST_ASSERT(wire_empty(0), "no bytes");
  H_ASSERT_INT(1, h_popup_n, "one warning");
  H_ASSERT_STR("POPEM00035", h_popup[0].a, "warning title");
  H_ASSERT_STR("POPEM00047", h_popup[0].b, "emergency-not-sent text");
  TEST_PASS("emergency beacon with transmit disabled warns the operator");
}

/*
 * Verifies: posit_tx_disable: no TNC commands, posit, display line or x_spider
 *           copy, but the net log is still written.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_gate_posit_tx_disable(void)
{
  posit_tx_disable = 1;
  log_net_data = 1;
  enable_server_port = 1;
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_add_port(1, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  TEST_ASSERT(wire_empty(0) && wire_empty(1), "no TNC commands and no posit");
  H_ASSERT_INT(0, h_display_n, "nothing displayed");
  H_ASSERT_INT(0, h_spider_len, "nothing sent to x_spider");
  H_ASSERT_INT(1, h_log_n, "net log still written");
  H_ASSERT_STR(NET_HDR "!" POS_U "Test\r", h_log[0].b, "net log line");
  TEST_PASS("posit_tx_disable stops posits but still logs");
}

/*
 * Verifies: Down ports and ports with transmit_data=0 send nothing, but their
 *           unproto path rotation still advances.
 * Source:   Xastir behavior. Pins quirk Q6 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_down_port_still_rotates_path(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_DOWN, H_TX_ON);
  h_set_paths(0, "WIDE1-1", "WIDE2-1", "WIDE2-2", NULL);
  h_add_port(1, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_OFF);
  h_set_paths(1, "WIDE1-1", "WIDE2-1", "WIDE2-2", NULL);
  output_my_aprs_data();
  TEST_ASSERT(wire_empty(0) && wire_empty(1), "down / tx-off ports send nothing");
  H_ASSERT_INT(0, h_display_n, "nothing displayed");
  H_ASSERT_INT(1, devices[0].unprotonum, "down port's path still rotated");
  H_ASSERT_INT(1, devices[1].unprotonum, "tx-off port's path still rotated");
  TEST_PASS("QUIRK: down / tx-off TNC ports still advance unproto rotation");
}

/*
 * Verifies: An AGWPE port that is down or has transmit off does not advance
 *           its unproto rotation: AGWPE rotates only when it transmits.
 * Source:   Xastir behavior (no spec rule). Compare quirk Q6 for TNC ports.
 */
static int test_agwpe_down_port_no_rotation(void)
{
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_DOWN, H_TX_ON);
  h_set_paths(0, "WIDE1-1", "WIDE2-1", "WIDE2-2", NULL);
  h_add_port(1, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_OFF);
  h_set_paths(1, "WIDE1-1", "WIDE2-1", "WIDE2-2", NULL);
  output_my_aprs_data();
  TEST_ASSERT(wire_empty(0) && wire_empty(1), "down / tx-off ports send nothing");
  H_ASSERT_INT(0, h_display_n, "nothing displayed");
  H_ASSERT_INT(0, devices[0].unprotonum, "down port's path not rotated");
  H_ASSERT_INT(0, devices[1].unprotonum, "tx-off port's path not rotated");
  TEST_PASS("AGWPE: down / tx-off ports do not advance unproto rotation");
}

/*
 * Verifies: An emergency beacon replaces the comment with "EMERGENCY" and shows
 *           the POPEM00048/POPEM00049 notice.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_emergency_sent(void)
{
  emergency_beacon = 1;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  if (expect_net(0, "!" POS_U "EMERGENCY")) return 1;
  H_ASSERT_INT(1, h_popup_n, "one notice");
  H_ASSERT_STR("POPEM00048", h_popup[0].a, "emergency mode title");
  H_ASSERT_STR("POPEM00049", h_popup[0].b, "emergency mode text");
  TEST_PASS("emergency beacon replaces the comment with EMERGENCY");
}

/*
 * Verifies: An emergency beacon with no usable port raises the
 *           POPEM00035/POPEM00050 warning.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_emergency_not_sent(void)
{
  emergency_beacon = 1;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_DOWN, H_TX_ON);
  output_my_aprs_data();
  TEST_ASSERT(wire_empty(0), "no bytes");
  H_ASSERT_INT(1, h_popup_n, "one warning");
  H_ASSERT_STR("POPEM00035", h_popup[0].a, "warning title");
  H_ASSERT_STR("POPEM00050", h_popup[0].b, "no-interfaces text");
  TEST_PASS("emergency beacon with no usable port warns the operator");
}


/* ------------------------------------------------------------------ */
/* Multiple ports and repeated beacons                                 */
/* ------------------------------------------------------------------ */

/*
 * Verifies: Successive beacons on a command-mode TNC port use unproto paths
 *           1, 2 and 3 in turn, then path 1 again, in the UNPROTO ... VIA
 *           command.
 * Source:   Xastir behavior (no spec rule). Command form per [TNC2].
 */
static int test_rotation_tnc(void)
{
  static const char *paths[] = {"WIDE1-1", "WIDE2-1", "WIDE2-2", "WIDE1-1"};
  int i;

  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1", "WIDE2-1", "WIDE2-2", NULL);
  for (i = 0; i < 4; i++)
  {
    output_my_aprs_data();
    if (expect_tnc(0, paths[i], "!" POS_U "Test")) return 1;
    h_wire_clear(0);
  }
  TEST_PASS("successive beacons rotate through the TNC paths");
}

/*
 * Verifies: Successive beacons on a KISS port use unproto paths 1, 2 and 3 in
 *           turn, as AX.25 digipeater addresses.
 * Source:   Xastir behavior (no spec rule). Addresses per [AX25 §3.12].
 */
static int test_rotation_kiss(void)
{
  static const char *hdrs[] =
  {
    H_CALL ">" H_TOCALL ",WIDE1-1", H_CALL ">" H_TOCALL ",WIDE2-1", H_CALL ">" H_TOCALL ",WIDE2-2"
  };
  int i;

  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1", "WIDE2-1", "WIDE2-2", NULL);
  for (i = 0; i < 3; i++)
  {
    output_my_aprs_data();
    if (expect_kiss(0, hdrs[i], "!" POS_U "Test")) return 1;
    h_wire_clear(0);
  }
  TEST_PASS("successive beacons rotate through the KISS paths");
}

/*
 * Verifies: Successive beacons on an AGWPE port use unproto paths 1, 2 and 3 in
 *           turn, as 'V' frame vias.
 * Source:   Xastir behavior (no spec rule). Frame per [AGWPE].
 */
static int test_rotation_agwpe(void)
{
  static const char *paths[] = {"WIDE1-1", "WIDE2-1", "WIDE2-2"};
  int i;

  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1", "WIDE2-1", "WIDE2-2", NULL);
  for (i = 0; i < 3; i++)
  {
    output_my_aprs_data();
    if (expect_agwpe(0, paths[i], "!" POS_U "Test")) return 1;
    h_wire_clear(0);
  }
  TEST_PASS("successive beacons rotate through the AGWPE paths");
}

/*
 * Verifies: The beacon goes to the AGWPE radio port configured for the
 *           interface. The configured port is 1-based ("3"); the frame
 *           header carries it 0-based (2).
 * Source:   [AGWPE] (Port field, bytes 0-3, 0-based).
 */
static int test_agwpe_radio_port(void)
{
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  snprintf(devices[0].device_host_filter_string,
           sizeof(devices[0].device_host_filter_string), "3");
  output_my_aprs_data();
  if (expect_agwpe(0, "WIDE1-1,WIDE2-1", "!" POS_U "Test")) return 1;
  TEST_PASS("AGWPE: beacon sent to the configured radio port");
}

/*
 * Verifies: Each port gets its own framing of the same info field: TNC-2
 *           command mode, APRS-IS line, KISS UI frame, AGWPE 'V' frame.
 * Source:   [TNC2], [APRSIS], [KISS], [AX25], [AGWPE].
 */
static int test_multi_port(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_add_port(1, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  h_add_port(2, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(2, "WIDE2-2", NULL, NULL, NULL);
  h_add_port(3, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  h_set_paths(3, "WIDE1-1", NULL, NULL, NULL);
  output_my_aprs_data();
  if (expect_tnc(0, "WIDE1-1,WIDE2-1", "!" POS_U "Test")) return 1;
  if (expect_net(1, "!" POS_U "Test")) return 1;
  if (expect_kiss(2, H_CALL ">" H_TOCALL ",WIDE2-2", "!" POS_U "Test")) return 1;
  if (expect_agwpe(3, "WIDE1-1", "!" POS_U "Test")) return 1;
  H_ASSERT_INT(4, h_display_n, "one display line per port");
  TEST_PASS("each port gets its own correctly framed copy");
}

/*
 * Verifies: A timestamped weather posit (station type 5) reaches every port
 *           as the identical info field, framed per port, and the timestamp
 *           is the weather sample time.
 * Source:   [APRS101 ch.6, ch.12]. Framing per [TNC2], [APRSIS], [KISS],
 *           [AX25], [AGWPE].
 */
static int check_multi_port_wx_zulu(int compressed)
{
  const char *info = compressed ? "@050608z" WX_POS_C WX_REST
                                : "@050608z4722.94N/12244.18W_" WX;

  transmit_compressed_posit = compressed;

  output_station_type = OUTPUT_STATION_TYPE_WEATHER_ZULU;
  my_symbol = '_';
  h_set_wx(WX, h_clock() - 3600);
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_add_port(1, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  h_add_port(2, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(2, "WIDE2-2", NULL, NULL, NULL);
  h_add_port(3, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  h_set_paths(3, "WIDE1-1", NULL, NULL, NULL);
  output_my_aprs_data();
  if (expect_tnc(0, "WIDE1-1,WIDE2-1", info)) return 1;
  if (expect_net(1, info)) return 1;
  if (expect_kiss(2, H_CALL ">" H_TOCALL ",WIDE2-2", info)) return 1;
  if (expect_agwpe(3, "WIDE1-1", info)) return 1;
  H_ASSERT_INT(4, h_display_n, "one display line per port");
  H_ASSERT_INT(1, h_wx_calls, "one weather sample for all ports");
  TEST_PASS("each port gets the same timestamped weather info field");
}

static int test_multi_port_wx_zulu(void)
{
  return check_multi_port_wx_zulu(0);
}

static int test_multi_port_wx_zulu_compressed(void)
{
  return check_multi_port_wx_zulu(1);
}

/* Five ports in mixed states, so each skipped port sits next to a working
 * one: 0 TNC down, 1 TNC working (default path), 2 NET transmit off,
 * 3 KISS working (WIDE2-2), 4 TNC transmit off. The skipped TNC ports use
 * WIDE3-3, a path no working port uses, so a leak from them is visible. */
static void mixed_ports_setup(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_DOWN, H_TX_ON);
  h_set_paths(0, "WIDE3-3", NULL, NULL, NULL);
  h_add_port(1, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_add_port(2, DEVICE_NET_STREAM, DEVICE_UP, H_TX_OFF);
  h_add_port(3, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(3, "WIDE2-2", NULL, NULL, NULL);
  h_add_port(4, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_OFF);
  h_set_paths(4, "WIDE3-3", NULL, NULL, NULL);
}

/*
 * Verifies: With working ports mixed among down and transmit-off ports, only
 *           the working ports send, each with its own path and framing, and
 *           only they get display lines. Skipped ports before or after a
 *           working port do not change its output.
 * Source:   Xastir behavior (no spec rule). Framing per [TNC2], [KISS],
 *           [AX25].
 */
static int test_mixed_port_states(void)
{
  mixed_ports_setup();
  output_my_aprs_data();
  TEST_ASSERT(wire_empty(0), "port 0 (down) sends nothing");
  if (expect_tnc(1, "WIDE1-1,WIDE2-1", "!" POS_U "Test")) return 1;
  TEST_ASSERT(wire_empty(2), "port 2 (transmit off) sends nothing");
  if (expect_kiss(3, H_CALL ">" H_TOCALL ",WIDE2-2", "!" POS_U "Test")) return 1;
  TEST_ASSERT(wire_empty(4), "port 4 (transmit off) sends nothing");
  H_ASSERT_INT(2, h_display_n, "display lines for the two working ports only");
  H_ASSERT_INT(1, h_display[0].port, "first display line is port 1");
  H_ASSERT_STR(H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1:!" POS_U "Test", h_display[0].b,
               "port 1 display line");
  H_ASSERT_INT(3, h_display[1].port, "second display line is port 3");
  H_ASSERT_STR(H_CALL ">" H_TOCALL ",WIDE2-2:!" POS_U "Test", h_display[1].b,
               "port 3 display line");
  TEST_PASS("mixed port states: only working ports send, each unaffected");
}

/*
 * Verifies: The TNC log line takes its path from the last TNC-type port in
 *           the loop even when that port did not transmit. Here it logs
 *           WIDE3-3 from port 4 (transmit off); nothing was sent via WIDE3-3.
 * Source:   Xastir behavior. Pins quirk Q16 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_tnc_log_path_from_skipped_port(void)
{
  log_tnc_data = 1;
  mixed_ports_setup();
  output_my_aprs_data();
  H_ASSERT_INT(1, h_log_n, "one TNC log line");
  H_ASSERT_STR(H_CALL ">" H_TOCALL ",WIDE3-3:!" POS_U "Test\r", h_log[0].b,
               "TNC log uses the skipped port 4's path");
  TEST_PASS("QUIRK: TNC log path comes from a port that did not transmit");
}

/*
 * Verifies: A posit sent on a TNC port is shown once in Incoming Data, tagged
 *           "TX ", as the TNC-2 header plus the info field without the CR.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_display_tnc(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  H_ASSERT_INT(1, h_display_n, "one display line");
  H_ASSERT_STR("TX ", h_display[0].a, "display tag");
  H_ASSERT_INT(0, h_display[0].port, "display port");
  H_ASSERT_STR(H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1:!" POS_U "Test", h_display[0].b,
               "display line (CR stripped)");
  TEST_PASS("transmitted posit shown in Incoming Data");
}

/*
 * Verifies: The display line for an APRS-IS posit is our header with an empty
 *           path, followed by the NET data with its own header.
 * Source:   Xastir behavior. Pins quirk Q7 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_display_net_double_header(void)
{
  /* NET ports have no unproto path, so the display line is built with an
   * empty path AND the NET header that is already in the data. */
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  H_ASSERT_INT(1, h_display_n, "one display line");
  H_ASSERT_STR(H_CALL ">" H_TOCALL ",:" NET_HDR "!" POS_U "Test", h_display[0].b,
               "NET display line");
  TEST_PASS("QUIRK: NET display line has empty path and doubled header");
}

/*
 * Verifies: When a TNC port comes first, the NET port's display line shows that
 *           TNC port's path.
 * Source:   Xastir behavior. Pins quirk Q8 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_display_net_reuses_tnc_path(void)
{
  /* The display path for a NET port leaks from the previous TNC port */
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_add_port(1, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  H_ASSERT_INT(2, h_display_n, "two display lines");
  H_ASSERT_STR(H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1:" NET_HDR "!" POS_U "Test",
               h_display[1].b, "NET display line uses port 0's path");
  TEST_PASS("QUIRK: NET display line reuses previous TNC port's path");
}

/*
 * Verifies: The net log line is the APRS-IS header plus the posit and CR. It is
 *           written even when no interface is configured.
 * Source:   Xastir behavior (no spec rule). Line form per [APRSIS].
 */
static int test_log_net(void)
{
  log_net_data = 1;
  output_my_aprs_data();                     /* no ports at all */
  H_ASSERT_INT(1, h_log_n, "one log line");
  H_ASSERT_STR("USER/logs/net.log", h_log[0].a, "net log file");
  H_ASSERT_STR(NET_HDR "!" POS_U "Test\r", h_log[0].b, "net log line");
  TEST_PASS("net log written even with no interfaces");
}

/*
 * Verifies: With several TNC-type ports, the TNC log line uses the header
 *           of the last one (here the KISS port's WIDE2-2).
 * Source:   Xastir behavior (no spec rule).
 */
static int test_log_tnc_uses_last_tnc_path(void)
{
  log_tnc_data = 1;
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1", NULL, NULL, NULL);
  h_add_port(1, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  h_add_port(2, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(2, "WIDE2-2", NULL, NULL, NULL);
  output_my_aprs_data();
  H_ASSERT_INT(1, h_log_n, "one TNC log line");
  H_ASSERT_STR("USER/logs/tnc.log", h_log[0].a, "tnc log file");
  H_ASSERT_STR(H_CALL ">" H_TOCALL ",WIDE2-2:!" POS_U "Test\r", h_log[0].b,
               "header from the last TNC-type port");
  TEST_PASS("TNC log uses the last TNC port's header");
}

/*
 * Verifies: No TNC log line is written when no TNC-type port is configured.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_log_tnc_needs_tnc_port(void)
{
  log_tnc_data = 1;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_aprs_data();
  H_ASSERT_INT(0, h_log_n, "no TNC log without a TNC port");
  TEST_PASS("TNC log skipped when no TNC port is configured");
}

/*
 * Verifies: The posit relayed to x_spider clients uses the APRS-IS line format
 *           with CR LF.
 * Source:   [APRSIS].
 */
static int test_x_spider(void)
{
  enable_server_port = 1;
  output_my_aprs_data();                     /* sent even with no ports */
  H_ASSERT_STR(NET_HDR "!" POS_U "Test\r\n", h_spider, "x_spider line");
  TEST_PASS("posit forwarded to x_spider with CR LF");
}


int main(int argc, char *argv[])
{
  static const h_test_t tests[] =
  {
    {"fixed_uncompressed", test_fixed_uncompressed},
    {"fixed_compressed", test_fixed_compressed},
    {"mobile_local_uncompressed", test_mobile_local_uncompressed},
    {"mobile_local_compressed", test_mobile_local_compressed},
    {"mobile_zulu_dhm_uncompressed", test_mobile_zulu_dhm_uncompressed},
    {"mobile_zulu_dhm_compressed", test_mobile_zulu_dhm_compressed},
    {"mobile_zulu_hms_uncompressed", test_mobile_zulu_hms_uncompressed},
    {"mobile_zulu_hms_compressed", test_mobile_zulu_hms_compressed},
    {"wx_uncompressed", test_wx_uncompressed},
    {"wx_compressed", test_wx_compressed},
    {"wx_compressed_wind_in_cs", test_wx_compressed_wind_in_cs},
    {"wx_compressed_ignores_motion_and_phg", test_wx_compressed_ignores_motion_and_phg},
    {"wx_compressed_calm", test_wx_compressed_calm},
    {"wx_compressed_unknown_wind", test_wx_compressed_unknown_wind},
    {"wx_none_falls_back_fixed", test_wx_none_falls_back_fixed},
    {"wx_zulu_uncompressed", test_wx_zulu_uncompressed},
    {"wx_zulu_compressed", test_wx_zulu_compressed},
    {"wx_zulu_none_falls_back_fixed", test_wx_zulu_none_falls_back_fixed},
    {"message_capable_equals", test_message_capable_equals},
    {"wx_message_capable_equals", test_wx_message_capable_equals},
    {"quirk_timestamp_ignores_message_type", test_quirk_timestamp_ignores_message_type},
    {"altnet_off_uses_real_tocall", test_altnet_off_uses_real_tocall},
    {"dev_serial_tnc", test_dev_serial_tnc},
    {"dev_aux_gps", test_dev_aux_gps},
    {"dev_hsp_gps", test_dev_hsp_gps},
    {"dev_custom_converse", test_dev_custom_converse},
    {"dev_kiss", test_dev_kiss},
    {"dev_mkiss", test_dev_mkiss},
    {"dev_agwpe", test_dev_agwpe},
    {"dev_ax25_kernel", test_dev_ax25_kernel},
    {"dev_non_tnc_ignored", test_dev_non_tnc_ignored},
    {"pos_south_east", test_pos_south_east},
    {"pos_south_east_compressed", test_pos_south_east_compressed},
    {"pos_zero_padded", test_pos_zero_padded},
    {"pos_round_down", test_pos_round_down},
    {"pos_minute_carry", test_pos_minute_carry},
    {"pos_alternate_table", test_pos_alternate_table},
    {"pos_overlay", test_pos_overlay},
    {"pos_overlay_compressed", test_pos_overlay_compressed},
    {"ambiguity_uncompressed", test_ambiguity_uncompressed},
    {"ambiguity_compressed", test_ambiguity_compressed},
    {"phg_fixed", test_phg_fixed},
    {"phg_too_short_dropped", test_phg_too_short_dropped},
    {"phg_not_on_mobile", test_phg_not_on_mobile},
    {"phg_compressed_range", test_phg_compressed_range},
    {"course_speed_uncompressed", test_course_speed_uncompressed},
    {"course_360", test_course_360},
    {"course_speed_compressed", test_course_speed_compressed},
    {"quirk_fixed_compressed_keeps_course", test_quirk_fixed_compressed_keeps_course},
    {"altitude_fixed_with_phg", test_altitude_fixed_with_phg},
    {"altitude_mobile", test_altitude_mobile},
    {"altitude_negative", test_altitude_negative},
    {"altitude_absent_without_time", test_altitude_absent_without_time},
    {"quirk_compressed_drops_altitude", test_quirk_compressed_drops_altitude},
    {"trunc_fixed_uncompressed", test_trunc_fixed_uncompressed},
    {"trunc_fixed_compressed", test_trunc_fixed_compressed},
    {"trunc_mobile_uncompressed", test_trunc_mobile_uncompressed},
    {"trunc_mobile_compressed", test_trunc_mobile_compressed},
    {"wx_long_not_truncated", test_wx_long_not_truncated},
    {"wx_long_compressed_not_truncated", test_wx_long_compressed_not_truncated},
    {"quirk_wx_zulu_truncated_at_70", test_quirk_wx_zulu_truncated_at_70},
    {"quirk_wx_zulu_compressed_truncated_at_61", test_quirk_wx_zulu_compressed_truncated_at_61},
    {"gate_transmit_disable", test_gate_transmit_disable},
    {"gate_transmit_disable_emergency", test_gate_transmit_disable_emergency},
    {"gate_posit_tx_disable", test_gate_posit_tx_disable},
    {"quirk_down_port_still_rotates_path", test_quirk_down_port_still_rotates_path},
    {"agwpe_down_port_no_rotation", test_agwpe_down_port_no_rotation},
    {"emergency_sent", test_emergency_sent},
    {"emergency_not_sent", test_emergency_not_sent},
    {"rotation_tnc", test_rotation_tnc},
    {"rotation_kiss", test_rotation_kiss},
    {"rotation_agwpe", test_rotation_agwpe},
    {"agwpe_radio_port", test_agwpe_radio_port},
    {"multi_port", test_multi_port},
    {"multi_port_wx_zulu", test_multi_port_wx_zulu},
    {"multi_port_wx_zulu_compressed", test_multi_port_wx_zulu_compressed},
    {"mixed_port_states", test_mixed_port_states},
    {"quirk_tnc_log_path_from_skipped_port", test_quirk_tnc_log_path_from_skipped_port},
    {"display_tnc", test_display_tnc},
    {"quirk_display_net_double_header", test_quirk_display_net_double_header},
    {"quirk_display_net_reuses_tnc_path", test_quirk_display_net_reuses_tnc_path},
    {"log_net", test_log_net},
    {"log_tnc_uses_last_tnc_path", test_log_tnc_uses_last_tnc_path},
    {"log_tnc_needs_tnc_port", test_log_tnc_needs_tnc_port},
    {"x_spider", test_x_spider},
    {NULL, NULL}
  };

  return h_run(tests, argc, argv);
}
