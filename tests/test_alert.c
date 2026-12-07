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

#include "alert.h"
#include "hashtable_itr.h"
#include "tests/test_framework.h"

static int test_smoke(void)
{
  Message message = {0};
  struct hashtable_itr *iterator;
  alert_entry *entry;
  int found_007 = 0;
  int found_065 = 0;

  message.active = RECORD_ACTIVE;
  message.heard_via_tnc = NOT_VIA_TNC;
  strcpy(message.from_call_sign, "SFONPW");
  strcpy(message.call_sign, "NWS-ADVIS");
  strcpy(message.message_line, "WIND,CA_Z007,CA_Z065, ALAMEDA AND CON & NAPA COUNTY");
  strcpy(message.seq, "JDIAA");

  alert_build_list(&message);

  TEST_ASSERT(message.active == RECORD_CLOSED, "message should be closed");
  TEST_ASSERT(alert_list_count() == 2, "two alerts should be stored");

  iterator = create_wx_alert_iterator();
  TEST_ASSERT(iterator != NULL, "alert iterator should exist");
  while ((entry = get_next_wx_alert(iterator)) != NULL)
  {
    if (strcmp(entry->title, "CA_Z007") == 0)
    {
      found_007++;
    }
    if (strcmp(entry->title, "CA_Z065") == 0)
    {
      found_065++;
    }
  }
#ifndef USING_LIBGC
  free(iterator);
#endif

  TEST_ASSERT(found_007 == 1 && found_065 == 1, "both alert titles should be stored");
  TEST_PASS("alert harness smoke test");
}

int main(int argc, char **argv)
{
  if (argc == 2 && strcmp(argv[1], "smoke") == 0)
  {
    return test_smoke();
  }

  fprintf(stderr, "Usage: %s smoke\n", argv[0]);
  return 1;
}
