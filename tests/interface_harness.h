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
 * interface_harness.h - Test harness for the transmit paths of interface.c.
 *
 * The tests link the REAL src/interface.c, src/util.c and
 * src/ambiguity_utils.c.  Only the GUI / database / logging / x_spider
 * boundary is stubbed, and every stub records how it was called so tests
 * can assert on it.  What a function transmitted is read straight out of
 * the port's transmit ring buffer (port_data[p].device_write_buffer),
 * i.e. the exact bytes that would go out the serial line or socket.
 *
 * Determinism:
 *   - sec_now() returns a fixed instant, 2026-03-05 07:08:09 UTC
 *     (util.c's own sec_now is renamed away at compile time).
 *   - TZ is forced to EST5 (UTC-5, no DST), so local time is 02:08:09.
 *   - altnet=1 / altnet_call="APZTST", so VERSIONFRM is "APZTST".
 *
 * Specification references
 * ------------------------
 * Tests that check behavior defined outside Xastir carry a comment of the
 * form "Verifies: ... Source: [TAG ...]".  The tags are:
 *
 *   [APRS101]  APRS Protocol Reference, Protocol Version 1.0.1
 *              (APRS Working Group, 2000), http://www.aprs.org/doc/APRS101.PDF
 *              ch.3  APRS and AX.25 (UI frames, Control 0x03, PID 0xF0)
 *              ch.4  Destination / path fields (APxxxx tocalls)
 *              ch.5  Data Type Identifiers ('!', '=', '/', '@', ':', '}')
 *              ch.6  Time and position formats, ambiguity, /A= altitude
 *              ch.7  Data extensions (CSE/SPD, PHGphgd)
 *              ch.8  Position report formats and comment lengths
 *              ch.9  Compressed position format (base-91, csT)
 *              ch.12 Weather reports (wind in the CSE/SPD slot)
 *              ch.14 Messages
 *              ch.17 Third-party traffic
 *              ch.20 Symbols and overlays
 *   [NEWN]     "Fixing the 144.39 APRS Network" New-N paradigm, Bob Bruninga,
 *              http://www.aprs.org/fix14439.html (WIDE1-1,WIDE2-n paths;
 *              paths beyond WIDE2-2 are antisocial)
 *   [APRSIS]   APRS-IS server documentation, http://www.aprs-is.net/
 *              (Connecting.aspx: lines end CR LF; q.aspx: client-originated
 *              packets carry TCPIP* in the path)
 *   [AX25]     AX.25 Link Access Protocol for Amateur Packet Radio v2.2
 *              (TAPR, 1998), https://www.tapr.org/pdf/AX25.2.2.pdf
 *              §3.12 address field encoding (shifted chars, SSID byte,
 *              reserved bits, extension bit, H bit on repeater
 *              addresses), §3.4 PID field, §4.3.3.6 UI frame (Control 0x03)
 *   [KISS]     M. Chepponis, P. Karn, "The KISS TNC: A simple Host-to-TNC
 *              communications protocol", 6th ARRL Computer Networking
 *              Conference, 1987, http://www.ka9q.net/papers/kiss.html
 *   [AGWPE]    AGWPE TCP/IP API Tutorial (AGWPE by SV2AGW): 36-byte header,
 *              frame kinds 'M', 'V', 'P'.  Mirror:
 *              https://www.on7lds.net/42/sites/default/files/AGWPEAPI.HTM
 *   [TNC2]     TAPR TNC-2 command set (MYCALL, UNPROTO dest VIA path,
 *              CONVERS; Ctrl-C returns to command mode), as implemented by
 *              TNC-2 compatible firmware (TAPR TNC-2 / Kantronics / TNC2 clones)
 *
 * Tests without such a comment check Xastir-internal behavior (gates,
 * logging, path rotation, popups) for which there is no external spec.
 */

#ifndef INTERFACE_HARNESS_H
#define INTERFACE_HARNESS_H

#ifdef HAVE_CONFIG_H
  #include "config.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <Xm/XmAll.h>

#include "xastir.h"
#include "main.h"
#include "interface.h"
#include "util.h"
#include "ambiguity_utils.h"

#include "tests/test_framework.h"
#include "aprs_wire.h"

/* interface.c functions without a prototype in interface.h */
void fix_up_callsign(unsigned char *data, int data_size);
unsigned char *select_unproto_path(int port);
void output_fixed_position(char *data_txt_save, size_t data_txt_save_size,
                           char *my_pos, char *output_phg, char *output_alt,
                           char *my_comment_tx,
                           char *data_txt, size_t data_txt_size,
                           char *output_net);

/* Fixed test clock */
#define H_TOCALL        "APZTST"
#define H_CALL          "N7ABC-9"

/* ------------------------------------------------------------------ */
/* Recorded calls                                                      */
/* ------------------------------------------------------------------ */

#define H_MAX_REC 64

typedef struct
{
  char a[256];       /* title / from / file */
  char b[1024];      /* message / line */
  int  port;
  int  extra;        /* from char (decode), dbadd */
} h_rec_t;

extern int     h_popup_n;
extern h_rec_t h_popup[H_MAX_REC];
extern int     h_display_n;          /* packet_data_add() */
extern h_rec_t h_display[H_MAX_REC];
extern int     h_log_n;              /* log_data() */
extern h_rec_t h_log[H_MAX_REC];
extern int     h_decode_n;           /* decode_ax25_line() */
extern h_rec_t h_decode[H_MAX_REC];
extern char    h_spider[4096];       /* everything writen() to x_spider */
extern int     h_spider_len;
extern int     h_wx_calls;

/* ------------------------------------------------------------------ */
/* Setup                                                               */
/* ------------------------------------------------------------------ */

/* Reset every global the transmit code reads, clear all ports, clear the
 * recorders, and set up the baseline station:
 *   N7ABC-9 at 4722.938N 12244.177W, symbol "/>", comment "Test",
 *   '!' messaging type, fixed station (type 0), uncompressed, no PHG,
 *   no altitude, course/speed 0/0, no ambiguity. */
void h_reset(void);

/* Values for h_add_port()'s tx argument: the port's "Allow transmitting"
 * setting (devices[port].transmit_data). */
#define H_TX_OFF 0
#define H_TX_ON  1

/* Bring up a port: device type, status (DEVICE_UP / DEVICE_DOWN), and
 * per-port transmit enable (H_TX_ON / H_TX_OFF).
 * Paths default to unproto1="WIDE1-1,WIDE2-1", 2/3/igate empty,
 * converse string "CONV", AGWPE radio port "1". */
void h_add_port(int port, int device_type, int status, int tx);

/* Set the three unproto paths and the igate path (NULL -> empty). */
void h_set_paths(int port, const char *p1, const char *p2, const char *p3,
                 const char *igate);

/* What the stubbed wx_tx_data1() returns: copies wx into the caller's
 * buffer and returns t. t == 0 means "no weather data". */
void h_set_wx(const char *wx, time_t t);

/* The fixed instant sec_now() returns. */
time_t h_clock(void);

/* Fill the next ~32 KB of stack below the caller with a repeating string
 * (shifted by 'shift' bytes).  Call it immediately before the function
 * under test, from the same function, so any local the function under
 * test fails to initialize holds this pattern instead of random bytes.
 * Used by the bug_* tests to make uninitialized reads reproducible. */
void h_poison_stack(const char *pattern, int shift);

/* ------------------------------------------------------------------ */
/* Wire access                                                         */
/* ------------------------------------------------------------------ */

/* Copy the pending transmit bytes of a port (write_out_pos..write_in_pos,
 * unwrapping the ring) into buf.  Returns the byte count. */
int h_wire(int port, unsigned char *buf, int bufsize);

/* Discard pending transmit bytes (write_out_pos = write_in_pos). */
void h_wire_clear(int port);

/* Compare a port's wire bytes to an expected byte string; on mismatch
 * print both (escaped) and return 1.  len < 0 means strlen(expected). */
int h_wire_eq(int port, const char *expected, int len, const char *what);

/* Split the wire into KISS frames; returns count, each decoded into
 * frames[i].  Returns -1 (with message printed) on any framing error or
 * trailing garbage. */
int h_wire_kiss(int port, ax25_frame_t *frames, int max);

/* Split the wire into AGWPE frames. Raw bytes are copied into rawbuf so
 * the frame pointers stay valid.  Returns count or -1. */
int h_wire_agwpe(int port, agwpe_frame_t *frames, int max,
                 unsigned char *rawbuf, int rawsize);

/* ------------------------------------------------------------------ */
/* Assertion helpers                                                   */
/* ------------------------------------------------------------------ */

/* Like TEST_ASSERT_STR_EQ but shows control characters escaped. */
#define H_ASSERT_STR(expected, actual, msg) do { \
    const char *h__e = (expected); \
    const char *h__a = (actual); \
    if (h__a == NULL || strcmp(h__e, h__a) != 0) { \
        char h__eb[2048], h__ab[2048]; \
        wire_escape((const unsigned char *)h__e, (int)strlen(h__e), h__eb, sizeof(h__eb)); \
        if (h__a) wire_escape((const unsigned char *)h__a, (int)strlen(h__a), h__ab, sizeof(h__ab)); \
        else snprintf(h__ab, sizeof(h__ab), "(null)"); \
        fprintf(stderr, "FAIL: %s\n  Expected: '%s'\n  Got:      '%s'\n", msg, h__eb, h__ab); \
        return 1; \
    } \
} while (0)

#define H_ASSERT_MEM(expected, elen, actual, alen, msg) do { \
    int h__el = (elen), h__al = (alen); \
    if (h__el != h__al || memcmp((expected), (actual), (size_t)h__el) != 0) { \
        char h__eb[2048], h__ab[2048]; \
        wire_escape((const unsigned char *)(expected), h__el, h__eb, sizeof(h__eb)); \
        wire_escape((const unsigned char *)(actual), h__al, h__ab, sizeof(h__ab)); \
        fprintf(stderr, "FAIL: %s\n  Expected (%d): '%s'\n  Got (%d):      '%s'\n", \
                msg, h__el, h__eb, h__al, h__ab); \
        return 1; \
    } \
} while (0)

#define H_ASSERT_WIRE(port, expected, msg) do { \
    if (h_wire_eq((port), (expected), -1, (msg))) return 1; \
} while (0)

#define H_ASSERT_INT(expected, actual, msg) do { \
    long h__e = (long)(expected), h__a = (long)(actual); \
    if (h__e != h__a) { \
        fprintf(stderr, "FAIL: %s\n  Expected: %ld\n  Got:      %ld\n", msg, h__e, h__a); \
        return 1; \
    } \
} while (0)

/* Parse an info field (trailing '\r' allowed and stripped) with the
 * strict APRS validator; fail the test with the validator's reason. */
#define H_ASSERT_POSIT(info, pos, msg) do { \
    char h__err[WIRE_ERR_LEN] = ""; \
    const char *h__i = (info); \
    int h__l = (int)strlen(h__i); \
    if (h__l > 0 && h__i[h__l - 1] == '\r') h__l--; \
    if (aprs_parse_position(h__i, h__l, (pos), h__err) != 0) { \
        fprintf(stderr, "FAIL: %s\n  APRS validator: %s\n  Info: '%s'\n", msg, h__err, h__i); \
        return 1; \
    } \
} while (0)

/* Test table plumbing shared by the test programs */
typedef struct
{
  const char *name;
  int (*func)(void);
} h_test_t;

int h_run(const h_test_t *tests, int argc, char *argv[]);

#endif /* INTERFACE_HARNESS_H */
