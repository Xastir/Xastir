/*
 *
 * XASTIR, Amateur Station Tracking and Information Reporting
 * Copyright (C) 1999,2000  Frank Giannandrea
 * Copyright (C) 2000-2026 The Xastir Group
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

// Path handling shared by the GUI and the tests.


#ifdef HAVE_CONFIG_H
  #include "config.h"
#endif  // HAVE_CONFIG_H

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "snprintf.h"
#include "globals.h"
#include "util.h"
#include "path_utils.h"





// This function chops off the first callsign, then returns a string
// containing the same string in reversed callsign order.  Note that
// if RELAY was used by the sending station and that RELAY did _not_
// do callsign substitution, that part of the path will be chopped
// heading back.  If the sending station really needed that relay
// station in order to receive the reply, he/she should have put in
// a callsign instead of RELAY.  We can't in good conscience use
// RELAY on the end of the return path.
//
// We also chop off anything after comma "q" two letters, and a
// comma.  This is the injection-ID called the Q-construct, which
// lets us know how a signal was injected into the NET and by whom.
//
// input_size is the size of the buffer input_string points to.  A
// path with too many entries, or too long to work on in that buffer,
// gives an empty result: no reverse path.
//
void reverse_path(char *input_string, size_t input_size)
{
  char reverse_path[200];
  int indexes[20];
  int i, j, len, rlen;
  char temp[MAX_CALLSIGN+1];


  // Check for NULL pointer
  if (input_string == NULL)
  {
    return;
  }

  // Check for zero-length string
  len = strlen(input_string);
  if (len == 0)
  {
    return;
  }

  // We add a comma below, so we need room for it and the '\0'
  if ((size_t)len + 2 > input_size)
  {
    input_string[0] = '\0';
    return;
  }

  // Initialize
  reverse_path[0] = '\0';
  for (i = 0; i < 20; i++)
  {
    indexes[i] = -1;
  }

  // Add a comma onto the end (makes later code easier)
  input_string[len++] = ',';
  input_string[len] = '\0';   // Terminate it

  // Find each comma
  j = 0;
  for (i = 0; i < (int)strlen(input_string); i++)
  {
    if (input_string[i] == ',')
    {
      if (j >= (int)(sizeof(indexes) / sizeof(indexes[0])))
      {
        // Too many entries to reverse
        input_string[0] = '\0';
        return;
      }
      indexes[j++] = i;
    }
  }

  // Get rid of asterisks and commas in the original string:
  for (i = 0; i < len; i++)
  {
    if (input_string[i] == '*' || input_string[i] == ',')
    {
      input_string[i] = '\0';
    }
  }

  // Go left to right looking for a 3-letter callsign starting
  // with 'q'.  If found readjust 'j' to skip that callsign and
  // everything after it.
  //
  for ( i = 0; i < j; i++)
  {
    char *c = &input_string[indexes[i] + 1];

    if (c[0] == 'q')
    {
      if ( strlen(c) == 3 )   // "qAR"
      {
        j = i;
      }
    }
  }

  // Convert used "WIDEn-N"/"TRACEn-N" paths back to their
  // original glory.  Convert "TRACE" to "WIDE" as well.  We could
  // also choose to change "WIDEn-N" to a slimmer version based on
  // how many digi's were used, for instance "WIDE7-6" could
  // change to "WIDE1-1" or "WIDE7-1", and "WIDE5-2" could change
  // to "WIDE3-3" or "WIDE5-3".
//    for ()

  // j now tells us how many were found.  Now go in the reverse
  // order and concatenate the substrings together.  Get rid of
  // "RELAY" and "TCPIP" calls as we're doing it.
  input_string[0] = '\0'; // Clear out the old string first
  for ( i = j - 1; i >= 0; i-- )
  {
    if ( (input_string[indexes[i]+1] != '\0')
         && (strncasecmp(&input_string[indexes[i]+1],"RELAY",5) != 0)
         && (strncasecmp(&input_string[indexes[i]+1],"TCPIP",5) != 0) )
    {

      // Snag each callsign into temp:
      xastir_snprintf(temp,
                      sizeof(temp),
                      "%s",
                      &input_string[indexes[i]+1]);

      // Massage temp until it resembles something we want to
      // use.
      //  "WIDEn" -> "WIDEn-N,"
      // "TRACEn" -> "WIDEn-N,"
      //  "TRACE" -> "WIDE,"
      if (strncasecmp(temp,"WIDE",4) == 0)
      {
        if ( (temp[4] != ',') && is_num_chr(temp[4]) )
        {
          xastir_snprintf(temp,
                          sizeof(temp),
                          "WIDE%c-%c",
                          temp[4],
                          temp[4]);
        }
        else
        {
          // Leave temp alone, it's just a WIDE
        }
      }
      else if (strncasecmp(temp,"TRACE",5) == 0)
      {
        if ( (temp[5] != ',') && is_num_chr(temp[5]) )
        {
          xastir_snprintf(temp,
                          sizeof(temp),
                          "WIDE%c-%c",
                          temp[5],
                          temp[5]);
        }
        else
        {
          // Convert it from TRACE to WIDE
          xastir_snprintf(temp,
                          sizeof(temp),
                          "WIDE");
        }
      }

      // Add temp to the end of our path:
      strncat(reverse_path,temp,sizeof(reverse_path)-strlen(reverse_path)-1);

      strncat(reverse_path,",",sizeof(reverse_path)-strlen(reverse_path)-1);
    }
  }

  // Remove the ending comma.  There is none if every entry was
  // dropped, as for a station heard direct or through APRS-IS.
  rlen = strlen(reverse_path);
  if (rlen > 0)
  {
    reverse_path[rlen - 1] = '\0';
  }

  // Save the new path back into the string we were given.
  xastir_snprintf(input_string, input_size, "%s", reverse_path);
}
