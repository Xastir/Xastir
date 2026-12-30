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

/*
 * Small, deterministic string assembly helpers shared by GUI code and tests.
 */

#ifndef XASTIR_STRING_ASSEMBLY_UTILS_H
#define XASTIR_STRING_ASSEMBLY_UTILS_H

#include <stddef.h>

int xastir_format_message_log(char *dest, size_t dest_size,
                              const char *to_call, const char *from_call,
                              const char *path, const char *message);
int xastir_format_view_message(char *dest, size_t dest_size,
                               const char *from_call, const char *call_sign,
                               const char *via, const char *data1,
                               const char *data2);
int xastir_copy_string_prefix(char *dest, size_t dest_size,
                              const char *source);
int xastir_copy_string_checked(char *dest, size_t dest_size,
                               const char *source);
int xastir_append_string_prefix(char *dest, size_t dest_size,
                                const char *source);
int xastir_append_string_checked(char *dest, size_t dest_size,
                                 const char *source);
int xastir_join_path_checked(char *dest, size_t dest_size,
                             const char *base, const char *name);
int xastir_assemble_strings_checked(char *dest, size_t dest_size,
                                    const char *const *parts,
                                    size_t part_count);
int xastir_format_three_digit_number(char *dest, size_t dest_size,
                                     int value);
int xastir_format_aprs_temperature(char *dest, size_t dest_size,
                                    int value);

#endif
