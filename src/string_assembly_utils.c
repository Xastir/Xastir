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
