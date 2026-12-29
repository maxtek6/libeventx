/*
 * Copyright (c) 2026 Maxtek Consulting
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef EXAMPLES_PROTON_AMQP_H
#define EXAMPLES_PROTON_AMQP_H

#include <eventx/qpid_proton.h>
#include <proton/disposition.h>

#include <event2/event.h>
#include <event2/util.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct amqp_node;

typedef void (*amqp_node_send_cb)(struct amqp_node *node, uint64_t result, void *arg);
typedef void (*amqp_node_recv_cb)(struct amqp_node *node, const char *buf, size_t len, uint64_t *result, void *arg);
typedef void (*amqp_node_done_cb)(struct amqp_node *node, void *arg);

struct amqp_node *amqp_node_new(
    struct event_base *base,
    amqp_node_done_cb done_cb,
    void *arg);

void amqp_node_free(struct amqp_node *node);

void amqp_node_send(
    struct amqp_node *node, 
    const char *message,
    amqp_node_send_cb cb,
    void *arg);

void amqp_node_recv(
    struct amqp_node *node,
    amqp_node_recv_cb cb,
    void *arg);

void amqp_node_done(struct amqp_node *node);

#endif /* EXAMPLES_PROTON_AMQP_H */