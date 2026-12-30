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
 * Text boundary between Xastir and Motif.
 *
 * Xastir keeps its text in ISO-8859-1 (Latin-1).  Motif can draw that with
 * a core X font, but its Xft (antialiased) fonts need UTF-8 text and a
 * UTF-8 LC_CTYPE.  The wrappers below convert text on its way into and out
 * of widgets, so the rest of Xastir can go on using Latin-1.
 *
 * All of this does nothing until xastir_motif_text_enable_utf8() succeeds.
 *
 * Include this after the Motif headers in any file that passes text to
 * Motif.  The macros at the end route the usual Motif calls through the
 * wrappers, so new code can call the Motif functions as normal.
 */

#ifndef XASTIR_MOTIF_TEXT_H
#define XASTIR_MOTIF_TEXT_H

#include <stddef.h>
#include <Xm/XmAll.h>

// Switch to UTF-8 at the Motif boundary.  Returns 1 on success, or 0 and
// changes nothing if the system has no usable UTF-8 locale.
extern int xastir_motif_text_enable_utf8(void);

// True once UTF-8 is enabled, which also means the system font is Xft.
extern int xastir_motif_text_is_utf8(void);

// Set LC_CTYPE: "C" normally, a UTF-8 locale once UTF-8 is enabled.
extern void xastir_set_ctype_locale(void);

// Split "Family:size=N" into its parts.  Returns 1 if spec has that form
// and family fits in the buffer, otherwise 0.
extern int xastir_parse_xft_font_spec(const char *spec, char *family, size_t family_size, int *size);

#ifdef HAVE_MOTIF_XFT
// Build a font list for an Xft font named like "DejaVu Sans:size=9" and
// switch to UTF-8.  Returns NULL if spec is some other kind of font name,
// or if there is no UTF-8 locale to go with it.
extern XmFontList xastir_xft_fontlist(Widget w, const char *spec);
#endif  // HAVE_MOTIF_XFT

// Width in pixels for a status bar field that shows the given number of
// characters.  Returns fixed_width with a core X font, and at least that
// with an Xft font.
extern int xastir_field_width(int chars, int fixed_width);

// Size a text widget to fit its XmNcolumns with an Xft font.  Motif makes
// a column too narrow in a text field, and as wide as the font's widest
// glyph in a text widget.  Does nothing to other widgets or with a core X
// font.  Returns its argument.
extern Widget xastir_fit_text_field(Widget w);

extern Widget xastir_create_scrolled_text(Widget parent, char *name, ArgList args, Cardinal n);

// Latin-1 to widget text.  The result is owned by Xt and must not be freed.
extern const char *xastir_widget_name(const char *latin1);

// Widget text to Latin-1, in place.  Accepts NULL.  Returns its argument.
extern char *xastir_text_from_widget(char *text);

extern void xastir_text_field_set_string(Widget w, const char *text);
extern void xastir_text_set_string(Widget w, const char *text);
extern void xastir_text_insert(Widget w, XmTextPosition position, const char *text);
extern void xastir_text_replace(Widget w, XmTextPosition from, XmTextPosition to, const char *text);
extern Boolean xastir_text_find_string(Widget w, XmTextPosition start, const char *text,
                                       XmTextDirection direction, XmTextPosition *position);
extern int xastir_text_get_substring(Widget w, XmTextPosition start, int num_chars,
                                     int buffer_size, char *buffer);
extern XmString xastir_string_create_localized(const char *text);
extern XmString xastir_string_generate(XtPointer text, XmStringTag tag,
                                       XmTextType type, XmStringTag rendition);
extern XtPointer xastir_string_unparse(XmString string, XmStringTag tag,
                                       XmTextType tag_type, XmTextType output_type,
                                       XmParseTable parse_table, Cardinal parse_count,
                                       XmParseModel parse_model);

#ifndef XASTIR_MOTIF_TEXT_NO_WRAP

#define XmTextFieldSetString    xastir_text_field_set_string
#define XmTextSetString         xastir_text_set_string
#define XmTextInsert            xastir_text_insert
#define XmTextReplace           xastir_text_replace
#define XmTextFindString        xastir_text_find_string
#define XmTextGetSubstring      xastir_text_get_substring
#define XmStringCreateLocalized xastir_string_create_localized
#define XmStringGenerate        xastir_string_generate
#define XmStringUnparse         xastir_string_unparse

#define XmCreateScrolledText    xastir_create_scrolled_text

#define XmTextFieldGetString(w) xastir_text_from_widget(XmTextFieldGetString(w))
#define XmTextGetString(w)      xastir_text_from_widget(XmTextGetString(w))

// A label or button with no XmNlabelString shows its widget name, and most
// of Xastir's translated labels are set that way.  A shell's name is also
// its default title.
//
// A macro's arguments can't portably contain #ifdef.  Calls that need one
// put the function name in parentheses, which bypasses the macro, and call
// xastir_widget_name() themselves.
#define XtVaCreateManagedWidget(name, ...) \
  xastir_fit_text_field(XtVaCreateManagedWidget(xastir_widget_name(name), __VA_ARGS__))
#define XtVaCreateWidget(name, ...) \
  XtVaCreateWidget(xastir_widget_name(name), __VA_ARGS__)
#define XtVaCreatePopupShell(name, ...) \
  XtVaCreatePopupShell(xastir_widget_name(name), __VA_ARGS__)
#define XtCreateManagedWidget(name, ...) \
  xastir_fit_text_field(XtCreateManagedWidget(xastir_widget_name(name), __VA_ARGS__))

#endif  // XASTIR_MOTIF_TEXT_NO_WRAP

#endif  // XASTIR_MOTIF_TEXT_H
