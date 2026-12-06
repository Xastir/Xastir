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
 * aprs_wire.c - Independent, specification-derived decoders for the bytes
 * Xastir transmits.  See aprs_wire.h.
 *
 * References used:
 *   - APRS Protocol Reference 1.0.1, chapters 5 (Data Type Identifiers),
 *     6 (Time and Position Formats), 7 (Data Extensions), 8 (Position
 *     and DF Report Data Formats), 9 (Compressed Position Report Data
 *     Formats).
 *   - AX.25 Link Access Protocol v2.2, section 3.12 (address field
 *     encoding) and 4.3.3.6 (UI frames).
 *   - KISS protocol (Chepponis & Karn): FEND 0xC0, FESC 0xDB,
 *     TFEND 0xDC, TFESC 0xDD, command byte 0x00 = data frame on port 0.
 *   - AGWPE TCP/IP API: 36-byte little-endian header followed by data.
 *     'M' = unproto without vias, 'V' = unproto with vias where the data
 *     begins with a via count byte followed by 10-byte via slots.
 *
 * Nothing in here calls or copies Xastir code.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

#include "aprs_wire.h"

#define FEND  0xC0
#define FESC  0xDB
#define TFEND 0xDC
#define TFESC 0xDD

#define SETERR(...) do { if (err) snprintf(err, WIRE_ERR_LEN, __VA_ARGS__); } while (0)


/* ------------------------------------------------------------------ */
/* Diagnostics                                                         */
/* ------------------------------------------------------------------ */

void wire_escape(const unsigned char *buf, int len, char *out, size_t n)
{
  size_t o = 0;
  int i;

  if (n == 0)
  {
    return;
  }
  for (i = 0; i < len && o + 5 < n; i++)
  {
    unsigned char c = buf[i];
    if (c == '\r')
    {
      out[o++] = '\\';
      out[o++] = 'r';
    }
    else if (c == '\n')
    {
      out[o++] = '\\';
      out[o++] = 'n';
    }
    else if (c == '\\')
    {
      out[o++] = '\\';
      out[o++] = '\\';
    }
    else if (c < 0x20 || c > 0x7e)
    {
      o += (size_t)snprintf(out + o, n - o, "\\x%02X", c);
    }
    else
    {
      out[o++] = (char)c;
    }
  }
  out[o] = '\0';
}


/* ------------------------------------------------------------------ */
/* KISS                                                                */
/* ------------------------------------------------------------------ */

int kiss_unframe(const unsigned char *in, int inlen,
                 unsigned char *out, int outsize, int *consumed,
                 char *err)
{
  int i, o = 0;

  if (inlen < 3 || in[0] != FEND)
  {
    SETERR("KISS: frame does not start with FEND");
    return -1;
  }
  if (in[1] != 0x00)
  {
    SETERR("KISS: command byte is 0x%02X, expected 0x00 (data, port 0)", in[1]);
    return -1;
  }

  i = 2;
  while (i < inlen && in[i] != FEND)
  {
    unsigned char c = in[i];

    if (o >= outsize)
    {
      SETERR("KISS: frame too long for output buffer");
      return -1;
    }
    if (c == FESC)
    {
      if (i + 1 >= inlen)
      {
        SETERR("KISS: FESC at end of data");
        return -1;
      }
      if (in[i + 1] == TFEND)
      {
        out[o++] = FEND;
      }
      else if (in[i + 1] == TFESC)
      {
        out[o++] = FESC;
      }
      else
      {
        SETERR("KISS: FESC followed by 0x%02X (must be TFEND/TFESC)", in[i + 1]);
        return -1;
      }
      i += 2;
    }
    else
    {
      out[o++] = c;
      i++;
    }
  }

  if (i >= inlen)
  {
    SETERR("KISS: missing trailing FEND");
    return -1;
  }
  if (consumed)
  {
    *consumed = i + 1;
  }
  return o;
}


/* ------------------------------------------------------------------ */
/* AX.25                                                               */
/* ------------------------------------------------------------------ */

static int ax25_decode_addr(const unsigned char *a, ax25_addr_t *addr,
                            const char *which, char *err)
{
  int i;
  int seen_space = 0;
  int n = 0;

  for (i = 0; i < 6; i++)
  {
    unsigned char b = a[i];
    char ch;

    if (b & 0x01)
    {
      SETERR("AX.25 %s: callsign byte %d has low bit set (0x%02X)", which, i, b);
      return -1;
    }
    ch = (char)(b >> 1);
    if (ch == ' ')
    {
      if (i == 0)
      {
        SETERR("AX.25 %s: callsign starts with a space", which);
        return -1;
      }
      seen_space = 1;
      continue;
    }
    if (seen_space)
    {
      SETERR("AX.25 %s: non-space after padding in callsign", which);
      return -1;
    }
    if (!((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9')))
    {
      SETERR("AX.25 %s: illegal callsign character 0x%02X", which, (unsigned char)ch);
      return -1;
    }
    addr->call[n++] = ch;
  }
  addr->call[n] = '\0';

  if ((a[6] & 0x60) != 0x60)
  {
    SETERR("AX.25 %s: SSID byte 0x%02X lacks reserved bits 0x60", which, a[6]);
    return -1;
  }
  addr->ssid  = (a[6] >> 1) & 0x0F;
  addr->h_bit = (a[6] & 0x80) ? 1 : 0;
  return 0;
}


int ax25_decode(const unsigned char *buf, int len, ax25_frame_t *f, char *err)
{
  int off = 0;
  int naddr = 0;
  int last = 0;

  memset(f, 0, sizeof(*f));

  while (!last)
  {
    ax25_addr_t *dst;
    const char *which;
    char wbuf[16];

    if (off + 7 > len)
    {
      SETERR("AX.25: address field runs past end of frame");
      return -1;
    }
    if (naddr == 0)
    {
      dst = &f->dest;
      which = "dest";
    }
    else if (naddr == 1)
    {
      dst = &f->src;
      which = "src";
    }
    else
    {
      if (f->ndigi >= AX25_MAX_DIGIS)
      {
        SETERR("AX.25: more than %d digipeaters", AX25_MAX_DIGIS);
        return -1;
      }
      dst = &f->digi[f->ndigi++];
      snprintf(wbuf, sizeof(wbuf), "digi%d", f->ndigi);
      which = wbuf;
    }
    if (ax25_decode_addr(&buf[off], dst, which, err) != 0)
    {
      return -1;
    }
    last = buf[off + 6] & 0x01;
    off += 7;
    naddr++;
    if (last && naddr < 2)
    {
      SETERR("AX.25: end-of-address bit set on destination address");
      return -1;
    }
  }

  if (off + 2 > len)
  {
    SETERR("AX.25: frame ends before control/PID");
    return -1;
  }
  f->control = buf[off++];
  f->pid = buf[off++];
  if (f->control != 0x03)
  {
    SETERR("AX.25: control 0x%02X, expected 0x03 (UI)", f->control);
    return -1;
  }
  if (f->pid != 0xF0)
  {
    SETERR("AX.25: PID 0x%02X, expected 0xF0 (no layer 3)", f->pid);
    return -1;
  }
  f->info_len = len - off;
  if (f->info_len > (int)sizeof(f->info))
  {
    SETERR("AX.25: info field too long");
    return -1;
  }
  memcpy(f->info, &buf[off], (size_t)f->info_len);
  return 0;
}


void ax25_addr_str(const ax25_addr_t *a, int mark_h, char *out, size_t n)
{
  if (a->ssid)
  {
    snprintf(out, n, "%s-%d%s", a->call, a->ssid, (mark_h && a->h_bit) ? "*" : "");
  }
  else
  {
    snprintf(out, n, "%s%s", a->call, (mark_h && a->h_bit) ? "*" : "");
  }
}


void ax25_header_str(const ax25_frame_t *f, char *out, size_t n)
{
  char tmp[16];
  int i;

  ax25_addr_str(&f->src, 0, out, n);
  strncat(out, ">", n - strlen(out) - 1);
  ax25_addr_str(&f->dest, 0, tmp, sizeof(tmp));
  strncat(out, tmp, n - strlen(out) - 1);
  for (i = 0; i < f->ndigi; i++)
  {
    strncat(out, ",", n - strlen(out) - 1);
    ax25_addr_str(&f->digi[i], 1, tmp, sizeof(tmp));
    strncat(out, tmp, n - strlen(out) - 1);
  }
}


/* ------------------------------------------------------------------ */
/* Callsign tokens                                                     */
/* ------------------------------------------------------------------ */

int ax25_call_valid(const char *tok, int allow_star)
{
  int i = 0;
  int n = 0;

  while (tok[i] && ((tok[i] >= 'A' && tok[i] <= 'Z') || (tok[i] >= '0' && tok[i] <= '9')))
  {
    i++;
    n++;
  }
  if (n < 1 || n > 6)
  {
    return 0;
  }
  if (tok[i] == '-')
  {
    int ssid = 0;
    int nd = 0;

    i++;
    while (tok[i] >= '0' && tok[i] <= '9')
    {
      ssid = ssid * 10 + (tok[i] - '0');
      i++;
      nd++;
    }
    if (nd < 1 || nd > 2 || ssid > 15 || (nd == 2 && tok[i - 2] == '0'))
    {
      return 0;
    }
  }
  if (tok[i] == '*' && allow_star)
  {
    i++;
  }
  return tok[i] == '\0';
}


/* ------------------------------------------------------------------ */
/* AGWPE                                                               */
/* ------------------------------------------------------------------ */

static unsigned int le32(const unsigned char *p)
{
  return (unsigned int)p[0] | ((unsigned int)p[1] << 8) |
         ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}


static int agwpe_field(const unsigned char *p, int width, char *out,
                       const char *which, char *err)
{
  int i;
  int end = -1;

  for (i = 0; i < width; i++)
  {
    if (p[i] == '\0')
    {
      end = i;
      break;
    }
  }
  if (end < 0)
  {
    SETERR("AGWPE: %s field not NUL terminated within %d bytes", which, width);
    return -1;
  }
  for (i = end; i < width; i++)
  {
    if (p[i] != '\0')
    {
      SETERR("AGWPE: %s field has garbage after NUL", which);
      return -1;
    }
  }
  memcpy(out, p, (size_t)end);
  out[end] = '\0';
  return 0;
}


int agwpe_decode(const unsigned char *buf, int len, agwpe_frame_t *f, char *err)
{
  memset(f, 0, sizeof(*f));

  if (len < AGWPE_HEADER_LEN)
  {
    SETERR("AGWPE: frame shorter than 36-byte header (%d)", len);
    return -1;
  }
  f->radio_port = (int)le32(&buf[0]);
  f->kind = (char)buf[4];
  if (buf[5] != 0 || buf[7] != 0)
  {
    SETERR("AGWPE: reserved header bytes 5/7 not zero");
    return -1;
  }
  f->pid = buf[6];
  if (agwpe_field(&buf[8], 10, f->from, "From", err) != 0)
  {
    return -1;
  }
  if (agwpe_field(&buf[18], 10, f->to, "To", err) != 0)
  {
    return -1;
  }
  f->data_len = le32(&buf[28]);
  f->user = le32(&buf[32]);
  if (f->user != 0)
  {
    SETERR("AGWPE: user field not zero");
    return -1;
  }
  /* Compare as unsigned: a DataLen with the high bit set must not turn
   * negative and slip past this check. len >= AGWPE_HEADER_LEN here. */
  if (f->data_len > (unsigned int)(len - AGWPE_HEADER_LEN))
  {
    SETERR("AGWPE: DataLen %u exceeds bytes available (%d)",
           f->data_len, len - AGWPE_HEADER_LEN);
    return -1;
  }
  f->data = &buf[AGWPE_HEADER_LEN];
  f->frame_len = AGWPE_HEADER_LEN + (int)f->data_len;
  f->info = f->data;
  f->info_len = (int)f->data_len;

  if (f->kind == 'V')
  {
    int i;

    if (f->data_len < 1)
    {
      SETERR("AGWPE: 'V' frame without via count");
      return -1;
    }
    f->nvia = f->data[0];
    if (f->nvia < 1 || f->nvia > 8)
    {
      SETERR("AGWPE: 'V' frame via count %d out of range 1-8", f->nvia);
      return -1;
    }
    if ((int)f->data_len < 1 + 10 * f->nvia)
    {
      SETERR("AGWPE: 'V' frame too short for %d vias", f->nvia);
      return -1;
    }
    for (i = 0; i < f->nvia; i++)
    {
      const unsigned char *slot = &f->data[1 + 10 * i];
      int k;
      int n = 0;

      while (n < 10 && slot[n] != '\0')
      {
        n++;
      }
      for (k = n; k < 10; k++)
      {
        if (slot[k] != '\0')
        {
          SETERR("AGWPE: via %d slot has garbage after NUL", i + 1);
          return -1;
        }
      }
      memcpy(f->via[i], slot, (size_t)n);
      f->via[i][n] = '\0';
      if (!ax25_call_valid(f->via[i], 1))
      {
        SETERR("AGWPE: via %d '%s' is not a valid callsign", i + 1, f->via[i]);
        return -1;
      }
    }
    f->info = &f->data[1 + 10 * f->nvia];
    f->info_len = (int)f->data_len - (1 + 10 * f->nvia);
  }
  return 0;
}


/* ------------------------------------------------------------------ */
/* TNC2                                                                */
/* ------------------------------------------------------------------ */

int tnc2_parse(const char *line, tnc2_t *t, char *err)
{
  const char *gt, *colon, *comma;
  size_t n;

  memset(t, 0, sizeof(*t));
  colon = strchr(line, ':');
  gt = strchr(line, '>');
  if (!colon || !gt || gt > colon)
  {
    SETERR("TNC2: no SRC>DEST...: header");
    return -1;
  }
  n = (size_t)(gt - line);
  if (n == 0 || n >= sizeof(t->src))
  {
    SETERR("TNC2: bad source length");
    return -1;
  }
  memcpy(t->src, line, n);

  comma = strchr(gt, ',');
  if (comma && comma < colon)
  {
    n = (size_t)(comma - gt - 1);
    if (n == 0 || n >= sizeof(t->dest))
    {
      SETERR("TNC2: bad destination length");
      return -1;
    }
    memcpy(t->dest, gt + 1, n);
    n = (size_t)(colon - comma - 1);
    if (n >= sizeof(t->path))
    {
      SETERR("TNC2: path too long");
      return -1;
    }
    memcpy(t->path, comma + 1, n);
  }
  else
  {
    n = (size_t)(colon - gt - 1);
    if (n == 0 || n >= sizeof(t->dest))
    {
      SETERR("TNC2: bad destination length");
      return -1;
    }
    memcpy(t->dest, gt + 1, n);
  }
  snprintf(t->info, sizeof(t->info), "%s", colon + 1);

  if (!ax25_call_valid(t->src, 0))
  {
    SETERR("TNC2: source '%s' is not a valid callsign", t->src);
    return -1;
  }
  if (!ax25_call_valid(t->dest, 0))
  {
    SETERR("TNC2: destination '%s' is not a valid callsign", t->dest);
    return -1;
  }
  if (t->path[0])
  {
    char tmp[128];
    char *tok, *save = NULL;
    int count = 0;

    if (t->path[strlen(t->path) - 1] == ',' || strstr(t->path, ",,"))
    {
      SETERR("TNC2: empty path element in '%s'", t->path);
      return -1;
    }
    snprintf(tmp, sizeof(tmp), "%s", t->path);
    for (tok = strtok_r(tmp, ",", &save); tok; tok = strtok_r(NULL, ",", &save))
    {
      if (!ax25_call_valid(tok, 1))
      {
        SETERR("TNC2: path element '%s' is not a valid callsign", tok);
        return -1;
      }
      count++;
    }
    if (count > 8)
    {
      SETERR("TNC2: more than 8 path elements");
      return -1;
    }
  }
  return 0;
}


/* ------------------------------------------------------------------ */
/* APRS positions                                                      */
/* ------------------------------------------------------------------ */

/*
 * Check a lat/lon field with possible ambiguity blanks.
 * digit_pos lists the digit positions from most to least significant.
 * Spaces may only replace the least significant digits, contiguously,
 * and never the leading 'deg_digits' degree digits. Returns the number of
 * blanked digits, or -1 if the pattern is illegal.
 */
static int check_ambiguous_digits(const char *s, const int *digit_pos,
                                  int ndigits, int deg_digits)
{
  int k;
  int blanks = 0;

  for (k = ndigits - 1; k >= 0; k--)
  {
    char c = s[digit_pos[k]];
    if (c == ' ')
    {
      if (blanks != (ndigits - 1 - k))
      {
        return -1;     /* a space above a digit */
      }
      blanks++;
    }
    else if (!isdigit((unsigned char)c))
    {
      return -1;
    }
  }
  /* any digit above a space? */
  for (k = 0; k < ndigits - blanks; k++)
  {
    if (!isdigit((unsigned char)s[digit_pos[k]]))
    {
      return -1;
    }
  }
  if (ndigits - blanks < deg_digits)
  {
    return -1;
  }
  return blanks;
}


static double digits_value(const char *s, int from, int count)
{
  double v = 0;
  int i;

  for (i = 0; i < count; i++)
  {
    char c = s[from + i];
    v = v * 10 + ((c == ' ') ? 0 : (c - '0'));
  }
  return v;
}


static int sym_table_ok_uncompressed(char c)
{
  return c == '/' || c == '\\' || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z');
}


static int sym_table_ok_compressed(char c)
{
  return c == '/' || c == '\\' || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'j');
}


static int b91_ok(char c)
{
  return (unsigned char)c >= 0x21 && (unsigned char)c <= 0x7B;
}


static long b91_value(const char *s)
{
  return (long)(s[0] - 33) * 91 * 91 * 91 + (long)(s[1] - 33) * 91 * 91 +
         (long)(s[2] - 33) * 91 + (long)(s[3] - 33);
}


int aprs_parse_position(const char *info, int len, aprs_pos_t *p, char *err)
{
  int i;

  memset(p, 0, sizeof(*p));
  p->info_len = len;

  for (i = 0; i < len; i++)
  {
    if (info[i] == '\r' || info[i] == '\n' || info[i] == '\0')
    {
      SETERR("APRS: control character 0x%02X inside info field at %d",
             (unsigned char)info[i], i);
      return -1;
    }
  }

  if (len < 1)
  {
    SETERR("APRS: empty info field");
    return -1;
  }
  p->dti = info[0];
  if (strchr("!=@/", p->dti) == NULL)
  {
    SETERR("APRS: data type identifier '%c' is not a position report", p->dti);
    return -1;
  }
  i = 1;

  if (p->dti == '@' || p->dti == '/')
  {
    int k;

    if (len < i + 7)
    {
      SETERR("APRS: truncated timestamp");
      return -1;
    }
    for (k = 0; k < 6; k++)
    {
      if (!isdigit((unsigned char)info[i + k]))
      {
        SETERR("APRS: timestamp digit %d is '%c'", k, info[i + k]);
        return -1;
      }
    }
    p->has_ts = 1;
    p->ts_kind = info[i + 6];
    p->ts1 = (int)digits_value(info, i, 2);
    p->ts2 = (int)digits_value(info, i + 2, 2);
    p->ts3 = (int)digits_value(info, i + 4, 2);
    if (p->ts_kind == 'z' || p->ts_kind == '/')
    {
      if (p->ts1 < 1 || p->ts1 > 31 || p->ts2 > 23 || p->ts3 > 59)
      {
        SETERR("APRS: DHM timestamp out of range %02d%02d%02d", p->ts1, p->ts2, p->ts3);
        return -1;
      }
    }
    else if (p->ts_kind == 'h')
    {
      if (p->ts1 > 23 || p->ts2 > 59 || p->ts3 > 59)
      {
        SETERR("APRS: HMS timestamp out of range %02d%02d%02d", p->ts1, p->ts2, p->ts3);
        return -1;
      }
    }
    else
    {
      SETERR("APRS: timestamp indicator '%c' (must be z, / or h)", p->ts_kind);
      return -1;
    }
    i += 7;
  }

  if (i >= len)
  {
    SETERR("APRS: missing position");
    return -1;
  }

  if (isdigit((unsigned char)info[i]) || info[i] == ' ')
  {
    /* Uncompressed: DDMM.mmN T DDDMM.mmW C */
    static const int lat_digits[6] = {0, 1, 2, 3, 5, 6};
    static const int lon_digits[7] = {0, 1, 2, 3, 4, 6, 7};
    const char *la = &info[i];
    const char *lo = &info[i + 9];
    double deg, min;
    int lon_blanks;

    if (len < i + 19)
    {
      SETERR("APRS: uncompressed position shorter than 19 bytes");
      return -1;
    }
    p->compressed = 0;
    memcpy(p->lat_str, la, 8);
    memcpy(p->lon_str, lo, 9);

    if (la[4] != '.' || (la[7] != 'N' && la[7] != 'S'))
    {
      SETERR("APRS: latitude '%.8s' not DDMM.mm[NS]", la);
      return -1;
    }
    p->ambiguity = check_ambiguous_digits(la, lat_digits, 6, 2);
    if (p->ambiguity < 0 || p->ambiguity > 4)
    {
      SETERR("APRS: latitude '%.8s' has illegal digits/ambiguity", la);
      return -1;
    }
    deg = digits_value(la, 0, 2);
    min = digits_value(la, 2, 2) + digits_value(la, 5, 2) / 100.0;
    if (deg > 90 || min >= 60 || (deg == 90 && min > 0))
    {
      SETERR("APRS: latitude '%.8s' out of range", la);
      return -1;
    }
    p->lat = (deg + min / 60.0) * (la[7] == 'S' ? -1 : 1);

    p->sym_table = info[i + 8];
    if (!sym_table_ok_uncompressed(p->sym_table))
    {
      SETERR("APRS: symbol table identifier '%c' invalid", p->sym_table);
      return -1;
    }

    if (lo[5] != '.' || (lo[8] != 'E' && lo[8] != 'W'))
    {
      SETERR("APRS: longitude '%.9s' not DDDMM.mm[EW]", lo);
      return -1;
    }
    /* Longitude may have no blanks even when latitude has some: decoders
     * differ (FAP takes the ambiguity from latitude alone; aprslib requires
     * both to match), so this validator accepts either. Blanks that are
     * present must match the latitude. Xastir blanks both, and the
     * ambiguity tests check its exact bytes, so a change there still fails. */
    lon_blanks = check_ambiguous_digits(lo, lon_digits, 7, 3);
    if (lon_blanks < 0 || (lon_blanks != 0 && lon_blanks != p->ambiguity))
    {
      SETERR("APRS: longitude '%.9s' has illegal digits/ambiguity", lo);
      return -1;
    }
    deg = digits_value(lo, 0, 3);
    min = digits_value(lo, 3, 2) + digits_value(lo, 6, 2) / 100.0;
    if (deg > 180 || min >= 60 || (deg == 180 && min > 0))
    {
      SETERR("APRS: longitude '%.9s' out of range", lo);
      return -1;
    }
    p->lon = (deg + min / 60.0) * (lo[8] == 'W' ? -1 : 1);

    p->sym_code = info[i + 18];
    if ((unsigned char)p->sym_code < 0x21 || (unsigned char)p->sym_code > 0x7E)
    {
      SETERR("APRS: symbol code 0x%02X not printable", (unsigned char)p->sym_code);
      return -1;
    }
    i += 19;

    /* Optional 7-byte data extension */
    if (len - i >= 7)
    {
      const char *e = &info[i];

      if (isdigit((unsigned char)e[0]) && isdigit((unsigned char)e[1]) &&
          isdigit((unsigned char)e[2]) && e[3] == '/' &&
          isdigit((unsigned char)e[4]) && isdigit((unsigned char)e[5]) &&
          isdigit((unsigned char)e[6]))
      {
        p->has_cse_spd = 1;
        p->course = (int)digits_value(e, 0, 3);
        p->speed = (int)digits_value(e, 4, 3);
        if (p->course > 360)
        {
          SETERR("APRS: course %03d out of range", p->course);
          return -1;
        }
        i += 7;
      }
      else if (strncmp(e, "PHG", 3) == 0)
      {
        int k;

        for (k = 3; k < 7; k++)
        {
          if (!isdigit((unsigned char)e[k]))
          {
            SETERR("APRS: PHG extension '%.7s' has non-digit", e);
            return -1;
          }
        }
        if (e[6] > '8')
        {
          SETERR("APRS: PHG directivity '%c' out of range 0-8", e[6]);
          return -1;
        }
        p->has_phg = 1;
        memcpy(p->phg, e, 7);
        i += 7;
      }
    }
  }
  else
  {
    /* Compressed: T YYYY XXXX $ c s t */
    const char *c = &info[i];
    int k;

    if (len < i + 13)
    {
      SETERR("APRS: compressed position shorter than 13 bytes");
      return -1;
    }
    p->compressed = 1;
    p->sym_table = c[0];
    if (!sym_table_ok_compressed(p->sym_table))
    {
      SETERR("APRS: compressed symbol table '%c' invalid", p->sym_table);
      return -1;
    }
    for (k = 1; k <= 8; k++)
    {
      if (!b91_ok(c[k]))
      {
        SETERR("APRS: compressed lat/lon byte %d (0x%02X) not base-91", k,
               (unsigned char)c[k]);
        return -1;
      }
    }
    p->lat = 90.0 - (double)b91_value(&c[1]) / 380926.0;
    p->lon = -180.0 + (double)b91_value(&c[5]) / 190463.0;
    if (p->lat < -90.0 || p->lat > 90.0 || p->lon < -180.0 || p->lon > 180.0)
    {
      SETERR("APRS: compressed position decodes out of range");
      return -1;
    }
    p->sym_code = c[9];
    if ((unsigned char)p->sym_code < 0x21 || (unsigned char)p->sym_code > 0x7E)
    {
      SETERR("APRS: symbol code 0x%02X not printable", (unsigned char)p->sym_code);
      return -1;
    }
    p->cs_c = c[10];
    p->cs_s = c[11];
    p->cs_t = c[12];
    if (p->cs_c == ' ')
    {
      p->cs_kind = 0;
    }
    else
    {
      if (!b91_ok(p->cs_c) || !b91_ok(p->cs_s) || !b91_ok(p->cs_t))
      {
        SETERR("APRS: compressed csT bytes out of range");
        return -1;
      }
      if (p->cs_c == '{')
      {
        p->cs_kind = 2;
        p->cs_range = 2.0 * pow(1.08, (double)(p->cs_s - 33));
      }
      else if ((((unsigned char)p->cs_t - 33) & 0x18) == 0x10)
      {
        p->cs_kind = 3;
      }
      else
      {
        if ((unsigned char)p->cs_c > 'z')
        {
          SETERR("APRS: compressed course byte 0x%02X out of range",
                 (unsigned char)p->cs_c);
          return -1;
        }
        p->cs_kind = 1;
        p->cs_course = (p->cs_c - 33) * 4;
        p->cs_speed = pow(1.08, (double)(p->cs_s - 33)) - 1.0;
      }
    }
    i += 13;
  }

  /* Comment (rest of info) */
  {
    int n = len - i;
    const char *a;

    if (n >= (int)sizeof(p->comment))
    {
      n = (int)sizeof(p->comment) - 1;
    }
    memcpy(p->comment, &info[i], (size_t)n);
    p->comment[n] = '\0';

    a = strstr(p->comment, "/A=");
    if (a)
    {
      int k;
      int neg = (a[3] == '-');

      for (k = neg ? 4 : 3; k < 9; k++)
      {
        if (!isdigit((unsigned char)a[k]))
        {
          SETERR("APRS: altitude '%.9s' is not /A= followed by 6 characters", a);
          return -1;
        }
      }
      p->has_alt = 1;
      {
        /* Exactly the 6 characters after "/A=": the comment may continue
         * with digits that are not part of the altitude. */
        char alt[7];

        memcpy(alt, &a[3], 6);
        alt[6] = '\0';
        p->alt_ft = strtol(alt, NULL, 10);
      }
    }
  }
  return 0;
}


/* ------------------------------------------------------------------ */
/* APRS messages                                                       */
/* ------------------------------------------------------------------ */

int aprs_parse_message(const char *info, int len, aprs_msg_t *m, char *err)
{
  int i, n;
  int brace = -1;

  memset(m, 0, sizeof(*m));
  if (len < 11 || info[0] != ':' || info[10] != ':')
  {
    SETERR("APRS msg: not ':ADDRESSEE:' with a 9-char addressee field");
    return -1;
  }
  for (n = 9; n > 0 && info[n] == ' '; n--)
    ;
  if (n < 1)
  {
    SETERR("APRS msg: empty addressee");
    return -1;
  }
  for (i = 1; i <= n; i++)
  {
    if ((unsigned char)info[i] < 0x21 || (unsigned char)info[i] > 0x7E)
    {
      SETERR("APRS msg: illegal addressee character 0x%02X", (unsigned char)info[i]);
      return -1;
    }
  }
  memcpy(m->addressee, &info[1], (size_t)n);

  for (i = 11; i < len; i++)
  {
    if (info[i] == '{')
    {
      brace = i;
      break;
    }
    if (info[i] == '|' || info[i] == '~' || info[i] == '\r' || info[i] == '\n')
    {
      SETERR("APRS msg: illegal character 0x%02X in text", (unsigned char)info[i]);
      return -1;
    }
  }
  n = (brace < 0 ? len : brace) - 11;
  if (n > 67)
  {
    SETERR("APRS msg: text longer than 67 characters (%d)", n);
    return -1;
  }
  memcpy(m->text, &info[11], (size_t)n);

  if (brace >= 0)
  {
    int idlen = len - brace - 1;

    if (idlen < 1 || idlen > 5)
    {
      SETERR("APRS msg: message id length %d not 1-5", idlen);
      return -1;
    }
    for (i = brace + 1; i < len; i++)
    {
      if (!isalnum((unsigned char)info[i]))
      {
        SETERR("APRS msg: message id character '%c' not alphanumeric", info[i]);
        return -1;
      }
    }
    memcpy(m->id, &info[brace + 1], (size_t)idlen);
  }
  return 0;
}
