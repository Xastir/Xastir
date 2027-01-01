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
 * Look at the README for more information about the program.
 */

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "festival_escape.h"

// Return the number of bytes needed after Festival string escaping and dash
// expansion, or zero when the size calculation would overflow.
static size_t festival_escaped_length(const char *text)
{
  const char *p;
  size_t length = 0;

  if (text == NULL)
  {
    return 0;
  }

  for (p = text; *p != '\0'; p++)
  {
    size_t extra = (*p == '"' || *p == '\\') ? 1 :
                   (*p == '-') ? 5 : 0;

    if (length > (size_t)-1 - 1 - extra)
    {
      return 0;
    }
    length += 1 + extra;
  }

  return length;
}

// Allocate and return text safe for use inside a Festival Scheme string.
// Quotes and backslashes are escaped, and dashes retain Xastir's existing
// speech expansion.  The caller owns the returned string and must free it.
char *festival_escape_text(const char *text)
{
  char *escaped;
  char *output;
  const char *p;
  size_t length;

  length = festival_escaped_length(text);
  if (length == 0 && text != NULL && text[0] != '\0')
  {
    return NULL;
  }

  escaped = malloc(length + 1);
  if (escaped == NULL)
  {
    return NULL;
  }

  output = escaped;
  for (p = text; p != NULL && *p != '\0'; p++)
  {
    if (*p == '"' || *p == '\\')
    {
      *output++ = '\\';
      *output++ = *p;
    }
    else if (*p == '-')
    {
      memcpy(output, ",dash,", 6);
      output += 6;
    }
    else
    {
      *output++ = *p;
    }
  }
  *output = '\0';

  return escaped;
}
