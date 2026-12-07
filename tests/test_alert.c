/*
 * Copyright (C) 2026 The Xastir Group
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

#include "config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "xastir.h"
#include "alert.h"
#include "hashtable_itr.h"
#include "tests/test_framework.h"

/* These are deliberately kept out of the production headers. */
void init_wx_alert_hash(int clobber);
void alert_test_set_time(time_t now);

/* 2026-12-07 02:00:00 UTC */
#define TEST_NOW ((time_t)1796608800)

static int reset_harness(time_t now)
{
  if (setenv("TZ", "UTC0", 1) != 0)
  {
    perror("setenv TZ");
    return 0;
  }
  tzset();
  alert_test_set_time(now);
  init_wx_alert_hash(1);
  alert_redraw_on_update = 0;
  redraw_on_new_data = 0;
  debug_level = 0;
  dangerous_operation[0] = '\0';
  return 1;
}

static int make_message(Message *message, const char *from, const char *to,
                        const char *body, const char *seq)
{
  memset(message, 0, sizeof(*message));
  if (strlen(from) >= sizeof(message->from_call_sign) ||
      strlen(to) >= sizeof(message->call_sign) ||
      strlen(body) >= sizeof(message->message_line) ||
      strlen(seq) >= sizeof(message->seq))
  {
    fprintf(stderr, "Alert fixture exceeds Message field size\n");
    return 0;
  }
  strcpy(message->from_call_sign, from);
  strcpy(message->call_sign, to);
  strcpy(message->message_line, body);
  strcpy(message->seq, seq);
  message->active = RECORD_ACTIVE;
  message->heard_via_tnc = NOT_VIA_TNC;
  return 1;
}

static int titles_match(const char *const *expected, size_t count)
{
  struct hashtable_itr *iterator;
  alert_entry *entry;
  size_t i;
  int ok = 1;
  int *seen;

  if (alert_list_count() != (int)count)
  {
    fprintf(stderr, "Expected %zu alerts, got %d\n", count, alert_list_count());
    return 0;
  }
  if (count == 0)
  {
    return 1;
  }
  seen = calloc(count, sizeof(*seen));
  if (seen == NULL)
  {
    perror("calloc");
    return 0;
  }
  iterator = create_wx_alert_iterator();
  if (iterator == NULL)
  {
    fprintf(stderr, "Could not create alert iterator\n");
    free(seen);
    return 0;
  }
  while ((entry = get_next_wx_alert(iterator)) != NULL)
  {
    for (i = 0; i < count; i++)
    {
      if (strcmp(entry->title, expected[i]) == 0 && !seen[i])
      {
        seen[i] = 1;
        break;
      }
    }
    if (i == count)
    {
      fprintf(stderr, "Unexpected or duplicate alert title: %s\n", entry->title);
      ok = 0;
    }
  }
  for (i = 0; i < count; i++)
  {
    if (!seen[i])
    {
      fprintf(stderr, "Missing alert title: %s\n", expected[i]);
      ok = 0;
    }
  }
#ifndef USING_LIBGC
  free(iterator);
#endif
  free(seen);
  return ok;
}

static alert_entry *find_alert(const char *title)
{
  struct hashtable_itr *iterator = create_wx_alert_iterator();
  alert_entry *entry = NULL;

  if (iterator != NULL)
  {
    while ((entry = get_next_wx_alert(iterator)) != NULL)
    {
      if (strcmp(entry->title, title) == 0)
      {
        break;
      }
    }
#ifndef USING_LIBGC
    free(iterator);
#endif
  }
  return entry;
}

static int test_smoke(void)
{
  Message message;
  const char *titles[] = {"CA_Z007", "CA_Z065"};

  TEST_ASSERT(reset_harness(TEST_NOW), "reset should succeed");
  TEST_ASSERT(make_message(&message, "SFONPW", "NWS-ADVIS",
                           "WIND,CA_Z007,CA_Z065, ALAMEDA AND CON & NAPA COUNTY",
                           "JDIAA"), "message should fit");
  alert_build_list(&message);

  TEST_ASSERT(message.active == RECORD_CLOSED, "message should be closed");
  TEST_ASSERT(titles_match(titles, 2), "both alert titles should be stored");
  TEST_PASS("alert harness smoke test");
}

static int test_clock(void)
{
  Message message;
  alert_entry *entry;
  time_t now;
  const char *titles[] = {"KY_C027"};

  TEST_ASSERT(reset_harness(TEST_NOW), "reset should succeed");
  TEST_ASSERT(time(&now) == TEST_NOW && now == TEST_NOW, "clock should set output and return value");
  TEST_ASSERT(sec_now() == TEST_NOW, "sec_now should use the test clock");
  TEST_ASSERT(make_message(&message, "LMKTOR", "NWS-WARN",
                           "070245z,TORNADO,KY_C027", "n10AA"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(titles_match(titles, 1), "future alert should be stored");
  entry = find_alert("KY_C027");
  TEST_ASSERT(entry != NULL, "alert should exist");
  TEST_ASSERT(entry->expiration == TEST_NOW + 45 * 60, "expiration should use the test date and UTC");

  TEST_ASSERT(reset_harness(TEST_NOW + 46 * 60), "reset should succeed");
  TEST_ASSERT(make_message(&message, "LMKTOR", "NWS-WARN",
                           "070245z,TORNADO,KY_C027", "n10AA"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(titles_match(NULL, 0), "expired alert should not be stored");

  TEST_ASSERT(reset_harness(TEST_NOW), "reset should succeed");
  TEST_ASSERT(make_message(&message, "SFONPW", "NWS-ADVIS",
                           "WIND,CA_Z007,CA_Z065", "JDIAA"), "message should fit");
  alert_build_list(&message);
  entry = find_alert("CA_Z007");
  TEST_ASSERT(entry != NULL, "undated alert should exist");
  TEST_ASSERT(entry->expiration == TEST_NOW + 24 * 60 * 60, "undated alert should expire in one day");
  TEST_PASS("alert harness controlled clock");
}

static int test_reset(void)
{
  Message message;
  const char *titles[] = {"CA_Z007"};

  TEST_ASSERT(reset_harness(TEST_NOW), "reset should succeed");
  TEST_ASSERT(make_message(&message, "SFONPW", "NWS-ADVIS",
                           "070245z,WIND,CA_Z007", "JDIAA"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(titles_match(titles, 1), "alert should be stored");
  TEST_ASSERT(alert_redraw_on_update == 2 && redraw_on_new_data == 2, "redraw flags should be set");

  TEST_ASSERT(reset_harness(TEST_NOW + 60), "reset should succeed");
  TEST_ASSERT(titles_match(NULL, 0), "reset should clear alerts");
  TEST_ASSERT(create_wx_alert_iterator() == NULL, "empty hash should have no iterator");
  TEST_ASSERT(alert_redraw_on_update == 0 && redraw_on_new_data == 0, "reset should clear redraw flags");
  TEST_ASSERT(sec_now() == TEST_NOW + 60, "reset should set the test clock");
  TEST_ASSERT(make_message(&message, "SFONPW", "NWS-ADVIS",
                           "070245z,WIND,CA_Z007", "JDIAA"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(titles_match(titles, 1), "same alert should be insertable after reset");
  TEST_PASS("alert harness reset");
}

int main(int argc, char **argv)
{
  if (argc == 2)
  {
    if (strcmp(argv[1], "smoke") == 0)
    {
      return test_smoke();
    }
    if (strcmp(argv[1], "clock") == 0)
    {
      return test_clock();
    }
    if (strcmp(argv[1], "reset") == 0)
    {
      return test_reset();
    }
  }

  fprintf(stderr, "Usage: %s {smoke|clock|reset}\n", argv[0]);
  return 1;
}
