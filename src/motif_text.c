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

#include <langinfo.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <Xm/XmAll.h>

#define XASTIR_MOTIF_TEXT_NO_WRAP
#include "motif_text.h"
#include "encoding.h"

// Must be last include file
#include "leak_detection.h"

static int utf8_enabled = 0;

// Width of a digit in the Xft system font, or 0 with a core X font.
static int xft_char_width = 0;



// Try to select a UTF-8 LC_CTYPE.  Returns 1 on success.
static int set_utf8_ctype(void)
{
  // C.UTF-8 comes first as it carries no language-specific case rules.
  // "UTF-8" is the macOS name, and "" is whatever the user has set.
  static const char *names[] = { "C.UTF-8", "en_US.UTF-8", "UTF-8", "" };
  size_t i;

  for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
  {
    if (setlocale(LC_CTYPE, names[i]) != NULL
        && strcmp(nl_langinfo(CODESET), "UTF-8") == 0)
    {
      return 1;
    }
  }
  return 0;
}



int xastir_motif_text_enable_utf8(void)
{
  utf8_enabled = set_utf8_ctype();
  if (!utf8_enabled)
  {
    (void)setlocale(LC_CTYPE, "C");
  }
  return utf8_enabled;
}



int xastir_motif_text_is_utf8(void)
{
  return utf8_enabled;
}



void xastir_set_ctype_locale(void)
{
  if (!utf8_enabled || !set_utf8_ctype())
  {
    (void)setlocale(LC_CTYPE, "C");
  }
}



int xastir_parse_xft_font_spec(const char *spec, char *family, size_t family_size, int *size)
{
  static const char key[] = ":size=";
  const char *colon;
  char *end;
  long value;
  size_t length;

  // A leading '-' means an X logical font description.
  if (spec == NULL || spec[0] == '-' || (colon = strstr(spec, key)) == NULL)
  {
    return 0;
  }

  length = (size_t)(colon - spec);
  value = strtol(colon + strlen(key), &end, 10);
  if (length == 0 || length >= family_size
      || end == colon + strlen(key) || *end != '\0'
      || value < 1 || value > 200)
  {
    return 0;
  }

  memcpy(family, spec, length);
  family[length] = '\0';
  *size = (int)value;
  return 1;
}



#ifdef HAVE_MOTIF_XFT
XmFontList xastir_xft_fontlist(Widget w, const char *spec)
{
  char family[100];
  int size;
  Arg args[4];
  Cardinal n = 0;
  XmRendition rendition;
  XmFontList fontlist;
  XmString digit;

  if (!xastir_parse_xft_font_spec(spec, family, sizeof(family), &size))
  {
    return NULL;
  }

  if (!xastir_motif_text_enable_utf8())
  {
    fprintf(stderr, "No UTF-8 locale found, can't use antialiased system font %s\n", spec);
    return NULL;
  }

  // Motif takes the family and size separately, not as an Xft pattern.
  XtSetArg(args[n], XmNfontName, family);
  n++;
  XtSetArg(args[n], XmNfontSize, size);
  n++;
  XtSetArg(args[n], XmNfontType, XmFONT_IS_XFT);
  n++;
  XtSetArg(args[n], XmNloadModel, XmLOAD_IMMEDIATE);
  n++;
  rendition = XmRenditionCreate(w, XmFONTLIST_DEFAULT_TAG, args, n);
  fontlist = XmRenderTableAddRenditions(NULL, &rendition, 1, XmMERGE_REPLACE);
  XmRenditionFree(rendition);

  digit = XmStringCreateLocalized("0");
  xft_char_width = XmStringWidth(fontlist, digit);
  XmStringFree(digit);
  return fontlist;
}
#endif  // HAVE_MOTIF_XFT



int xastir_field_width(int chars, int fixed_width)
{
  // Motif's default margin, shadow and highlight, on both sides.
  const int border = 2 * (5 + 2 + 2);
  int width = chars * xft_char_width + border;

  return (xft_char_width > 0 && width > fixed_width) ? width : fixed_width;
}



Widget xastir_fit_text_field(Widget w)
{
  short columns = 0;
  Dimension width = 0, margin = 0, shadow = 0, highlight = 0;
  int needed;

  if (xft_char_width == 0 || w == NULL || !(XmIsTextField(w) || XmIsText(w)))
  {
    return w;
  }

  XtVaGetValues(w,
                XmNcolumns, &columns,
                XmNwidth, &width,
                XmNmarginWidth, &margin,
                XmNshadowThickness, &shadow,
                XmNhighlightThickness, &highlight,
                NULL);

  // Capital letters are wider than digits, which matters most in the
  // one-character fields for things like N/S and the symbol table.
  needed = columns * xft_char_width + xft_char_width / 2 + 2 * (margin + shadow + highlight);
  if (needed > width || XmIsText(w))
  {
    XtVaSetValues(w, XmNwidth, (Dimension)needed, NULL);
  }
  return w;
}



Widget xastir_create_scrolled_text(Widget parent, char *name, ArgList args, Cardinal n)
{
  return xastir_fit_text_field(XmCreateScrolledText(parent, name, args, n));
}



// Allocate the text to hand to Motif.  Free the result with XtFree().
static char *to_widget(const char *latin1)
{
  size_t size;
  char *text;

  if (latin1 == NULL)
  {
    return NULL;
  }

  if (!utf8_enabled)
  {
    return XtNewString((char *)latin1);
  }

  size = strlen(latin1) * 2 + 1;
  text = XtMalloc((Cardinal)size);
  latin1_to_utf8(latin1, text, size);
  return text;
}



const char *xastir_widget_name(const char *latin1)
{
  char *text;
  const char *name;

  if (!utf8_enabled || latin1 == NULL)
  {
    return latin1;
  }

  // Xt interns every widget name as a quark anyway, so this gives the
  // result a safe lifetime without using any more memory.
  text = to_widget(latin1);
  name = XrmQuarkToString(XrmStringToQuark(text));
  XtFree(text);
  return name;
}



char *xastir_text_from_widget(char *text)
{
  if (utf8_enabled && text != NULL)
  {
    utf8_to_latin1_inplace(text);
  }
  return text;
}



void xastir_text_field_set_string(Widget w, const char *text)
{
  char *converted = to_widget(text);

  XmTextFieldSetString(w, converted);
  XtFree(converted);
}



void xastir_text_set_string(Widget w, const char *text)
{
  char *converted = to_widget(text);

  XmTextSetString(w, converted);
  XtFree(converted);
}



// Motif counts positions in characters, which matches Latin-1 bytes.
void xastir_text_insert(Widget w, XmTextPosition position, const char *text)
{
  char *converted = to_widget(text);

  XmTextInsert(w, position, converted);
  XtFree(converted);
}



void xastir_text_replace(Widget w, XmTextPosition from, XmTextPosition to, const char *text)
{
  char *converted = to_widget(text);

  XmTextReplace(w, from, to, converted);
  XtFree(converted);
}



Boolean xastir_text_find_string(Widget w, XmTextPosition start, const char *text,
                                XmTextDirection direction, XmTextPosition *position)
{
  char *converted = to_widget(text);
  Boolean found = XmTextFindString(w, start, converted, direction, position);

  XtFree(converted);
  return found;
}



int xastir_text_get_substring(Widget w, XmTextPosition start, int num_chars,
                              int buffer_size, char *buffer)
{
  int status = XmTextGetSubstring(w, start, num_chars, buffer_size, buffer);

  if (status != XmCOPY_FAILED)
  {
    xastir_text_from_widget(buffer);
  }
  return status;
}



XmString xastir_string_create_localized(const char *text)
{
  char *converted = to_widget(text);
  XmString string = XmStringCreateLocalized(converted);

  XtFree(converted);
  return string;
}



XmString xastir_string_generate(XtPointer text, XmStringTag tag,
                                XmTextType type, XmStringTag rendition)
{
  char *converted;
  XmString string;

  if (type == XmWIDECHAR_TEXT)
  {
    return XmStringGenerate(text, tag, type, rendition);
  }

  converted = to_widget((const char *)text);
  string = XmStringGenerate(converted, tag, type, rendition);
  XtFree(converted);
  return string;
}



XtPointer xastir_string_unparse(XmString string, XmStringTag tag,
                                XmTextType tag_type, XmTextType output_type,
                                XmParseTable parse_table, Cardinal parse_count,
                                XmParseModel parse_model)
{
  XtPointer text = XmStringUnparse(string, tag, tag_type, output_type,
                                   parse_table, parse_count, parse_model);

  if (output_type != XmWIDECHAR_TEXT)
  {
    xastir_text_from_widget((char *)text);
  }
  return text;
}
