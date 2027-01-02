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
 * Test program for object_utils.c functions
 *
 */


#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

#include "tests/test_framework.h"

#include "util.h"
#include "globals.h"
#include "path_utils.h"

extern long scale_x, scale_y;
extern long center_longitude, center_latitude;
extern long NW_corner_longitude, NW_corner_latitude;
extern long SE_corner_longitude, SE_corner_latitude;
extern long screen_height, screen_width;

int test_convert_lat_l2s_basic(void)
{
  long lat;
  char lat_str[20];
  // Compute Xastir coordinates for 35d01.631'N
  // Xastir coordinates are in hundredths of seconds, with 0 being 90d N
  lat = 90*60*60*100-(35*60+1.631)*60*100;
  convert_lat_l2s(lat,lat_str, sizeof(lat_str),CONVERT_HP_NOSP);
  TEST_ASSERT_STR_EQ("3501.631N",lat_str,"xastir y value correctly converted to string");
  TEST_PASS("convert_lat_l2s: correct");
}
int test_convert_lon_l2s_basic(void)
{
  long lon;
  char lon_str[20];
  // Compute Xastir coordinates for 106d12.385'W
  // Xastir coordinates are in hundredths of seconds, with 0 being 90d N
  lon = 180*60*60*100-(106*60+12.385)*60*100;
  convert_lon_l2s(lon,lon_str, sizeof(lon_str),CONVERT_HP_NOSP);
  TEST_ASSERT_STR_EQ("10612.385W",lon_str,"xastir x value correctly converted to string");
  TEST_PASS("convert_lon_l2s: correct");
}
int test_convert_lat_l2s_basic_s(void)
{
  long lat;
  char lat_str[20];
  // Compute Xastir coordinates for 35d01.631'S
  // Xastir coordinates are in hundredths of seconds, with 0 being 90d N
  lat = 90*60*60*100+(35*60+1.631)*60*100;
  convert_lat_l2s(lat,lat_str, sizeof(lat_str),CONVERT_HP_NOSP);
  TEST_ASSERT_STR_EQ("3501.631S",lat_str,"xastir y value correctly converted to string");
  TEST_PASS("convert_lat_l2s: correct");
}
int test_convert_lon_l2s_basic_e(void)
{
  long lon;
  char lon_str[20];
  // Compute Xastir coordinates for 106d12.385'E
  // Xastir coordinates are in hundredths of seconds, with 0 being 90d N
  lon = 180*60*60*100+(106*60+12.385)*60*100;
  convert_lon_l2s(lon,lon_str, sizeof(lon_str),CONVERT_HP_NOSP);
  TEST_ASSERT_STR_EQ("10612.385E",lon_str,"xastir x value correctly converted to string");
  TEST_PASS("convert_lon_l2s: correct");
}
int test_convert_lat_l2s_lp(void)
{
  long lat;
  char lat_str[20];
  // Compute Xastir coordinates for 35d01.631'N
  // Xastir coordinates are in hundredths of seconds, with 0 being 90d N
  lat = 90*60*60*100-(35*60+1.631)*60*100;
  convert_lat_l2s(lat,lat_str, sizeof(lat_str),CONVERT_LP_NOSP);
  TEST_ASSERT_STR_EQ("3501.63N",lat_str,"xastir y value correctly converted to string");
  TEST_PASS("convert_lat_l2s: correct");
}
int test_convert_lon_l2s_lp(void)
{
  long lon;
  char lon_str[20];
  // Compute Xastir coordinates for 106d12.384'W
  // Xastir coordinates are in hundredths of seconds, with 0 being 90d N
  // we're using ".384" here because ".385" would get rounded up, not truncated.
  lon = 180*60*60*100-(106*60+12.384)*60*100;
  convert_lon_l2s(lon,lon_str, sizeof(lon_str),CONVERT_LP_NOSP);
  TEST_ASSERT_STR_EQ("10612.38W",lon_str,"xastir x value correctly converted to string");
  TEST_PASS("convert_lon_l2s: correct");
}

int test_convert_l2s_formats(void)
{
  // Normal position at 5 degrees 22 minutes 30 seconds, and 0.02 seconds
  // short of 50 degrees, in Xastir units.
  const long normal = 5 * 360000L + 22 * 6000L + 30 * 100L;
  const long boundary = 50 * 360000L - 2;
  const struct
  {
    int type;
    const char *lat_normal;
    const char *lon_normal;
    const char *lat_boundary;
    const char *lon_boundary;
  } cases[] = {
    {CONVERT_LP_NOSP, "0522.50N", "00522.50W", "5000.00N", "05000.00W"},
    {CONVERT_LP_NORMAL, "05 22.50N", "005 22.50W", "50 00.00N", "050 00.00W"},
    {CONVERT_HP_NOSP, "0522.500N", "00522.500W", "4959.999N", "04959.999W"},
    {CONVERT_HP_NORMAL, "05 22.500N", "005 22.500W", "49 59.999N", "049 59.999W"},
    {CONVERT_HP_NORMAL_FORMATED, "05\xb0" "22.500N", "005\xb0" "22.500W",
     "49\xb0" "59.999N", "049\xb0" "59.999W"},
    {CONVERT_VHP_NOSP, "0522.5000N", "00522.5000W", "4959.9994N", "04959.9994W"},
    {CONVERT_UP_TRK, "N05 22.5000", "W005 22.5000", "N49 59.9994", "W049 59.9994"},
    {CONVERT_DEC_DEG, "05.37500N", "005.37500W", "49.99999N", "049.99999W"},
    {CONVERT_DMS_NORMAL, "05 22 30.0N", "005 22 30.0W", "49 59 59.9N", "049 59 59.9W"},
    {CONVERT_DMS_NORMAL_FORMATED, "05\xb0" "22'30.0N", "005\xb0" "22'30.0W",
     "49\xb0" "59'59.9N", "049\xb0" "59'59.9W"}
  };
  char str[20];

  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
  {
    convert_lat_l2s(32400000L - normal, str, sizeof(str), cases[i].type);
    TEST_ASSERT_STR_EQ(cases[i].lat_normal, str, "normal latitude");
    convert_lon_l2s(64800000L - normal, str, sizeof(str), cases[i].type);
    TEST_ASSERT_STR_EQ(cases[i].lon_normal, str, "normal longitude");
    convert_lat_l2s(32400000L - boundary, str, sizeof(str), cases[i].type);
    TEST_ASSERT_STR_EQ(cases[i].lat_boundary, str, "latitude near a degree boundary");
    convert_lon_l2s(64800000L - boundary, str, sizeof(str), cases[i].type);
    TEST_ASSERT_STR_EQ(cases[i].lon_boundary, str, "longitude near a degree boundary");
  }

  convert_lat_l2s(32400000L + boundary, str, sizeof(str), CONVERT_LP_NOSP);
  TEST_ASSERT_STR_EQ("5000.00S", str, "carry for southern latitude");
  convert_lon_l2s(64800000L + boundary, str, sizeof(str), CONVERT_LP_NOSP);
  TEST_ASSERT_STR_EQ("05000.00E", str, "carry for eastern longitude");
  convert_lat_l2s(32400000L + boundary, str, sizeof(str), CONVERT_LP_NORMAL);
  TEST_ASSERT_STR_EQ("50 00.00S", str, "carry for southern latitude with spacing");
  convert_lon_l2s(64800000L + boundary, str, sizeof(str), CONVERT_LP_NORMAL);
  TEST_ASSERT_STR_EQ("050 00.00E", str, "carry for eastern longitude with spacing");

  TEST_PASS("convert_lat/lon_l2s: format and carry correct");
}

int test_convert_lat_s2l_basic(void)
{
  long lat;
  long lat_expect;
  // Compute Xastir coordinates for 35d01.631'N
  // Xastir coordinates are in hundredths of seconds, with 0 being 90d N
  lat_expect = 90*60*60*100-(35*60+1.631)*60*100;
  lat = convert_lat_s2l("3501.631N");
  TEST_ASSERT(lat==lat_expect,"xastir y value correctly converted from string");
  TEST_PASS("convert_lat_s2l: correct");
}
int test_convert_lon_s2l_basic(void)
{
  long lon;
  long lon_expect;
  // Compute Xastir coordinates for 106d12.385'W
  // Xastir coordinates are in hundredths of seconds, with 0 being 90d N
  lon_expect = 180*60*60*100-(106*60+12.385)*60*100;
  lon = convert_lon_s2l("10612.385W");
  TEST_ASSERT(lon==lon_expect,"xastir x value correctly converted from string");
  TEST_PASS("convert_lon_s2l: correct");
}
int test_convert_lat_s2l_basic_s(void)
{
  long lat;
  long lat_expect;
  // Compute Xastir coordinates for 35d01.631'S
  // Xastir coordinates are in hundredths of seconds, with 0 being 90d N
  lat_expect = 90*60*60*100+(35*60+1.631)*60*100;
  lat = convert_lat_s2l("3501.631S");
  TEST_ASSERT(lat==lat_expect,"xastir y value correctly converted from string");
  TEST_PASS("convert_lat_s2l: correct");
}
int test_convert_lon_s2l_basic_e(void)
{
  long lon;
  long lon_expect;
  // Compute Xastir coordinates for 106d12.385'E
  // Xastir coordinates are in hundredths of seconds, with 0 being 90d N
  lon_expect = 180*60*60*100+(106*60+12.385)*60*100;
  lon = convert_lon_s2l("10612.385E");
  TEST_ASSERT(lon==lon_expect,"xastir x value correctly converted from string");
  TEST_PASS("convert_lon_s2l: correct");
}

// Check that s2l->l2s gives back what we started with.
int test_s2l_l2s_consistency(void)
{
  long lon;
  long lat;
  char lon_s[10+1];
  char lat_s[9+1];
  lon=convert_lon_s2l("10612.385W");
  lat=convert_lat_s2l("3501.631N");
  convert_lon_l2s(lon,lon_s,sizeof(lon_s),CONVERT_HP_NOSP);
  convert_lat_l2s(lat,lat_s,sizeof(lat_s),CONVERT_HP_NOSP);

  TEST_ASSERT_STR_EQ("3501.631N",lat_s,"Round-trip latitude consistent");
  TEST_ASSERT_STR_EQ("10612.385W",lon_s,"Round-trip longitude consistent");
  TEST_PASS("convert_lon_s2l and back: correct");
}
// Check that l2s->s2l gives back what we started with.
int test_l2s_s2l_consistency(void)
{
  long lon;
  long lat;
  long lon_return;
  long lat_return;
  char lon_s[10+1];
  char lat_s[9+1];
  lon = 180*60*60*100-(106*60+12.385)*60*100;
  lat = 90*60*60*100-(35*60+1.631)*60*100;
  convert_lon_l2s(lon,lon_s,sizeof(lon_s),CONVERT_HP_NOSP);
  convert_lat_l2s(lat,lat_s,sizeof(lat_s),CONVERT_HP_NOSP);
  lat_return = convert_lat_s2l(lat_s);
  lon_return = convert_lon_s2l(lon_s);
  TEST_ASSERT(lat==lat_return,"Round-trip latitude consistent");
  TEST_ASSERT(lon==lon_return,"Round-trip longitude consistent");
  TEST_PASS("convert_lon_s2l and back: correct");
}

// test screen/xastir/other converters
int test_convert_screen_to_xastir_coordinates(void)
{
  // presume screen to be 1900x712 pixels
  // NW corner 3515.704N 10706.340W
  // SW corner 3454.727N 10548.923W
  // the "long" coords are in centi-seconds (1/100 second)
  // scale_x and scale_y are centi-seconds per pixel
  long lon_xa, lat_xa;

  screen_width=1900;
  screen_height=712;
  NW_corner_longitude = convert_lon_s2l("10706.340W");
  NW_corner_latitude  = convert_lat_s2l("3515.704N");
  SE_corner_longitude = convert_lon_s2l("10548.923W");
  SE_corner_latitude  = convert_lat_s2l("3454.727N");
  // Remember that Xastir coords are 0,0 at 90N 180W and increase as we
  // go east and south.
  scale_x = (SE_corner_longitude - NW_corner_longitude)/screen_width;
  scale_y = (SE_corner_latitude - NW_corner_latitude)/screen_height;
  center_latitude = (NW_corner_latitude + SE_corner_latitude)/2;
  center_longitude = (NW_corner_longitude + SE_corner_longitude)/2;

  // Now, Xastir itself actually makes the center lat/lon the primary
  // variable, and recomputes NW and SW based on that and the scale.  Let's
  // do that ourselves now.  Otherwise we get rounding problems later.

  NW_corner_longitude = center_longitude - (screen_width*scale_x)/2;
  NW_corner_latitude  = center_latitude  - (screen_height*scale_y)/2;
  SE_corner_longitude = center_longitude + (screen_width*scale_x)/2;
  SE_corner_latitude  = center_latitude  + (screen_height*scale_y)/2;

  convert_screen_to_xastir_coordinates(screen_width/2, screen_height/2,
                                       &lat_xa, &lon_xa);
  TEST_ASSERT(lon_xa == center_longitude, "Center pixel mapped correctly to center longitude");
  TEST_ASSERT(lat_xa == center_latitude, "Center pixel mapped correctly to center latitude");

  // Now the NW corner
  convert_screen_to_xastir_coordinates(0,0,
                                       &lat_xa, &lon_xa);

  TEST_ASSERT(lon_xa == NW_corner_longitude, "Top left pixel mapped correctly to NW corner longitude");
  TEST_ASSERT(lat_xa == NW_corner_latitude, "top left pixel mapped correctly to NW corner latitude");

  // now the SE corner
  convert_screen_to_xastir_coordinates(screen_width, screen_height,
                                       &lat_xa, &lon_xa);
  TEST_ASSERT(lon_xa == SE_corner_longitude, "Bottom right pixel mapped correctly to SE corner longitude");
  TEST_ASSERT(lat_xa == SE_corner_latitude, "Bottom right pixel mapped correctly to SE corner latitude");

  TEST_PASS("convert_screen_to_xastir_coordinates: works as expected");
}

// Note that this is *identical* to the previous function except it
// calls convert_xastir_to_screen_coordinates instead of having hard-coded
// junk in it.
int test_convert_xastir_to_screen_coordinates(void)
{
  // presume screen to be 1900x712 pixels
  // NW corner 3515.704N 10706.340W
  // SW corner 3454.727N 10548.923W
  // the "long" coords are in centi-seconds (1/100 second)
  // scale_x and scale_y are centi-seconds per pixel
  long screen_x, screen_y;

  screen_width=1900;
  screen_height=712;
  NW_corner_longitude = convert_lon_s2l("10706.340W");
  NW_corner_latitude  = convert_lat_s2l("3515.704N");
  SE_corner_longitude = convert_lon_s2l("10548.923W");
  SE_corner_latitude  = convert_lat_s2l("3454.727N");
  // Remember that Xastir coords are 0,0 at 90N 180W and increase as we
  // go east and south.
  scale_x = (SE_corner_longitude - NW_corner_longitude)/screen_width;
  scale_y = (SE_corner_latitude - NW_corner_latitude)/screen_height;
  center_latitude = (NW_corner_latitude + SE_corner_latitude)/2;
  center_longitude = (NW_corner_longitude + SE_corner_longitude)/2;

  // Now, Xastir itself actually makes the center lat/lon the primary
  // variable, and recomputes NW and SW based on that and the scale.  Let's
  // do that ourselves now.  Otherwise we get rounding problems later.

  NW_corner_longitude = center_longitude - (screen_width*scale_x)/2;
  NW_corner_latitude  = center_latitude  - (screen_height*scale_y)/2;
  SE_corner_longitude = center_longitude + (screen_width*scale_x)/2;
  SE_corner_latitude  = center_latitude  + (screen_height*scale_y)/2;

  // Now try to convert this back to screen coords using the
  // utility function
  convert_xastir_to_screen_coordinates(center_longitude, center_latitude, &screen_x, &screen_y);

  // We expect these screen coords to be screen_width/2, screen_height/2
  TEST_ASSERT(screen_x == screen_width/2, "center lon maps onto center pixel");
  TEST_ASSERT(screen_y == screen_height/2, "center lat maps onto center pixel.");

  // Now what about NW and SE corners?

  convert_xastir_to_screen_coordinates(NW_corner_longitude, NW_corner_latitude, &screen_x, &screen_y);
  // We expect these screen coords to be 0,0
  TEST_ASSERT(screen_x == 0, "NW corner lon maps onto top left pixel");
  TEST_ASSERT(screen_y == 0, "NW corner lat maps onto top left pixel.");

  // now the SE corner

  convert_xastir_to_screen_coordinates(SE_corner_longitude, SE_corner_latitude, &screen_x, &screen_y);

  // We expect these screen coords to be screen_width, screen_height
  TEST_ASSERT(screen_x == screen_width, "SE corner lon maps onto bot right pixel");
  TEST_ASSERT(screen_y == screen_height, "SE corner lat maps onto bot right pixel.");

  TEST_PASS("convert_xastir_to_screen_coordinates: works as expected");
}

int test_short_filename_for_status_notrunc(void)
{
  char filename[MAX_FILENAME]="this_is_short.shp";
  char short_filename[MAX_FILENAME];

  short_filename_for_status(filename, short_filename, sizeof(short_filename));

  TEST_ASSERT_STR_EQ("this_is_short.shp", short_filename, "Name not truncated if already short enough");
  TEST_PASS("short_filename_for_status");
}
int test_short_filename_for_status_trunc(void)
{
  char filename[MAX_FILENAME]="/a/long/path/with/lots/of/components/basename.shp";
  char short_filename[MAX_FILENAME];

  short_filename_for_status(filename, short_filename, sizeof(short_filename));

  TEST_ASSERT_STR_EQ("..ots/of/components/basename.shp", short_filename, "Name truncated if long");
  TEST_PASS("short_filename_for_status");
}

int test_copy_token_plain(void)
{
  char dest[16];
  int len;

  len = copy_token(dest, sizeof(dest), "png");

  TEST_ASSERT_STR_EQ("png", dest, "Plain token copied unchanged");
  TEST_ASSERT(len == 3, "Return value is the token length");
  TEST_PASS("copy_token");
}

int test_copy_token_leading_space(void)
{
  char dest[16];

  copy_token(dest, sizeof(dest), "    png");

  TEST_ASSERT_STR_EQ("png", dest, "Leading whitespace is skipped");
  TEST_PASS("copy_token");
}

int test_copy_token_stops_at_space(void)
{
  char dest[16];
  int len;

  len = copy_token(dest, sizeof(dest), "  png   and more");

  TEST_ASSERT_STR_EQ("png", dest, "Copy stops at the first trailing whitespace");
  TEST_ASSERT(len == 3, "Return value covers only the first token");
  TEST_PASS("copy_token");
}

int test_copy_token_exact_fit(void)
{
  char dest[4];
  int len;

  len = copy_token(dest, sizeof(dest), "png");

  TEST_ASSERT_STR_EQ("png", dest, "Token that exactly fills the buffer is not truncated");
  TEST_ASSERT(len < (int)sizeof(dest), "Exact fit is not reported as truncation");
  TEST_PASS("copy_token");
}

int test_copy_token_truncates(void)
{
  char dest[4];
  char canary[8];
  int len;

  memset(canary, 'x', sizeof(canary));

  len = copy_token(dest, sizeof(dest), "abcdefghij");

  TEST_ASSERT_STR_EQ("abc", dest, "Oversized token is truncated to fit the buffer");
  TEST_ASSERT(len == 10, "Return value is the full length the token would have needed");
  TEST_ASSERT(len >= (int)sizeof(dest), "Truncation is detectable from the return value");
  TEST_ASSERT(canary[0] == 'x', "Neighbouring storage is untouched");
  TEST_PASS("copy_token");
}

int test_copy_token_empty(void)
{
  char dest[16];
  int len;

  len = copy_token(dest, sizeof(dest), "");

  TEST_ASSERT_STR_EQ("", dest, "Empty input yields an empty string");
  TEST_ASSERT(len == 0, "Empty input reports no token");
  TEST_PASS("copy_token");
}

int test_copy_token_whitespace_only(void)
{
  char dest[16];
  int len;

  len = copy_token(dest, sizeof(dest), "     ");

  TEST_ASSERT_STR_EQ("", dest, "Whitespace-only input yields an empty string");
  TEST_ASSERT(len == 0, "Whitespace-only input reports no token");
  TEST_PASS("copy_token");
}

int test_copy_token_null_source(void)
{
  char dest[16];
  int len;

  len = copy_token(dest, sizeof(dest), NULL);

  TEST_ASSERT_STR_EQ("", dest, "NULL source yields an empty string");
  TEST_ASSERT(len == 0, "NULL source reports no token");
  TEST_ASSERT(copy_token(NULL, sizeof(dest), "png") == 0, "NULL destination is rejected");
  TEST_ASSERT(copy_token(dest, 0, "png") == 0, "Zero destination size is rejected");
  TEST_PASS("copy_token");
}

int test_alert_xbm_names(void)
{
  char name[MAX_FILENAME];
  const struct
  {
    const char *alert;
    const char *normalized;
    const char *alias;
  } cases[] = {
    {"WINTER_STORM", "winter_storm", "winter_storm"},
    {"Storm Warning", "storm_warning", "wind"},
    {"TORNADO", "tornado", "torndo"},
    {"SVR_STORM", "svr_storm", "wind"},
    {"SVR_WX", "svr_wx", "wind"},
    {"SEVERE_WX", "severe_wx", "wind"},
    {"Tornado Warning", "tornado_warning", "torndo"},
    {"Severe Thunderstorm Warning", "severe_thunderstorm_warning", "wind"},
    {"Severe Weather Statement", "severe_weather_statement", "wind"},
    {"  High-Wind Warning  ", "high_wind_warning", "wind"},
    {"Winter Weather Advisory", "winter_weather_advisory", "winter_weather"},
    {"Red Flag Warning", "red_flag_warning", "red_flag"},
    {"Snow Squall Warning", "snow_squall_warning", "snow"},
    {"Flash Flood Watch", "flash_flood_watch", "flood"},
    {"../Red Flag", "red_flag", "red_flag"},
    {"Air Quality Alert", "air_quality_alert", NULL},
    {"Hurricane Warning", "hurricane_warning", "wind"},
    {"Hurricane Watch", "hurricane_watch", "wind"},
    {"Typhoon Warning", "typhoon_warning", "wind"},
    {"Typhoon Watch", "typhoon_watch", "wind"},
    {"Tropical Cyclone Local Statement", "tropical_cyclone_local_statement", "wind"},
    {"Gale Warning", "gale_warning", "wind"},
    {"Gale Watch", "gale_watch", "wind"},
    {"Fire Weather Watch", "fire_weather_watch", "red_flag"},
    {"Extreme Fire Danger", "extreme_fire_danger", "red_flag"},
    {"Fire Warning", "fire_warning", NULL},
    {"Ice Storm Warning", "ice_storm_warning", "winter_storm"},
    {"Storm Surge Warning", "storm_surge_warning", "flood"},
    {"Storm Surge Watch", "storm_surge_watch", "flood"}
  };

  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
  {
    normalize_alert_xbm_name(cases[i].alert, name, sizeof(name));
    TEST_ASSERT_STR_EQ(cases[i].normalized, name, "Alert name is normalized");
    TEST_ASSERT((cases[i].alias == NULL) ==
                (alert_xbm_alias(cases[i].alert) == NULL),
                "Alert alias presence is correct");
    if (cases[i].alias != NULL)
    {
      TEST_ASSERT_STR_EQ(cases[i].alias, alert_xbm_alias(cases[i].alert),
                         "Alert maps to a known XBM");
    }
  }

  normalize_alert_xbm_name("Flood", name, 5);
  TEST_ASSERT_STR_EQ("floo", name, "Alert name respects output size");
  TEST_PASS("alert XBM name normalization and aliases");
}

/* calc_distance_course() tests.  Positions are given in decimal
 * degrees (north and east positive) and converted to Xastir
 * coordinates, hundredths of seconds from 90N and 180W. */
static long course_lat(double lat)
{
  return lround((90.0 - lat) * 360000.0);
}

static long course_lon(double lon)
{
  return lround((180.0 + lon) * 360000.0);
}

static double course_between(double lat1, double lon1, double lat2, double lon2, char *course, int course_len)
{
  calc_distance_course(course_lat(lat1), course_lon(lon1),
                       course_lat(lat2), course_lon(lon2),
                       course, course_len);
  return atof(course);
}

/* Difference between two courses in degrees, taking 0/360 wrap into account */
static double course_diff(double a, double b)
{
  double d = fabs(a - b);
  return (d > 180.0) ? 360.0 - d : d;
}

int test_calc_distance_course_nsew(void)
{
  char course[20];

  TEST_ASSERT(course_diff(course_between(48.1, 11.5, 48.11, 11.5, course, sizeof(course)), 0.0) <= 0.1,
              "Course to a station due north is 0");
  TEST_ASSERT(course_diff(course_between(48.1, 11.5, 48.1, 11.51, course, sizeof(course)), 90.0) <= 0.1,
              "Course to a station due east is 90");
  TEST_ASSERT(course_diff(course_between(48.1, 11.5, 48.09, 11.5, course, sizeof(course)), 180.0) <= 0.1,
              "Course to a station due south is 180");
  TEST_ASSERT(course_diff(course_between(48.1, 11.5, 48.1, 11.49, course, sizeof(course)), 270.0) <= 0.1,
              "Course to a station due west is 270");
  TEST_PASS("calc_distance_course: N/E/S/W");
}

int test_calc_distance_course_same_point(void)
{
  char course[20];
  double dist;

  dist = calc_distance_course(course_lat(48.1), course_lon(11.5),
                              course_lat(48.1), course_lon(11.5),
                              course, sizeof(course));
  if (dist == 0.0)
  {
    fprintf(stderr,"PASS: Distance is zero\n");
  }
  else
  {
    fprintf(stderr,"FAIL:  Distance is %lg\n",dist);
  }
  TEST_ASSERT(dist == 0.0, "Distance to the same position is 0");
  TEST_ASSERT_STR_EQ("0.0", course, "Course to the same position is 0.0");
  TEST_PASS("calc_distance_course: same point");
}

int test_calc_distance_course_dateline(void)
{
  char course[20];

  TEST_ASSERT(course_diff(course_between(-17.0, 179.9, -17.0, -179.9, course, sizeof(course)), 90.0) <= 0.1,
              "Course east across the dateline is 90");
  TEST_ASSERT(course_diff(course_between(-17.0, -179.9, -17.0, 179.9, course, sizeof(course)), 270.0) <= 0.1,
              "Course west across the dateline is 270");
  TEST_PASS("calc_distance_course: dateline");
}

int test_calc_distance_course_no_nan(void)
{
  char course[20];
  double lat, lon, d;

  /* Stations sharing a longitude, or a position, are common with
   * APRS position resolution.  None of these may give a "nan" course. */
  for (lat = -60.0; lat <= 60.0; lat += 1.7)
  {
    for (lon = -179.0; lon <= 179.0; lon += 13.3)
    {
      for (d = 0.001; d <= 0.05; d += 0.007)
      {
        course_between(lat, lon, lat + d, lon, course, sizeof(course));
        TEST_ASSERT(strstr(course, "nan") == NULL, "Course due north is not nan");
        TEST_ASSERT(course_diff(atof(course), 0.0) <= 0.1, "Course due north is 0");
        course_between(lat, lon, lat - d, lon, course, sizeof(course));
        TEST_ASSERT(strstr(course, "nan") == NULL, "Course due south is not nan");
        TEST_ASSERT(course_diff(atof(course), 180.0) <= 0.1, "Course due south is 180");
      }
      course_between(lat, lon, lat, lon, course, sizeof(course));
      TEST_ASSERT(strstr(course, "nan") == NULL, "Course to the same position is not nan");
    }
  }
  TEST_PASS("calc_distance_course: no nan");
}

/* reverse_path() works in place; get_path_data() gives it a 200-byte
 * buffer, so the tests do too. */
static int reverse_path_case(const char *path, const char *expect)
{
  char buf[200];

  snprintf(buf, sizeof(buf), "%s", path);
  reverse_path(buf, sizeof(buf));
  if (strcmp(buf, expect) != 0)
  {
    fprintf(stderr, "FAIL: reverse_path(\"%s\")\n  Expected: '%s'\n  Got: '%s'\n",
            path, expect, buf);
    return 1;
  }
  return 0;
}

int test_reverse_path_digipeaters(void)
{
  if (reverse_path_case("APRS,WIDE1-1,WIDE2-1", "WIDE2-2,WIDE1-1")) return 1;
  if (reverse_path_case("APRS,N7ABC*,WIDE2*", "WIDE2-2,N7ABC")) return 1;
  if (reverse_path_case("APRS,N7ABC-3*,K7XYZ*,WIDE2-1", "WIDE2-2,K7XYZ,N7ABC-3")) return 1;
  if (reverse_path_case("apz,wide1-1,n7abc*", "n7abc,WIDE1-1")) return 1;
  TEST_PASS("reverse_path: digipeaters reversed");
}

int test_reverse_path_wide_trace(void)
{
  if (reverse_path_case("APRS,WIDE3", "WIDE3-3")) return 1;
  if (reverse_path_case("APRS,TRACE3*", "WIDE3-3")) return 1;
  if (reverse_path_case("APRS,TRACE", "WIDE")) return 1;
  TEST_PASS("reverse_path: WIDEn and TRACEn restored");
}

int test_reverse_path_skips(void)
{
  if (reverse_path_case("APRS,RELAY,WIDE", "WIDE")) return 1;
  if (reverse_path_case("APRS,TCPIP*,N7ABC", "N7ABC")) return 1;
  if (reverse_path_case("APRS,N7ABC*,qAR,K7XYZ", "N7ABC")) return 1;
  if (reverse_path_case("APRS,N7ABC*,WIDE2*,qAO,K7XYZ", "WIDE2-2,N7ABC")) return 1;
  TEST_PASS("reverse_path: RELAY, TCPIP and Q-construct dropped");
}

/* An empty reverse path: heard direct, through APRS-IS, or every
 * entry dropped.  This used to write reverse_path[-1]. */
int test_reverse_path_empty_result(void)
{
  if (reverse_path_case("APRS", "")) return 1;
  if (reverse_path_case("APRS,TCPIP*,qAC,T2TEST", "")) return 1;
  if (reverse_path_case("APRS,qAR,K7XYZ", "")) return 1;
  if (reverse_path_case("APRS,RELAY", "")) return 1;
  TEST_PASS("reverse_path: empty result");
}

/* 20 entries (including the first, which is dropped) fit; 21 don't. */
int test_reverse_path_too_many_entries(void)
{
  char path[200], expect[200];
  int i;

  snprintf(path, sizeof(path), "APRS");
  expect[0] = '\0';
  for (i = 1; i < 20; i++)
  {
    char call[8];

    snprintf(call, sizeof(call), "W%d", i);
    strcat(path, ",");
    strcat(path, call);
    if (expect[0] != '\0')
    {
      memmove(expect + strlen(call) + 1, expect, strlen(expect) + 1);
      memcpy(expect, call, strlen(call));
      expect[strlen(call)] = ',';
    }
    else
    {
      strcpy(expect, call);
    }
  }
  if (reverse_path_case(path, expect)) return 1;
  strcat(path, ",W20");
  if (reverse_path_case(path, "")) return 1;
  TEST_PASS("reverse_path: too many entries");
}

/* The comma it adds needs room in the caller's buffer.  Nothing may be
 * written past input_size. */
static int reverse_path_sized(const char *path, size_t size, const char *expect)
{
  char buf[64];
  size_t i;

  memset(buf, 'Z', sizeof(buf));
  snprintf(buf, size, "%s", path);
  reverse_path(buf, size);
  if (strcmp(buf, expect) != 0)
  {
    fprintf(stderr, "FAIL: reverse_path(\"%s\", %zu)\n  Expected: '%s'\n  Got: '%s'\n",
            path, size, expect, buf);
    return 1;
  }
  for (i = size; i < sizeof(buf); i++)
  {
    if (buf[i] != 'Z')
    {
      fprintf(stderr, "FAIL: reverse_path(\"%s\", %zu) wrote past the buffer\n", path, size);
      return 1;
    }
  }
  return 0;
}

int test_reverse_path_buffer_full(void)
{
  const char *path = "APRS,WIDE1-1,N7ABC*";   /* 19 characters */

  if (reverse_path_sized(path, 21, "N7ABC,WIDE1-1")) return 1;
  if (reverse_path_sized(path, 20, "")) return 1;
  TEST_PASS("reverse_path: full buffer");
}

/* WIDEn and TRACEn grow to WIDEn-N, so the result can be longer than the
 * path it came from.  It used to be cut off at the input's length. */
int test_reverse_path_longer_than_input(void)
{
  if (reverse_path_case("A,WIDE2,WIDE3,WIDE4", "WIDE4-4,WIDE3-3,WIDE2-2")) return 1;
  TEST_PASS("reverse_path: result longer than input");
}

/* check_unproto_path() returns 1 for a bad path, 0 for a good one.
 * It takes a writable string, so each case is copied first. */
static int unproto_path_is_bad(const char *path)
{
  char buf[100];

  snprintf(buf, sizeof(buf), "%s", path);
  return check_unproto_path(buf);
}

int test_check_unproto_path_good(void)
{
  TEST_ASSERT(unproto_path_is_bad("WIDE1-1,WIDE2-1") == 0, "WIDE1-1,WIDE2-1 is good");
  TEST_ASSERT(unproto_path_is_bad("WIDE2-2") == 0, "WIDE2-2 is good");
  TEST_ASSERT(unproto_path_is_bad("wide1-1,wide2-1") == 0, "lower case is good");
  TEST_ASSERT(unproto_path_is_bad("WIDE7-7") == 1, "WIDE7-7 is bad");
  TEST_ASSERT(unproto_path_is_bad("WIDE2-1,WIDE1-1") == 1, "WIDE1-1 after the first slot is bad");
  TEST_PASS("check_unproto_path: good and bad paths");
}

int test_check_unproto_path_empty(void)
{
  /* The interface dialogs check every path field, blank ones included */
  TEST_ASSERT(unproto_path_is_bad("") == 0, "an empty path is good");
  TEST_PASS("check_unproto_path: empty path");
}

int test_check_unproto_path_empty_first_entry(void)
{
  TEST_ASSERT(unproto_path_is_bad(",WIDE2-1") == 1, ",WIDE2-1 is bad");
  TEST_ASSERT(unproto_path_is_bad(",,") == 1, ",, is bad");
  TEST_ASSERT(unproto_path_is_bad("/WIDE2-1") == 1, "/WIDE2-1 is bad");
  TEST_PASS("check_unproto_path: empty first entry");
}

int test_check_unproto_path_empty_later_entry(void)
{
  TEST_ASSERT(unproto_path_is_bad("WIDE1-1,,WIDE2-1") == 1, "WIDE1-1,,WIDE2-1 is bad");
  TEST_ASSERT(unproto_path_is_bad("WIDE1-1,") == 1, "WIDE1-1, is bad");
  TEST_PASS("check_unproto_path: empty later entry");
}

/* calc_distance_course() writes the bearing into course_deg with
 * xastir_snprintf(course_deg, course_deg_length, "%.1f", ...).  It must never
 * write past course_deg_length.  This is the contract distance_from_my_station()
 * relies on: its old code passed sizeof() on a pointer (8) instead of the real
 * buffer size, so a 3-digit bearing ("100.0", 6 bytes) overflowed a char[5] by
 * one byte.  Here we confirm a correctly sized buffer holds the full bearing and
 * a too-small length is honored rather than overrun. */
int test_calc_distance_course_respects_length(void)
{
  long lat1 = convert_lat_s2l("4000.00N");
  long lon1 = convert_lon_s2l("10000.00W");
  long lat2 = convert_lat_s2l("3000.00N");   // south-east of point 1
  long lon2 = convert_lon_s2l("08000.00W");  // -> a three-digit bearing

  struct { char course[10]; char guard; } big;
  struct { char course[5];  char guard; } small;

  big.guard = 0x7f;
  small.guard = 0x7f;

  // Correctly sized buffer: full "%.1f" bearing, no overflow.
  calc_distance_course(lat1, lon1, lat2, lon2, big.course, sizeof(big.course));
  TEST_ASSERT(big.guard == 0x7f, "must not write past a 10-byte course buffer");
  TEST_ASSERT(strlen(big.course) >= 5, "a 3-digit bearing like 1XX.X should fit in full");

  // Undersized buffer: the length is honored (truncated), never overrun.
  calc_distance_course(lat1, lon1, lat2, lon2, small.course, sizeof(small.course));
  TEST_ASSERT(small.guard == 0x7f, "must not write past a 5-byte course buffer");
  TEST_ASSERT(small.course[4] == '\0', "string stays NUL-terminated within 5 bytes");

  TEST_PASS("calc_distance_course respects course_deg_length");
}

/* shg_range() turns the strength/height/gain characters of a DF or PHG circle
 * into a range in miles via 10 * 2^(h-'0').  The APRS spec gives the height
 * code no upper limit -- codes above '9' (':' = 10240 ft, etc.) describe
 * balloons, aircraft and satellites -- so shg_range() must NOT clamp a height
 * above '9'; it returns a correspondingly larger range.  The denial-of-service
 * from an extreme height is handled where the range is drawn (the fill-loop cap
 * in draw_DF_circle()), not by distorting the range here.
 */
int test_shg_range_valid_height(void)
{
    double r = shg_range('2', '3', '6');   // strength 2, height 3, gain 6

    TEST_ASSERT(isfinite(r), "range must be finite for a valid height");
    TEST_ASSERT(r > 9.0 && r < 11.0, "range for DFS height '3' should be about 9.9 miles");

    TEST_PASS("shg_range returns a sane value for a digit height");
}

int test_shg_range_extended_height(void)
{
    double r = shg_range('2', ':', '6');   // ':' = height 10 = 10240 ft (valid)

    // Height ':' means 10 * 2^10 ft, roughly an order of magnitude taller than
    // height '9'; the range must scale up accordingly (about 112 miles) and
    // must NOT be clamped down to the height-'3' value.
    TEST_ASSERT(isfinite(r), "range must be finite for an extended height");
    TEST_ASSERT(r > 100.0 && r < 130.0, "extended height ':' should give about 112 miles");

    TEST_PASS("shg_range honors an extended height code");
}

/* Test runner */
typedef struct {
    const char *name;
    int (*func)(void);
} test_case_t;

int main(int argc, char *argv[])
{
  test_case_t tests[] = {
    {"convert_lat_l2s_basic",test_convert_lat_l2s_basic},
    {"convert_lon_l2s_basic",test_convert_lon_l2s_basic},
    {"convert_lat_l2s_basic_s",test_convert_lat_l2s_basic_s},
    {"convert_lon_l2s_basic_e",test_convert_lon_l2s_basic_e},
    {"convert_lat_l2s_lp",test_convert_lat_l2s_lp},
    {"convert_lon_l2s_lp",test_convert_lon_l2s_lp},
    {"convert_l2s_formats",test_convert_l2s_formats},
    {"convert_lat_s2l_basic",test_convert_lat_s2l_basic},
    {"convert_lon_s2l_basic",test_convert_lon_s2l_basic},
    {"convert_lat_s2l_basic_s",test_convert_lat_s2l_basic_s},
    {"convert_lon_s2l_basic_e",test_convert_lon_s2l_basic_e},
    {"s2l_l2s_consistency",test_s2l_l2s_consistency},
    {"l2s_s2l_consistency",test_l2s_s2l_consistency},
    {"convert_screen_to_xastir_coordinates", test_convert_screen_to_xastir_coordinates},
    {"convert_xastir_to_screen_coordinates", test_convert_xastir_to_screen_coordinates},
    {"short_filename_for_status_notrunc",test_short_filename_for_status_notrunc},
    {"short_filename_for_status_trunc",test_short_filename_for_status_trunc},
    {"copy_token_plain",test_copy_token_plain},
    {"copy_token_leading_space",test_copy_token_leading_space},
    {"copy_token_stops_at_space",test_copy_token_stops_at_space},
    {"copy_token_exact_fit",test_copy_token_exact_fit},
    {"copy_token_truncates",test_copy_token_truncates},
    {"copy_token_empty",test_copy_token_empty},
    {"copy_token_whitespace_only",test_copy_token_whitespace_only},
    {"copy_token_null_source",test_copy_token_null_source},
    {"alert_xbm_names",test_alert_xbm_names},
    {"calc_distance_course_nsew",test_calc_distance_course_nsew},
    {"calc_distance_course_same_point",test_calc_distance_course_same_point},
    {"calc_distance_course_dateline",test_calc_distance_course_dateline},
    {"calc_distance_course_no_nan",test_calc_distance_course_no_nan},
    {"reverse_path_digipeaters",test_reverse_path_digipeaters},
    {"reverse_path_wide_trace",test_reverse_path_wide_trace},
    {"reverse_path_skips",test_reverse_path_skips},
    {"reverse_path_empty_result",test_reverse_path_empty_result},
    {"reverse_path_too_many_entries",test_reverse_path_too_many_entries},
    {"reverse_path_buffer_full",test_reverse_path_buffer_full},
    {"reverse_path_longer_than_input",test_reverse_path_longer_than_input},
    {"check_unproto_path_good",test_check_unproto_path_good},
    {"check_unproto_path_empty",test_check_unproto_path_empty},
    {"check_unproto_path_empty_first_entry",test_check_unproto_path_empty_first_entry},
    {"check_unproto_path_empty_later_entry",test_check_unproto_path_empty_later_entry},
    {"calc_distance_course_respects_length",test_calc_distance_course_respects_length},
    {"shg_range_valid_height",test_shg_range_valid_height},
    {"shg_range_extended_height",test_shg_range_extended_height},
    {NULL,NULL}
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

  /* Run the requested test */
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
