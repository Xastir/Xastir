/*
 *
 * XASTIR, Amateur Station Tracking and Information Reporting
 * Copyright (C) 2025-2026 The Xastir Group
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
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 * 02111-1307, USA.
 *
 * Look at the README for more information on the program.
 */

#include "test_framework.h"
#include "x_spider_utils.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/*
 * Sends a datagram larger than the receive buffer and verifies that the
 * helper truncates it while preserving the terminator and canary bytes.
 * Inputs are supplied by the test runner; the result is zero on success.
 */
static int test_receive_oversized_datagram(void)
{
  struct
  {
    char data[1024];
    unsigned char canary[8];
  } storage;
  char payload[1024];
  struct sockaddr_in address;
  struct sockaddr_storage from;
  socklen_t address_len;
  socklen_t from_len;
  ssize_t received;
  int receiver;
  int sender;
  size_t i;

  receiver = socket(AF_INET, SOCK_DGRAM, 0);
  TEST_ASSERT(receiver >= 0, "create receiver socket");
  sender = socket(AF_INET, SOCK_DGRAM, 0);
  TEST_ASSERT(sender >= 0, "create sender socket");

  memset(&address, 0, sizeof(address));
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  address.sin_port = htons(0);
  TEST_ASSERT(bind(receiver, (struct sockaddr *)&address, sizeof(address)) == 0,
              "bind receiver socket");

  address_len = sizeof(address);
  TEST_ASSERT(getsockname(receiver, (struct sockaddr *)&address, &address_len) == 0,
              "get receiver address");

  memset(payload, 'A', sizeof(payload));
  memset(&storage, 'Z', sizeof(storage));
  from_len = sizeof(from);
  TEST_ASSERT(sendto(sender,
                     payload,
                     sizeof(payload),
                     0,
                     (struct sockaddr *)&address,
                     address_len) == (ssize_t)sizeof(payload),
              "send oversized datagram");

  received = x_spider_receive_datagram(receiver,
                                       storage.data,
                                       sizeof(storage.data),
                                       (struct sockaddr *)&from,
                                       &from_len);
  TEST_ASSERT(received == (ssize_t)(sizeof(storage.data) - 1),
              "truncate oversized datagram");
  TEST_ASSERT(storage.data[sizeof(storage.data) - 2] == 'A',
              "retain final received byte");
  TEST_ASSERT(storage.data[sizeof(storage.data) - 1] == '\0',
              "terminate received data");
  for (i = 0; i < sizeof(storage.canary); i++)
  {
    TEST_ASSERT(storage.canary[i] == 'Z', "preserve bytes after buffer");
  }

  close(sender);
  close(receiver);
  TEST_PASS("oversized UDP datagram is truncated and safely terminated");
}

/*
 * Dispatches the named x_spider utility regression test.  Inputs are the
 * command-line arguments; the result is the selected test status.
 */
int main(int argc, char *argv[])
{
  if (argc == 2 && strcmp(argv[1], "receive_oversized_datagram") == 0)
  {
    return test_receive_oversized_datagram();
  }

  fprintf(stderr, "unknown or missing test name\n");
  return 2;
}
