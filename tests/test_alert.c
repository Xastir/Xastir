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
#include "leak_detection.h"

/* These are deliberately kept out of the production headers. */
void init_wx_alert_hash(int clobber);
void alert_test_set_time(time_t now);
int alert_test_expand_compressed_wx(const char *input, char *output,
                                    size_t output_size, int bom_format);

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
    exit(EXIT_FAILURE);
  }
  iterator = create_wx_alert_iterator();
  if (iterator == NULL)
  {
    fprintf(stderr, "Could not create alert iterator\n");
    free(seen);
    exit(EXIT_FAILURE);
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

static alert_entry *find_alert_by_identity(const char *from, const char *title,
                                           const char *seq_prefix)
{
  struct hashtable_itr *iterator = create_wx_alert_iterator();
  alert_entry *entry = NULL;

  if (iterator != NULL)
  {
    while ((entry = get_next_wx_alert(iterator)) != NULL)
    {
      if (strcmp(entry->from, from) == 0 &&
          strcmp(entry->title, title) == 0 &&
          strncmp(entry->seq, seq_prefix, 4) == 0)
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
  TEST_ASSERT_STR_EQ("490100z", entry->issue_date_time, "sequence decoding should be retained");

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
  TEST_ASSERT_STR_EQ("------z", entry->activity, "undated activity should be normalized");
  TEST_ASSERT_STR_EQ("WIND", entry->alert_tag, "undated alert type should be retained");
  entry = find_alert("CA_Z065");
  TEST_ASSERT(entry != NULL, "second undated alert should exist");
  TEST_ASSERT(entry->expiration == TEST_NOW + 24 * 60 * 60, "second undated alert should expire in one day");
  TEST_ASSERT_STR_EQ("WIND", entry->alert_tag, "second undated alert type should be retained");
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

typedef struct
{
  const char *from, *to, *body, *seq, *tag;
  char level;
  const char *titles[6];
} uncompressed_case_t;

static int test_uncompressed_examples(void)
{
  static const uncompressed_case_t cases[] = {
    {"SFONPW", "NWS-ADVIS", "191700z,WIND,CA_Z007,CA_Z065, ALAMEDA AND CON & NAPA COUNTY ", "JDIAA", "WIND", 'B', {"CA_Z007", "CA_Z065"}},
    {"SFONPW", "NWS-ADVIS", "WIND,CA_Z007,CA_Z065, ALAMEDA AND CON & NAPA COUNTY ", "JDIAA", "WIND", 'B', {"CA_Z007", "CA_Z065"}},
    {"TAEFFS", "NWS-ADVIS", "181830z,FLOOD,FL_C013,FL_C037,FL_C045,FL_C077, ", "HHEAA", "FLOOD", 'B', {"FL_C013", "FL_C037", "FL_C045", "FL_C077"}},
    {"ICTFFS", "NWS-ADVIS", "180200z,FLOOD,KS_C035, ", "HEtAA", "FLOOD", 'B', {"KS_C035"}},
    {"JANFFS", "NWS-ADVIS", "180200z,FLOOD,MS_C049,MS_C079,MS_C089,MS_C099,MS_C121, ", "HEvAA", "FLOOD", 'B', {"MS_C049", "MS_C079", "MS_C089", "MS_C099", "MS_C121"}},
    {"DSMFFS", "NWS-ADVIS", "180500z,FLOOD,IA_Z086, ", "HHGAA", "FLOOD", 'B', {"IA_Z086"}},
    {"EAXFFS", "NWS-ADVIS", "180500z,FLOOD,MO_Z023,MO_Z024,MO_Z028,MO_Z030,MO_Z031, ", "HHIAA", "FLOOD", 'B', {"MO_Z023", "MO_Z024", "MO_Z028", "MO_Z030", "MO_Z031"}},
    {"SHVFFS", "NWS-ADVIS", "181800z,FLOOD,TX_C005,TX_C073,TX_C347,TX_C365,TX_C401, ", "HF2AA", "FLOOD", 'B', {"TX_C005", "TX_C073", "TX_C347", "TX_C365", "TX_C401"}},
    {"FWDFFS", "NWS-ADVIS", "180200z,FLOOD,TX_C379,TX_C467, ", "HF5AA", "FLOOD", 'B', {"TX_C379", "TX_C467"}},
    {"LCHFFS", "NWS-ADVIS", "180400z,FLOOD,LA_C003,LA_C079, ", "HIdAA", "FLOOD", 'B', {"LA_C003", "LA_C079"}},
    {"GIDFFS", "NWS-ADVIS", "180200z,FLOOD,NE_C125, ", "H2uAA", "FLOOD", 'B', {"NE_C125"}},
    {"FWDSWO", "NWS-ADVIS", "181100z,SKY,CW_AFWD, -NO Activation Expected ", "HLqAA", "SKY", 'B', {"CW_AFWD"}},
    {"BGMWSW", "NWS-ADVIS", "180500z,WINTER_WEATHER,NY_Z015,NY_Z016,NY_Z017,NY_Z022,NY_Z023, ", "HKYAA", "WINTER_WEATHER", 'B', {"NY_Z015", "NY_Z016", "NY_Z017", "NY_Z022", "NY_Z023"}},
    {"AMAWSW", "NWS-WARN", "180400z,WINTER_STORM,OK_Z001,OK_Z002,TX_Z001,TX_Z002,TX_Z003, ", "HLGBA", "WINTER_STORM", 'R', {"OK_Z001", "OK_Z002", "TX_Z001", "TX_Z002", "TX_Z003"}}
  };
  size_t i, j;
  Message message;
  alert_entry *entry;
  const time_t now = (time_t)1797552000; /* 2026-12-18 00:00 UTC */

  for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
  {
    const uncompressed_case_t *c = &cases[i];
    size_t count = 0;
    while (c->titles[count] != NULL)
      count++;
    TEST_ASSERT(reset_harness(now), "reset should succeed");
    TEST_ASSERT(make_message(&message, c->from, c->to, c->body, c->seq), "message should fit");
    alert_build_list(&message);
    if (!titles_match(c->titles, count))
    {
      fprintf(stderr, "Example from %s failed\n", c->from);
      return 1;
    }
    TEST_ASSERT(message.active == RECORD_CLOSED, "alert message should be closed");
    for (j = 0; j < count; j++)
    {
      entry = find_alert(c->titles[j]);
      TEST_ASSERT(entry != NULL, "expected alert should exist");
      TEST_ASSERT_STR_EQ(c->from, entry->from, "source should be retained");
      TEST_ASSERT_STR_EQ(c->to, entry->to, "address should be retained");
      TEST_ASSERT_STR_EQ(c->seq, entry->seq, "sequence should be retained");
      TEST_ASSERT_STR_EQ(c->tag, entry->alert_tag, "alert type should be retained");
      TEST_ASSERT(entry->alert_level == c->level, "alert level should match address");
    }
  }
  TEST_PASS("uncompressed examples");
}

static int test_solar_example(void)
{
  Message message;
  TEST_ASSERT(reset_harness((time_t)1797552000), "reset should succeed");
  TEST_ASSERT(make_message(&message, "SECIND", "NWS-SOLAR",
    "Flx134 A004 BK0001232.  PlnK0000232.Ep............Ee........", "HLaAA"),
    "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(message.active == RECORD_CLOSED, "solar message should be closed");
  TEST_ASSERT(titles_match(NULL, 0), "solar message should not create area alerts");
  TEST_PASS("solar comment example");
}

static int check_compressed(const char *from, const char *to, const char *body,
                            const char *seq, time_t now,
                            const char *const *titles, size_t count)
{
  Message message;
  alert_entry *entry;
  size_t i;
  TEST_ASSERT(reset_harness(now), "reset should succeed");
  TEST_ASSERT(make_message(&message, from, to, body, seq), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(message.active == RECORD_CLOSED, "alert message should be closed");
  TEST_ASSERT(titles_match(titles, count), "expanded titles should match exactly");
  for (i = 0; i < count; i++)
  {
    entry = find_alert(titles[i]);
    TEST_ASSERT(entry != NULL, "expected alert should exist");
    TEST_ASSERT_STR_EQ(from, entry->from, "source should be retained");
    TEST_ASSERT_STR_EQ(to, entry->to, "address should be retained");
    TEST_ASSERT_STR_EQ(seq, entry->seq, "sequence should be retained");
  }
  return 0;
}

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

static int test_compressed_examples(void)
{
  static const char *arkansas[] = {
    "AR_Z003", "AR_Z004", "AR_Z005", "AR_Z006", "AR_Z007",
    "AR_Z012", "AR_Z013", "AR_Z014", "AR_Z015", "AR_Z016",
    "AR_Z021", "AR_Z022", "AR_Z023", "AR_Z024", "AR_Z025",
    "AR_Z030", "AR_Z031", "AR_Z032", "AR_Z033", "AR_Z034",
    "AR_Z037", "AR_Z038", "AR_Z039", "AR_Z040", "AR_Z041", "AR_Z042",
    "AR_Z043", "AR_Z044", "AR_Z045", "AR_Z046", "AR_Z047",
    "AR_Z052", "AR_Z053", "AR_Z054", "AR_Z055", "AR_Z056", "AR_Z057",
    "AR_Z062", "AR_Z063", "AR_Z064", "AR_Z065", "AR_Z066", "AR_Z067",
    "AR_Z068", "AR_Z069"
  };
  static const char *dvn[] = {"IA_C057", "IA_C095", "IA_C103", "IA_C111", "IA_C115",
    "IA_C163", "IA_C171", "IL_C001", "IL_C067", "IL_C071", "IL_C131", "MO_C045"};
  static const char *issue_range[] = {"DE_Z001", "DE_Z002", "DE_Z003", "DE_Z004",
    "MD_Z012", "MD_Z015", "MD_Z019", "MD_Z020", "NJ_Z001", "NJ_Z007", "NJ_Z008",
    "NJ_Z009", "NJ_Z010", "NJ_Z012", "NJ_Z013", "NJ_Z014", "NJ_Z015", "NJ_Z016",
    "NJ_Z017", "NJ_Z018", "NJ_Z019", "NJ_Z020", "NJ_Z021", "NJ_Z022", "NJ_Z023",
    "NJ_Z024", "NJ_Z025", "NJ_Z026", "NJ_Z027"};
  const time_t now = (time_t)1797552000;

  TEST_ASSERT(check_compressed("LZKNPW", "NWS-ADVIS",
    "221000z,WINTER_STORM,ARZ003>007-012>016-021>025-030>034-037>047-052>057-062>069",
    "LLSAA", now, arkansas, ARRAY_COUNT(arkansas)) == 0, "padded Arkansas ranges");
  TEST_ASSERT(check_compressed("LZKNPW", "NWS-ADVIS",
    "221000z,WINTER_STORM,ARZ3>7-12>16-21>25-30>34-37>47-52>57-62>69",
    "LLSAA", now, arkansas, ARRAY_COUNT(arkansas)) == 0, "unpadded Arkansas ranges");
  TEST_ASSERT(check_compressed("DVNFFS", "NWS_ADVIS",
    "022300z,FLOOD,IAC57-95-103-111-115-163-171-ILC1-67-71-131-MOC45 ",
    "2FsAA", (time_t)1796169600, dvn, ARRAY_COUNT(dvn)) == 0, "multiple state prefixes"); /* Dec 2 */
  TEST_ASSERT(check_compressed("WXSVR", "NWS_WARN",
    "072200z,Wind,DEZ001>004-MDZ012-015-019>020-NJZ001-007>010-012>027",
    "n10AA", TEST_NOW, issue_range, ARRAY_COUNT(issue_range)) == 0, "issue 436 packed ranges");
  TEST_PASS("compressed comment examples");
}

static int test_compressed_expander(void)
{
  char expanded[512];

  TEST_ASSERT(alert_test_expand_compressed_wx(
    "COZ91-92-KSZ27>29-41-42", expanded, sizeof(expanded), 0),
    "NWS compressed list should expand");
  TEST_ASSERT_STR_EQ(",CO_Z091,CO_Z092,KS_Z027,KS_Z028,KS_Z029,KS_Z041,KS_Z042",
                     expanded, "NWS expansion");

  TEST_ASSERT(alert_test_expand_compressed_wx(
    "TAS_MW002>003-005>007-009-SA_MW005", expanded, sizeof(expanded), 1),
    "BOM compressed list should expand");
  TEST_ASSERT_STR_EQ(",TAS_MW002,TAS_MW003,TAS_MW005,TAS_MW006,TAS_MW007,TAS_MW009,SA_MW005",
                     expanded, "BOM expansion with changing state prefix");

  TEST_ASSERT(alert_test_expand_compressed_wx(
    "SA_MW005-TAS_MW002>003-005>007-009", expanded, sizeof(expanded), 1),
    "BOM list with two-letter to three-letter state prefix should expand");
  TEST_ASSERT_STR_EQ(",SA_MW005,TAS_MW002,TAS_MW003,TAS_MW005,TAS_MW006,TAS_MW007,TAS_MW009",
                     expanded, "BOM expansion with reverse state prefix transition");

  TEST_ASSERT(alert_test_expand_compressed_wx(
    "TAS_MW2>3-5>7-9", expanded, sizeof(expanded), 1),
    "BOM list with one-digit suffixes should expand");
  TEST_ASSERT_STR_EQ(",TAS_MW002,TAS_MW003,TAS_MW005,TAS_MW006,TAS_MW007,TAS_MW009",
                     expanded, "BOM expansion should pad one-digit suffixes");

  TEST_ASSERT(alert_test_expand_compressed_wx(
    "TAS_MW998>999", expanded, sizeof(expanded), 1),
    "BOM list at the three-digit boundary should expand");
  TEST_ASSERT_STR_EQ(",TAS_MW998,TAS_MW999",
                     expanded, "BOM expansion should retain three-digit suffixes");
  TEST_PASS("compressed area expansion helper");
}

static int test_documented_compressed(void)
{
  static const char *zones[] = {"CO_Z091", "CO_Z092", "KS_Z027", "KS_Z028",
    "KS_Z029", "KS_Z041", "KS_Z042"};
  static const char *counties[] = {"TX_C067", "TX_C183", "TX_C203", "TX_C315",
    "TX_C459", "LA_C017"};
  TEST_ASSERT(check_compressed("WXSVR", "NWS_ADVIS", "070245z,WIND,COZ91-92-KSZ27>29-41-42",
    "n10AA", TEST_NOW, zones, ARRAY_COUNT(zones)) == 0, "documented zones");
  TEST_ASSERT(check_compressed("WXSVR", "NWS_ADVIS", "070245z,WIND,TXC67-183-203-315-459-LAC17",
    "n10AA", TEST_NOW, counties, ARRAY_COUNT(counties)) == 0, "documented counties");
  TEST_PASS("documented compressed examples");
}

static int test_red_flag(void)
{
  Message message;
  const char *titles[] = {"NM_F101", "NM_F102", "NM_C001"};

  TEST_ASSERT(reset_harness(TEST_NOW), "reset should succeed");
  TEST_ASSERT(make_message(&message, "WXSVR", "NWS-WARN",
    "070245z,RED_FLAG,NM_Z101,NM_Z102,NM_C001", "n10AA"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(titles_match(titles, ARRAY_COUNT(titles)), "red flag should convert zones but not counties");

  TEST_ASSERT(check_compressed("WXSVR", "NWS_WARN",
    "070245z,RED_FLAG,NMZ101>102-NMC001", "n10AA", TEST_NOW,
    titles, ARRAY_COUNT(titles)) == 0, "red flag compressed zones");
  TEST_PASS("red flag zone titles");
}

static int test_bom_examples(void)
{
  static const char *tas[] = {"TAS_MW002", "TAS_MW003", "TAS_MW005", "TAS_MW006",
    "TAS_MW007", "TAS_MW009"};
  static const char *sa[] = {"SA_MW005"};
  const time_t now = (time_t)1797120000; /* 2026-12-13 00:00 UTC */
  TEST_ASSERT(check_compressed("NECMWW", "BOM_WARN", "141300z,WIND,TAS_MW002>003-005>007-009 ",
    "D55AG", now, tas, ARRAY_COUNT(tas)) == 0, "BOM ranges");
  TEST_ASSERT(check_compressed("YKPMWW", "BOM_ADVIS", "131330z,WIND,SA_MW005 ",
    "D5aAA", now, sa, ARRAY_COUNT(sa)) == 0, "BOM two-letter state");
  TEST_PASS("BOM comment examples");
}

static int test_bom_prefix_transitions(void)
{
  static const char *tas_then_sa[] = {
    "TAS_MW002", "TAS_MW003", "TAS_MW005", "TAS_MW006", "TAS_MW007",
    "TAS_MW009", "SA_MW005"
  };
  static const char *sa_then_tas[] = {
    "SA_MW005", "TAS_MW002", "TAS_MW003", "TAS_MW005", "TAS_MW006",
    "TAS_MW007", "TAS_MW009"
  };
  const time_t now = (time_t)1797120000; /* 2026-12-13 00:00 UTC */

  TEST_ASSERT(check_compressed("NECMWW", "BOM_WARN",
    "141300z,WIND,TAS_MW002>003-005>007-009-SA_MW005", "D55AG", now,
    tas_then_sa, ARRAY_COUNT(tas_then_sa)) == 0, "BOM three-letter to two-letter prefix");
  TEST_ASSERT(check_compressed("NECMWW", "BOM_WARN",
    "141300z,WIND,SA_MW005-TAS_MW002>003-005>007-009", "D55AG", now,
    sa_then_tas, ARRAY_COUNT(sa_then_tas)) == 0, "BOM two-letter to three-letter prefix");
  TEST_PASS("BOM state prefix transitions");
}

static int test_bom_short_suffixes(void)
{
  static const char *titles[] = {
    "TAS_MW002", "TAS_MW003", "TAS_MW005", "TAS_MW006", "TAS_MW007",
    "TAS_MW009"
  };
  const time_t now = (time_t)1797120000; /* 2026-12-13 00:00 UTC */

  TEST_ASSERT(check_compressed("NECMWW", "BOM_WARN",
    "141300z,WIND,TAS_MW2>3-5>7-9", "D55AG", now,
    titles, ARRAY_COUNT(titles)) == 0, "BOM shortened suffixes");
  TEST_PASS("BOM shortened suffixes");
}

static int test_sky_continuations(void)
{
  Message message;
  alert_entry *entry;
  const char *titles[] = {"WY_Z014"};
  TEST_ASSERT(reset_harness((time_t)1797552000), "reset should succeed");
  TEST_ASSERT(make_message(&message, "RIWWSW", "NWS-WARN",
    "191800z,WINTER_STORM,WY_Z014, GREEN MOUNTAINS ", "JBNBA"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(titles_match(titles, 1), "original alert should exist");
  TEST_ASSERT(make_message(&message, "RIWWSW", "SKYRIW",
    "WINTER STORM WARNING CONTINUING TODAY ", "JBNBB"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(make_message(&message, "RIWWSW", "SKYRIW",
    "THROUGH SATURDAY ", "JBNBC"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(make_message(&message, "RIWWSW", "SKYRIW", "THIRD LINE", "JBNBD"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(make_message(&message, "RIWWSW", "SKYRIW", "FOURTH LINE", "JBNBE"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(make_message(&message, "OTHER", "SKYRIW", "NOT A MATCH", "JBNBB"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(make_message(&message, "RIWWSW", "SKYRIW", "NOT A MATCH", "XXXBB"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(titles_match(titles, 1), "continuations should not add alerts");
  entry = find_alert("WY_Z014");
  TEST_ASSERT(entry != NULL, "original alert should remain");
  TEST_ASSERT_STR_EQ("WINTER STORM WARNING CONTINUING TODAY ", entry->desc0, "first continuation");
  TEST_ASSERT_STR_EQ("THROUGH SATURDAY ", entry->desc1, "second continuation");
  TEST_ASSERT_STR_EQ("THIRD LINE", entry->desc2, "third continuation");
  TEST_ASSERT_STR_EQ("FOURTH LINE", entry->desc3, "fourth continuation");
  TEST_PASS("SKY comment examples");
}

static int test_sky_multiple_areas(void)
{
  Message message;
  alert_entry *entry;
  const char *titles[] = {"WY_Z014", "WY_Z015"};
  size_t i;

  TEST_ASSERT(reset_harness((time_t)1797552000), "reset should succeed");
  TEST_ASSERT(make_message(&message, "RIWWSW", "SKYRIW", "NO MATCH", "JBNBB"),
              "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(titles_match(NULL, 0), "SKY without alerts should not create records");
  TEST_ASSERT(message.active == RECORD_ACTIVE, "SKY message state should not change");

  TEST_ASSERT(make_message(&message, "RIWWSW", "NWS-WARN",
    "191800z,WINTER_STORM,WY_Z014,WY_Z015", "JBNBA"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(make_message(&message, "RIWWSW", "SKYRIW", "SHARED TEXT", "JBNBB"),
              "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(titles_match(titles, ARRAY_COUNT(titles)), "SKY should retain both areas");
  for (i = 0; i < ARRAY_COUNT(titles); i++)
  {
    entry = find_alert(titles[i]);
    TEST_ASSERT(entry != NULL, "area should exist");
    TEST_ASSERT_STR_EQ("SHARED TEXT", entry->desc0, "SKY should update each matching area");
  }
  TEST_PASS("SKY multiple areas");
}

static int test_update_cancel(void)
{
  Message message;
  alert_entry *entry;
  const char *titles[] = {"KY_C027"};
  TEST_ASSERT(reset_harness(TEST_NOW), "reset should succeed");
  TEST_ASSERT(make_message(&message, "LMKTOR", "NWS-WARN", "070245z,TORNADO,KY_C027", "n10AA"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(make_message(&message, "LMKTOR", "SKYLMK", "ADDITIONAL TEXT", "n10AB"), "SKY message should fit");
  alert_build_list(&message);
  TEST_ASSERT(make_message(&message, "LMKTOR", "NWS-WARN", "070345z,SVR_STORM,KY_C027", "n10AB"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(titles_match(titles, 1), "update should not duplicate alert");
  entry = find_alert("KY_C027");
  TEST_ASSERT(entry != NULL, "updated alert should exist");
  TEST_ASSERT_STR_EQ("SVR_STORM", entry->alert_tag, "update should replace tag");
  TEST_ASSERT_STR_EQ("ADDITIONAL TEXT", entry->desc0, "update should retain continuation text");
  TEST_ASSERT(entry->expiration == TEST_NOW + 105 * 60, "update should replace expiration");
  TEST_ASSERT(make_message(&message, "LMKTOR", "NWS-CANCL", "070345z,ADVIS,KY_C027", "n10AC"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(titles_match(titles, 1), "cancel should match existing alert");
  entry = find_alert("KY_C027");
  TEST_ASSERT(entry != NULL && entry->alert_level == 'C', "cancel should take precedence");
  TEST_ASSERT_STR_EQ("ADDITIONAL TEXT", entry->desc0, "cancellation should retain continuation text");
  TEST_ASSERT(make_message(&message, "LMKTOR", "NWS-WARN", "070345z,TORNADO,KY_C027", "n10AD"), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(entry->alert_level == 'C', "later update should not undo cancellation");
  TEST_ASSERT_STR_EQ("n10AC", entry->seq, "later update should not replace the cancellation");
  TEST_ASSERT_STR_EQ("ADVIS", entry->alert_tag, "later update should not replace the cancellation type");
  TEST_PASS("alert update and cancellation");
}

static int test_cancel_one_of_two_alerts(void)
{
  Message message;
  alert_entry *wind, *flood;
  const char *titles[] = {"CA_Z007", "CA_Z007"};

  TEST_ASSERT(reset_harness(TEST_NOW), "reset should succeed");
  TEST_ASSERT(make_message(&message, "SFONPW", "NWS-WARN",
    "070245z,WIND,CA_Z007", "JDIAA"), "wind message should fit");
  alert_build_list(&message);
  TEST_ASSERT(make_message(&message, "SFOFFW", "NWS-WARN",
    "070345z,FLOOD,CA_Z007", "JDIAA"), "flood message should fit");
  alert_build_list(&message);
  TEST_ASSERT(titles_match(titles, ARRAY_COUNT(titles)), "both alerts should be stored");
  wind = find_alert_by_identity("SFONPW", "CA_Z007", "JDIA");
  flood = find_alert_by_identity("SFOFFW", "CA_Z007", "JDIA");
  TEST_ASSERT(wind != NULL && flood != NULL, "both alert identities should exist");
  TEST_ASSERT_STR_EQ("WIND", wind->alert_tag, "wind alert type");
  TEST_ASSERT_STR_EQ("FLOOD", flood->alert_tag, "flood alert type");
  TEST_ASSERT(wind->alert_level != 'C' && flood->alert_level != 'C', "both alerts should be active");

  TEST_ASSERT(make_message(&message, "SFONPW", "NWS-CANCL",
    "070245z,WIND,CA_Z007", "JDIAB"), "cancellation message should fit");
  alert_build_list(&message);
  TEST_ASSERT(titles_match(titles, ARRAY_COUNT(titles)), "cancellation should retain both records");
  wind = find_alert_by_identity("SFONPW", "CA_Z007", "JDIA");
  flood = find_alert_by_identity("SFOFFW", "CA_Z007", "JDIA");
  TEST_ASSERT(wind != NULL && flood != NULL, "both alert identities should remain");
  TEST_ASSERT(wind->alert_level == 'C', "wind alert should be cancelled");
  TEST_ASSERT_STR_EQ("JDIAB", wind->seq, "wind cancellation should update the sequence");
  TEST_ASSERT(flood->alert_level != 'C', "flood alert should not be cancelled");
  TEST_ASSERT_STR_EQ("FLOOD", flood->alert_tag, "flood type should be unchanged");
  TEST_ASSERT_STR_EQ("NWS-WARN", flood->to, "flood address should be unchanged");
  TEST_ASSERT_STR_EQ("JDIAA", flood->seq, "flood sequence should be unchanged");
  TEST_ASSERT(flood->expiration == TEST_NOW + 105 * 60, "flood expiration should be unchanged");
  TEST_PASS("cancellation preserves other alert");
}

typedef struct
{
  const char *from, *to, *body, *seq;
  const char *titles[11];
} issue_case_t;

static const issue_case_t issue_cases[] = {
  {"LMKTOR", "NWS-WARN", "070245z,TORNADO,INC123,KYC027,KYC091", "n10AA",
    {"IN_C123", "KY_C027", "KY_C091"}},
  {"GSPSVR", "NWS_WARN", "070345z,SVR_STORM,NCC045,NCC071,NCC109", "v60AA",
    {"NC_C045", "NC_C071", "NC_C109"}},
  {"PAHSVR", "NWS_WARN", "070130z,SVR_STORM,INC129,KYC101,KYC225,KYC233", "G60AA",
    {"IN_C129", "KY_C101", "KY_C225", "KY_C233"}},
  {"OHXFFW", "NWS-WARN", "070245z,FLOOD,TNC003,TNC005,TNC007,TNC009,TNC011,TNC013,TNC015", "n10AA",
    {"TN_C003", "TN_C005", "TN_C007", "TN_C009", "TN_C011", "TN_C013", "TN_C015"}}
};

static int issue_fixture(size_t i)
{
  const issue_case_t *c = &issue_cases[i];
  Message message;
  alert_entry *entry;
  TEST_ASSERT(reset_harness(TEST_NOW - 3600), "reset should succeed");
  TEST_ASSERT(make_message(&message, c->from, c->to, c->body, c->seq), "message should fit");
  alert_build_list(&message);
  TEST_ASSERT(message.active == RECORD_CLOSED, "alert message should be closed");
  entry = find_alert(c->titles[0]);
  TEST_ASSERT(entry != NULL, "first area should be stored");
  TEST_ASSERT_STR_EQ(c->from, entry->from, "source should match");
  TEST_ASSERT_STR_EQ(c->seq, entry->seq, "sequence should match");
  return 0;
}

static int test_issue_fixtures(void)
{
  size_t i;
  for (i = 0; i < ARRAY_COUNT(issue_cases); i++)
    TEST_ASSERT(issue_fixture(i) == 0, "issue fixture should be valid");
  TEST_PASS("issue 436 fixtures");
}

static int test_active_levels(void)
{
  /* '\0' and 'X' are not alert levels. */
  static const char levels[] = {'?', 'R', 'Y', 'B', 'T', 'G', 'C', '\0', 'X'};
  static const int expected[] = {0, 1, 2, 3, 4, 5, 6, 7, 7};
  const issue_case_t *c = &issue_cases[0];
  alert_entry *entry;
  size_t i;

  TEST_ASSERT(issue_fixture(0) == 0, "fixture should be valid");
  entry = find_alert(c->titles[0]);
  TEST_ASSERT(entry != NULL, "alert should be stored");
  for (i = 0; i < ARRAY_COUNT(levels); i++)
  {
    entry->alert_level = levels[i];
    TEST_ASSERT(alert_active(entry, ALERT_ALL) == expected[i],
                "alert level should map to its index");
  }
  TEST_PASS("alert_active levels");
}

/* Return successful execution separately from the semantic result, so the
 * expected-failure checks cannot hide setup failures. */
static int issue_output(size_t i)
{
  size_t count = 0;
  TEST_ASSERT(issue_fixture(i) == 0, "issue fixture should be valid");
  while (issue_cases[i].titles[count] != NULL)
    count++;
  puts(titles_match(issue_cases[i].titles, count) ? "correct" : "incorrect");
  return 0;
}

static int test_issue_lmktor(void) { return issue_output(0); }
static int test_issue_gspsvr(void) { return issue_output(1); }
static int test_issue_pahsvr(void) { return issue_output(2); }
static int test_issue_many(void) { return issue_output(3); }

typedef struct
{
  const char *name;
  int (*func)(void);
} test_case_t;

int main(int argc, char **argv)
{
  test_case_t tests[] = {
    {"smoke", test_smoke},
    {"clock", test_clock},
    {"reset", test_reset},
    {"uncompressed", test_uncompressed_examples},
    {"solar", test_solar_example},
    {"compressed", test_compressed_examples},
    {"compressed_helper", test_compressed_expander},
    {"documented", test_documented_compressed},
    {"red_flag", test_red_flag},
    {"bom", test_bom_examples},
    {"bom_prefixes", test_bom_prefix_transitions},
    {"bom_short_suffixes", test_bom_short_suffixes},
    {"sky", test_sky_continuations},
    {"sky_multiple", test_sky_multiple_areas},
    {"update_cancel", test_update_cancel},
    {"cancel_one", test_cancel_one_of_two_alerts},
    {"active_levels", test_active_levels},
    {"issue_fixtures", test_issue_fixtures},
    {"issue_lmktor", test_issue_lmktor},
    {"issue_gspsvr", test_issue_gspsvr},
    {"issue_pahsvr", test_issue_pahsvr},
    {"issue_many", test_issue_many},
    {NULL, NULL}
  };
  int i;

  if (argc != 2)
  {
    fprintf(stderr, "Usage: %s <test name>\nAvailable tests:\n", argv[0]);
    for (i = 0; tests[i].name != NULL; i++)
      fprintf(stderr, "  %s\n", tests[i].name);
    return 1;
  }
  for (i = 0; tests[i].name != NULL; i++)
  {
    if (strcmp(argv[1], tests[i].name) == 0)
    {
      return tests[i].func();
    }
  }
  fprintf(stderr, "Unknown test: %s\n", argv[1]);
  return 1;
}
