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
 * test_interface_encoders.c - Wire-level tests for the low-level encoders
 * in interface.c that output_my_aprs_data() and output_my_data() sit on:
 *
 *   fix_up_callsign()      AX.25 address field encoding
 *   send_ax25_frame()      AX.25 UI frame + KISS framing/escaping
 *   send_agwpe_packet()    AGWPE 'M', 'V', 'P' and bare-header frames
 *   select_unproto_path()  path round-robin and validation
 *   port_write_string()    transmit ring buffer
 *   output_fixed_position() fixed-station info field + truncation
 *
 * Expected byte sequences are written out by hand from the AX.25, KISS
 * and AGWPE specs, then cross-checked with the independent decoders in
 * aprs_wire.c.
 */

#include "interface_harness.h"

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>


/* ------------------------------------------------------------------ */
/* fix_up_callsign                                                     */
/* ------------------------------------------------------------------ */

static int check_callsign(const char *in, const unsigned char expect[7], const char *msg)
{
  unsigned char buf[16];

  snprintf((char *)buf, sizeof(buf), "%s", in);
  fix_up_callsign(buf, sizeof(buf));
  H_ASSERT_MEM(expect, 7, buf, (int)strlen((char *)buf), msg);
  return 0;
}

/*
 * Verifies: Each address is 7 bytes: six callsign characters, each shifted
 *           left one bit, then an SSID byte 0b0RRSSSS0 with the reserved bits
 *           RR set (0x60 | SSID<<1).
 * Source:   [AX25 §3.12], [APRS101 ch.3].
 */
static int test_callsign_ssid9(void)
{
  /* N 7 A B C pad, SSID 9: (0x30|9)<<1 = 0x72 */
  static const unsigned char e[7] = {0x9C, 0x6E, 0x82, 0x84, 0x86, 0x40, 0x72};
  if (check_callsign("N7ABC-9", e, "N7ABC-9 address field")) return 1;
  TEST_PASS("fix_up_callsign encodes N7ABC-9");
}

/*
 * Verifies: A 6-character callsign with SSID 0 has SSID byte 0x60 (reserved
 *           bits only).
 * Source:   [AX25 §3.12].
 */
static int test_callsign_no_ssid(void)
{
  static const unsigned char e[7] = {0x82, 0xA0, 0xB4, 0xA8, 0xA6, 0xA8, 0x60};
  if (check_callsign("APZTST", e, "APZTST address field")) return 1;
  TEST_PASS("fix_up_callsign encodes 6-char call with SSID 0");
}

/*
 * Verifies: The largest SSID, 15, encodes as 0x7E.
 * Source:   [AX25 §3.12] (SSID is a 4-bit field).
 */
static int test_callsign_ssid15(void)
{
  static const unsigned char e[7] = {0x9C, 0x60, 0x86, 0x82, 0x98, 0x98, 0x7E};
  if (check_callsign("N0CALL-15", e, "N0CALL-15 address field")) return 1;
  TEST_PASS("fix_up_callsign encodes SSID 15");
}

/*
 * Verifies: Callsigns shorter than six characters are padded with shifted
 *           spaces (0x40).
 * Source:   [AX25 §3.12].
 */
static int test_callsign_short_padded(void)
{
  static const unsigned char e[7] = {0x96, 0x62, 0x82, 0x40, 0x40, 0x40, 0x60};
  if (check_callsign("K1A", e, "K1A padded with spaces")) return 1;
  TEST_PASS("fix_up_callsign pads short calls with shifted spaces");
}

/*
 * Verifies: Address characters are upper-case letters and digits, so lower-
 *           case input is upper-cased before encoding.
 * Source:   [AX25 §3.12].
 */
static int test_callsign_lowercase(void)
{
  static const unsigned char e[7] = {0xAE, 0x92, 0x88, 0x8A, 0x64, 0x40, 0x62};
  if (check_callsign("wide2-1", e, "lowercase wide2-1")) return 1;
  TEST_PASS("fix_up_callsign upper-cases");
}

/*
 * Verifies: fix_up_callsign() returns -1 for a value that can't be encoded
 *           and leaves the buffer unencoded.
 */
static int check_callsign_rejected(const char *in, const char *msg)
{
  unsigned char buf[16];

  snprintf((char *)buf, sizeof(buf), "%s", in);
  H_ASSERT_INT(-1, fix_up_callsign(buf, sizeof(buf)), msg);
  TEST_ASSERT(strlen((char *)buf) == strlen(in), msg);
  return 0;
}

/*
 * Verifies: SSIDs outside 0-15, or that aren't a number, are rejected.  A
 *           dash with nothing after it still means SSID 0.
 * Source:   [AX25 §3.12] (4-bit SSID field).
 */
static int test_callsign_bad_ssid(void)
{
  static const unsigned char e[7] = {0x9C, 0x60, 0x86, 0x82, 0x98, 0x98, 0x60};
  if (check_callsign_rejected("N0CALL-16", "SSID 16 rejected")) return 1;
  if (check_callsign_rejected("N0CALL-99", "SSID 99 rejected")) return 1;
  if (check_callsign_rejected("N0CALL-015", "three-digit SSID rejected")) return 1;
  if (check_callsign_rejected("N0CALL-X", "non-numeric SSID rejected")) return 1;
  if (check_callsign_rejected("WIDE1-1WIDE2-1", "missing comma rejected")) return 1;
  if (check_callsign("N0CALL-", e, "dangling dash -> SSID 0")) return 1;
  TEST_PASS("fix_up_callsign rejects invalid SSIDs");
}

/*
 * Verifies: Trailing whitespace is ignored, so a path typed as
 *           "WIDE1-1 ,WIDE2-1" encodes as it did before the SSID check.
 * Source:   Xastir's choice.
 */
static int test_callsign_trailing_space(void)
{
  static const unsigned char wide[7] = {0xAE, 0x92, 0x88, 0x8A, 0x62, 0x40, 0x62};
  static const unsigned char call[7] = {0x9C, 0x60, 0x86, 0x82, 0x98, 0x98, 0x60};
  if (check_callsign("WIDE1-1 ", wide, "space after SSID")) return 1;
  if (check_callsign("WIDE1-1\r", wide, "CR after SSID")) return 1;
  if (check_callsign("WIDE1-1 \t", wide, "space and tab after SSID")) return 1;
  if (check_callsign("N0CALL ", call, "space after 6-char call")) return 1;
  if (check_callsign_rejected("WIDE1-1 X", "text after the space still rejected")) return 1;
  TEST_PASS("fix_up_callsign ignores trailing whitespace");
}

/*
 * Verifies: A callsign part longer than six characters is rejected rather
 *           than overflowing the encoder or being cut to six characters.
 * Source:   [AX25 §3.12] (six-character callsign field).
 */
static int test_callsign_too_long(void)
{
  if (check_callsign_rejected("ABCDEFG", "7-char call rejected")) return 1;
  if (check_callsign_rejected("ABCDEFG-1", "7-char call with SSID rejected")) return 1;
  if (check_callsign_rejected("ABCDEFGHI", "9-char call rejected")) return 1;
  if (check_callsign_rejected("WIDEWIDE2-1", "8-char call rejected")) return 1;
  if (check_callsign_rejected("ABCDEFGHIJKLMNO", "15-char call rejected")) return 1;
  TEST_PASS("fix_up_callsign rejects callsigns longer than 6 characters");
}

/*
 * Verifies: A '*' after a digipeater callsign (TNC-2 monitor notation for 'has
 *           been repeated') sets the H bit, 0x80, of its SSID byte.
 * Source:   [AX25 §3.12] (H bit of repeater addresses), [APRS101 ch.3].
 */
static int test_callsign_h_bit(void)
{
  /* '*' sets the has-been-repeated bit: (0x31|0x40)<<1 = 0xE2 */
  static const unsigned char e1[7] = {0xAE, 0x92, 0x88, 0x8A, 0x62, 0x40, 0xE2};
  /* TCPIP* : star dropped from the call, H bit on SSID 0: 0x70<<1 = 0xE0 */
  static const unsigned char e2[7] = {0xA8, 0x86, 0xA0, 0x92, 0xA0, 0x40, 0xE0};
  if (check_callsign("WIDE1-1*", e1, "WIDE1-1* H bit")) return 1;
  if (check_callsign("TCPIP*", e2, "TCPIP* H bit")) return 1;
  TEST_PASS("fix_up_callsign sets H bit for '*'");
}


/* ------------------------------------------------------------------ */
/* send_ax25_frame                                                     */
/* ------------------------------------------------------------------ */

static const unsigned char A_DEST[7]   = {0x82, 0xA0, 0xB4, 0xA8, 0xA6, 0xA8, 0x60};  /* APZTST  */
static const unsigned char A_SRC[7]    = {0x9C, 0x6E, 0x82, 0x84, 0x86, 0x40, 0x72};  /* N7ABC-9 */
static const unsigned char A_WIDE11[7] = {0xAE, 0x92, 0x88, 0x8A, 0x62, 0x40, 0x62};  /* WIDE1-1 */
static const unsigned char A_WIDE21[7] = {0xAE, 0x92, 0x88, 0x8A, 0x64, 0x40, 0x62};  /* WIDE2-1 */

/* Build C0 00 <addrs, last |= 1> 03 F0 <info> C0 (info must not need escaping) */
static int build_kiss(unsigned char *out, const unsigned char *addrs[], int naddr,
                      const char *info)
{
  int n = 0, i;

  out[n++] = 0xC0;
  out[n++] = 0x00;
  for (i = 0; i < naddr; i++)
  {
    memcpy(&out[n], addrs[i], 7);
    n += 7;
  }
  out[n - 1] |= 0x01;
  out[n++] = 0x03;
  out[n++] = 0xF0;
  memcpy(&out[n], info, strlen(info));
  n += (int)strlen(info);
  out[n++] = 0xC0;
  return n;
}

/*
 * Verifies: A KISS data frame is FEND, command byte 0x00 (data, port 0), the
 *           AX.25 UI frame, FEND. The UI frame is destination address, source
 *           address with the end-of-address bit (0x01) on its last byte,
 *           Control 0x03, PID 0xF0, then the info field.
 * Source:   [AX25 §3.12, §3.4, §4.3.3.6], [APRS101 ch.3], [KISS].
 */
static int test_ax25_no_path(void)
{
  unsigned char e[128];
  const unsigned char *addrs[] = {A_DEST, A_SRC};
  int n = build_kiss(e, addrs, 2, "!test\r");
  ax25_frame_t f[2];
  char hdr[128];

  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  send_ax25_frame(0, "N7ABC-9", "APZTST", "", "!test\r");
  if (h_wire_eq(0, (const char *)e, n, "KISS frame without digipeaters")) return 1;

  TEST_ASSERT(h_wire_kiss(0, f, 2) == 1, "exactly one decodable KISS frame");
  ax25_header_str(&f[0], hdr, sizeof(hdr));
  H_ASSERT_STR("N7ABC-9>APZTST", hdr, "decoded header");
  H_ASSERT_INT(0, f[0].ndigi, "no digis");
  TEST_PASS("send_ax25_frame without path");
}

/*
 * Verifies: Digipeater addresses follow the source address in path order, and
 *           only the last address of the whole field carries the end-of-
 *           address bit. The info field is copied verbatim.
 * Source:   [AX25 §3.12, §3.4, §4.3.3.6], [APRS101 ch.3], [KISS].
 */
static int test_ax25_two_digis(void)
{
  unsigned char e[128];
  const unsigned char *addrs[] = {A_DEST, A_SRC, A_WIDE11, A_WIDE21};
  int n = build_kiss(e, addrs, 4, "!test\r");
  ax25_frame_t f[2];
  char hdr[128];

  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  send_ax25_frame(0, "N7ABC-9", "APZTST", "WIDE1-1,WIDE2-1", "!test\r");
  if (h_wire_eq(0, (const char *)e, n, "KISS frame with two digis")) return 1;

  TEST_ASSERT(h_wire_kiss(0, f, 2) == 1, "one decodable frame");
  ax25_header_str(&f[0], hdr, sizeof(hdr));
  H_ASSERT_STR("N7ABC-9>APZTST,WIDE1-1,WIDE2-1", hdr, "decoded header");
  H_ASSERT_MEM("!test\r", 6, f[0].info, f[0].info_len, "info field verbatim");
  TEST_PASS("send_ax25_frame with WIDE1-1,WIDE2-1 (end bit only on last address)");
}

/*
 * Verifies: A starred digipeater gets the H bit and an unstarred one does not;
 *           path text is upper-cased.
 * Source:   [AX25 §3.12].
 */
static int test_ax25_used_digi_h_bit(void)
{
  ax25_frame_t f[2];
  char hdr[128];

  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  send_ax25_frame(0, "N7ABC-9", "APZTST", "wide1-1*,wide2-1", ":x");
  TEST_ASSERT(h_wire_kiss(0, f, 2) == 1, "one decodable frame");
  ax25_header_str(&f[0], hdr, sizeof(hdr));
  H_ASSERT_STR("N7ABC-9>APZTST,WIDE1-1*,WIDE2-1", hdr,
               "used digi marked with H bit, path upper-cased");
  H_ASSERT_INT(1, f[0].digi[0].h_bit, "H bit on first digi");
  H_ASSERT_INT(0, f[0].digi[1].h_bit, "no H bit on second digi");
  TEST_PASS("send_ax25_frame sets H bit for starred digis");
}

/*
 * Verifies: FEND (0xC0) inside a frame is sent as FESC TFEND (DB DC) and FESC
 *           (0xDB) as FESC TFESC (DB DD), and decoding restores the original
 *           bytes.
 * Source:   [KISS] (Special characters / transparency).
 */
static int test_ax25_kiss_escaping(void)
{
  /* Info contains FEND and FESC; they must be transposed */
  static const unsigned char e_tail[] = {0x03, 0xF0, 'A', 0xDB, 0xDC, 'B', 0xDB, 0xDD, 'C', 0xC0};
  unsigned char wire[256];
  int n;
  ax25_frame_t f[2];

  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  send_ax25_frame(0, "N7ABC-9", "APZTST", "", "A\xC0" "B\xDB" "C");
  n = h_wire(0, wire, (int)sizeof(wire));
  TEST_ASSERT(n == 2 + 14 + (int)sizeof(e_tail), "frame length with escapes");
  H_ASSERT_MEM(e_tail, (int)sizeof(e_tail), &wire[16], n - 16, "escaped info + FEND");
  TEST_ASSERT(h_wire_kiss(0, f, 2) == 1, "frame decodes after unescape");
  H_ASSERT_MEM("A\xC0" "B\xDB" "C", 5, f[0].info, f[0].info_len, "unescaped info");
  TEST_PASS("send_ax25_frame escapes FEND/FESC in the info field");
}

/*
 * Verifies: No KISS frame is written when the port has transmit_data=0, or when
 *           transmit_disable is set globally.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_ax25_tx_gates(void)
{
  unsigned char wire[64];

  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_OFF);
  send_ax25_frame(0, "N7ABC-9", "APZTST", "", "!x\r");
  H_ASSERT_INT(0, h_wire(0, wire, sizeof(wire)), "port transmit_data=0 sends nothing");

  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  transmit_disable = 1;
  send_ax25_frame(0, "N7ABC-9", "APZTST", "", "!x\r");
  H_ASSERT_INT(0, h_wire(0, wire, sizeof(wire)), "global transmit_disable sends nothing");
  TEST_PASS("send_ax25_frame honours transmit gates");
}


/*
 * Verifies: No frame is written when the source, destination or any path
 *           element can't be encoded, including path elements too long for
 *           the copy buffer.
 * Source:   [AX25 §3.12].
 */
static int test_ax25_rejects_bad_address(void)
{
  static const char *bad_paths[] =
  {
    "WIDE1-1;WIDE2-1",
    "WIDE1-1,THISELEMENTISWAYTOOLONG123456",
    "WIDEWIDE2-1",
    "WIDE1-1,WIDE2-16",
    "WIDE1-1WIDE2-1",
  };
  unsigned char wire[64];
  int k;

  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  send_ax25_frame(0, "ABCDEFGHI", "APZTST", "", "!x\r");
  H_ASSERT_INT(0, h_wire(0, wire, sizeof(wire)), "9-char source sends nothing");

  h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
  send_ax25_frame(0, "N7ABC-9", "APZTSTAPZTSTAPZTST", "", "!x\r");
  H_ASSERT_INT(0, h_wire(0, wire, sizeof(wire)), "18-char destination sends nothing");

  for (k = 0; k < (int)(sizeof(bad_paths) / sizeof(bad_paths[0])); k++)
  {
    h_add_port(0, DEVICE_SERIAL_KISS_TNC, DEVICE_UP, H_TX_ON);
    send_ax25_frame(0, "N7ABC-9", "APZTST", (char *)bad_paths[k], "!x\r");
    H_ASSERT_INT(0, h_wire(0, wire, sizeof(wire)), bad_paths[k]);
  }
  TEST_PASS("send_ax25_frame drops frames with invalid addresses");
}


/* ------------------------------------------------------------------ */
/* send_agwpe_packet                                                   */
/* ------------------------------------------------------------------ */

/* 36-byte AGWPE header */
static void agw_header(unsigned char *h, int port, char kind, int pid,
                       const char *from, const char *to, int datalen)
{
  memset(h, 0, 36);
  h[0] = (unsigned char)port;
  h[4] = (unsigned char)kind;
  h[6] = (unsigned char)pid;
  if (from) memcpy(&h[8], from, strlen(from));
  if (to) memcpy(&h[18], to, strlen(to));
  h[28] = (unsigned char)(datalen & 0xff);
  h[29] = (unsigned char)((datalen >> 8) & 0xff);
}

/*
 * Verifies: AGWPE frame layout: a 36-byte header (radio port as 32-bit little-
 *           endian at 0, DataKind at 4, PID at 6, CallFrom at 8-17 and CallTo
 *           at 18-27 NUL padded, DataLen little-endian at 28-31, User at
 *           32-35), then the data. 'M' = unproto frame without vias, PID 0xF0.
 * Source:   [AGWPE], [AX25 §3.4] (PID 0xF0 = no layer 3).
 * Note:     Xastir sends the info field without its trailing CR.
 */
static int test_agwpe_m_frame(void)
{
  unsigned char e[128];
  agwpe_frame_t f[2];
  unsigned char raw[1024];

  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  send_agwpe_packet(0, 0, '\0', (unsigned char *)"N7ABC-9", (unsigned char *)"APZTST",
                    NULL, (unsigned char *)"!test\r", 5);
  agw_header(e, 0, 'M', 0xF0, "N7ABC-9", "APZTST", 5);
  memcpy(&e[36], "!test", 5);
  if (h_wire_eq(0, (const char *)e, 41, "AGWPE 'M' frame")) return 1;

  TEST_ASSERT(h_wire_agwpe(0, f, 2, raw, sizeof(raw)) == 1, "one decodable AGWPE frame");
  H_ASSERT_INT('M', f[0].kind, "kind");
  H_ASSERT_MEM("!test", 5, f[0].info, f[0].info_len, "info excludes the CR");
  TEST_PASS("send_agwpe_packet builds 'M' frame without path");
}

// Verify that the AGWPE data field preserves embedded NUL bytes because its
// length is explicit and the field is binary rather than NUL-terminated text.
static int test_agwpe_binary_data(void)
{
  static const unsigned char data[] = {'a', '\0', 'b'};
  agwpe_frame_t f[2];
  unsigned char raw[1024];

  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  send_agwpe_packet(0, 0, '\0', (unsigned char *)"N7ABC-9",
                    (unsigned char *)"APZTST", NULL, (unsigned char *)data,
                    (int)sizeof(data));
  TEST_ASSERT(h_wire_agwpe(0, f, 2, raw, sizeof(raw)) == 1,
              "one binary AGWPE frame");
  H_ASSERT_INT(3, (int)f[0].info_len, "binary info length");
  H_ASSERT_MEM(data, sizeof(data), f[0].info, f[0].info_len,
               "embedded NUL preserved");
  TEST_PASS("send_agwpe_packet preserves binary data");
}

/*
 * Verifies: 'V' = unproto frame with vias. The data field starts with a via-
 *           count byte, then one 10-byte NUL-padded slot per via, then the
 *           info field. DataLen counts all of it.
 * Source:   [AGWPE].
 */
static int test_agwpe_v_frame(void)
{
  unsigned char e[128];
  agwpe_frame_t f[2];
  unsigned char raw[1024];

  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  send_agwpe_packet(0, 2, '\0', (unsigned char *)"N7ABC-9", (unsigned char *)"APZTST",
                    (unsigned char *)"wide1-1,wide2-1", (unsigned char *)"!test\r", 5);
  agw_header(e, 2, 'V', 0xF0, "N7ABC-9", "APZTST", 1 + 20 + 5);
  memset(&e[36], 0, 21);
  e[36] = 2;
  memcpy(&e[37], "WIDE1-1", 7);
  memcpy(&e[47], "WIDE2-1", 7);
  memcpy(&e[57], "!test", 5);
  if (h_wire_eq(0, (const char *)e, 62, "AGWPE 'V' frame")) return 1;

  TEST_ASSERT(h_wire_agwpe(0, f, 2, raw, sizeof(raw)) == 1, "one decodable AGWPE frame");
  H_ASSERT_INT(2, f[0].radio_port, "radio port");
  H_ASSERT_INT(2, f[0].nvia, "via count");
  H_ASSERT_STR("WIDE2-1", f[0].via[1], "second via");
  TEST_PASS("send_agwpe_packet builds 'V' frame, upper-cases vias");
}

// Verify that a via path which cannot fit in the working buffer is rejected
// before packet construction, rather than being used without a terminator.
static int test_agwpe_path_overflow(void)
{
  unsigned char wire[1024];
  char path[201];

  memset(path, 'A', sizeof(path) - 1);
  path[sizeof(path) - 1] = '\0';
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  send_agwpe_packet(0, 0, '\0', (unsigned char *)"N7ABC-9",
                    (unsigned char *)"APZTST", (unsigned char *)path,
                    (unsigned char *)"!test\r", 5);
  H_ASSERT_INT(0, h_wire(0, wire, sizeof(wire)),
               "overlong AGWPE path is not sent");
  TEST_PASS("send_agwpe_packet rejects an overlong path");
}

/*
 * Verifies: Up to eight vias are carried, the AX.25 maximum number of
 *           digipeaters.
 * Source:   [AGWPE], [AX25 §3.12], [APRS101 ch.3].
 */
static int test_agwpe_eight_vias(void)
{
  agwpe_frame_t f[2];
  unsigned char raw[1024];

  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  send_agwpe_packet(0, 0, '\0', (unsigned char *)"N7ABC-9", (unsigned char *)"APZTST",
                    (unsigned char *)"A1,A2,A3,A4,A5,A6,A7,A8", (unsigned char *)":hi\r", 3);
  TEST_ASSERT(h_wire_agwpe(0, f, 2, raw, sizeof(raw)) == 1, "one decodable AGWPE frame");
  H_ASSERT_INT(8, f[0].nvia, "eight vias");
  H_ASSERT_STR("A1", f[0].via[0], "first via");
  H_ASSERT_STR("A8", f[0].via[7], "eighth via");
  H_ASSERT_INT(1 + 80 + 3, (int)f[0].data_len, "data length");
  H_ASSERT_MEM(":hi", 3, f[0].info, f[0].info_len, "info");
  TEST_PASS("send_agwpe_packet handles eight vias");
}

/*
 * Verifies: DataLen of a 'V' frame covers the via count, the via slots and the
 *           info field. The largest frame Xastir allows (512 data bytes) is
 *           sent intact.
 * Source:   [AGWPE] (frame layout).
 * Note:     The 512-byte cap is Xastir's own limit, not part of the API.
 */
static int test_agwpe_too_long(void)
{
  unsigned char wire[2048];
  char big[600];

  memset(big, 'x', sizeof(big) - 1);
  big[sizeof(big) - 1] = '\0';
  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  send_agwpe_packet(0, 0, '\0', (unsigned char *)"N7ABC-9", (unsigned char *)"APZTST",
                    NULL, (unsigned char *)big, 513);
  H_ASSERT_INT(0, h_wire(0, wire, sizeof(wire)), "data > 512 dropped");
  send_agwpe_packet(0, 0, '\0', (unsigned char *)"N7ABC-9", (unsigned char *)"APZTST",
                    NULL, (unsigned char *)big, -1);
  send_agwpe_packet(0, 0, '\0', (unsigned char *)"N7ABC-9", (unsigned char *)"APZTST",
                    (unsigned char *)"WIDE1-1,WIDE2-1", (unsigned char *)big, -1);
  H_ASSERT_INT(0, h_wire(0, wire, sizeof(wire)), "negative lengths dropped");

  /*
   * 491 + 1 + 20 = 512 bytes exactly fills the buffer; 492 exceeds it.
   */
  {
    agwpe_frame_t f[2];
    unsigned char raw[2048];

    send_agwpe_packet(0, 0, '\0', (unsigned char *)"N7ABC-9", (unsigned char *)"APZTST",
                      (unsigned char *)"WIDE1-1,WIDE2-1", (unsigned char *)big, 492);
    H_ASSERT_INT(0, h_wire(0, wire, sizeof(wire)), "513-byte 'V' data field dropped");
    big[1] = '\0';
    send_agwpe_packet(0, 0, '\0', (unsigned char *)"N7ABC-9", (unsigned char *)"APZTST",
                      (unsigned char *)"WIDE1-1,WIDE2-1", (unsigned char *)big, 491);
    TEST_ASSERT(h_wire_agwpe(0, f, 2, raw, sizeof(raw)) == 1, "512-byte data field sent");
    H_ASSERT_INT(512, (int)f[0].data_len, "DataLen 512");
    H_ASSERT_MEM(big, 491, f[0].info, f[0].info_len, "all 491 binary info bytes present");
  }
  (void)wire;
  TEST_PASS("send_agwpe_packet drops >512 'M' data, sends a full 512-byte 'V' frame");
}

/*
 * Verifies: 'P' login frame: the data field is a 255-byte NUL-padded user name
 *           followed by a 255-byte NUL-padded password (DataLen 510), with no
 *           port or callsigns in the header.
 * Source:   [AGWPE] ('P' application login).
 */
static int test_agwpe_login_frame(void)
{
  unsigned char e[36 + 510];

  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  send_agwpe_packet(0, 0, 'P', NULL, NULL, NULL, (unsigned char *)"secret", 6);
  agw_header(e, 0, 'P', 0, NULL, NULL, 510);
  memset(&e[36], 0, 510);
  memcpy(&e[36], "N7ABC", 5);              /* callsign without SSID */
  memcpy(&e[36 + 255], "secret", 6);
  if (h_wire_eq(0, (const char *)e, (int)sizeof(e), "AGWPE 'P' login frame")) return 1;
  TEST_PASS("send_agwpe_packet builds 255+255 byte login frame");
}

/*
 * Verifies: Command frames such as 'k' (raw monitoring on/off) are a bare
 *           36-byte header with DataLen 0.
 * Source:   [AGWPE].
 */
static int test_agwpe_bare_header(void)
{
  unsigned char e[36];

  h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
  send_agwpe_packet(0, 1, 'k', NULL, NULL, NULL, NULL, 0);
  agw_header(e, 1, 'k', 0, NULL, NULL, 0);
  if (h_wire_eq(0, (const char *)e, 36, "AGWPE bare 'k' header")) return 1;
  TEST_PASS("send_agwpe_packet sends header-only command frames");
}


/* ------------------------------------------------------------------ */
/* select_unproto_path                                                 */
/* ------------------------------------------------------------------ */

/*
 * Verifies: select_unproto_path() returns unproto paths 1, 2, 3, then 1 again
 *           on successive calls, with unprotonum pointing at the next slot.
 *           Sane paths raise no warning.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_path_round_robin(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1", "WIDE2-1", "WIDE2-2", NULL);
  H_ASSERT_STR("WIDE1-1", (char *)select_unproto_path(0), "1st call -> path 1");
  H_ASSERT_INT(1, devices[0].unprotonum, "unprotonum after 1st");
  H_ASSERT_STR("WIDE2-1", (char *)select_unproto_path(0), "2nd call -> path 2");
  H_ASSERT_STR("WIDE2-2", (char *)select_unproto_path(0), "3rd call -> path 3");
  H_ASSERT_INT(0, devices[0].unprotonum, "unprotonum wraps");
  H_ASSERT_STR("WIDE1-1", (char *)select_unproto_path(0), "4th call -> path 1");
  H_ASSERT_INT(0, h_popup_n, "no warnings for sane paths");
  TEST_PASS("select_unproto_path rotates through all three paths");
}

/*
 * Verifies: An empty unproto path slot is skipped. unprotonum moves past it, so
 *           the next call starts from the following slot.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_path_skip_empty(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE1-1", "", "WIDE2-2", NULL);
  H_ASSERT_STR("WIDE1-1", (char *)select_unproto_path(0), "path 1");
  H_ASSERT_STR("WIDE2-2", (char *)select_unproto_path(0), "empty path 2 skipped");
  H_ASSERT_INT(0, devices[0].unprotonum, "unprotonum bumped past empty slot");
  H_ASSERT_STR("WIDE1-1", (char *)select_unproto_path(0), "back to path 1");
  TEST_PASS("select_unproto_path skips empty slots");
}

/*
 * Verifies: When all three unproto path slots are empty, the path falls back to
 *           WIDE2-2, and unprotonum still advances.
 * Source:   Xastir behavior (no spec rule). WIDE2-2 matches [NEWN] guidance
 *           (n at most 2).
 */
static int test_path_all_empty_default(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "", "", "", NULL);
  H_ASSERT_STR("WIDE2-2", (char *)select_unproto_path(0), "no paths -> WIDE2-2");
  H_ASSERT_INT(1, devices[0].unprotonum, "unprotonum = (0+1+3)%3");
  TEST_PASS("select_unproto_path defaults to WIDE2-2");
}

/*
 * Verifies: The configured unproto path is upper-cased before use.
 * Source:   Xastir behavior (no spec rule). AX.25 callsigns are
 *           upper case ([AX25 §3.12]).
 */
static int test_path_uppercased(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "wide1-1,wide2-1", NULL, NULL, NULL);
  H_ASSERT_STR("WIDE1-1,WIDE2-1", (char *)select_unproto_path(0), "upper-cased");
  TEST_PASS("select_unproto_path upper-cases the path");
}

/*
 * Verifies: Paths the New-N paradigm calls antisocial, such as WIDE7-7, raise
 *           the operator warning. The path is still sent.
 * Source:   [NEWN]: use WIDE1-1,WIDE2-n with n at most 2.
 * Note:     Warning, then sending anyway, is Xastir policy.
 */
static int test_path_bad_warns(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  h_set_paths(0, "WIDE7-7", NULL, NULL, NULL);
  H_ASSERT_STR("WIDE7-7", (char *)select_unproto_path(0), "bad path still used");
  H_ASSERT_INT(1, h_popup_n, "one warning popup");
  H_ASSERT_STR("WPUPCFT045", h_popup[0].a, "warning title");
  H_ASSERT_STR("WPUPCFT043", h_popup[0].b, "warning text");
  TEST_PASS("select_unproto_path warns about antisocial paths");
}


/* ------------------------------------------------------------------ */
/* port_write_string                                                   */
/* ------------------------------------------------------------------ */

/*
 * Verifies: port_write_string() appends the exact bytes to the port's transmit
 *           ring buffer, in order. NULL and empty strings write nothing.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_write_append(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  port_write_string(0, "\x03MYCALL N7ABC-9\r");
  port_write_string(0, "hello\r");
  port_write_string(0, "");
  port_write_string(0, NULL);
  H_ASSERT_WIRE(0, "\x03MYCALL N7ABC-9\rhello\r", "appended bytes");
  TEST_PASS("port_write_string appends exact bytes, ignores NULL/empty");
}

/*
 * Verifies: port_write_string() wraps across the end of the transmit ring
 *           buffer. The bytes come out in order and write_in_pos wraps to the
 *           start.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_write_wraparound(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  port_data[0].write_in_pos = port_data[0].write_out_pos = MAX_DEVICE_BUFFER - 3;
  port_write_string(0, "ABCDEF");
  H_ASSERT_WIRE(0, "ABCDEF", "bytes across the wrap");
  H_ASSERT_INT(3, port_data[0].write_in_pos, "write_in_pos wrapped");
  TEST_PASS("port_write_string wraps the ring buffer");
}

/*
 * Verifies: A string that would overrun the unsent data is dropped whole:
 *           write_in_pos is rolled back and the port's error count goes up.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_write_overrun(void)
{
  h_add_port(0, DEVICE_SERIAL_TNC, DEVICE_UP, H_TX_ON);
  port_data[0].write_in_pos = 0;
  port_data[0].write_out_pos = 5;
  port_write_string(0, "0123456789");
  H_ASSERT_INT(0, port_data[0].write_in_pos, "write rolled back");
  H_ASSERT_INT(1, port_data[0].errors, "error counted");
  TEST_PASS("port_write_string drops a string that would overrun");
}

/*
 * Verifies: On a kernel AX.25 port the string bypasses the ring buffer and goes
 *           to data_out_ax25(); bytes_output counts it.
 * Source:   Xastir behavior (no spec rule).
 */
static int test_write_ax25_device(void)
{
  unsigned char wire[64];

  h_add_port(0, DEVICE_AX25_TNC, DEVICE_UP, H_TX_ON);
  port_write_string(0, "!x\r");
  H_ASSERT_INT(0, h_wire(0, wire, sizeof(wire)), "kernel AX.25 port bypasses ring");
  H_ASSERT_INT(3, (int)port_data[0].bytes_output, "bytes_output counted");
  TEST_PASS("port_write_string routes AX25_TNC to data_out_ax25");
}


/* ------------------------------------------------------------------ */
/* output_fixed_position                                               */
/* ------------------------------------------------------------------ */

/*
 * Verifies: Field order of a report without a timestamp: Data Type Identifier,
 *           then position (latitude, symbol table, longitude, symbol code),
 *           then the 7-byte PHG data extension, then the comment. /A=aaaaaa
 *           altitude sits in the comment.
 * Source:   [APRS101 ch.5, ch.6, ch.7, ch.8].
 */
static int test_fixed_position_format(void)
{
  char save[600];

  aprs_station_message_type = '=';
  output_fixed_position(save, sizeof(save), "4722.94N/12244.18W>", "PHG5132",
                        "/A=001234", "Hi");
  H_ASSERT_STR("=4722.94N/12244.18W>PHG5132/A=001234Hi\r", save, "info field");
  TEST_PASS("output_fixed_position orders type, position, PHG, altitude, comment");
}

static int fixed_trunc_case(int compressed, const char *pos, int comment_len, int expect_len)
{
  char save[600], comment[200], expect[600], msg[120];

  memset(comment, 'a', (size_t)comment_len);
  comment[comment_len] = '\0';
  for (int i = 0; i < comment_len; i++)
  {
    comment[i] = (char)('A' + i % 26);
  }
  transmit_compressed_posit = compressed;
  output_fixed_position(save, sizeof(save), pos, "", "", comment);
  snprintf(expect, sizeof(expect), "!%s%s", pos, comment);
  expect[expect_len] = '\0';
  strcat(expect, "\r");
  snprintf(msg, sizeof(msg), "%s comment %d -> info %d", compressed ? "compressed" : "uncompressed",
           comment_len, expect_len);
  H_ASSERT_STR(expect, save, msg);
  return 0;
}

/*
 * Verifies: Length limits: an uncompressed report is DTI + 19-byte position +
 *           at most 43 comment characters = 63. A compressed one is DTI +
 *           13-byte position + at most 40 = 54. Tested one below, at, and one
 *           above each limit.
 * Source:   [APRS101 ch.8] (comment max 43, or 36 after a data extension),
 *           [APRS101 ch.9] (compressed comment max 40).
 */
static int test_fixed_position_truncation(void)
{
  /* uncompressed: 1 + 19 + 43 = 63 */
  if (fixed_trunc_case(0, "4722.94N/12244.18W>", 42, 62)) return 1;
  if (fixed_trunc_case(0, "4722.94N/12244.18W>", 43, 63)) return 1;
  if (fixed_trunc_case(0, "4722.94N/12244.18W>", 44, 63)) return 1;
  /* compressed: 1 + 13 + 40 = 54 */
  if (fixed_trunc_case(1, "/6RF_/L&x>   ", 39, 53)) return 1;
  if (fixed_trunc_case(1, "/6RF_/L&x>   ", 40, 54)) return 1;
  if (fixed_trunc_case(1, "/6RF_/L&x>   ", 41, 54)) return 1;
  TEST_PASS("output_fixed_position truncates at 63 / 54");
}


/* ------------------------------------------------------------------ */
/* The test decoders themselves (aprs_wire.c)                          */
/* ------------------------------------------------------------------ */

/*
 * Verifies: agwpe_decode() rejects a header whose DataLen is larger than the
 *           bytes available, including lengths with the high bit set that
 *           would be negative as an int.
 * Source:   [AGWPE] (DataLen is a 32-bit unsigned little-endian count).
 */
static int test_wire_agwpe_rejects_huge_datalen(void)
{
  unsigned char h[36];
  agwpe_frame_t f;
  char err[WIRE_ERR_LEN];

  agw_header(h, 0, 'M', 0xF0, "N7ABC-9", "APZTST", 0);
  h[31] = 0x80;                                  /* DataLen = 0x80000000 */
  TEST_ASSERT(agwpe_decode(h, (int)sizeof(h), &f, err) < 0,
              "DataLen 0x80000000 with no data is rejected");
  agw_header(h, 0, 'M', 0xF0, "N7ABC-9", "APZTST", 1);
  TEST_ASSERT(agwpe_decode(h, (int)sizeof(h), &f, err) < 0,
              "DataLen 1 with no data is rejected");
  TEST_PASS("agwpe_decode rejects DataLen beyond the buffer");
}

/*
 * Verifies: aprs_parse_position() reads only the six characters of the
 *           /A=aaaaaa altitude, so a comment that continues with digits is
 *           not taken as part of the altitude.
 * Source:   [APRS101 ch.6] (altitude is /A= followed by exactly 6 characters).
 */
static int test_wire_altitude_six_chars(void)
{
  static const char up[] = "!4722.94N/12244.18W>/A=0012342026";
  static const char down[] = "!4722.94N/12244.18W>/A=-000502026";
  aprs_pos_t p;
  char err[WIRE_ERR_LEN];

  TEST_ASSERT(aprs_parse_position(up, (int)strlen(up), &p, err) == 0, "parses");
  TEST_ASSERT(p.has_alt, "altitude found");
  H_ASSERT_INT(1234, p.alt_ft, "altitude stops after 6 characters");
  TEST_ASSERT(aprs_parse_position(down, (int)strlen(down), &p, err) == 0, "parses");
  H_ASSERT_INT(-50, p.alt_ft, "negative altitude stops after 6 characters");
  TEST_PASS("altitude is read from exactly six characters");
}


/*
 * Verifies: a 'V' frame whose data field (1 via-count byte + 10 bytes per
 * via + info) would exceed 512 bytes is not sent, and the call does not
 * write past its 548-byte frame buffer.
 * Source: [AGWPE] ('V' data field layout); 512-byte limit is Xastir's own.
 *
 * The caller passes a valid, readable 512-byte info buffer with 8 vias
 * (1 + 80 + 512 = 593 bytes of data field). The call runs in a child
 * process so a stack protector abort can be reported.
 * Without a stack protector the overflow cannot be seen reliably, so the
 * test skips (exit 77) instead of risking a false pass.
 */
static int test_agwpe_v_frame_overflow(void)
{
#if defined(__SSP__) || defined(__SSP_STRONG__) || defined(__SSP_ALL__)
  static unsigned char info[512];
  pid_t pid;
  int status = 0;

  memset(info, 'x', sizeof(info));
  fflush(stdout);
  fflush(stderr);
  pid = fork();
  TEST_ASSERT(pid >= 0, "fork");
  if (pid == 0)
  {
    unsigned char wire[64];

    h_add_port(0, DEVICE_NET_AGWPE, DEVICE_UP, H_TX_ON);
    send_agwpe_packet(0, 0, '\0', (unsigned char *)"N7ABC-9", (unsigned char *)"APZTST",
                      (unsigned char *)"WIDE1-1,WIDE2-1,WIDE2-2,WIDE3-3,"
                      "WIDE4-4,WIDE5-5,WIDE6-6,WIDE7-7",
                      info, (int)sizeof(info));
    _exit(h_wire(0, wire, sizeof(wire)) == 0 ? 0 : 3);
  }
  waitpid(pid, &status, 0);

  if (WIFSIGNALED(status))
  {
    fprintf(stderr, "FAIL: send_agwpe_packet() was killed by signal %d: it wrote "
            "past its 548-byte frame buffer before rejecting the oversized frame "
            "(stack buffer overflow)\n", WTERMSIG(status));
    return 1;
  }
  H_ASSERT_INT(0, WEXITSTATUS(status), "oversized 'V' frame must not be sent");
  TEST_PASS("oversized AGWPE 'V' frame rejected without overflowing");
#else
  fprintf(stderr, "SKIP: built without a stack protector; the overflow "
          "cannot be detected reliably\n");
  return 77;
#endif
}


int main(int argc, char *argv[])
{
  static const h_test_t tests[] =
  {
    {"callsign_ssid9", test_callsign_ssid9},
    {"callsign_no_ssid", test_callsign_no_ssid},
    {"callsign_ssid15", test_callsign_ssid15},
    {"callsign_short_padded", test_callsign_short_padded},
    {"callsign_lowercase", test_callsign_lowercase},
    {"callsign_bad_ssid", test_callsign_bad_ssid},
    {"callsign_too_long", test_callsign_too_long},
    {"callsign_trailing_space", test_callsign_trailing_space},
    {"callsign_h_bit", test_callsign_h_bit},
    {"ax25_no_path", test_ax25_no_path},
    {"ax25_two_digis", test_ax25_two_digis},
    {"ax25_used_digi_h_bit", test_ax25_used_digi_h_bit},
    {"ax25_kiss_escaping", test_ax25_kiss_escaping},
    {"ax25_tx_gates", test_ax25_tx_gates},
    {"ax25_rejects_bad_address", test_ax25_rejects_bad_address},
    {"agwpe_m_frame", test_agwpe_m_frame},
    {"agwpe_binary_data", test_agwpe_binary_data},
    {"agwpe_v_frame", test_agwpe_v_frame},
    {"agwpe_path_overflow", test_agwpe_path_overflow},
    {"agwpe_eight_vias", test_agwpe_eight_vias},
    {"agwpe_too_long", test_agwpe_too_long},
    {"agwpe_login_frame", test_agwpe_login_frame},
    {"agwpe_bare_header", test_agwpe_bare_header},
    {"path_round_robin", test_path_round_robin},
    {"path_skip_empty", test_path_skip_empty},
    {"path_all_empty_default", test_path_all_empty_default},
    {"path_uppercased", test_path_uppercased},
    {"path_bad_warns", test_path_bad_warns},
    {"write_append", test_write_append},
    {"write_wraparound", test_write_wraparound},
    {"write_overrun", test_write_overrun},
    {"write_ax25_device", test_write_ax25_device},
    {"fixed_position_format", test_fixed_position_format},
    {"fixed_position_truncation", test_fixed_position_truncation},
    {"wire_agwpe_rejects_huge_datalen", test_wire_agwpe_rejects_huge_datalen},
    {"wire_altitude_six_chars", test_wire_altitude_six_chars},
    {"agwpe_v_frame_overflow", test_agwpe_v_frame_overflow},
    {NULL, NULL}
  };

  return h_run(tests, argc, argv);
}
