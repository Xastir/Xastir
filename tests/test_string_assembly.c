#include <stdio.h>
#include <string.h>

#include "string_assembly_utils.h"
#include "tests/test_framework.h"

static int test_message_log(void)
{
  char output[64];
  xastir_format_message_log(output, sizeof(output), "N0CALL", "W1AW",
                             "WIDE1-1", "hello");
  TEST_ASSERT_STR_EQ("N0CALL>W1AW,WIDE1-1:hello", output,
                     "message log format");
  TEST_PASS("message log format");
}

static int test_view_message(void)
{
  char output[64];
  xastir_format_view_message(output, sizeof(output), "N0CALL", "W1AW",
                             "K7ABC", "hello", " world");
  TEST_ASSERT_STR_EQ("N0CALL to W1AW via:K7ABC\thello world\n", output,
                     "view message format");
  TEST_PASS("view message format");
}

static int test_truncation(void)
{
  struct
  {
    char output[8];
    char sentinel;
  } buffer;

  memset(&buffer, 0, sizeof(buffer));
  buffer.sentinel = 'X';
  xastir_format_message_log(buffer.output, sizeof(buffer.output),
                             "N0CALL", "W1AW", "WIDE1-1", "hello");
  TEST_ASSERT(buffer.sentinel == 'X', "truncation does not overwrite sentinel");
  TEST_ASSERT(buffer.output[sizeof(buffer.output) - 1] == '\0',
              "truncation remains NUL terminated");
  TEST_PASS("bounded truncation");
}

int main(int argc, char **argv)
{
  if (argc != 2)
  {
    return 2;
  }
  if (strcmp(argv[1], "message_log") == 0)
  {
    return test_message_log();
  }
  if (strcmp(argv[1], "view_message") == 0)
  {
    return test_view_message();
  }
  if (strcmp(argv[1], "truncation") == 0)
  {
    return test_truncation();
  }
  return 2;
}
