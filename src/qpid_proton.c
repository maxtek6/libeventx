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

#include <eventx/qpid_proton.h>

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include <event2/buffer.h>
#include <event2/event.h>
#include <event2/util.h>
#include <event2/watch.h>
#include <proton/connection_driver.h>

enum {
    EP_STARTED = 1u << 0, /* first service() has run: transport is bound */
    EP_BUSY = 1u << 1,    /* inside service(): defer evproton_free() */
    EP_FREED = 1u << 2,   /* evproton_free() called while busy */
    EP_CLOSED = 1u << 3,  /* PN_TRANSPORT_CLOSED delivered */
};

struct evproton {
    pn_connection_driver_t driver;
    struct bufferevent *bev;
    struct event *tick_timer;
    struct evwatch *prepare_watch;
    struct evutil_monotonic_timer *clock;
    evproton_cb event_cb;
    void *arg;
    bufferevent_event_cb bev_event_cb; /* the caller's, with its argument */
    void *bev_arg;
    pn_event_t *closed_event; /* PN_TRANSPORT_CLOSED, once taken */
    uint8_t flags;
};

static void service(struct evproton *ep);

/* ---- Buffers ----------------------------------------------------------- */

static size_t input_length(const struct evproton *ep)
{
    return evbuffer_get_length(bufferevent_get_input(ep->bev));
}

static size_t output_length(const struct evproton *ep)
{
    return evbuffer_get_length(bufferevent_get_output(ep->bev));
}

/* bufferevent -> Proton. Returns true if any bytes were consumed. */
static bool transfer_input(struct evproton *ep)
{
    struct evbuffer *input = bufferevent_get_input(ep->bev);
    pn_rwbytes_t space;
    int n;

    if (pn_connection_driver_read_closed(&ep->driver)) {
        evbuffer_drain(input, input_length(ep)); /* nobody wants it */
        return false;
    }
    space = pn_connection_driver_read_buffer(&ep->driver);
    if (!space.size || !input_length(ep)) return false;

    n = evbuffer_remove(input, space.start, space.size);
    if (n <= 0) return false;
    pn_connection_driver_read_done(&ep->driver, (size_t)n);
    return true;
}

/* Proton -> bufferevent. Returns true if any bytes were queued. Takes one
 * chunk at a time: the write callback asks for more once it has drained. */
static bool transfer_output(struct evproton *ep)
{
    struct evbuffer *output = bufferevent_get_output(ep->bev);
    pn_bytes_t pending;

    if (output_length(ep)) return false;

    pending = pn_connection_driver_write_buffer(&ep->driver);
    if (!pending.size) return false;

    if (evbuffer_add(output, pending.start, pending.size) != 0) return false;
    pn_connection_driver_write_done(&ep->driver, pending.size);
    return true;
}

/* ---- Engine ------------------------------------------------------------ */

/* PN_TRANSPORT_CLOSED tells the application it may free the bufferevent, so it
 * is held back while our last bytes are still queued there. It stays valid only
 * until Proton is next asked for an event, so none is requested while held. */
static void dispatch_events(struct evproton *ep)
{
    pn_event_t *event;

    while (!(ep->flags & EP_FREED) && !ep->closed_event &&
           (event = pn_connection_driver_next_event(&ep->driver))) {
        if (pn_event_type(event) == PN_TRANSPORT_CLOSED)
            ep->closed_event = event;
        else
            ep->event_cb(ep, event, ep->arg);
    }

    if (ep->closed_event && !(ep->flags & (EP_FREED | EP_CLOSED)) &&
        !output_length(ep)) {
        ep->flags |= EP_CLOSED;
        ep->event_cb(ep, ep->closed_event, ep->arg);
    }
}

/* Monotonic milliseconds; never 0, which Proton treats specially. */
static pn_timestamp_t monotonic_ms(struct evproton *ep)
{
    struct timeval tv;

    evutil_gettime_monotonic(ep->clock, &tv);
    return (pn_timestamp_t)tv.tv_sec * 1000 + tv.tv_usec / 1000 + 1;
}

/* Runs Proton's idle timeout and heartbeats, and schedules the next run. */
static void tick(struct evproton *ep)
{
    pn_timestamp_t now = monotonic_ms(ep);
    pn_timestamp_t deadline = pn_transport_tick(ep->driver.transport, now);
    pn_timestamp_t delay = deadline > now ? deadline - now : 0;
    struct timeval tv;

    if (!deadline) {
        evtimer_del(ep->tick_timer);
        return;
    }
    tv.tv_sec = (long)(delay / 1000);
    tv.tv_usec = (long)(delay % 1000) * 1000;
    evtimer_add(ep->tick_timer, &tv);
}

/* Once both sides have closed (or Proton failed) and our last bytes have left,
 * closes Proton's read side without waiting for the peer's EOF, so that
 * PN_TRANSPORT_CLOSED is delivered. Returns true if this call closed it. */
static bool close_input(struct evproton *ep)
{
    pn_connection_driver_t *driver = &ep->driver;

    if (pn_connection_driver_read_closed(driver) ||
        !pn_connection_driver_write_closed(driver) || output_length(ep))
        return false;
    if (!(pn_connection_state(driver->connection) & PN_REMOTE_CLOSED) &&
        !pn_condition_is_set(pn_transport_condition(driver->transport)))
        return false;

    pn_connection_driver_read_close(driver);
    return true;
}

/* ---- Lifecycle --------------------------------------------------------- */

static void destroy(struct evproton *ep)
{
    if (ep->prepare_watch) evwatch_free(ep->prepare_watch);
    if (ep->tick_timer) event_free(ep->tick_timer);
    if (ep->clock) evutil_monotonic_timer_free(ep->clock);
    pn_connection_driver_destroy(&ep->driver);
    free(ep);
}

/* Does all pending work: events, input, timers and output. */
static void service(struct evproton *ep)
{
    bool progress;

    ep->flags |= EP_BUSY;
    do {
        /* Events first: the transport is bound after PN_CONNECTION_INIT. */
        dispatch_events(ep);
        if (ep->flags & EP_FREED) break;

        progress = transfer_input(ep);
        tick(ep);
        progress |= transfer_output(ep);
        progress |= close_input(ep);
    } while (progress || (!ep->closed_event &&
                          pn_connection_driver_has_event(&ep->driver)));
    ep->flags &= (uint8_t)~EP_BUSY;
    ep->flags |= EP_STARTED;

    if (ep->flags & EP_FREED) destroy(ep);
}

/* ---- libevent callbacks ------------------------------------------------ */

static void on_read(struct bufferevent *bev, void *arg)
{
    (void)bev;
    service(arg);
}

static void on_write(struct bufferevent *bev, void *arg)
{
    (void)bev;
    service(arg);
}

/* Passes events to the caller's callback. Needed only because a bufferevent's
 * three callbacks share one argument. */
static void on_bev_event(struct bufferevent *bev, short what, void *arg)
{
    struct evproton *ep = arg;

    ep->bev_event_cb(bev, what, ep->bev_arg); /* may free ep: must be last */
}

static void on_tick(evutil_socket_t fd, short what, void *arg)
{
    (void)fd;
    (void)what;
    service(arg);
}

/* Runs just before the loop polls, to send what the application produced
 * outside event_cb. It only queues output: that schedules the bufferevent's
 * write, and on_write does the rest. */
static void on_prepare(struct evwatch *watch,
                       const struct evwatch_prepare_cb_info *info, void *arg)
{
    struct evproton *ep = arg;
    (void)watch;
    (void)info;

    if (ep->flags & EP_STARTED) transfer_output(ep);
}

/* ---- Public API -------------------------------------------------------- */

/* Takes over the read and write callbacks; events still reach the caller. */
static bool attach(struct evproton *ep)
{
    bufferevent_getcb(ep->bev, NULL, NULL, &ep->bev_event_cb, &ep->bev_arg);
    bufferevent_setcb(ep->bev, on_read, on_write, on_bev_event, ep);
    return bufferevent_enable(ep->bev, EV_READ | EV_WRITE) == 0;
}

static void detach(struct evproton *ep)
{
    bufferevent_setcb(ep->bev, NULL, NULL, ep->bev_event_cb, ep->bev_arg);
}

struct evproton *evproton_new(struct bufferevent *bev,
                              evproton_cb event_cb, void *arg)
{
    struct event_base *base = bufferevent_get_base(bev);
    struct evproton *ep = calloc(1, sizeof(*ep));

    if (!ep) return NULL;
    ep->bev = bev;
    ep->event_cb = event_cb;
    ep->arg = arg;

    if (pn_connection_driver_init(&ep->driver, NULL, NULL) != 0) {
        free(ep);
        return NULL;
    }
    ep->tick_timer = evtimer_new(base, on_tick, ep);
    ep->prepare_watch = evwatch_prepare_new(base, on_prepare, ep);
    ep->clock = evutil_monotonic_timer_new();
    if (!ep->tick_timer || !ep->prepare_watch || !ep->clock ||
        evutil_configure_monotonic_time(ep->clock, 0) != 0) {
        destroy(ep);
        return NULL;
    }
    if (!attach(ep)) {
        detach(ep);
        destroy(ep);
        return NULL;
    }
    /* First service() runs from the loop, after the caller has configured. */
    event_active(ep->tick_timer, EV_TIMEOUT, 0);
    return ep;
}

void evproton_free(struct evproton *ep)
{
    if (!ep || (ep->flags & EP_FREED)) return;

    detach(ep);
    if (ep->flags & EP_BUSY)
        ep->flags |= EP_FREED; /* service() will destroy it */
    else
        destroy(ep);
}

struct bufferevent *evproton_get_bufferevent(struct evproton *ep)
{
    return ep->bev;
}

pn_connection_t *evproton_get_connection(struct evproton *ep)
{
    return ep->driver.connection;
}

pn_transport_t *evproton_get_transport(struct evproton *ep)
{
    return ep->driver.transport;
}