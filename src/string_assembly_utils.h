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

#endif
