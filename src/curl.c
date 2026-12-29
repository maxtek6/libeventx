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

#include <eventx/curl.h>

#include <event2/event_struct.h>

#include <stdlib.h>

struct evcurl
{
    CURLM *multi;
    struct event timer_event;
    evcurl_cb cb;
    void *arg;
};

static void _evcurl_step(struct evcurl *handle, curl_socket_t sock, int bitmask)
{
    int unused;
    CURLMsg *msg;
    
    (void)curl_multi_socket_action(handle->multi, sock, bitmask, &unused);
    msg = curl_multi_info_read(handle->multi, &unused);
    while (msg) 
    {
        handle->cb(handle, msg, handle->arg);
        msg = curl_multi_info_read(handle->multi, &unused);
    }
}

static void _evcurl_event_cb(evutil_socket_t fd, short what, void *arg)
{
    struct evcurl *handle = (struct evcurl *)arg;
    int flags = ((what & EV_READ)  ? CURL_CSELECT_IN  : 0) |
                ((what & EV_WRITE) ? CURL_CSELECT_OUT : 0);
    _evcurl_step(handle, fd, flags);
}

static void _evcurl_timer_cb(evutil_socket_t fd, short what, void *arg)
{
    (void)fd;
    (void)what;
    _evcurl_step((struct evcurl *)arg, CURL_SOCKET_TIMEOUT, 0);
}

static int _evcurl_socket_function(CURL *easy, curl_socket_t s, int what, void *userp, void *socketp)
{
    struct evcurl *handle = (struct evcurl *)userp;
    struct event *ev = (struct event *)socketp;
    int result = 0;

    (void)easy;

    if (what != CURL_POLL_REMOVE)
    {
        short events = EV_PERSIST;
        if (what & CURL_POLL_IN) events |= EV_READ;
        if (what & CURL_POLL_OUT) events |= EV_WRITE;

        if (!ev)
        {
            ev = event_new(evcurl_get_base(handle), s, events, _evcurl_event_cb, handle);    
            curl_multi_assign(handle->multi, s, ev);
        }
        else
        {
            event_del(ev);
            event_assign(ev, evcurl_get_base(handle), s, events, _evcurl_event_cb, handle);
        }
        result = event_add(ev, NULL) == 0 ? 0 : -1;
    }
    else
    {
        event_del(ev);
        event_free(ev);
        curl_multi_assign(handle->multi, s, NULL);
    }
    return result;
}

static int _evcurl_timer_function(CURLM *multi, long timeout_ms, void *userp)
{
    struct evcurl *handle = (struct evcurl *)userp;
    (void)multi;
    if (timeout_ms >= 0)
    {
        const struct timeval tv = { timeout_ms / 1000, (timeout_ms % 1000) * 1000 };
        evtimer_add(&handle->timer_event, &tv);
    }
    else
    {
        evtimer_del(&handle->timer_event);
    }
    return 0;
}

struct evcurl *evcurl_new(struct event_base *base, evcurl_cb cb, void *arg)
{
    struct evcurl *handle = malloc(sizeof(struct evcurl));

    handle->multi = curl_multi_init();
    curl_multi_setopt(handle->multi, CURLMOPT_SOCKETFUNCTION, _evcurl_socket_function);
    curl_multi_setopt(handle->multi, CURLMOPT_SOCKETDATA, handle);
    curl_multi_setopt(handle->multi, CURLMOPT_TIMERFUNCTION, _evcurl_timer_function);
    curl_multi_setopt(handle->multi, CURLMOPT_TIMERDATA, handle);
    handle->cb = cb;
    handle->arg = arg;
    evtimer_assign(&handle->timer_event, base, _evcurl_timer_cb, handle);
    return handle;
}

void evcurl_free(struct evcurl *handle)
{
    curl_multi_cleanup(handle->multi);
    event_del(&handle->timer_event);
    free(handle);
}

struct event_base *evcurl_get_base(struct evcurl *handle)
{
    return handle->timer_event.ev_base;
}

CURLM *evcurl_get_multi_handle(struct evcurl *handle)
{
    return handle->multi;
}

CURLMcode evcurl_submit(struct evcurl *handle, CURL *easy)
{
    return curl_multi_add_handle(handle->multi, easy);
}

void evcurl_seen(struct evcurl *handle, CURLMsg *msg)
{
    (void)curl_multi_remove_handle(handle->multi, msg->easy_handle);
}