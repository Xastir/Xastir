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
 * interface_harness.c - Stubs, recorders and wire readers for the
 * interface.c transmit tests.  See interface_harness.h.
 *
 * This replaces the old mock_output_my_aprs_data.c, which mocked out the
 * coordinate conversion, compression and upper-casing code with canned
 * values.  Those functions are now the real ones from util.c and
 * ambiguity_utils.c; only things that would need a GUI, a database, a
 * log directory or the x_spider pipe are stubbed here.
 */

#include "interface_harness.h"

#include <stdarg.h>
#include <sys/types.h>
#include <netdb.h>


/* ------------------------------------------------------------------ */
/* Globals interface.c / util.c read                                   */
/* ------------------------------------------------------------------ */

int transmit_disable = 0;
int posit_tx_disable = 0;
int emergency_beacon = 0;
char my_callsign[MAX_CALLSIGN+1];
char my_lat[MAX_LAT];
char my_long[MAX_LONG];
char my_group = '/';
char my_symbol = '>';
char my_comment[MAX_COMMENT+1];
char my_phg[MAX_PHG+1];
int my_last_course = 0;
int my_last_speed = 0;
long my_last_altitude = 0;
time_t my_last_altitude_time = 0;
int my_position_valid = 1;
int using_gps_position = 0;
int transmit_compressed_posit = 0;
OutputStationType output_station_type = OUTPUT_STATION_TYPE_FIXED;
char aprs_station_message_type = '!';
int debug_level = 0;

int altnet = 1;
char altnet_call[MAX_CALLSIGN+1] = H_TOCALL;

ioparam devices[MAX_IFACE_DEVICES];
xastir_mutex devices_lock;

char LOGFILE_NET[400];
char LOGFILE_TNC[400];
int log_net_data = 0;
int log_tnc_data = 0;
int enable_server_port = 0;
int pipe_xastir_to_tcp_server = -1;

int serial_char_pacing = 0;
char gpgga_save_string[MAX_LINE_SIZE+1];
char gprmc_save_string[MAX_LINE_SIZE+1];
int gps_port_save = 0;

uid_t euid;
gid_t egid;
Widget appshell;

/* map globals util.c references */
long scale_x, scale_y;
long center_longitude, center_latitude;
long NW_corner_longitude, NW_corner_latitude;
long screen_height, screen_width;
char dangerous_operation[200];


/* ------------------------------------------------------------------ */
/* Recorders                                                           */
/* ------------------------------------------------------------------ */

int     h_popup_n;
h_rec_t h_popup[H_MAX_REC];
int     h_display_n;
h_rec_t h_display[H_MAX_REC];
int     h_log_n;
h_rec_t h_log[H_MAX_REC];
int     h_decode_n;
h_rec_t h_decode[H_MAX_REC];
char    h_spider[4096];
int     h_spider_len;
int     h_wx_calls;

static char   h_wx_string[512];
static time_t h_wx_time;


static void h_record(h_rec_t *arr, int *n, const char *a, const char *b,
                     int port, int extra)
{
  h_rec_t *r;

  if (*n >= H_MAX_REC)
  {
    fprintf(stderr, "harness: recorder overflow\n");
    abort();
  }
  r = &arr[(*n)++];
  snprintf(r->a, sizeof(r->a), "%s", a ? a : "");
  snprintf(r->b, sizeof(r->b), "%s", b ? b : "");
  r->port = port;
  r->extra = extra;
}


/* ------------------------------------------------------------------ */
/* Stubs                                                               */
/* ------------------------------------------------------------------ */

time_t h_clock(void)
{
  static time_t t = 0;

  if (t == 0)
  {
    struct tm tm;

    memset(&tm, 0, sizeof(tm));
    tm.tm_year = 2026 - 1900;
    tm.tm_mon  = 3 - 1;
    tm.tm_mday = 5;
    tm.tm_hour = 7;
    tm.tm_min  = 8;
    tm.tm_sec  = 9;
    t = timegm(&tm);
  }
  return t;
}

#define H_POISON_BYTES 32768

void __attribute__((noinline)) h_poison_stack(const char *pattern, int shift)
{
  /* volatile so the stores can't be optimized away as dead */
  volatile char buf[H_POISON_BYTES];
  size_t plen = strlen(pattern) + 1;          /* period includes the NUL */
  size_t i;

  for (i = 0; i < sizeof(buf); i++)
  {
    buf[i] = pattern[(i + (size_t)shift) % plen];
  }
  buf[sizeof(buf) - 1] = '\0';
}

/* util.c's sec_now() is compiled as util_sec_now(); this one wins. */
time_t sec_now(void)
{
  return h_clock();
}

int begin_critical_section(xastir_mutex *lock, char *text)
{
  (void)lock;
  (void)text;
  return 0;
}

int end_critical_section(xastir_mutex *lock, char *text)
{
  (void)lock;
  (void)text;
  return 0;
}

void init_critical_section(xastir_mutex *lock)
{
  (void)lock;
}

char *langcode(char *code)
{
  /* Return the key itself so tests can assert which message was shown */
  return code;
}

void popup_message_always(char *banner, char *message)
{
  h_record(h_popup, &h_popup_n, banner, message, 0, 1);
}

void popup_message(char *banner, char *message)
{
  h_record(h_popup, &h_popup_n, banner, message, 0, 0);
}

void packet_data_add(char *from, char *line, int data_port)
{
  h_record(h_display, &h_display_n, from, line, data_port, 0);
}

void log_data(char *file, char *line)
{
  h_record(h_log, &h_log_n, file, line, 0, 0);
}

int decode_ax25_line(char *line, char from, int port, int dbadd)
{
  h_record(h_decode, &h_decode_n, "", line, port, (from << 8) | (dbadd & 0xff));
  return 0;
}

int writen(int fd, char *ptr, int nbytes)
{
  (void)fd;
  if (h_spider_len + nbytes < (int)sizeof(h_spider))
  {
    memcpy(&h_spider[h_spider_len], ptr, (size_t)nbytes);
    h_spider_len += nbytes;
    h_spider[h_spider_len] = '\0';
  }
  return nbytes;
}

time_t wx_tx_data1(char *st, int st_size)
{
  h_wx_calls++;
  snprintf(st, (size_t)st_size, "%s", h_wx_string);
  return h_wx_time;
}

char *get_user_base_dir(char *dir, char *dest, size_t dest_size)
{
  snprintf(dest, dest_size, "USER/%s", dir);
  return dest;
}

char *get_data_base_dir(char *dir)
{
  static char buf[512];
  snprintf(buf, sizeof(buf), "DATA/%s", dir);
  return buf;
}

void statusline(char *status_text, int update)
{
  (void)status_text;
  (void)update;
}

void busy_cursor(Widget w)
{
  (void)w;
}

void update_interface_list(void)
{
}

int isGGA(char *gps_line_data)
{
  (void)gps_line_data;
  return 0;
}

int isRMC(char *gps_line_data)
{
  (void)gps_line_data;
  return 0;
}

int forked_getaddrinfo(const char *hostname, const char *servname,
                       const struct addrinfo *hints,
                       struct addrinfo **resout, int time)
{
  (void)hostname;
  (void)servname;
  (void)hints;
  (void)resout;
  (void)time;
  return -1;
}

void forked_freeaddrinfo(struct addrinfo *ai)
{
  (void)ai;
}

/* Never reached by the transmit paths under test */
STUB_IMPL(decode_ax25_header)
STUB_IMPL(ll_to_utm_ups)
STUB_IMPL(utm_ups_to_ll)
STUB_IMPL(search_station_name)


/* ------------------------------------------------------------------ */
/* Setup                                                               */
/* ------------------------------------------------------------------ */

void h_reset(void)
{
  int i;

  setenv("TZ", "EST5", 1);
  tzset();

  transmit_disable = 0;
  posit_tx_disable = 0;
  emergency_beacon = 0;
  snprintf(my_callsign, sizeof(my_callsign), "%s", H_CALL);
  snprintf(my_lat, sizeof(my_lat), "4722.938N");
  snprintf(my_long, sizeof(my_long), "12244.177W");
  my_group = '/';
  my_symbol = '>';
  snprintf(my_comment, sizeof(my_comment), "Test");
  my_phg[0] = '\0';
  my_last_course = 0;
  my_last_speed = 0;
  my_last_altitude = 0;
  my_last_altitude_time = 0;
  transmit_compressed_posit = 0;
  output_station_type = OUTPUT_STATION_TYPE_FIXED;
  aprs_station_message_type = '!';
  position_amb_chars = 0;
  debug_level = 0;
  altnet = 1;
  snprintf(altnet_call, sizeof(altnet_call), "%s", H_TOCALL);

  snprintf(LOGFILE_NET, sizeof(LOGFILE_NET), "logs/net.log");
  snprintf(LOGFILE_TNC, sizeof(LOGFILE_TNC), "logs/tnc.log");
  log_net_data = 0;
  log_tnc_data = 0;
  enable_server_port = 0;

  for (i = 0; i < MAX_IFACE_DEVICES; i++)
  {
    memset(&port_data[i], 0, sizeof(port_data[i]));
    memset(&devices[i], 0, sizeof(devices[i]));
    port_data[i].device_type = DEVICE_NONE;
    port_data[i].status = DEVICE_DOWN;
    port_data[i].active = DEVICE_NOT_IN_USE;
    port_data[i].channel = -1;
    port_data[i].channel2 = -1;
    devices[i].device_type = DEVICE_NONE;
  }

  h_popup_n = h_display_n = h_log_n = h_decode_n = 0;
  memset(h_popup, 0, sizeof(h_popup));
  memset(h_display, 0, sizeof(h_display));
  memset(h_log, 0, sizeof(h_log));
  memset(h_decode, 0, sizeof(h_decode));
  h_spider[0] = '\0';
  h_spider_len = 0;
  h_wx_calls = 0;
  h_wx_string[0] = '\0';
  h_wx_time = 0;
}


void h_add_port(int port, int device_type, int status, int tx)
{
  port_data[port].device_type = device_type;
  port_data[port].status = status;
  port_data[port].active = DEVICE_IN_USE;
  port_data[port].channel = -1;
  port_data[port].channel2 = -1;
  port_data[port].write_in_pos = 0;
  port_data[port].write_out_pos = 0;
  port_data[port].dtr = 1;

  devices[port].device_type = device_type;
  devices[port].transmit_data = tx;
  devices[port].unprotonum = 0;
  snprintf(devices[port].unproto1, sizeof(devices[port].unproto1), "WIDE1-1,WIDE2-1");
  devices[port].unproto2[0] = '\0';
  devices[port].unproto3[0] = '\0';
  devices[port].unproto_igate[0] = '\0';
  snprintf(devices[port].device_converse_string,
           sizeof(devices[port].device_converse_string), "CONV");
  snprintf(devices[port].device_host_filter_string,
           sizeof(devices[port].device_host_filter_string), "1");
  devices[port].tnc_extra_delay = 0;
}


void h_set_paths(int port, const char *p1, const char *p2, const char *p3,
                 const char *igate)
{
  snprintf(devices[port].unproto1, sizeof(devices[port].unproto1), "%s", p1 ? p1 : "");
  snprintf(devices[port].unproto2, sizeof(devices[port].unproto2), "%s", p2 ? p2 : "");
  snprintf(devices[port].unproto3, sizeof(devices[port].unproto3), "%s", p3 ? p3 : "");
  snprintf(devices[port].unproto_igate, sizeof(devices[port].unproto_igate), "%s",
           igate ? igate : "");
}


void h_set_wx(const char *wx, time_t t)
{
  snprintf(h_wx_string, sizeof(h_wx_string), "%s", wx ? wx : "");
  h_wx_time = t;
}


/* ------------------------------------------------------------------ */
/* Wire access                                                         */
/* ------------------------------------------------------------------ */

int h_wire(int port, unsigned char *buf, int bufsize)
{
  int i = port_data[port].write_out_pos;
  int end = port_data[port].write_in_pos;
  int n = 0;

  while (i != end && n < bufsize)
  {
    buf[n++] = (unsigned char)port_data[port].device_write_buffer[i];
    i++;
    if (i >= MAX_DEVICE_BUFFER)
    {
      i = 0;
    }
  }
  return n;
}


void h_wire_clear(int port)
{
  port_data[port].write_out_pos = port_data[port].write_in_pos;
}


int h_wire_eq(int port, const char *expected, int len, const char *what)
{
  unsigned char buf[MAX_DEVICE_BUFFER];
  int n = h_wire(port, buf, (int)sizeof(buf));

  if (len < 0)
  {
    len = (int)strlen(expected);
  }
  if (n != len || memcmp(buf, expected, (size_t)n) != 0)
  {
    char eb[4096], ab[4096];

    wire_escape((const unsigned char *)expected, len, eb, sizeof(eb));
    wire_escape(buf, n, ab, sizeof(ab));
    fprintf(stderr, "FAIL: %s (port %d wire)\n  Expected (%d): '%s'\n  Got (%d):      '%s'\n",
            what, port, len, eb, n, ab);
    return 1;
  }
  return 0;
}


int h_wire_kiss(int port, ax25_frame_t *frames, int max)
{
  unsigned char buf[MAX_DEVICE_BUFFER];
  unsigned char payload[2048];
  char err[WIRE_ERR_LEN];
  int n = h_wire(port, buf, (int)sizeof(buf));
  int off = 0;
  int count = 0;

  while (off < n)
  {
    int used = 0;
    int plen = kiss_unframe(&buf[off], n - off, payload, (int)sizeof(payload), &used, err);

    if (plen < 0)
    {
      fprintf(stderr, "KISS decode error at offset %d: %s\n", off, err);
      return -1;
    }
    if (count >= max)
    {
      fprintf(stderr, "KISS: more than %d frames\n", max);
      return -1;
    }
    if (ax25_decode(payload, plen, &frames[count], err) != 0)
    {
      fprintf(stderr, "AX.25 decode error in frame %d: %s\n", count, err);
      return -1;
    }
    count++;
    off += used;
  }
  return count;
}


int h_wire_agwpe(int port, agwpe_frame_t *frames, int max,
                 unsigned char *rawbuf, int rawsize)
{
  char err[WIRE_ERR_LEN];
  int n = h_wire(port, rawbuf, rawsize);
  int off = 0;
  int count = 0;

  while (off < n)
  {
    if (count >= max)
    {
      fprintf(stderr, "AGWPE: more than %d frames\n", max);
      return -1;
    }
    if (agwpe_decode(&rawbuf[off], n - off, &frames[count], err) != 0)
    {
      fprintf(stderr, "AGWPE decode error at offset %d: %s\n", off, err);
      return -1;
    }
    off += frames[count].frame_len;
    count++;
  }
  return count;
}


/* ------------------------------------------------------------------ */
/* Runner                                                              */
/* ------------------------------------------------------------------ */

int h_run(const h_test_t *tests, int argc, char *argv[])
{
  int i;

  if (argc < 2)
  {
    fprintf(stderr, "Usage: %s <test_name>|all\nAvailable tests:\n", argv[0]);
    for (i = 0; tests[i].name != NULL; i++)
    {
      fprintf(stderr, "  %s\n", tests[i].name);
    }
    return 1;
  }

  if (strcmp(argv[1], "all") == 0)
  {
    int failed = 0;

    for (i = 0; tests[i].name != NULL; i++)
    {
      /* bug_* tests document known bugs and are expected to fail
       * (AT_XFAIL_IF in the .at files); a pass means the bug was fixed. */
      int expect_fail = strncmp(tests[i].name, "bug_", 4) == 0;
      int rc;

      h_reset();
      rc = tests[i].func();
      if (expect_fail && rc != 0)
      {
        fprintf(stderr, "  ^^^ expected failure (known bug) in test %s\n", tests[i].name);
      }
      else if (expect_fail)
      {
        fprintf(stderr, "UNEXPECTED PASS: %s - bug fixed? Remove AT_XFAIL_IF and "
                "rename the test.\n", tests[i].name);
        failed++;
      }
      else if (rc != 0)
      {
        fprintf(stderr, "  ^^^ in test %s\n", tests[i].name);
        failed++;
      }
    }
    fprintf(stderr, "%d test(s) failed\n", failed);
    return failed ? 1 : 0;
  }

  for (i = 0; tests[i].name != NULL; i++)
  {
    if (strcmp(argv[1], tests[i].name) == 0)
    {
      h_reset();
      return tests[i].func();
    }
  }
  fprintf(stderr, "Unknown test: %s\n", argv[1]);
  return 1;
}
