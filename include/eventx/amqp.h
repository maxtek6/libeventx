#ifndef EVENTX_EVAMQP_H
#define EVENTX_EVAMQP_H

#include <event2/bufferevent.h>
#include <rabbitmq-c/amqp.h>

#ifdef __cplusplus
extern "C" {
#endif

struct evamqp_connection;

typedef void (*evamqp_frame_cb)(struct evamqp_connection *conn, const amqp_frame_t *frame, void *arg);

struct evamqp_connection *evamqp_connection_new(struct bufferevent *bev, evamqp_frame_cb cb, void *arg);

void evamqp_connection_free(struct evamqp_connection *conn);

int evamqp_connection_send(struct evamqp_connection *conn, const amqp_frame_t *frame);

#ifdef __cplusplus
}
#endif

#endif // EVENTX_EVAMQP_H