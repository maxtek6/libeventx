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

#include <eventx/evares.h>
#include <event2/event_struct.h>

#include <stdlib.h>
#include <string.h>

struct event_tree_node
{
    struct event ev;
    struct event_tree_node *parent;
    struct event_tree_node *left;
    struct event_tree_node *right;
};

struct evares 
{
    struct event timer;
    struct event_tree_node *root;
    ares_channel_t *channel;
};

static void _evares_reset_timer(struct evares *ev)
{
    struct timeval tv;
    struct timeval *tvp;
    tvp = ares_timeout(ev->channel, NULL, &tv);
    if (tvp)
        evtimer_add(&ev->timer, tvp);
    else
        evtimer_del(&ev->timer);
}

static void _evares_timer_cb(evutil_socket_t fd, short what, void *arg)
{
    struct evares *ev = (struct evares *)arg;
    ares_process_fd(ev->channel, ARES_SOCKET_BAD, ARES_SOCKET_BAD);
    _evares_reset_timer(ev);
}

static void _evares_io_cb(evutil_socket_t fd, short what, void *arg)
{
    struct evares *ev = (struct evares *)arg;
    ares_process_fd(ev->channel, (what & EV_READ) ? fd : ARES_SOCKET_BAD, (what & EV_WRITE) ? fd : ARES_SOCKET_BAD);
    _evares_reset_timer(ev);
}

struct event_tree_node *_event_tree_node_find(struct event_tree_node *iter, evutil_socket_t fd)
{
    struct event_tree_node *node = NULL;
    while (iter && !node)
    {
        if (fd < iter->ev.ev_fd)
            iter = iter->left;
        else if (fd > iter->ev.ev_fd)
            iter = iter->right;
        else
            node = iter;
    }
    return node;
}

void _event_tree_node_insert(struct event_tree_node **root, struct event_tree_node *node)
{
    struct event_tree_node *parent = NULL;
    struct event_tree_node *iter = *root;
    while (iter)
    {
        parent = iter;
        if (node->ev.ev_fd < iter->ev.ev_fd)
            iter = iter->left;
        else
            iter = iter->right;
    }
    node->parent = parent;
    node->left = node->right = NULL;
    if (!parent)
        *root = node;
    else if (node->ev.ev_fd < parent->ev.ev_fd)
        parent->left = node;
    else
        parent->right = node;
}

void _event_tree_node_push(
    struct event_tree_node **root, 
    struct event_base *base, evutil_socket_t fd, 
    short what, void *arg)
{
    struct event_tree_node *node = _event_tree_node_find(*root, fd);
    if (node)
    {
        event_assign(&node->ev, base, fd, what, _evares_io_cb, arg);
    }
    else
    {
        node = malloc(sizeof(struct event_tree_node));
        event_assign(&node->ev, base, fd, what, _evares_io_cb, arg);
        _event_tree_node_insert(root, node);
    }
    event_add(&node->ev, NULL);
}

void _event_tree_node_pop(struct event_tree_node **root, evutil_socket_t fd)
{
    struct event_tree_node *node = _event_tree_node_find(*root, fd);
    if (node)
    {
        event_del(&node->ev);
        if (node->parent)
        {
            if (node->parent->left == node)
                node->parent->left = NULL;
            else if (node->parent->right == node)
                node->parent->right = NULL;
        }
        else
        {
            *root = NULL;
        }
        free(node);
    }
}

static void _evares_sock_state_cb(void *data, ares_socket_t fd, int read, int write)
{
    struct evares *ev = data;
    if (read || write)
        _event_tree_node_push(&ev->root, ev->timer.ev_base, fd, (read ? EV_READ : 0) | (write ? EV_WRITE : 0), ev);
    else
        _event_tree_node_pop(&ev->root, fd);
}

struct evares *evares_new(struct event_base *base, const struct ares_options *options, int optmask)
{
    struct ares_options opts;
    struct evares *ev = malloc(sizeof(struct evares));
    evtimer_assign(&ev->timer, base, _evares_timer_cb, ev);
    if (options)
        memcpy(&opts, options, sizeof(struct ares_options));
    ev->root = NULL;
    opts.sock_state_cb = _evares_sock_state_cb;
    opts.sock_state_cb_data = ev;
    optmask |= ARES_OPT_SOCK_STATE_CB;
    if (ares_init_options(&ev->channel, &opts, optmask) != ARES_SUCCESS)
    {
        free(ev);
        ev = NULL;
    }
    return ev;
}

void evares_free(struct evares *ev)
{
    if (ev)
    {
        ares_destroy(ev->channel);
        evtimer_del(&ev->timer);
        while (ev->root)
        {
            _event_tree_node_pop(&ev->root, ev->root->ev.ev_fd);
        }
        free(ev);
    }
}

struct event_base *evares_get_base(struct evares *ev)
{
    return ev->timer.ev_base;
}

ares_channel_t *evares_get_channel(struct evares *ev)
{
    return ev->channel;
}