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

#include <amqp.h>

static void amqp_send_cb(struct amqp_node *node, uint64_t result, void *arg)
{
    (void)node;
    (void)arg;
    if (result == PN_ACCEPTED)
        puts("Message accepted");
    else
        printf("Message not accepted(%llu)\n", (unsigned long long)result);
    amqp_node_done(node);
}

static void amqp_done_cb(struct amqp_node *node, void *arg)
{
    (void)node;
    struct event_base *base = (struct event_base*)arg;
    event_base_loopbreak(base);
}

int main(int argc, const char **argv)
{
    struct event_base *base = event_base_new();
    struct amqp_node *node;
    if (argc > 1)
    {
        node = amqp_node_new(base, amqp_done_cb, base);
        amqp_node_send(node, argv[1], amqp_send_cb, base);
        event_base_dispatch(base);
        amqp_node_free(node);
    }
    else
        fprintf(stderr, "Usage: %s <message>\n", argv[0]);
    event_base_free(base);
    return 0;
}