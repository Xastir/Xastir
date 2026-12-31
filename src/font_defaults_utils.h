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

#ifndef XASTIR_FONT_DEFAULTS_UTILS_H
#define XASTIR_FONT_DEFAULTS_UTILS_H

// The parts of Xastir that can draw antialiased text.  Combine with '|'.
#define FONT_AA_NONE 0
#define FONT_AA_MAP  1  // Map and station labels, drawn with Cairo
#define FONT_AA_MENU 2  // Menus and dialogs, drawn by Motif with Xft

// What this build supports.
#ifdef HAVE_CAIRO
  #define FONT_AA_BUILD_MAP FONT_AA_MAP
#else
  #define FONT_AA_BUILD_MAP FONT_AA_NONE
#endif  // HAVE_CAIRO
#ifdef HAVE_MOTIF_XFT
  #define FONT_AA_BUILD_MENU FONT_AA_MENU
#else
  #define FONT_AA_BUILD_MENU FONT_AA_NONE
#endif  // HAVE_MOTIF_XFT
#define FONT_AA_BUILD (FONT_AA_BUILD_MAP | FONT_AA_BUILD_MENU)

// Default name for one of the FONT_* fonts in xastir.h.  Gives an
// antialiased font if the part of Xastir that uses it is in aa_parts, and
// a core X (bitmap) font otherwise.
extern const char *default_font_name(int font, int aa_parts);

#endif  // XASTIR_FONT_DEFAULTS_UTILS_H
