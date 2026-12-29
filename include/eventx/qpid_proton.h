#ifndef EVENTX_QPID_PROTON_H
#define EVENTX_QPID_PROTON_H

#ifdef __cplusplus
extern "C" {
#endif

#include <event2/bufferevent.h>
#include <proton/connection.h>
#include <proton/event.h>
#include <proton/transport.h>

struct evproton;

typedef void (*evproton_cb)(struct evproton *ep, pn_event_t *event, void *arg);

struct evproton *evproton_new(struct bufferevent *bev, evproton_cb event_cb, void *arg);

void evproton_free(struct evproton *ep);

struct bufferevent *evproton_get_bufferevent(struct evproton *ep);

pn_connection_t *evproton_get_connection(struct evproton *ep);

pn_transport_t *evproton_get_transport(struct evproton *ep);

#ifdef __cplusplus
}
#endif

#endif // EVENTX_QPID_PROTON_H