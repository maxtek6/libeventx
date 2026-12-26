#include <eventx/qpid_proton.h>

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <event2/buffer.h>
#include <event2/event.h>
#include <event2/util.h>
#include <event2/watch.h>
#include <proton/connection_driver.h>

#define INPUT_HIGH_WATERMARK (64 * 1024)
#define DRAIN_TIMEOUT_SECONDS 10 /* for a peer that has stopped reading */

enum {
    EP_STARTED = 1u << 0,  /* first service() has run: transport is bound */
    EP_BUSY = 1u << 1,     /* inside service(): defer evproton_free() */
    EP_FREED = 1u << 2,    /* evproton_free() called while busy */
    EP_EOF = 1u << 3,      /* peer sent EOF; input may still be buffered */
    EP_BROKEN = 1u << 4,   /* bufferevent failed: output will never drain */
    EP_DRAINING = 1u << 5, /* drain timeout armed */
    EP_CLOSED = 1u << 6,   /* close_cb delivered */
};

struct evproton {
    pn_connection_driver_t driver;
    struct bufferevent *bev;
    struct event *tick_timer;
    struct evwatch *prepare_watch;
    struct evutil_monotonic_timer *clock;
    evproton_event_cb event_cb;
    evproton_close_cb close_cb;
    void *arg;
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

    if ((ep->flags & EP_BROKEN) || output_length(ep)) return false;

    pending = pn_connection_driver_write_buffer(&ep->driver);
    if (!pending.size) return false;

    if (evbuffer_add(output, pending.start, pending.size) != 0) return false;
    pn_connection_driver_write_done(&ep->driver, pending.size);
    return true;
}

/* ---- Engine ------------------------------------------------------------ */

static void dispatch_events(struct evproton *ep)
{
    pn_event_t *event;

    while (!(ep->flags & EP_FREED) &&
           (event = pn_connection_driver_next_event(&ep->driver)))
        ep->event_cb(ep, event, ep->arg);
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

/* True once there is nothing left to say and the AMQP exchange is over. */
static bool exchange_complete(const struct evproton *ep)
{
    pn_connection_driver_t *driver = (pn_connection_driver_t *)&ep->driver;

    return pn_connection_driver_write_closed(driver) &&
           ((ep->flags & EP_BROKEN) || !output_length(ep)) &&
           ((pn_connection_state(driver->connection) & PN_REMOTE_CLOSED) ||
            pn_condition_is_set(pn_transport_condition(driver->transport)));
}

/* Closes Proton's read side when no more input is coming or needed. We do not
 * wait for the peer's EOF: a bufferevent cannot be half closed portably.
 * Returns true if the read side was closed by this call. */
static bool close_input(struct evproton *ep)
{
    bool peer_finished = (ep->flags & EP_EOF) && !input_length(ep);

    if (pn_connection_driver_read_closed(&ep->driver)) return false;
    if (!peer_finished && !exchange_complete(ep)) return false;

    pn_connection_driver_read_close(&ep->driver);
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

static void start_drain_timeout(struct evproton *ep)
{
    struct timeval tv = {DRAIN_TIMEOUT_SECONDS, 0};

    if (ep->flags & EP_DRAINING) return;
    ep->flags |= EP_DRAINING;
    bufferevent_set_timeouts(ep->bev, NULL, &tv);
}

/* Proton is finished; report it once our output has left. */
static void finish(struct evproton *ep)
{
    evtimer_del(ep->tick_timer);

    if (!(ep->flags & EP_BROKEN) && output_length(ep)) {
        start_drain_timeout(ep);
    } else if (!(ep->flags & EP_CLOSED)) {
        ep->flags |= EP_CLOSED;
        ep->close_cb(ep, ep->arg); /* may free ep: must be last */
    }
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
    } while (progress || pn_connection_driver_has_event(&ep->driver));
    ep->flags &= (uint8_t)~EP_BUSY;
    ep->flags |= EP_STARTED;

    if (ep->flags & EP_FREED)
        destroy(ep);
    else if (pn_connection_driver_finished(&ep->driver))
        finish(ep);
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

static void on_error(struct evproton *ep)
{
    int error = EVUTIL_SOCKET_ERROR();

    ep->flags |= EP_BROKEN;
    if (pn_connection_driver_finished(&ep->driver)) return;

    pn_connection_driver_errorf(&ep->driver, "proton:io",
                                "bufferevent failed: %s",
                                evutil_socket_error_to_string(error));
    pn_connection_driver_close(&ep->driver);
}

static void on_eof(struct evproton *ep)
{
    ep->flags |= EP_EOF;
    start_drain_timeout(ep);
}

static void on_bev_event(struct bufferevent *bev, short what, void *arg)
{
    struct evproton *ep = arg;
    (void)bev;

    if (what & (BEV_EVENT_ERROR | BEV_EVENT_TIMEOUT))
        on_error(ep);
    else if (what & BEV_EVENT_EOF)
        on_eof(ep);
    service(ep);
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

    if ((ep->flags & EP_STARTED) && !(ep->flags & EP_CLOSED))
        transfer_output(ep);
}

static bool attach(struct evproton *ep)
{
    bufferevent_setcb(ep->bev, on_read, on_write, on_bev_event, ep);
    return bufferevent_enable(ep->bev, EV_READ | EV_WRITE) == 0;
}

/* Leaves writing enabled so that already queued output can still be sent. */
static void detach(struct evproton *ep)
{
    bufferevent_setcb(ep->bev, NULL, NULL, NULL, NULL);
    bufferevent_disable(ep->bev, EV_READ);
}

struct evproton *evproton_new(struct bufferevent *bev,
                              evproton_event_cb event_cb,
                              evproton_close_cb close_cb, void *arg)
{
    struct event_base *base = bufferevent_get_base(bev);
    struct evproton *ep = calloc(1, sizeof(*ep));

    ep->bev = bev;
    ep->event_cb = event_cb;
    ep->close_cb = close_cb;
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