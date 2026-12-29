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

#include <event2/event.h>
#include <event2/event_struct.h>

#include <signal.h>

static void recv_cb(struct amqp_node *node, const char *buf, size_t len, uint64_t *result, void *arg)
{
    (void)node;
    (void)arg;
    printf("Received message: %.*s\n", (int)len, buf);
    *result = PN_ACCEPTED;
}

static void done_cb(struct amqp_node *node, void *arg)
{
    (void)node;
    struct event_base *base = (struct event_base*)arg;
    event_base_loopbreak(base);
}

static void signal_cb(evutil_socket_t sig, short events, void *arg)
{
    (void)events;
    printf("signal received: %d\n", (int)sig);
    struct amqp_node *node = (struct amqp_node*)arg;
    amqp_node_done(node);
}

int main()
{
    struct event sigint_event;
    struct event sigterm_event;
    struct event_base *base = event_base_new();
    struct amqp_node *node = amqp_node_new(base, done_cb, base);
    
    evsignal_assign(&sigint_event, base, SIGINT, signal_cb, node);
    evsignal_assign(&sigterm_event, base, SIGTERM, signal_cb, node);
    amqp_node_recv(node, recv_cb, NULL);

    event_add(&sigint_event, NULL);
    event_add(&sigterm_event, NULL);
    event_base_dispatch(base);
    
    amqp_node_free(node);
    event_base_free(base);
    return 0;
}