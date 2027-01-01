/*
 *
 * XASTIR, Amateur Station Tracking and Information Reporting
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
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 * 02111-1307, USA.
 *
 * Look at the README for more information on the program.
 */

#include "x_spider_utils.h"

#include <errno.h>

/*
 * Receives one UDP datagram into a string buffer, reserving one byte for
 * the NUL terminator.  Inputs are the socket, destination buffer and size,
 * plus the sender address storage.  Returns the received byte count or -1
 * on error.
 */
ssize_t x_spider_receive_datagram(int sock,
                                  char *buffer,
                                  size_t buffer_size,
                                  struct sockaddr *from,
                                  socklen_t *fromlen)
{
  ssize_t received;

  if (buffer == NULL || buffer_size == 0)
  {
    errno = EINVAL;
    return -1;
  }

  received = recvfrom(sock,
                      buffer,
                      buffer_size - 1,
                      0,
                      from,
                      fromlen);
  if (received > 0)
  {
    buffer[received] = '\0';
  }

  return received;
}
