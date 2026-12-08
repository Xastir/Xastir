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

#include "xastir.h"
#include "globals.h"
#include "datum.h"
#include "db_funcs.h"

int debug_level = 0;
int redraw_on_new_data = 0;
long scale_x, scale_y;
long center_longitude, center_latitude;
long NW_corner_longitude, NW_corner_latitude;
long SE_corner_longitude, SE_corner_latitude;
long screen_height, screen_width;
char dangerous_operation[200];
char my_long[MAX_LONG], my_lat[MAX_LAT];

static time_t test_now;

void alert_test_set_time(time_t now)
{
  test_now = now;
}

time_t alert_test_time(time_t *result)
{
  if (result != NULL)
  {
    *result = test_now;
  }
  return test_now;
}

int search_station_name(DataRow **station, char *call, int exact)
{
  (void)station;
  (void)call;
  (void)exact;
  return 0;
}

char *langcode(char *code)
{
  (void)code;
  fprintf(stderr, "Unexpected call to langcode\n");
  abort();
}

void ll_to_utm_ups(short ellipsoidID, const double lat, const double lon,
                   double *northing, double *easting, char *zone, int zone_length)
{
  (void)ellipsoidID;
  (void)lat;
  (void)lon;
  (void)northing;
  (void)easting;
  (void)zone;
  (void)zone_length;
  fprintf(stderr, "Unexpected call to ll_to_utm_ups\n");
  abort();
}

void utm_ups_to_ll(short ellipsoidID, const double northing, const double easting,
                   const char *zone, double *lat, double *lon)
{
  (void)ellipsoidID;
  (void)northing;
  (void)easting;
  (void)zone;
  (void)lat;
  (void)lon;
  fprintf(stderr, "Unexpected call to utm_ups_to_ll\n");
  abort();
}
