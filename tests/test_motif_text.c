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
 * Tests for the Latin-1/UTF-8 boundary in motif_text.c.  These call the
 * same names the rest of Xastir does, so they also cover the macros.
 */

#include <langinfo.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motif_text.h"
#include "tests/test_framework.h"

#define LATIN1 "caf\xe9 35\xb0"
#define UTF8   "caf\xc3\xa9 35\xc2\xb0"

// Exit code autotest reads as "skipped".
#define SKIP 77

#define NEED_UTF8() \
  do { if (!xastir_motif_text_enable_utf8()) { return SKIP; } } while (0)

int test_passthrough_when_disabled(void)
{
  char text[] = UTF8;
  const char *name = LATIN1;

  TEST_ASSERT(xastir_widget_name(name) == name, "name should be passed through");
  xastir_text_from_widget(text);
  TEST_ASSERT(strcmp(text, UTF8) == 0, "widget text should be untouched");
  TEST_PASS("motif_text: text is unchanged until UTF-8 is enabled");
}

int test_locale_stays_c_when_disabled(void)
{
  xastir_set_ctype_locale();
  TEST_ASSERT(strcmp(setlocale(LC_CTYPE, NULL), "C") == 0, "LC_CTYPE should be C");
  TEST_PASS("motif_text: LC_CTYPE stays C until UTF-8 is enabled");
}

int test_name_to_utf8(void)
{
  NEED_UTF8();
  TEST_ASSERT(strcmp(xastir_widget_name(LATIN1), UTF8) == 0, "name should be UTF-8");
  TEST_ASSERT(strcmp(xastir_widget_name("plain"), "plain") == 0, "ASCII should not change");
  TEST_PASS("motif_text: widget names become UTF-8");
}

int test_from_widget_to_latin1(void)
{
  char text[] = UTF8;

  NEED_UTF8();
  TEST_ASSERT(xastir_text_from_widget(text) == text, "should return its argument");
  TEST_ASSERT(strcmp(text, LATIN1) == 0, "text should be Latin-1");
  TEST_PASS("motif_text: widget text becomes Latin-1");
}

int test_string_round_trip(void)
{
  XmString string;
  char *text;

  NEED_UTF8();
  string = XmStringGenerate(LATIN1, XmFONTLIST_DEFAULT_TAG, XmCHARSET_TEXT, NULL);
  text = XmStringUnparse(string, NULL, XmCHARSET_TEXT, XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
  TEST_ASSERT(text != NULL && strcmp(text, LATIN1) == 0, "round trip should keep the text");
  XtFree(text);
  XmStringFree(string);
  TEST_PASS("motif_text: XmString round trip keeps Latin-1 bytes");
}

int test_locale_is_utf8_when_enabled(void)
{
  NEED_UTF8();
  xastir_set_ctype_locale();
  TEST_ASSERT(strcmp(nl_langinfo(CODESET), "UTF-8") == 0, "LC_CTYPE should be UTF-8");
  TEST_ASSERT(strcmp(setlocale(LC_NUMERIC, NULL), "C") == 0, "LC_NUMERIC should be C");
  TEST_PASS("motif_text: LC_CTYPE stays UTF-8 once enabled");
}

int test_null_text(void)
{
  NEED_UTF8();
  TEST_ASSERT(xastir_widget_name(NULL) == NULL, "NULL name should stay NULL");
  TEST_ASSERT(xastir_text_from_widget(NULL) == NULL, "NULL text should stay NULL");
  TEST_PASS("motif_text: NULL text is accepted");
}

int test_font_spec_valid(void)
{
  char family[32];
  int size = 0;

  TEST_ASSERT(xastir_parse_xft_font_spec("DejaVu Sans:size=9", family, sizeof(family), &size),
              "spec should be accepted");
  TEST_ASSERT(strcmp(family, "DejaVu Sans") == 0 && size == 9, "wrong family or size");
  TEST_PASS("motif_text: Family:size=N is accepted");
}

int test_font_spec_rejected(void)
{
  static const char *bad[] =
  {
    NULL, "", "fixed", "sans", ":size=9", "sans:size=", "sans:size=x",
    "sans:size=0", "sans:size=-4", "sans:size=9999", "sans:size=9:bold",
    "a family name too long for it:size=9",
    "-adobe-helvetica-medium-r-normal--12-*-*-*-*-*-iso8859-1"
  };
  char family[16];
  int size;
  size_t i;

  for (i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
  {
    TEST_ASSERT(!xastir_parse_xft_font_spec(bad[i], family, sizeof(family), &size),
                "spec should be rejected");
  }
  TEST_PASS("motif_text: other font names are rejected");
}

int test_field_width_core_font(void)
{
  TEST_ASSERT(xastir_field_width(25, (25*7)+2) == 177, "width should not change");
  TEST_ASSERT(!xastir_motif_text_is_utf8(), "UTF-8 should be off");
  TEST_PASS("motif_text: field widths are unchanged with a core font");
}

/* Test runner */
typedef struct
{
  const char *name;
  int (*func)(void);
} test_case_t;

int main(int argc, char *argv[])
{
  test_case_t tests[] =
  {
    {"passthrough_when_disabled", test_passthrough_when_disabled},
    {"locale_stays_c_when_disabled", test_locale_stays_c_when_disabled},
    {"name_to_utf8", test_name_to_utf8},
    {"from_widget_to_latin1", test_from_widget_to_latin1},
    {"string_round_trip", test_string_round_trip},
    {"locale_is_utf8_when_enabled", test_locale_is_utf8_when_enabled},
    {"null_text", test_null_text},
    {"font_spec_valid", test_font_spec_valid},
    {"font_spec_rejected", test_font_spec_rejected},
    {"field_width_core_font", test_field_width_core_font},
    {NULL, NULL}
  };

  if (argc < 2)
  {
    fprintf(stderr, "Usage: %s <test name>\n", argv[0]);
    fprintf(stderr, "Available tests: \n");
    for (int i = 0; tests[i].name != NULL; i++)
    {
      fprintf(stderr, "  %s\n", tests[i].name);
    }
    return 1;
  }

  const char *test_name = argv[1];

  for (int i = 0; tests[i].name != NULL; i++)
  {
    if (strcmp(test_name, tests[i].name) == 0)
    {
      return tests[i].func();
    }
  }

  fprintf(stderr, "Unknown test: %s\n", test_name);
  return 1;
}
