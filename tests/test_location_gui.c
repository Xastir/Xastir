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
 * Tests for the map display bookmarks in location_gui.c.
 *
 * Bookmarks are kept in locations.sys.  To show them, jump_sort() writes a
 * sorted copy to locations_db.dat as fixed-size records, and sort_list()
 * reads it back.  If the two disagree on the record size, bookmarks go
 * missing from the dialog.
 *
 * The real location_gui.c is included below so that only its own calls to
 * the GUI and to get_user_base_dir() are replaced.  The code that writes the
 * records is the real db.c.
 */

#ifdef HAVE_CONFIG_H
  #include "config.h"
#endif  // HAVE_CONFIG_H

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <Xm/XmAll.h>

#include "xastir.h"
#include "main.h"
#include "globals.h"
#include "db_funcs.h"
#include "xa_config.h"
#include "util.h"
#include "mutex_utils.h"
#include "motif_utils.h"
#include "lang.h"
#include "snprintf.h"

#include "tests/test_framework.h"

#define MAX_ITEMS 20

static char test_dir[] = "/tmp/xastir_test_location_XXXXXX";

// Contents of the fake list widget, its selection and the name field.
static char items[MAX_ITEMS][2000];
static int item_count;
static int selected;
static const char *entered_name;

// Last position passed to map_pos().
static int map_pos_calls;
static long map_pos_zoom;

XmFontList fontlist1;
Widget appshell;
Pixel colors[256];

// These have visible prototypes, so STUB_IMPL() can't be used.
void map_pos_last_position(void)
{
  abort();
}

void pos_dialog(Widget w)
{
  (void)w;
  abort();
}

void resize_dialog(Widget form, Widget dialog)
{
  (void)form;
  (void)dialog;
  abort();
}

void init_critical_section(xastir_mutex *lock)
{
  (void)lock;
  abort();
}

void map_pos(long mid_y, long mid_x, long sz)
{
  (void)mid_y;
  (void)mid_x;
  map_pos_calls++;
  map_pos_zoom = sz;
}

// Put every file directly in the test directory.
static char *fake_get_user_base_dir(char *dir, char *dest, size_t dest_size)
{
  const char *base = strrchr(dir, '/');

  snprintf(dest, dest_size, "%s/%s", test_dir, base ? base + 1 : dir);
  return(dest);
}

static char *fake_text_get(Widget w)
{
  (void)w;
  return(XtNewString(entered_name));
}

static void fake_text_set(Widget w, char *value)
{
  (void)w;
  (void)value;
}

static void fake_list_delete_all(Widget w)
{
  (void)w;
  item_count = 0;
}

static void fake_list_delete_pos(Widget w, int pos)
{
  (void)w;
  memmove(items[pos - 1], items[pos], (item_count - pos) * sizeof(items[0]));
  item_count--;
}

static int fake_selected_position(Widget w)
{
  (void)w;
  return(selected);
}

// The fake list holds plain strings in place of XmStrings.
static char *fake_unparse(XmString string)
{
  return(XtNewString((char *)string));
}

static void fake_get_values(Widget w, ...)
{
  static XmString list[MAX_ITEMS];
  va_list ap;
  char *name;
  int i;

  (void)w;
  for (i = 0; i < item_count; i++)
  {
    list[i] = (XmString)items[i];
  }
  va_start(ap, w);
  while ((name = va_arg(ap, char *)) != NULL)
  {
    if (strcmp(name, XmNitemCount) == 0)
    {
      *va_arg(ap, int *) = item_count;
    }
    else if (strcmp(name, XmNitems) == 0)
    {
      *va_arg(ap, XmString **) = list;
    }
    else
    {
      fprintf(stderr, "Unexpected resource: %s\n", name);
      abort();
    }
  }
  va_end(ap);
}

// Reads records the way sort_list() in main.c does, which can't be linked
// here.  The record size is the one location_gui.c passes in.
static void fake_sort_list(char *filename, int size, Widget list, int *item)
{
  char ptr_filename[400];
  char fill[2000];
  long file_ptr;
  FILE *f_data;
  FILE *f_pointer;

  fake_list_delete_all(list);
  snprintf(ptr_filename, sizeof(ptr_filename), "%s-ptr", filename);
  f_pointer = fopen(ptr_filename, "r");
  f_data = fopen(filename, "r");
  if (f_pointer != NULL && f_data != NULL)
  {
    while (fread(&file_ptr, sizeof(file_ptr), 1, f_pointer) == 1)
    {
      (void)fseek(f_data, file_ptr, SEEK_SET);
      if (fread(fill, (size_t)size, 1, f_data) == 1 && item_count < MAX_ITEMS)
      {
        snprintf(items[item_count++], sizeof(items[0]), "%.*s", size, fill);
        (*item)++;
      }
    }
  }
  if (f_pointer != NULL)
  {
    (void)fclose(f_pointer);
  }
  if (f_data != NULL)
  {
    (void)fclose(f_data);
  }
}

#define get_user_base_dir fake_get_user_base_dir
#define sort_list fake_sort_list
#define xastir_selected_list_position fake_selected_position
#define xastir_xmstring_unparse fake_unparse
#define XmListDeleteAllItems fake_list_delete_all
#define XmListDeletePos fake_list_delete_pos
#define XmTextFieldGetString fake_text_get
#define XmTextFieldSetString fake_text_set
#define XtVaGetValues fake_get_values

#include "src/location_gui.c"

static void test_file(char *buf, size_t buf_size, const char *name)
{
  snprintf(buf, buf_size, "%s/%s", test_dir, name);
}

static void cleanup(void)
{
  static const char *names[] = { "locations.sys", "locations.sys-tmp",
                                 "locations_db.dat", "locations_db.dat-ptr"
                               };
  char path[MAX_VALUE];
  size_t i;

  for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
  {
    test_file(path, sizeof(path), names[i]);
    (void)unlink(path);
  }
  (void)rmdir(test_dir);
}

// Append a bookmark to locations.sys.
static int save_bookmark(const char *name, int zoom)
{
  char path[MAX_VALUE];
  FILE *f;

  test_file(path, sizeof(path), "locations.sys");
  f = fopen(path, "a");
  if (f == NULL)
  {
    return(0);
  }
  fprintf(f, "%s|40000000N 090000000W %d\n", name, zoom);
  return(fclose(f) == 0);
}

// Add a bookmark as the dialog's Add button does, which redisplays the list.
static void add_bookmark(const char *name)
{
  entered_name = name;
  location_add(NULL, NULL, NULL);
}

static void fill_name(char *name, int length)
{
  memset(name, 'x', length);
  name[length] = '\0';
}

static int test_all_bookmarks_listed(void)
{
  static const char *saved[] = { "Delta", "Alpha", "Echo", "Bravo", "Foxtrot" };
  static const char *sorted[] = { "Alpha", "Bravo", "Charlie", "Delta", "Echo", "Foxtrot" };
  int i;

  for (i = 0; i < 5; i++)
  {
    TEST_ASSERT(save_bookmark(saved[i], 512), "write locations.sys");
  }
  // The last record written belongs in the middle of the sorted list.
  add_bookmark("Charlie");

  for (i = 0; i < item_count && i < 6; i++)
  {
    TEST_ASSERT_STR_EQ(sorted[i], items[i], "bookmark in sorted position");
  }
  TEST_ASSERT(item_count == 6, "every bookmark is listed");
  TEST_PASS("bookmarks: every saved bookmark is listed in order");
}

static int test_single_bookmark_listed(void)
{
  char path[MAX_VALUE];
  FILE *f;

  // Start with an empty file, so that no missing file is reported.
  test_file(path, sizeof(path), "locations.sys");
  f = fopen(path, "w");
  TEST_ASSERT(f != NULL, "create locations.sys");
  (void)fclose(f);

  add_bookmark("Home");
  TEST_ASSERT(item_count == 1, "the only bookmark is listed");
  TEST_ASSERT_STR_EQ("Home", items[0], "the only bookmark is listed");
  TEST_PASS("bookmarks: a single bookmark is listed");
}

// Records must be zero past the longest possible name.  Other data there
// means the write ran past the end of the buffer holding the name.  After a
// shorter name, a record also holds the position from locations.sys, which
// is never read and isn't checked here.
static int test_records_zero_past_longest_name(void)
{
  char name[LOCATION_NAME_SIZE];
  char path[MAX_VALUE];
  char record[LOCATION_RECORD_SIZE];
  FILE *f;
  int records = 0;
  int bad_bytes = 0;
  int i;

  fill_name(name, LOCATION_NAME_SIZE - 1);
  TEST_ASSERT(save_bookmark("Short", 512), "write locations.sys");
  add_bookmark(name);

  test_file(path, sizeof(path), "locations_db.dat");
  f = fopen(path, "r");
  TEST_ASSERT(f != NULL, "open locations_db.dat");
  while (fread(record, sizeof(record), 1, f) == 1)
  {
    records++;
    for (i = LOCATION_NAME_SIZE - 1; i < LOCATION_RECORD_SIZE; i++)
    {
      bad_bytes += (record[i] != '\0');
    }
  }
  (void)fclose(f);
  TEST_ASSERT(records == 2, "one full record per bookmark");
  TEST_ASSERT(bad_bytes == 0, "record is zero past the longest name");
  TEST_PASS("bookmarks: records are zero past the longest name");
}

// Set up a hand-edited name that is too long, and select it in the list.
static int select_long_name(void)
{
  char name[LOCATION_NAME_SIZE + 31];

  fill_name(name, LOCATION_NAME_SIZE + 30);
  TEST_ASSERT(save_bookmark(name, 777), "write locations.sys");
  add_bookmark("Alpha");
  TEST_ASSERT(item_count == 2, "both bookmarks are listed");
  TEST_ASSERT(strlen(items[1]) == LOCATION_NAME_SIZE - 1, "long name is limited");
  selected = 2;
  return(0);
}

static int test_long_name_can_be_viewed(void)
{
  if (select_long_name() != 0)
  {
    return(1);
  }
  location_view(NULL, NULL, NULL);
  TEST_ASSERT(map_pos_calls == 1, "map moves to the bookmark");
  TEST_ASSERT(map_pos_zoom == 777, "map moves to the right bookmark");
  TEST_PASS("bookmarks: an overlong name can be selected and viewed");
}

static int test_long_name_can_be_deleted(void)
{
  if (select_long_name() != 0)
  {
    return(1);
  }
  location_delete(NULL, NULL, NULL);
  add_bookmark("Bravo");
  TEST_ASSERT(item_count == 2, "only the selected bookmark is deleted");
  TEST_ASSERT_STR_EQ("Alpha", items[0], "other bookmark is kept");
  TEST_ASSERT_STR_EQ("Bravo", items[1], "new bookmark is listed");
  TEST_PASS("bookmarks: an overlong name can be selected and deleted");
}

typedef struct
{
  const char *name;
  int (*func)(void);
} test_case_t;

int main(int argc, char *argv[])
{
  test_case_t tests[] =
  {
    {"all_bookmarks_listed", test_all_bookmarks_listed},
    {"single_bookmark_listed", test_single_bookmark_listed},
    {"records_zero_past_longest_name", test_records_zero_past_longest_name},
    {"long_name_can_be_viewed", test_long_name_can_be_viewed},
    {"long_name_can_be_deleted", test_long_name_can_be_deleted},
    {NULL, NULL}
  };
  int i;

  if (argc < 2)
  {
    fprintf(stderr, "Usage: %s <test name>\nAvailable tests:\n", argv[0]);
    for (i = 0; tests[i].name != NULL; i++)
    {
      fprintf(stderr, "  %s\n", tests[i].name);
    }
    return(1);
  }

  for (i = 0; tests[i].name != NULL; i++)
  {
    if (strcmp(argv[1], tests[i].name) == 0)
    {
      if (mkdtemp(test_dir) == NULL)
      {
        perror("mkdtemp");
        return(1);
      }
      atexit(cleanup);
      return(tests[i].func());
    }
  }

  fprintf(stderr, "Unknown test: %s\n", argv[1]);
  return(1);
}
