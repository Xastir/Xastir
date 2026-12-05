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
 * aprs_wire.h - Independent decoders/validators for the bytes Xastir puts
 * on the wire: KISS framing, AX.25 UI frames, AGWPE frames, TNC2
 * monitor-format lines, and APRS position info fields.
 *
 * These are written from the specifications (APRS Protocol Reference 1.0.1,
 * AX.25 2.2, KISS, AGWPE TCP/IP API), NOT copied from Xastir code, so they
 * act as a second opinion on the golden strings in the interface tests.
 * Every decoder is strict: it rejects anything that is out of spec and
 * explains why in an error string.
 */

#ifndef APRS_WIRE_H
#define APRS_WIRE_H

#include <stddef.h>

#define WIRE_ERR_LEN 160

/* ------------------------------------------------------------------ */
/* KISS                                                                */
/* ------------------------------------------------------------------ */

/*
 * Decode one KISS frame starting at in[0] (which must be FEND 0xC0).
 * Checks the command byte is 0x00 (data frame, port 0), undoes the
 * FESC/TFEND/TFESC escaping, and rejects a raw FEND/FESC inside the frame.
 * On success returns the length of the unescaped AX.25 payload copied
 * into out (command byte not included) and sets *consumed to the number
 * of input bytes used, including both FENDs. Returns -1 on error.
 */
int kiss_unframe(const unsigned char *in, int inlen,
                 unsigned char *out, int outsize, int *consumed,
                 char *err);

/* ------------------------------------------------------------------ */
/* AX.25 UI frame                                                      */
/* ------------------------------------------------------------------ */

typedef struct
{
  char call[7];     /* callsign, trailing spaces removed */
  int  ssid;        /* 0-15 */
  int  h_bit;       /* has-been-repeated bit (0x80 in SSID byte) */
} ax25_addr_t;

#define AX25_MAX_DIGIS 8

typedef struct
{
  ax25_addr_t dest;
  ax25_addr_t src;
  ax25_addr_t digi[AX25_MAX_DIGIS];
  int ndigi;
  int control;
  int pid;
  unsigned char info[1024];
  int info_len;
} ax25_frame_t;

/*
 * Decode an AX.25 UI frame (no flags, no FCS, as carried in KISS).
 * Address bytes are checked to be shifted printable upper-case/digit/space
 * characters with bit 0 clear, SSID bytes have the reserved bits (0x60)
 * set, the end-of-address bit is on the last address only, the control
 * field is 0x03 (UI), and PID is 0xF0 (no layer 3).
 * Returns 0 on success, -1 on error (with err filled in).
 */
int ax25_decode(const unsigned char *buf, int len, ax25_frame_t *f, char *err);

/* Render an address as CALL[-SSID][*]. Mark '*' only when mark_h is set. */
void ax25_addr_str(const ax25_addr_t *a, int mark_h, char *out, size_t n);

/* Render "SRC>DEST[,DIGI[*]...]" for the frame. */
void ax25_header_str(const ax25_frame_t *f, char *out, size_t n);

/* ------------------------------------------------------------------ */
/* AGWPE                                                               */
/* ------------------------------------------------------------------ */

#define AGWPE_HEADER_LEN 36

typedef struct
{
  int  radio_port;           /* bytes 0-3, little endian */
  char kind;                 /* byte 4 */
  int  pid;                  /* byte 6 */
  char from[11];             /* bytes 8-17, NUL padded */
  char to[11];               /* bytes 18-27, NUL padded */
  unsigned int data_len;     /* bytes 28-31, little endian */
  unsigned int user;         /* bytes 32-35 */
  const unsigned char *data; /* points at byte 36 */
  int frame_len;             /* 36 + data_len */
  /* 'V' frames only: via list prefix of the data field */
  int  nvia;
  char via[8][11];
  const unsigned char *info; /* info portion of the data field */
  int  info_len;
} agwpe_frame_t;

/*
 * Decode one AGWPE frame. Checks that the header is well formed (reserved
 * bytes zero, callsign fields NUL padded and NUL terminated, length fits
 * the buffer) and for 'V' frames that the via count is 1-8 and each via
 * occupies a NUL-padded 10-byte slot. Returns 0 on success, -1 on error.
 */
int agwpe_decode(const unsigned char *buf, int len, agwpe_frame_t *f, char *err);

/* ------------------------------------------------------------------ */
/* TNC2 monitor format: SRC>DEST[,PATH]:INFO                           */
/* ------------------------------------------------------------------ */

typedef struct
{
  char src[16];
  char dest[16];
  char path[128];      /* empty if no path */
  char info[1024];
} tnc2_t;

/* Returns 0 on success, -1 if the line is not SRC>DEST[,PATH]:INFO. */
int tnc2_parse(const char *line, tnc2_t *t, char *err);

/* Check a callsign-SSID token ("N7ABC-9", "WIDE2-1*"): 1-6 upper-case
 * letters/digits, optional -0..15, optional '*'. Returns 1 if valid. */
int ax25_call_valid(const char *tok, int allow_star);

/* ------------------------------------------------------------------ */
/* APRS position report info field (APRS101 ch. 8 & 9)                */
/* ------------------------------------------------------------------ */

typedef struct
{
  char dti;               /* '!', '=', '@', '/' */
  int  has_ts;
  char ts_kind;           /* 'z' (DHM zulu), '/' (DHM local), 'h' (HMS zulu) */
  int  ts1, ts2, ts3;     /* DD HH MM  or  HH MM SS */

  int  compressed;
  char sym_table;
  char sym_code;
  double lat;             /* decimal degrees, + north */
  double lon;             /* decimal degrees, + east  */
  int  ambiguity;         /* uncompressed only: digits blanked (0-4) */
  char lat_str[9];        /* uncompressed only */
  char lon_str[10];       /* uncompressed only */

  /* compressed only */
  char cs_c, cs_s, cs_t;
  int  cs_kind;           /* 0 = none (c==' '), 1 = course/speed, 2 = range, 3 = altitude */
  int  cs_course;         /* degrees, cs_kind == 1 */
  double cs_speed;        /* knots,   cs_kind == 1 */
  double cs_range;        /* miles,   cs_kind == 2 */

  /* data extension (uncompressed only) */
  int  has_cse_spd;
  int  course;
  int  speed;
  int  has_phg;
  char phg[8];

  /* /A=aaaaaa anywhere in the comment */
  int  has_alt;
  long alt_ft;

  char comment[512];      /* everything after position + extension */
  int  info_len;          /* total length of info field validated */
} aprs_pos_t;

/*
 * Strictly parse an APRS position report info field (without the trailing
 * '\r'). Handles '!', '=', '@', '/' report types, both uncompressed and
 * compressed positions, the CSE/SPD and PHG data extensions, and a /A=
 * altitude in the comment. Rejects malformed latitude/longitude fields,
 * illegal ambiguity patterns, illegal symbol table identifiers,
 * out-of-range base-91 characters and invalid timestamps.
 * Returns 0 on success, -1 on error.
 */
int aprs_parse_position(const char *info, int len, aprs_pos_t *p, char *err);

/*
 * Maximum info-field length Xastir allows for its own position reports.
 * These equal the APRS101 limits: data type + optional 7-char timestamp +
 * position (19 uncompressed / 13 compressed) + optional 7-char data
 * extension + comment (43 uncompressed without extension, 36 with,
 * 40 compressed).
 *   fixed (no timestamp)     uncompressed 63, compressed 54
 *   timestamped              uncompressed 70, compressed 61
 */
#define APRS_SPEC_FIXED_UNCOMP_MAX   63
#define APRS_SPEC_FIXED_COMP_MAX     54
#define APRS_SPEC_TS_UNCOMP_MAX      70
#define APRS_SPEC_TS_COMP_MAX        61

/* ------------------------------------------------------------------ */
/* APRS message (APRS101 ch. 14)                                       */
/* ------------------------------------------------------------------ */

typedef struct
{
  char addressee[10];     /* trailing pad spaces removed */
  char text[100];
  char id[6];             /* message number, empty if none */
} aprs_msg_t;

/*
 * Strictly parse ":ADDRESSEE:text{id" (no trailing CR): addressee field
 * exactly 9 characters space-padded, text up to 67 characters without
 * '|', '~' or '{', optional message id of 1-5 alphanumerics.
 * Returns 0 on success, -1 on error.
 */
int aprs_parse_message(const char *info, int len, aprs_msg_t *m, char *err);

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

/* Escape bytes for diagnostics: \r \n \xNN for non-printables. */
void wire_escape(const unsigned char *buf, int len, char *out, size_t n);

#endif /* APRS_WIRE_H */
