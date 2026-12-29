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

#include <string.h>

#include "snprintf.h"
#include "string_assembly_utils.h"

int xastir_format_message_log(char *dest, size_t dest_size,
                              const char *to_call, const char *from_call,
                              const char *path, const char *message)
{
  return xastir_snprintf(dest, dest_size, "%s>%s,%s:%s",
                         to_call, from_call, path, message);
}

int xastir_format_view_message(char *dest, size_t dest_size,
                               const char *from_call, const char *call_sign,
                               const char *via, const char *data1,
                               const char *data2)
{
  return xastir_snprintf(dest, dest_size, "%s to %s via:%s\t%s%s\n",
                         from_call, call_sign, via, data1, data2);
}

// Copy source into dest, retaining at most dest_size - 1 characters.
// Returns the number of characters copied, including zero for an empty
// destination size.
int xastir_copy_string_prefix(char *dest, size_t dest_size,
                              const char *source)
{
  size_t copy_length;

  if (dest_size == 0)
  {
    return 0;
  }
  copy_length = strlen(source);
  if (copy_length >= dest_size)
  {
    copy_length = dest_size - 1;
  }
  memcpy(dest, source, copy_length);
  dest[copy_length] = '\0';
  return (int)copy_length;
}

// Copy a complete string when it fits, clearing the destination on overflow.
// Inputs are the destination buffer, its size, and a NUL-terminated source;
// output is nonzero on success and zero when the source does not fit.
int xastir_copy_string_checked(char *dest, size_t dest_size,
                               const char *source)
{
  size_t source_length;

  if (dest_size == 0)
  {
    return 0;
  }
  source_length = strlen(source);
  if (source_length >= dest_size)
  {
    dest[0] = '\0';
    return 0;
  }
  memcpy(dest, source, source_length + 1);
  return 1;
}

// Append source to the existing destination, retaining the destination
// terminator and at most dest_size - 1 total characters.
// Returns the number of characters appended.
int xastir_append_string_prefix(char *dest, size_t dest_size,
                                const char *source)
{
  size_t dest_length;

  if (dest_size == 0)
  {
    return 0;
  }
  dest_length = strlen(dest);
  if (dest_length >= dest_size - 1)
  {
    dest[dest_size - 1] = '\0';
    return 0;
  }
  return xastir_copy_string_prefix(dest + dest_length,
                                   dest_size - dest_length,
                                   source);
}

// Append a complete string when it fits, clearing the destination on overflow.
// Inputs are the destination buffer, its size, and a NUL-terminated source;
// output is nonzero on success and zero when the source does not fit.
int xastir_append_string_checked(char *dest, size_t dest_size,
                                 const char *source)
{
  size_t dest_length;
  size_t source_length;

  if (dest_size == 0)
  {
    return 0;
  }
  dest_length = strlen(dest);
  source_length = strlen(source);
  if (dest_length >= dest_size ||
      source_length >= dest_size - dest_length)
  {
    dest[0] = '\0';
    return 0;
  }
  memcpy(dest + dest_length, source, source_length + 1);
  return 1;
}

// Join a base path and one name, clearing the destination on overflow.
// Inputs are the destination buffer, its size, a base path, and a name;
// output is nonzero when the complete path fits and zero otherwise.
int xastir_join_path_checked(char *dest, size_t dest_size,
                             const char *base, const char *name)
{
  size_t base_length;

  if (!xastir_copy_string_checked(dest, dest_size, base))
  {
    return 0;
  }
  base_length = strlen(dest);
  if (base_length > 0 && dest[base_length - 1] != '/' &&
      !xastir_append_string_checked(dest, dest_size, "/"))
  {
    return 0;
  }
  return xastir_append_string_checked(dest, dest_size, name);
}

// Assemble a sequence of complete strings, clearing the destination on
// overflow. Inputs are the destination buffer, its size, an array of strings,
// and its element count; output is nonzero when the result fits.
int xastir_assemble_strings_checked(char *dest, size_t dest_size,
                                    const char *const *parts,
                                    size_t part_count)
{
  size_t i;

  if (dest_size == 0)
  {
    return 0;
  }
  dest[0] = '\0';
  for (i = 0; i < part_count; i++)
  {
    if (!xastir_append_string_checked(dest, dest_size, parts[i]))
    {
      return 0;
    }
  }
  return 1;
}

// Format value as a zero-padded three-digit decimal number.
// Returns nonzero when value fits in the three-digit range and zero
// otherwise; a failing call leaves an empty terminated destination.
int xastir_format_three_digit_number(char *dest, size_t dest_size,
                                     int value)
{
  if (dest_size < 4 || value < 0 || value > 999)
  {
    if (dest_size > 0)
    {
      dest[0] = '\0';
    }
    return 0;
  }
  dest[0] = (char)('0' + value / 100);
  dest[1] = (char)('0' + (value / 10) % 10);
  dest[2] = (char)('0' + value % 10);
  dest[3] = '\0';
  return 1;
}

// Format an APRS weather temperature using the specification's range.
// Inputs are the destination buffer, its size, and a Fahrenheit value;
// output is nonzero for 000-999 or -01--99 and zero otherwise.
int xastir_format_aprs_temperature(char *dest, size_t dest_size,
                                   int value)
{
  if (dest_size < 5 || value < -99 || value > 999)
  {
    if (dest_size > 0)
    {
      dest[0] = '\0';
    }
    return 0;
  }
  if (value < 0)
  {
    value = -value;
    dest[0] = '-';
    dest[1] = (char)('0' + value / 10);
    dest[2] = (char)('0' + value % 10);
    dest[3] = '\0';
  }
  else
  {
    dest[0] = (char)('0' + value / 100);
    dest[1] = (char)('0' + (value / 10) % 10);
    dest[2] = (char)('0' + value % 10);
    dest[3] = '\0';
  }
  return 1;
}
