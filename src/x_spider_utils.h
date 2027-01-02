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

#ifndef XASTIR_X_SPIDER_UTILS_H
#define XASTIR_X_SPIDER_UTILS_H

#include <stddef.h>
#include <sys/socket.h>
#include <sys/types.h>

ssize_t x_spider_receive_datagram(int sock,
                                  char *buffer,
                                  size_t buffer_size,
                                  struct sockaddr *from,
                                  socklen_t *fromlen);

#endif /* XASTIR_X_SPIDER_UTILS_H */
