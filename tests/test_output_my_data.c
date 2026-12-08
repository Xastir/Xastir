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
 * test_output_my_data.c - Regression tests for output_my_data(), which
 * sends messages, objects, items, queries and igated traffic.
 *
 *   output_my_data(message, port, type, loopback_only, use_igate_path, path)
 *     port            -1 = all ports, else one port
 *     type            0 = cooked (add our header), 1 = raw (igated, as-is)
 *     loopback_only   1 = don't transmit, only log/decode locally
 *     use_igate_path  1 = use the port's igate path if it has one
 *     path            NULL/"" | "DIRECT PATH" | "DEFAULT PATH" | custom
 *
 * Exact wire bytes are asserted for each device type, plus the side
 * channels: Incoming Data display, net/TNC logs, x_spider, and the string
 * handed to decode_ax25_line() for local loopback.
 *
 * Tests named "quirk_" pin current behavior that is inconsistent or
 * questionable, so a refactor can't change it silently.
 */

#include "interface_harness.h"

#define MSG       ":WB7XYZ   :Hello{01"
#define NET_HDR   H_CALL ">" H_TOCALL ",TCPIP*:"
#define DECODE_L  (('L' << 8) | 1)        /* DATA_VIA_LOCAL, dbadd=1 */


/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

/*
 * Verifies: APRS message format: ':' + 9-character space-padded addressee +
 *           ':' + text (max 67, no '|', '~' or '{') + optional '{' message
 *           number of 1-5 alphanumerics.
 * Source:   [APRS101 ch.14].
 */
static int check_msg(const char *info)
{
  aprs_msg_t m;
  char err[WIRE_ERR_LEN];

  if (aprs_parse_message(info, (int)strlen(info), &m, err) != 0)
  {
    fprintf(stderr, "FAIL: message validator: %s\n  Info: '%s'\n", err, info);
    return 1;
  }
  H_ASSERT_STR("WB7XYZ", m.addressee, "addressee");
  H_ASSERT_STR("Hello", m.text, "text");
  H_ASSERT_STR("01", m.id, "message id");
  return 0;
}

/* Command-mode TNC: MYCALL, UNPROTO [VIA path], CONV, message */
/*
 * Verifies: TNC-2 command mode: 0x03 MYCALL, 0x03 UNPROTO <tocall> [VIA
 *           <path>], 0x03 CONV, then the message line. Each ends in CR.
 *           Without VIA the frame has no digipeaters.
 * Source:   [TNC2], [APRS101 ch.4].
 */
static int expect_tnc(int port, const char *path, const char *info)
{
  char exp[1200];

  if (path)
  {
    snprintf(exp, sizeof(exp), "\x03MYCALL %s\r\x03UNPROTO %s VIA %s\r\x03""CONV\r%s\r",
             H_CALL, H_TOCALL, path, info);
  }
  else
  {
    snprintf(exp, sizeof(exp), "\x03MYCALL %s\r\x03UNPROTO %s\r\x03""CONV\r%s\r",
             H_CALL, H_TOCALL, info);
  }
  if (h_wire_eq(port, exp, -1, "TNC command-mode wire"))
  {
    return 1;
  }
  return check_msg(info);
}

/*
 * Verifies: APRS-IS line: SRC>DEST,TCPIP*:info followed by CR LF.
 * Source:   [APRSIS], [APRS101 ch.14].
 */
static int expect_net(int port, const char *info)
{
  char exp[1200];

  snprintf(exp, sizeof(exp), "%s%s\r\n", NET_HDR, info);
  if (h_wire_eq(port, exp, -1, "NET_STREAM wire"))
  {
    return 1;
  }
  return check_msg(info);
}

/*
 * Verifies: Exactly one valid KISS-framed AX.25 UI frame with the expected
 *           address field; the info field is the message plus CR.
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
  H_ASSERT_MEM(want, (int)strlen(want), f[0].info, f[0].info_len, "AX.25 info");
  return check_msg(info);
}

/*
 * Verifies: Exactly one valid AGWPE 'V' frame for the port's configured radio
 *           port, with PID 0xF0, the expected From/To and vias; the info
 *           field has no CR.
 * Source:   [AGWPE].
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
  H_ASSERT_INT('V', f[0].kind, "AGWPE kind");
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
  H_ASSERT_STR(vias, got, "AGWPE vias");
  H_ASSERT_MEM(info, (int)strlen(info), f[0].info, f[0].info_len, "AGWPE info (no CR)");
  return check_msg(info);
}

static int wire_empty(int port)
{
  unsigned char b[16];
  return h_wire(port, b, sizeof(b)) == 0;
}

static int expect_display(const char *line, int port)
{
  H_ASSERT_INT(1, h_display_n, "one Incoming Data line");
  H_ASSERT_STR("TX ", h_display[0].a, "display tag");
  H_ASSERT_INT(port, h_display[0].port, "display port");
  H_ASSERT_STR(line, h_display[0].b, "display line");
  return 0;
}

static int expect_decode(const char *line, int port)
{
  H_ASSERT_INT(1, h_decode_n, "decoded locally once");
  H_ASSERT_STR(line, h_decode[0].b, "string given to decode_ax25_line");
  H_ASSERT_INT(port, h_decode[0].port, "decode port");
  H_ASSERT_INT(DECODE_L, h_decode[0].extra, "decoded as DATA_VIA_LOCAL with dbadd");
  return 0;
}


/* ------------------------------------------------------------------ */
/* NET_STREAM                                                          */
/* ------------------------------------------------------------------ */

/*
 * Verifies: A message on an APRS-IS port is SRC>DEST,TCPIP*: + message + CR
 *           LF.
 * Source:   [APRSIS], [APRS101 ch.14].
 */
static int test_net_basic(void)
{
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  if (expect_net(0, MSG)) return 1;
  if (expect_decode(NET_HDR MSG, 1)) return 1;
  TEST_PASS("NET_STREAM: header + message + CR LF; decoded as from port 1");
}

/*
 * Verifies: Display line for an APRS-IS message: our header with an empty path
 *           ("CALL>DEST,:").
 * Source:   Xastir behavior. Pins quirk Q9 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_net_display_empty_path(void)
{
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  if (expect_display(H_CALL ">" H_TOCALL ",:" MSG, 0)) return 1;
  TEST_PASS("QUIRK: NET display line has an empty path ',:'");
}


/* ------------------------------------------------------------------ */
/* Command-mode TNC path selection                                     */
/* ------------------------------------------------------------------ */

/*
 * Verifies: TNC-2 command sequence with UNPROTO VIA the unproto path.
 * Source:   [TNC2].
 * Note:     Rotating through the configured paths is Xastir behavior.
 */
static int test_tnc_null_path_rotation(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  if (expect_tnc(0, "WIDE1-1,WIDE2-1", MSG)) return 1;
  if (expect_display(H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1:" MSG, 0)) return 1;
  H_ASSERT_INT(1, devices[0].unprotonum, "rotation advanced");
  TEST_PASS("TNC, no path: next unproto path");
}

/*
 * Verifies: An empty path string is treated like NULL: the next unproto path in
 *           the rotation is used.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_tnc_empty_path_rotation(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, "");
  if (expect_tnc(0, "WIDE1-1,WIDE2-1", MSG)) return 1;
  TEST_PASS("TNC, empty path string: same as NULL");
}

/*
 * Verifies: A caller-supplied path goes in UNPROTO ... VIA.
 * Source:   [TNC2].
 */
static int test_tnc_custom_path(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, "WIDE2-2");
  if (expect_tnc(0, "WIDE2-2", MSG)) return 1;
  if (expect_display(H_CALL ">" H_TOCALL ",WIDE2-2:" MSG, 0)) return 1;
  H_ASSERT_INT(0, devices[0].unprotonum, "rotation not advanced");
  TEST_PASS("TNC, custom path: UNPROTO VIA custom");
}

/*
 * Verifies: A direct (no digipeater) packet uses 'UNPROTO <tocall>' with no
 *           VIA, and the logged header has no path.
 * Source:   [TNC2], [APRS101 ch.4].
 */
static int test_tnc_direct_path(void)
{
  log_tnc_data = 1;
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, "DIRECT PATH");
  if (expect_tnc(0, NULL, MSG)) return 1;
  if (expect_display(H_CALL ">" H_TOCALL ":" MSG, 0)) return 1;
  H_ASSERT_INT(1, h_log_n, "TNC log line");
  H_ASSERT_STR(H_CALL ">" H_TOCALL ":" MSG, h_log[0].b, "TNC log has no path");
  TEST_PASS("TNC, DIRECT PATH: UNPROTO without VIA");
}

/*
 * Verifies: The "DEFAULT PATH" keyword selects the next unproto path in the
 *           rotation, on the wire and in the display line.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_tnc_default_path_keyword(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, "DEFAULT PATH");
  if (expect_tnc(0, "WIDE1-1,WIDE2-1", MSG)) return 1;
  if (expect_display(H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1:" MSG, 0)) return 1;
  TEST_PASS("TNC, DEFAULT PATH: next unproto path");
}

/*
 * Verifies: The igate path goes in UNPROTO ... VIA.
 * Source:   [TNC2].
 * Note:     Choosing the igate path is Xastir behavior.
 */
static int test_tnc_igate_path(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE2-1");
  output_my_data(MSG, -1, 0, 0, 1, NULL);
  if (expect_tnc(0, "WIDE2-1", MSG)) return 1;
  H_ASSERT_INT(0, devices[0].unprotonum, "rotation not advanced");
  H_ASSERT_INT(0, h_popup_n, "no warning for a sane igate path");
  TEST_PASS("TNC, use_igate_path: UNPROTO VIA igate path");
}

/*
 * Verifies: With use_igate_path, the display line shows an empty path even
 *           though the igate path went out on the wire.
 * Source:   Xastir behavior. Pins quirk Q10 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_tnc_igate_display_empty_path(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE2-1");
  output_my_data(MSG, -1, 0, 0, 1, NULL);
  if (expect_display(H_CALL ">" H_TOCALL ",:" MSG, 0)) return 1;
  TEST_PASS("QUIRK: igate-path display line shows an empty path");
}

/*
 * Verifies: A configured igate path is ignored unless the caller sets
 *           use_igate_path; the rotation is used instead.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_tnc_igate_not_requested(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE2-1");
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  if (expect_tnc(0, "WIDE1-1,WIDE2-1", MSG)) return 1;
  TEST_PASS("TNC, igate path configured but not requested: rotation");
}

/*
 * Verifies: use_igate_path with no igate path configured falls back to the
 *           rotation.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_tnc_igate_requested_but_empty(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 1, NULL);
  if (expect_tnc(0, "WIDE1-1,WIDE2-1", MSG)) return 1;
  TEST_PASS("TNC, igate path requested but empty: rotation");
}

/*
 * Verifies: On a command-mode TNC port a caller-supplied path beats the igate
 *           path.
 * Source:   Xastir behavior (no spec rule). Every port type uses this order
 *           (see agwpe_custom_overrides_igate).
 */
static int test_tnc_custom_overrides_igate(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE2-1");
  output_my_data(MSG, -1, 0, 0, 1, "WIDE3-3");
  if (expect_tnc(0, "WIDE3-3", MSG)) return 1;
  TEST_PASS("TNC custom path overrides igate path");
}

/*
 * Verifies: On a command-mode TNC port "DEFAULT PATH" beats the igate path.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_tnc_default_overrides_igate(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE2-1");
  output_my_data(MSG, -1, 0, 0, 1, "DEFAULT PATH");
  if (expect_tnc(0, "WIDE1-1,WIDE2-1", MSG)) return 1;
  TEST_PASS("TNC DEFAULT PATH overrides igate path");
}

/*
 * Verifies: "DIRECT PATH" beats the igate path: UNPROTO with no VIA.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_tnc_direct_overrides_igate(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE2-1");
  output_my_data(MSG, -1, 0, 0, 1, "DIRECT PATH");
  if (expect_tnc(0, NULL, MSG)) return 1;
  TEST_PASS("TNC, DIRECT PATH beats igate path");
}

/*
 * Verifies: An antisocial igate path such as WIDE7-7 raises the warning. It is
 *           still sent.
 * Source:   [NEWN].
 */
static int test_tnc_igate_bad_warns(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE7-7");
  output_my_data(MSG, -1, 0, 0, 1, NULL);
  if (expect_tnc(0, "WIDE7-7", MSG)) return 1;
  H_ASSERT_INT(1, h_popup_n, "one warning");
  H_ASSERT_STR("WPUPCFT046", h_popup[0].a, "igate path warning title");
  H_ASSERT_STR("WPUPCFT043", h_popup[0].b, "igate path warning text");
  TEST_PASS("TNC, antisocial igate path: warn but still send");
}

/*
 * Verifies: The igate path warning is raised whenever use_igate_path is set
 *           and the port has an igate path, even when a caller-supplied path
 *           is sent instead of it.
 * Source:   Xastir behavior. Pins quirk Q17 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_tnc_igate_warns_when_overridden(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE7-7");
  output_my_data(MSG, -1, 0, 0, 1, "WIDE3-3");
  if (expect_tnc(0, "WIDE3-3", MSG)) return 1;
  H_ASSERT_INT(1, h_popup_n, "one warning");
  H_ASSERT_STR("WPUPCFT046", h_popup[0].a, "igate path warning title");
  TEST_PASS("QUIRK: TNC igate path warning raised though a custom path is sent");
}

/*
 * Verifies: A TNC port that is down or has transmit off still advances its
 *           unproto rotation in output_my_data(), as in output_my_aprs_data().
 * Source:   Xastir behavior. Pins quirk Q6 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_down_port_still_rotates_path(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_DOWN, H_TX_ON);
  h_set_paths(0, "WIDE1-1", "WIDE2-1", "WIDE2-2", NULL);
  h_add_port(1, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_OFF);
  h_set_paths(1, "WIDE1-1", "WIDE2-1", "WIDE2-2", NULL);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  TEST_ASSERT(wire_empty(0) && wire_empty(1), "down / tx-off ports send nothing");
  H_ASSERT_INT(0, h_display_n, "nothing displayed");
  H_ASSERT_INT(1, devices[0].unprotonum, "down port's path still rotated");
  H_ASSERT_INT(1, devices[1].unprotonum, "tx-off port's path still rotated");
  TEST_PASS("QUIRK: down / tx-off TNC ports still advance unproto rotation");
}

/*
 * Verifies: With "DEFAULT PATH", a NET port after a TNC port shows the TNC
 *           port's rotation path in its display line.
 * Source:   Xastir behavior. Pins quirk Q8 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_display_after_tnc_default_path(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_add_port(1, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, "DEFAULT PATH");
  if (expect_tnc(0, "WIDE1-1,WIDE2-1", MSG)) return 1;
  if (expect_net(1, MSG)) return 1;
  H_ASSERT_INT(2, h_display_n, "one display line per port");
  H_ASSERT_INT(1, h_display[1].port, "second display line is the NET port");
  H_ASSERT_STR(H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1:" MSG, h_display[1].b,
               "NET display line shows the TNC port's rotation path");
  TEST_PASS("QUIRK: NET display after a TNC port shows its DEFAULT PATH rotation");
}

/*
 * Verifies: TNC-2 command sequence on an HSP-cable port.
 * Source:   [TNC2].
 * Note:     DTR switching is HSP-cable behavior.
 */
static int test_hsp_gps_dtr(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC_HSP_GPS, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  if (expect_tnc(0, "WIDE1-1,WIDE2-1", MSG)) return 1;
  H_ASSERT_INT(0, port_data[0].dtr, "DTR dropped to talk to TNC");
  TEST_PASS("HSP_GPS: DTR dropped, then TNC sequence");
}

/*
 * Verifies: In loopback mode an HSP-cable port is not switched: nothing is sent
 *           and DTR stays high (GPS side).
 * Source:   Xastir behavior (no spec rule).
 */
static int test_hsp_gps_loopback_keeps_dtr(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC_HSP_GPS, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 1, 0, NULL);
  TEST_ASSERT(wire_empty(0), "loopback sends nothing");
  H_ASSERT_INT(1, port_data[0].dtr, "DTR untouched in loopback");
  TEST_PASS("HSP_GPS loopback leaves DTR alone");
}

/*
 * Verifies: On a kernel AX.25 port the TNC command strings and the data go to
 *           data_out_ax25(), not the ring buffer. MYCALL sets ui_call and
 *           bytes_output counts every string.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_ax25_kernel(void)
{
  h_add_port(0, DEVICE_AX25_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  TEST_ASSERT(wire_empty(0), "kernel AX.25 port bypasses ring buffer");
  H_ASSERT_STR(H_CALL, port_data[0].ui_call, "MYCALL parsed");
  H_ASSERT_INT((long)(strlen("\x03MYCALL " H_CALL "\r") +
                      strlen("\x03UNPROTO " H_TOCALL " VIA WIDE1-1,WIDE2-1\r") +
                      strlen("\x03""CONV\r") + strlen(MSG "\r")),
               (long)port_data[0].bytes_output, "all strings passed to data_out_ax25");
  TEST_PASS("AX25_TNC: routed through data_out_ax25");
}


/* ------------------------------------------------------------------ */
/* KISS                                                                */
/* ------------------------------------------------------------------ */

/*
 * Verifies: KISS UI frame with the unproto path as digipeaters and no TNC
 *           commands.
 * Source:   [AX25 §3.12, §3.4, §4.3.3.6], [APRS101 ch.3], [KISS].
 */
static int test_kiss_rotation(void)
{
  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  if (expect_kiss(0, H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1", MSG)) return 1;
  if (expect_display(H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1:" MSG, 0)) return 1;
  TEST_PASS("KISS, no path: frame with rotation path, no TNC commands");
}

/*
 * Verifies: DIRECT PATH gives a UI frame whose address field is only
 *           destination and source; the source carries the end-of-address bit.
 * Source:   [AX25 §3.12, §3.4, §4.3.3.6], [APRS101 ch.3], [KISS].
 */
static int test_kiss_direct(void)
{
  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, "DIRECT PATH");
  if (expect_kiss(0, H_CALL ">" H_TOCALL, MSG)) return 1;
  TEST_PASS("KISS, DIRECT PATH: no digipeaters");
}

/*
 * Verifies: A custom path is encoded (upper-cased) as digipeater addresses.
 * Source:   [AX25 §3.12, §3.4, §4.3.3.6], [APRS101 ch.3], [KISS].
 */
static int test_kiss_custom(void)
{
  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, "wide2-2");
  if (expect_kiss(0, H_CALL ">" H_TOCALL ",WIDE2-2", MSG)) return 1;
  TEST_PASS("KISS, custom path: encoded (upper-cased) digipeater");
}

/*
 * Verifies: The igate path is encoded as digipeater addresses.
 * Source:   [AX25 §3.12, §3.4, §4.3.3.6], [APRS101 ch.3], [KISS].
 */
static int test_kiss_igate(void)
{
  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE2-1");
  output_my_data(MSG, -1, 0, 0, 1, NULL);
  if (expect_kiss(0, H_CALL ">" H_TOCALL ",WIDE2-1", MSG)) return 1;
  TEST_PASS("KISS, igate path");
}

/*
 * Verifies: Multi-port KISS uses the same framing, on KISS port 0.
 * Source:   [KISS].
 */
static int test_mkiss(void)
{
  h_add_port(0, DEVICE_SERIAL_MKISS_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  if (expect_kiss(0, H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1", MSG)) return 1;
  TEST_PASS("MKISS behaves as KISS");
}


/* ------------------------------------------------------------------ */
/* AGWPE                                                               */
/* ------------------------------------------------------------------ */

/*
 * Verifies: 'V' frame with the unproto path as vias.
 * Source:   [AGWPE].
 */
static int test_agwpe_rotation(void)
{
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  if (expect_agwpe(0, "WIDE1-1,WIDE2-1", MSG)) return 1;
  if (expect_display(H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1:" MSG, 0)) return 1;
  H_ASSERT_INT(1, devices[0].unprotonum, "rotation advanced once");
  TEST_PASS("AGWPE, no path: 'V' frame with rotation path");
}

/*
 * Verifies: 'V' frame with the custom path as vias.
 * Source:   [AGWPE].
 */
static int test_agwpe_custom(void)
{
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, "WIDE2-2");
  if (expect_agwpe(0, "WIDE2-2", MSG)) return 1;
  TEST_PASS("AGWPE, custom path");
}

/*
 * Verifies: 'V' frame with the next unproto path as vias.
 * Source:   [AGWPE].
 */
static int test_agwpe_default_keyword(void)
{
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, "DEFAULT PATH");
  if (expect_agwpe(0, "WIDE1-1,WIDE2-1", MSG)) return 1;
  if (expect_display(H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1:" MSG, 0)) return 1;
  TEST_PASS("AGWPE, DEFAULT PATH: rotation");
}

/*
 * Verifies: 'V' frame with the igate path as vias.
 * Source:   [AGWPE].
 */
static int test_agwpe_igate(void)
{
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE2-1");
  output_my_data(MSG, -1, 0, 0, 1, NULL);
  if (expect_agwpe(0, "WIDE2-1", MSG)) return 1;
  TEST_PASS("AGWPE, igate path");
}

/*
 * Verifies: The frame goes to the AGWPE radio port configured for the
 *           interface. The configured port is 1-based ("3"); the frame
 *           header carries it 0-based (2).
 * Source:   [AGWPE] (Port field, bytes 0-3, 0-based).
 */
static int test_agwpe_radio_port(void)
{
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  snprintf(devices[0].device_host_filter_string,
           sizeof(devices[0].device_host_filter_string), "3");
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  if (expect_agwpe(0, "WIDE1-1,WIDE2-1", MSG)) return 1;
  TEST_PASS("AGWPE: frame sent to the configured radio port");
}

/*
 * Verifies: On an AGWPE port, an antisocial igate path such as WIDE7-7
 *           raises the warning, and the frame is still sent with it as the
 *           via. A sane igate path raises no warning.
 * Source:   [NEWN].
 * Note:     The AGWPE branch has its own copy of this check, separate from
 *           the TNC one (tnc_igate_bad_warns).
 */
static int test_agwpe_igate_bad_warns(void)
{
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE2-1");
  output_my_data(MSG, -1, 0, 0, 1, NULL);
  H_ASSERT_INT(0, h_popup_n, "no warning for a sane igate path");

  h_reset();
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE7-7");
  output_my_data(MSG, -1, 0, 0, 1, NULL);
  if (expect_agwpe(0, "WIDE7-7", MSG)) return 1;
  H_ASSERT_INT(1, h_popup_n, "one warning");
  H_ASSERT_STR("WPUPCFT046", h_popup[0].a, "igate path warning title");
  H_ASSERT_STR("WPUPCFT043", h_popup[0].b, "igate path warning text");
  TEST_PASS("AGWPE, antisocial igate path: warn but still send");
}

/*
 * Verifies: An AGWPE port that is down or has transmit off does not advance
 *           its unproto rotation, with no path or with "DEFAULT PATH".
 * Source:   Xastir behavior (no spec rule). Compare quirk Q6 for TNC ports.
 */
static int test_agwpe_down_port_no_rotation(void)
{
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_DOWN, H_TX_ON);
  h_set_paths(0, "WIDE1-1", "WIDE2-1", "WIDE2-2", NULL);
  h_add_port(1, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_OFF);
  h_set_paths(1, "WIDE1-1", "WIDE2-1", "WIDE2-2", NULL);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  output_my_data(MSG, -1, 0, 0, 0, "DEFAULT PATH");
  TEST_ASSERT(wire_empty(0) && wire_empty(1), "down / tx-off ports send nothing");
  H_ASSERT_INT(0, h_display_n, "nothing displayed");
  H_ASSERT_INT(0, devices[0].unprotonum, "down port's path not rotated");
  H_ASSERT_INT(0, devices[1].unprotonum, "tx-off port's path not rotated");
  TEST_PASS("AGWPE: down / tx-off ports do not advance unproto rotation");
}

/*
 * Verifies: With use_igate_path, an AGWPE port sends via the igate path but
 *           its display line shows an empty path, as on TNC ports.
 * Source:   Xastir behavior. Pins quirk Q10 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_agwpe_igate_display_empty_path(void)
{
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE2-1");
  output_my_data(MSG, -1, 0, 0, 1, NULL);
  if (expect_agwpe(0, "WIDE2-1", MSG)) return 1;
  if (expect_display(H_CALL ">" H_TOCALL ",:" MSG, 0)) return 1;
  TEST_PASS("QUIRK: AGWPE igate-path display line shows an empty path");
}

/*
 * Verifies: On an AGWPE port a caller-supplied path beats the igate path, as
 *           on TNC and KISS ports.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_agwpe_custom_overrides_igate(void)
{
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE2-1");
  output_my_data(MSG, -1, 0, 0, 1, "WIDE3-3");
  if (expect_agwpe(0, "WIDE3-3", MSG)) return 1;
  if (expect_display(H_CALL ">" H_TOCALL ",WIDE3-3:" MSG, 0)) return 1;
  H_ASSERT_INT(0, devices[0].unprotonum, "rotation not advanced");
  TEST_PASS("AGWPE custom path overrides igate path");
}

/*
 * Verifies: On an AGWPE port "DEFAULT PATH" beats the igate path: the next
 *           rotation path is sent and shown.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_agwpe_default_overrides_igate(void)
{
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE2-1");
  output_my_data(MSG, -1, 0, 0, 1, "DEFAULT PATH");
  if (expect_agwpe(0, "WIDE1-1,WIDE2-1", MSG)) return 1;
  if (expect_display(H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1:" MSG, 0)) return 1;
  H_ASSERT_INT(1, devices[0].unprotonum, "rotation advanced once");
  TEST_PASS("AGWPE DEFAULT PATH overrides igate path");
}

/*
 * Verifies: On an AGWPE port "DIRECT PATH" beats the igate path: the frame is
 *           byte for byte the one sent without an igate path.
 * Source:   Xastir behavior (no spec rule). The frame itself is bug 2 in
 *           KNOWN_BUGS_interface.md (quirk_agwpe_direct_sends_empty_via).
 */
static int test_agwpe_direct_overrides_igate(void)
{
  unsigned char want[512], got[512];
  int want_n, got_n;

  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, "DIRECT PATH");
  want_n = h_wire(0, want, sizeof(want));

  h_reset();
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE2-1");
  output_my_data(MSG, -1, 0, 0, 1, "DIRECT PATH");
  got_n = h_wire(0, got, sizeof(got));

  TEST_ASSERT(want_n > 0, "a frame is sent");
  H_ASSERT_MEM(want, want_n, got, got_n, "same frame as without an igate path");
  if (expect_display(H_CALL ">" H_TOCALL ":" MSG, 0)) return 1;
  TEST_PASS("AGWPE DIRECT PATH overrides igate path");
}

/*
 * Verifies: On an AGWPE port, as on TNC ports, the igate path warning is
 *           raised when use_igate_path is set and the port has an igate
 *           path, even when a caller-supplied path is sent instead of it.
 * Source:   Xastir behavior. Pins quirk Q17 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_agwpe_igate_warns_when_overridden(void)
{
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1,WIDE2-1", NULL, NULL, "WIDE7-7");
  output_my_data(MSG, -1, 0, 0, 1, "WIDE3-3");
  if (expect_agwpe(0, "WIDE3-3", MSG)) return 1;
  H_ASSERT_INT(1, h_popup_n, "one warning");
  H_ASSERT_STR("WPUPCFT046", h_popup[0].a, "igate path warning title");
  TEST_PASS("QUIRK: AGWPE igate path warning raised though a custom path is sent");
}

/*
 * Verifies: CURRENT (wrong) AGWPE bytes for DIRECT PATH.
 * Source:   [AGWPE] (a 'V' frame should carry 1-8 real vias; no vias means an
 *           'M' frame).
 * Note:     Kept so a refactor cannot change it silently. See
 *           bug_agwpe_direct_path_m_frame and KNOWN_BUGS_interface.md, bug 2.
 */
static int test_quirk_agwpe_direct_sends_empty_via(void)
{
  /* "DIRECT PATH" passes an empty (non-NULL) path to send_agwpe_packet(),
   * which then builds a 'V' frame with ONE EMPTY via slot instead of an
   * 'M' frame.  aprs_wire's strict decoder rejects that, so check bytes. */
  unsigned char raw[512];
  int n;
  int i;

  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, "DIRECT PATH");
  n = h_wire(0, raw, sizeof(raw));
  H_ASSERT_INT(36 + 1 + 10 + (int)strlen(MSG), n, "frame length");
  H_ASSERT_INT('V', raw[4], "frame kind 'V'");
  H_ASSERT_INT(1 + 10 + (int)strlen(MSG), raw[28] | (raw[29] << 8), "DataLen");
  H_ASSERT_INT(1, raw[36], "via count 1");
  for (i = 37; i < 47; i++)
  {
    H_ASSERT_INT(0, raw[i], "empty via slot");
  }
  H_ASSERT_MEM(MSG, (int)strlen(MSG), &raw[47], n - 47, "info");
  TEST_PASS("QUIRK: AGWPE DIRECT PATH sends 'V' frame with one empty via");
}


/* ------------------------------------------------------------------ */
/* Raw (igated) data                                                   */
/* ------------------------------------------------------------------ */

/*
 * Verifies: Igated (raw) data goes to APRS-IS unchanged, with only CR LF
 *           appended.
 * Source:   [APRSIS].
 */
static int test_raw_net(void)
{
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_data("W1AW>APRS,WIDE2-1:" MSG, -1, 1, 0, 0, NULL);
  H_ASSERT_WIRE(0, "W1AW>APRS,WIDE2-1:" MSG "\r\n", "raw data sent as-is");
  TEST_PASS("type 1 on NET: no header added");
}

/*
 * Verifies: A third-party packet ('}' + original TNC-2 header + ':' + info) is
 *           sent as the info line without TNC commands.
 * Source:   [APRS101 ch.17], [TNC2].
 */
static int test_raw_tnc(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  output_my_data("}W1AW>APRS,TCPIP,N7ABC-9*:" MSG, -1, 1, 0, 0, NULL);
  H_ASSERT_WIRE(0, "}W1AW>APRS,TCPIP,N7ABC-9*:" MSG "\r", "raw data, no TNC commands");
  TEST_PASS("type 1 on TNC: no MYCALL/UNPROTO/CONV");
}

/*
 * Verifies: Raw (type 1) data is shown in the display line wrapped in our own
 *           header with an empty path.
 * Source:   Xastir behavior. Pins quirk Q14 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_raw_display_gets_our_header(void)
{
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_data("W1AW>APRS:" MSG, -1, 1, 0, 0, NULL);
  if (expect_display(H_CALL ">" H_TOCALL ",:W1AW>APRS:" MSG, 0)) return 1;
  TEST_PASS("QUIRK: raw packet display line gets our header prepended");
}


/* ------------------------------------------------------------------ */
/* Port selection and gates                                            */
/* ------------------------------------------------------------------ */

/*
 * Verifies: With a specific port, only that port transmits, and the local
 *           decode is tagged with that port number.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_single_port(void)
{
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  h_add_port(1, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, 0, 0, 0, 0, NULL);
  if (expect_net(0, MSG)) return 1;
  TEST_ASSERT(wire_empty(1), "other port untouched");
  if (expect_decode(NET_HDR MSG, 0)) return 1;
  TEST_PASS("specific port: only that port, decoded with that port");
}

/*
 * Verifies: Each port type frames the same message per its own protocol.
 * Source:   [TNC2], [APRSIS], [KISS], [AX25], [AGWPE], [APRS101 ch.14].
 */
static int test_all_ports(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_add_port(1, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  h_add_port(2, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(2, "WIDE2-2", NULL, NULL, NULL);
  h_add_port(3, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  h_set_paths(3, "WIDE1-1", NULL, NULL, NULL);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  if (expect_tnc(0, "WIDE1-1,WIDE2-1", MSG)) return 1;
  if (expect_net(1, MSG)) return 1;
  if (expect_kiss(2, H_CALL ">" H_TOCALL ",WIDE2-2", MSG)) return 1;
  if (expect_agwpe(3, "WIDE1-1", MSG)) return 1;
  H_ASSERT_INT(4, h_display_n, "one display line per port");
  TEST_PASS("all ports: each gets its own framing");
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
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  TEST_ASSERT(wire_empty(0), "port 0 (down) sends nothing");
  if (expect_tnc(1, "WIDE1-1,WIDE2-1", MSG)) return 1;
  TEST_ASSERT(wire_empty(2), "port 2 (transmit off) sends nothing");
  if (expect_kiss(3, H_CALL ">" H_TOCALL ",WIDE2-2", MSG)) return 1;
  TEST_ASSERT(wire_empty(4), "port 4 (transmit off) sends nothing");
  H_ASSERT_INT(2, h_display_n, "display lines for the two working ports only");
  H_ASSERT_INT(1, h_display[0].port, "first display line is port 1");
  H_ASSERT_STR(H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1:" MSG, h_display[0].b,
               "port 1 display line");
  H_ASSERT_INT(3, h_display[1].port, "second display line is port 3");
  H_ASSERT_STR(H_CALL ">" H_TOCALL ",WIDE2-2:" MSG, h_display[1].b,
               "port 3 display line");
  TEST_PASS("mixed port states: only working ports send, each unaffected");
}

/*
 * Verifies: The TNC log line and the local-decode string take their path
 *           from the last TNC-type port in the loop even when that port did
 *           not transmit. Both show WIDE3-3 from port 4 (transmit off);
 *           nothing was sent via WIDE3-3.
 * Source:   Xastir behavior. Pins quirk Q16 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_tnc_log_path_from_skipped_port(void)
{
  log_tnc_data = 1;
  mixed_ports_setup();
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  H_ASSERT_INT(1, h_log_n, "one TNC log line");
  H_ASSERT_STR(H_CALL ">" H_TOCALL ",WIDE3-3:" MSG, h_log[0].b,
               "TNC log uses the skipped port 4's path");
  if (expect_decode(H_CALL ">" H_TOCALL ",WIDE3-3:" MSG, 1)) return 1;
  TEST_PASS("QUIRK: TNC log and local decode use a path that was not sent");
}

/*
 * Verifies: Global transmit_disable without loopback: no bytes, display, log,
 *           x_spider or local decode.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_gate_transmit_disable(void)
{
  transmit_disable = 1;
  log_net_data = 1;
  enable_server_port = 1;
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  TEST_ASSERT(wire_empty(0), "nothing sent");
  H_ASSERT_INT(0, h_display_n + h_log_n + h_decode_n + h_spider_len, "no side effects");
  TEST_PASS("transmit disabled: nothing at all");
}

/*
 * Verifies: transmit_disable plus loopback: nothing on the wire, displayed
 *           or sent to x_spider, but the net log is written and the packet is
 *           still decoded locally.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_gate_transmit_disable_loopback(void)
{
  transmit_disable = 1;
  log_net_data = 1;
  enable_server_port = 1;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 1, 0, NULL);
  TEST_ASSERT(wire_empty(0), "nothing sent");
  H_ASSERT_INT(0, h_display_n, "nothing displayed");
  H_ASSERT_INT(0, h_spider_len, "nothing to x_spider");
  H_ASSERT_INT(1, h_log_n, "net log written");
  if (expect_decode(NET_HDR MSG, 1)) return 1;
  TEST_PASS("transmit disabled + loopback: decode and log only");
}

/*
 * Verifies: Loopback alone: no TNC commands and no data on the wire,
 *           nothing displayed or sent to x_spider, but the TNC log line is
 *           still written.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_loopback_only(void)
{
  log_tnc_data = 1;
  enable_server_port = 1;
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 1, 0, NULL);
  TEST_ASSERT(wire_empty(0), "no TNC commands, no data");
  H_ASSERT_INT(0, h_display_n, "nothing displayed");
  H_ASSERT_INT(0, h_spider_len, "nothing to x_spider");
  H_ASSERT_INT(1, h_log_n, "TNC log written");
  H_ASSERT_STR(H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1:" MSG, h_log[0].b, "TNC log line");
  TEST_PASS("loopback only: nothing on the wire, still logged");
}

/*
 * Verifies: Ports that are down or have transmit_data=0 get no bytes and no
 *           display line.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_port_down_or_tx_off(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_DOWN, H_TX_ON);
  h_add_port(1, DEVICE_NET_STREAM, DEVICE_UP, H_TX_OFF);
  h_add_port(2, DEVICE_SERIAL_KISS_TNC, DEVICE_DOWN, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  TEST_ASSERT(wire_empty(0) && wire_empty(1) && wire_empty(2), "nothing sent");
  H_ASSERT_INT(0, h_display_n, "nothing displayed");
  TEST_PASS("down / tx-disabled ports get nothing");
}

/*
 * Verifies: Up ports of every TNC type with transmit_data=0 get nothing: no
 *           MYCALL/UNPROTO/CONV commands, no data line, no frame, no display
 *           line. The command writes and the data write are gated separately,
 *           so each needs a port that is up with transmit off.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_tnc_types_up_tx_off(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_OFF);
  h_add_port(1, DEVICE_SERIAL_TNC_AUX_GPS, DEVICE_UP, H_TX_OFF);
  h_add_port(2, DEVICE_SERIAL_TNC_HSP_GPS, DEVICE_UP, H_TX_OFF);
  h_add_port(3, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_OFF);
  h_add_port(4, DEVICE_SERIAL_MKISS_TNC, DEVICE_UP, H_TX_OFF);
  h_add_port(5, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_OFF);
  h_add_port(6, DEVICE_AX25_TNC, DEVICE_UP, H_TX_OFF);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  TEST_ASSERT(wire_empty(0), "SERIAL_TNC: no commands, no data");
  TEST_ASSERT(wire_empty(1), "SERIAL_TNC_AUX_GPS: no commands, no data");
  TEST_ASSERT(wire_empty(2), "SERIAL_TNC_HSP_GPS: no commands, no data");
  TEST_ASSERT(wire_empty(3), "SERIAL_KISS_TNC: no frame");
  TEST_ASSERT(wire_empty(4), "SERIAL_MKISS_TNC: no frame");
  TEST_ASSERT(wire_empty(5), "NET_AGWPE: no frame");
  H_ASSERT_INT(0, (long)port_data[6].bytes_output,
               "AX25_TNC: nothing to data_out_ax25");
  H_ASSERT_INT(0, h_display_n, "nothing displayed");
  TEST_PASS("TNC-type ports that are up with transmit off get nothing");
}

/*
 * Verifies: A NULL or empty message is ignored: no bytes, log, display or local
 *           decode.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_null_and_empty_message(void)
{
  log_net_data = 1;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_data(NULL, -1, 0, 0, 0, NULL);
  output_my_data("", -1, 0, 0, 0, NULL);
  TEST_ASSERT(wire_empty(0), "nothing sent");
  H_ASSERT_INT(0, h_log_n + h_decode_n + h_display_n, "no side effects");
  TEST_PASS("NULL / empty message ignored");
}


/* ------------------------------------------------------------------ */
/* Logs, x_spider, local decode                                        */
/* ------------------------------------------------------------------ */

/*
 * Verifies: The net log line is the APRS-IS header plus the message, with no
 *           CR, written to net.log.
 * Source:   Xastir behavior (no spec rule). Header form per [APRSIS].
 */
static int test_log_net(void)
{
  log_net_data = 1;
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  H_ASSERT_INT(1, h_log_n, "one log line");
  H_ASSERT_STR("USER/logs/net.log", h_log[0].a, "net log file");
  H_ASSERT_STR(NET_HDR MSG, h_log[0].b, "net log line (no CR)");
  TEST_PASS("net log: TCPIP header + message");
}

/*
 * Verifies: The TNC log line is the TNC-2 header with the chosen path plus the
 *           message, written to tnc.log.
 * Source:   Xastir behavior (no spec rule). Header form per [TNC2].
 */
static int test_log_tnc(void)
{
  log_tnc_data = 1;
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  H_ASSERT_INT(1, h_log_n, "one log line");
  H_ASSERT_STR("USER/logs/tnc.log", h_log[0].a, "tnc log file");
  H_ASSERT_STR(H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1:" MSG, h_log[0].b, "tnc log line");
  TEST_PASS("TNC log: TNC header + message");
}

/*
 * Verifies: No TNC log line is written when no TNC-type port is configured.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_log_tnc_needs_tnc_port(void)
{
  log_tnc_data = 1;
  h_add_port(0, DEVICE_NET_STREAM, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  H_ASSERT_INT(0, h_log_n, "no TNC log");
  TEST_PASS("TNC log skipped without a TNC port");
}

/*
 * Verifies: The x_spider copy is the APRS-IS header plus the message.
 * Source:   [APRSIS] (header form).
 * Note:     x_spider lines end in LF only, an Xastir-internal convention.
 */
static int test_spider_cooked(void)
{
  enable_server_port = 1;
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  H_ASSERT_STR(NET_HDR MSG "\n", h_spider, "x_spider line");
  TEST_PASS("x_spider gets TCPIP header + message + LF");
}

/*
 * Verifies: Raw (type 1) data goes to x_spider unchanged, ending in LF.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_spider_raw(void)
{
  enable_server_port = 1;
  output_my_data("W1AW>APRS:" MSG, -1, 1, 0, 0, NULL);
  H_ASSERT_STR("W1AW>APRS:" MSG "\n", h_spider, "x_spider raw line");
  TEST_PASS("x_spider gets raw data unchanged + LF");
}

/*
 * Verifies: With a TNC port configured and x_spider off, the local decode gets
 *           the TNC-log form of the packet.
 * Source:   Xastir behavior. Pins quirk Q15 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_decode_string_tnc_form(void)
{
  /* The loopback decode reuses whatever data_txt last held: with a TNC
   * port configured that's the TNC-log string, not the TCPIP string. */
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  if (expect_decode(H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1:" MSG, 1)) return 1;
  TEST_PASS("QUIRK: decode string has TNC header when a TNC port is present");
}

/*
 * Verifies: With x_spider enabled, the local decode gets the APRS-IS form even
 *           when a TNC port is configured.
 * Source:   Xastir behavior. Pins quirk Q15 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_decode_string_spider_form(void)
{
  enable_server_port = 1;
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, NULL);
  if (expect_decode(NET_HDR MSG, 1)) return 1;
  TEST_PASS("QUIRK: decode string has TCPIP header when x_spider is enabled");
}

/*
 * Verifies: With x_spider enabled, raw data is decoded locally unchanged.
 * Source:   Xastir behavior. Pins quirk Q15 in KNOWN_BUGS_interface.md.
 */
static int test_quirk_decode_string_raw_spider(void)
{
  enable_server_port = 1;
  output_my_data("W1AW>APRS:" MSG, -1, 1, 0, 0, NULL);
  if (expect_decode("W1AW>APRS:" MSG, 1)) return 1;
  h_reset();
  output_my_data("W1AW>APRS:" MSG, -1, 1, 0, 0, NULL);
  if (expect_decode(NET_HDR "W1AW>APRS:" MSG, 1)) return 1;
  TEST_PASS("QUIRK: raw decode string depends on whether x_spider is enabled");
}


/* ------------------------------------------------------------------ */
/* Known bugs (expected failures; see tests/KNOWN_BUGS_interface.md)  */
/* ------------------------------------------------------------------ */

/*
 * BUG 2: AGWPE "DIRECT PATH" sends a 'V' frame with one empty via.
 *
 * Verifies: a packet sent with no digipeaters goes to AGWPE as an 'M'
 * (unproto, no vias) frame whose data field is exactly the info field.
 * Source: [AGWPE] 'M' = unproto without via calls, 'V' = unproto with a
 * via count of 1-8 followed by 10-byte callsign slots; an empty callsign
 * is not a valid AX.25 address [AX25 §3.12].
 * Currently pinned as quirk_agwpe_direct_sends_empty_via.
 */
static int test_bug_agwpe_direct_path_m_frame(void)
{
  agwpe_frame_t f[4];
  unsigned char raw[1024];

  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  output_my_data(MSG, -1, 0, 0, 0, "DIRECT PATH");
  if (h_wire_agwpe(0, f, 4, raw, sizeof(raw)) != 1)
  {
    fprintf(stderr, "FAIL: expected exactly one valid AGWPE frame "
            "(an empty via slot is rejected by the decoder)\n");
    return 1;
  }
  H_ASSERT_INT('M', f[0].kind, "AGWPE kind 'M' (no vias)");
  H_ASSERT_INT(0xF0, f[0].pid, "PID");
  H_ASSERT_STR(H_CALL, f[0].from, "From");
  H_ASSERT_STR(H_TOCALL, f[0].to, "To");
  H_ASSERT_INT((int)strlen(MSG), (int)f[0].data_len, "DataLen = info only");
  H_ASSERT_MEM(MSG, (int)strlen(MSG), f[0].data, (int)f[0].data_len, "data field");
  if (check_msg(MSG)) return 1;
  TEST_PASS("AGWPE DIRECT PATH sends an 'M' frame");
}

/*
 * BUG 3: raw (type 1) data on a KISS port uses an uninitialized path.
 *
 * Verifies: when output_my_data() wraps raw/third-party data in an AX.25
 * frame for a KISS TNC, the digipeater path is one Xastir chose (none, or
 * the port's unproto path) and never leftover stack contents, and the
 * frame is a valid UI frame carrying the data unchanged.
 * Source: [AX25 §3.12, §4.3.3.6], [KISS], [APRS101 ch.17] (third-party
 * '}' info field carried verbatim).
 *
 * How the bug is detected: path_txt[] is only filled in for type 0, so
 * for type 1 send_ax25_frame() reads whatever was on the stack.  The test
 * pre-fills the stack with "BAD,BAD,...\0" at every alignment of the
 * pattern, so the garbage path is reproducible instead of random.
 */
#define RAW_3RD  "}W1AW>APRS,TCPIP,N7ABC-9*:" MSG
#define POISON   "BAD,BAD,BAD,BAD,BAD,BAD,BAD,BAD,BAD"

static int __attribute__((noinline)) raw_kiss_once(int shift)
{
  ax25_frame_t f[4];
  char hdr[256];

  h_reset();
  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  h_poison_stack(POISON, shift);
  output_my_data(RAW_3RD, -1, 1, 0, 0, NULL);

  if (h_wire_kiss(0, f, 4) != 1)
  {
    fprintf(stderr, "FAIL: stack pattern shift %d: no single valid AX.25 frame; "
            "the path came from uninitialized memory\n", shift);
    return 1;
  }
  ax25_header_str(&f[0], hdr, sizeof(hdr));
  if (strcmp(hdr, H_CALL ">" H_TOCALL) != 0
      && strcmp(hdr, H_CALL ">" H_TOCALL ",WIDE1-1,WIDE2-1") != 0)
  {
    fprintf(stderr, "FAIL: stack pattern shift %d: address field '%s' contains a "
            "path Xastir never chose\n", shift, hdr);
    return 1;
  }
  H_ASSERT_MEM(RAW_3RD "\r", (int)strlen(RAW_3RD "\r"), f[0].info, f[0].info_len,
               "info carries the raw data unchanged");
  return 0;
}

static int test_bug_raw_kiss_uninitialized_path(void)
{
  int shift;

  for (shift = 0; shift < (int)sizeof(POISON); shift++)
  {
    if (raw_kiss_once(shift)) return 1;
  }
  TEST_PASS("raw data on KISS uses a defined path");
}


int main(int argc, char *argv[])
{
  static const h_test_t tests[] =
  {
    {"net_basic", test_net_basic},
    {"quirk_net_display_empty_path", test_quirk_net_display_empty_path},
    {"tnc_null_path_rotation", test_tnc_null_path_rotation},
    {"tnc_empty_path_rotation", test_tnc_empty_path_rotation},
    {"tnc_custom_path", test_tnc_custom_path},
    {"tnc_direct_path", test_tnc_direct_path},
    {"tnc_default_path_keyword", test_tnc_default_path_keyword},
    {"tnc_igate_path", test_tnc_igate_path},
    {"quirk_tnc_igate_display_empty_path", test_quirk_tnc_igate_display_empty_path},
    {"tnc_igate_not_requested", test_tnc_igate_not_requested},
    {"tnc_igate_requested_but_empty", test_tnc_igate_requested_but_empty},
    {"tnc_custom_overrides_igate", test_tnc_custom_overrides_igate},
    {"tnc_default_overrides_igate", test_tnc_default_overrides_igate},
    {"tnc_direct_overrides_igate", test_tnc_direct_overrides_igate},
    {"tnc_igate_bad_warns", test_tnc_igate_bad_warns},
    {"quirk_tnc_igate_warns_when_overridden", test_quirk_tnc_igate_warns_when_overridden},
    {"quirk_down_port_still_rotates_path", test_quirk_down_port_still_rotates_path},
    {"quirk_display_after_tnc_default_path", test_quirk_display_after_tnc_default_path},
    {"hsp_gps_dtr", test_hsp_gps_dtr},
    {"hsp_gps_loopback_keeps_dtr", test_hsp_gps_loopback_keeps_dtr},
    {"ax25_kernel", test_ax25_kernel},
    {"kiss_rotation", test_kiss_rotation},
    {"kiss_direct", test_kiss_direct},
    {"kiss_custom", test_kiss_custom},
    {"kiss_igate", test_kiss_igate},
    {"mkiss", test_mkiss},
    {"agwpe_rotation", test_agwpe_rotation},
    {"agwpe_custom", test_agwpe_custom},
    {"agwpe_default_keyword", test_agwpe_default_keyword},
    {"agwpe_igate", test_agwpe_igate},
    {"agwpe_radio_port", test_agwpe_radio_port},
    {"agwpe_igate_bad_warns", test_agwpe_igate_bad_warns},
    {"agwpe_down_port_no_rotation", test_agwpe_down_port_no_rotation},
    {"quirk_agwpe_igate_display_empty_path", test_quirk_agwpe_igate_display_empty_path},
    {"agwpe_custom_overrides_igate", test_agwpe_custom_overrides_igate},
    {"agwpe_default_overrides_igate", test_agwpe_default_overrides_igate},
    {"agwpe_direct_overrides_igate", test_agwpe_direct_overrides_igate},
    {"quirk_agwpe_igate_warns_when_overridden", test_quirk_agwpe_igate_warns_when_overridden},
    {"quirk_agwpe_direct_sends_empty_via", test_quirk_agwpe_direct_sends_empty_via},
    {"raw_net", test_raw_net},
    {"raw_tnc", test_raw_tnc},
    {"quirk_raw_display_gets_our_header", test_quirk_raw_display_gets_our_header},
    {"single_port", test_single_port},
    {"all_ports", test_all_ports},
    {"mixed_port_states", test_mixed_port_states},
    {"quirk_tnc_log_path_from_skipped_port", test_quirk_tnc_log_path_from_skipped_port},
    {"gate_transmit_disable", test_gate_transmit_disable},
    {"gate_transmit_disable_loopback", test_gate_transmit_disable_loopback},
    {"loopback_only", test_loopback_only},
    {"port_down_or_tx_off", test_port_down_or_tx_off},
    {"tnc_types_up_tx_off", test_tnc_types_up_tx_off},
    {"null_and_empty_message", test_null_and_empty_message},
    {"log_net", test_log_net},
    {"log_tnc", test_log_tnc},
    {"log_tnc_needs_tnc_port", test_log_tnc_needs_tnc_port},
    {"spider_cooked", test_spider_cooked},
    {"spider_raw", test_spider_raw},
    {"quirk_decode_string_tnc_form", test_quirk_decode_string_tnc_form},
    {"quirk_decode_string_spider_form", test_quirk_decode_string_spider_form},
    {"quirk_decode_string_raw_spider", test_quirk_decode_string_raw_spider},
    {"bug_agwpe_direct_path_m_frame", test_bug_agwpe_direct_path_m_frame},
    {"bug_raw_kiss_uninitialized_path", test_bug_raw_kiss_uninitialized_path},
    {NULL, NULL}
  };

  return h_run(tests, argc, argv);
}
