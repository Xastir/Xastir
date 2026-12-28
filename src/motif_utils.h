/*
 * XASTIR, Amateur Station Tracking and Information Reporting
 */

#ifndef XASTIR_MOTIF_UTILS_H
#define XASTIR_MOTIF_UTILS_H

#include <Xm/Xm.h>

XmString xastir_xmstring_generate(const char *text);
char *xastir_xmstring_unparse(XmString string);
int xastir_selected_list_position(Widget list);

#endif /* XASTIR_MOTIF_UTILS_H */
