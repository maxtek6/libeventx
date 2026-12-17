#ifndef EVENTX_EVAMQP_H
#define EVENTX_EVAMQP_H

#include <event2/bufferevent.h>
#include <rabbitmq-c/amqp.h>
#include <rabbitmq-c/export.h>
#include <rabbitmq-c/tcp_socket.h>


#ifdef __cplusplus
extern "C" {
#endif

struct evamqp_options
{
    const char *vhost;
    int channel_max;
    int frame_max;
    int heartbeat;
};
struct evamqp_connection;
struct evamqp_channel;

typedef void (*evamqp_connection_rpc_cb)(struct evamqp_connection *conn, const amqp_rpc_reply_t *reply, void *arg);
typedef void (*evamqp_channel_rpc_cb)(struct evamqp_channel *channel, const amqp_rpc_reply_t *reply, void *arg);

struct evamqp_connection *evamqp_connection_new(struct bufferevent *bev);

void evamqp_connection_free(struct evamqp_connection *conn);

void evamqp_connection_login(
    struct evamqp_connection *conn,
    const struct evamqp_options *options,
    const char *username, const char *password,
    evamqp_connection_rpc_cb cb, void *arg);

struct evamqp_channel *evamqp_channel_new(struct evamqp_connection *conn, int channel_id);

void evamqp_channel_free(struct evamqp_channel *channel);

int evamqp_channel_open(struct evamqp_channel *channel, evamqp_channel_rpc_cb cb, void *arg);



#ifdef __cplusplus
}
#endif

#endif // EVENTX_EVAMQP_H