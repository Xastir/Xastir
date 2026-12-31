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

#ifdef HAVE_CONFIG_H
  #include "config.h"
#endif  // HAVE_CONFIG_H

#include <stddef.h>

#include "xastir.h"
#include "font_defaults_utils.h"

// Must be last include file
#include "leak_detection.h"



const char *default_font_name(int font, int aa_parts)
{
  // "sans" is an alias that fontconfig always resolves to an installed
  // font.  Cairo takes its sizes in pixels and Motif in points, so the
  // menu font's 9 is about as big as a 12 on the map.
  static const struct
  {
    int part;             // What draws it antialiased
    const char *aa;       // NULL if it can only be a core X font
    const char *bitmap;
  } fonts[FONT_MAX] =
  {
    [FONT_SYSTEM]  = { FONT_AA_MENU, "sans:size=9",  "fixed" },
    [FONT_STATION] = { FONT_AA_MAP,  "sans:size=12", "fixed" },
    [FONT_TINY]    = { FONT_AA_MAP,  "sans:size=8",  "-adobe-helvetica-medium-r-normal--8-*-*-*-*-*-iso8859-1" },
    [FONT_SMALL]   = { FONT_AA_MAP,  "sans:size=10", "-adobe-helvetica-medium-r-normal--10-*-*-*-*-*-iso8859-1" },
    [FONT_MEDIUM]  = { FONT_AA_MAP,  "sans:size=12", "-adobe-helvetica-medium-r-normal--12-*-*-*-*-*-iso8859-1" },
    [FONT_LARGE]   = { FONT_AA_MAP,  "sans:size=14", "-adobe-helvetica-medium-r-normal--14-*-*-*-*-*-iso8859-1" },
    [FONT_HUGE]    = { FONT_AA_MAP,  "sans:size=24", "-adobe-helvetica-medium-r-normal--24-*-*-*-*-*-iso8859-1" },
    [FONT_BORDER]  = { FONT_AA_MAP,  "sans:size=14", "-adobe-helvetica-medium-r-normal--14-*-*-*-*-*-iso8859-1" },
    [FONT_ATV_ID]  = { FONT_AA_NONE, NULL,           "-*-helvetica-*-*-*-*-*-240-*-*-*-*-*-*" },
  };

  if (font < 0 || font >= FONT_MAX)
  {
    return "fixed";
  }

  return (fonts[font].part & aa_parts) ? fonts[font].aa : fonts[font].bitmap;
}
