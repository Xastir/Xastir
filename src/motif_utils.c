/*
 * XASTIR, Amateur Station Tracking and Information Reporting
 */

#ifdef HAVE_CONFIG_H
  #include "config.h"
#endif  // HAVE_CONFIG_H

#include <Xm/List.h>

#include "motif_utils.h"

// Convert ordinary text into an XmString using the default font-list tag.
// The input text is borrowed and may be NULL; returns a newly allocated
// XmString for the caller to release with XmStringFree, or NULL on failure.
XmString xastir_xmstring_generate(const char *text)
{
  if (text == NULL)
  {
    return NULL;
  }

  return XmStringGenerate((XtPointer)text,
                          XmFONTLIST_DEFAULT_TAG,
                          XmCHARSET_TEXT,
                          NULL);
}

// Convert an XmString into ordinary text using the text charset.
// The input XmString is borrowed; returns Xt-allocated text for the caller
// to release with XtFree, or NULL when conversion fails or produces no text.
char *xastir_xmstring_unparse(XmString string)
{
  char *text;

  if (string == NULL)
  {
    return NULL;
  }

  text = XmStringUnparse(string,
                         NULL,
                         XmCHARSET_TEXT,
                         XmCHARSET_TEXT,
                         NULL,
                         0,
                         XmOUTPUT_ALL);
  if (text != NULL && text[0] == '\0')
  {
    XtFree(text);
    text = NULL;
  }

  return text;
}

// Find the first selected item in a Motif list.
// The input widget is borrowed; returns its one-based item position, or zero
// when the widget is NULL or no item is selected.
int xastir_selected_list_position(Widget list)
{
  int item_count;
  int position;

  if (list == NULL)
  {
    return 0;
  }

  XtVaGetValues(list,
                XmNitemCount, &item_count,
                NULL);

  for (position = 1; position <= item_count; position++)
  {
    if (XmListPosSelected(list, position))
    {
      return position;
    }
  }

  return 0;
}
