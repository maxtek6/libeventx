#include <amqp.h>

#include <eventx/qpid_proton.h>

#include <proton/condition.h>
#include <proton/delivery.h>
#include <proton/disposition.h>
#include <proton/link.h>
#include <proton/message.h>
#include <proton/sasl.h>
#include <proton/session.h>
#include <proton/terminus.h>

enum amqp_node_type
{
    AMQP_NODE_TYPE_NULL,
    AMQP_NODE_TYPE_SENDER,
    AMQP_NODE_TYPE_RECEIVER
};

struct amqp_node
{
    enum amqp_node_type type;
    union
    {
        amqp_node_send_cb send_;
        amqp_node_recv_cb recv_;
    } cb;
    union
    {
        const char *cstr;
        char *str;
    } buf;
    size_t len;
    void *arg;

    amqp_node_done_cb done_cb;
    void *done_arg;

    pn_link_t *link;

    struct evproton *evp;
};

static void _open_session(struct amqp_node *node, pn_connection_t *conn)
{
    pn_session_t *session = pn_session(conn);
    pn_terminus_t *terminus = NULL;
    pn_session_open(session);

    if (node->type == AMQP_NODE_TYPE_SENDER)
    {
        node->link = pn_sender(session, "amqp-sender");
        terminus = pn_link_target(node->link);
    }
    else if (node->type == AMQP_NODE_TYPE_RECEIVER)
    {
        node->link = pn_receiver(session, "amqp-receiver");
        terminus = pn_link_source(node->link);
    }

    if (node->link && terminus)
    {
        pn_terminus_set_address(terminus, "/queues/libeventx-example");
        pn_link_open(node->link);
        if (node->type == AMQP_NODE_TYPE_RECEIVER)
        {
            pn_link_flow(node->link, 10);
        }
    }
}

static void _send_message(struct amqp_node *node)
{
    pn_message_t *message;
    if (node->type == AMQP_NODE_TYPE_SENDER && node->buf.cstr)
    {
        message = pn_message();
        pn_data_put_string(pn_message_body(message), pn_bytes(node->len, node->buf.cstr));
        pn_delivery(node->link, pn_dtag("1", 1));
        pn_message_send(message, node->link, NULL);
        pn_message_free(message);
        node->buf.cstr = NULL;
    }
}

static pn_message_t *_recv_message(struct amqp_node *node, pn_delivery_t *delivery)
{
    pn_message_t *result = NULL;
    if (pn_delivery_readable(delivery))
    {
        if (!pn_delivery_aborted(delivery))
        {
            if (!pn_delivery_partial(delivery))
            {
                node->len = pn_delivery_pending(delivery);
                node->buf.str = malloc(node->len);
                result = pn_message();
                node->len = pn_link_recv(node->link, &node->buf.str[0], node->len);
                pn_message_decode(result, &node->buf.str[0], node->len);
                pn_data_rewind(pn_message_body(result));
                free(node->buf.str);
                node->len = 0;
                node->buf.str = NULL;
            }
        }
        else
        {
            pn_delivery_settle(delivery);
            pn_link_flow(node->link, 1);
        }
    }
    return result;
}

static void _handle_delivery(struct amqp_node *node, pn_event_t *event)
{
    if (node->type == AMQP_NODE_TYPE_SENDER)
    {
        pn_delivery_t *delivery = pn_event_delivery(event);
        uint64_t result = pn_delivery_remote_state(delivery);
        node->cb.send_(node, result, node->arg);
        pn_delivery_settle(delivery);
    }
    else if (node->type == AMQP_NODE_TYPE_RECEIVER)
    {
        pn_delivery_t *delivery = pn_link_current(node->link);
        pn_message_t *message = _recv_message(node, delivery);
        if (message)
        {
            pn_data_t *body = pn_message_body(message);
            if (pn_data_next(body) && pn_data_type(body) == PN_STRING)
            {
                pn_bytes_t bytes = pn_data_get_string(body);
                uint64_t result;
                node->cb.recv_(node, bytes.start, bytes.size, &result, node->arg);
                pn_delivery_update(delivery, result);
                pn_delivery_settle(delivery);
                pn_link_flow(node->link, 1);
            }
            pn_message_free(message);
        }
    }
}

static void _evproton_cb(struct evproton *ep, pn_event_t *event, void *arg)
{
    struct amqp_node *node = arg;
    switch (pn_event_type(event))
    {
    case PN_CONNECTION_INIT:
        _open_session(node, pn_event_connection(event));
        break;
    case PN_LINK_FLOW:
        _send_message(node);
        break;
    case PN_DELIVERY:
        _handle_delivery(node, event);
        break;
    case PN_LINK_REMOTE_CLOSE:
    case PN_SESSION_REMOTE_CLOSE:
    case PN_CONNECTION_REMOTE_CLOSE:
        amqp_node_done(node);
        break;
    case PN_TRANSPORT_CLOSED:
        node->done_cb(node, node->done_arg);
        break;
    default:
        break;
    }
}

static void _bev_callback(struct bufferevent *bev, short what, void *ctx)
{
    struct amqp_node *node = ctx;
    if (what & BEV_EVENT_CONNECTED)
    {
        node->evp = evproton_new(bev, _evproton_cb, node);
        pn_sasl_t *sasl = pn_sasl(evproton_get_transport(node->evp));
        pn_sasl_set_allow_insecure_mechs(sasl, true);
        pn_sasl_allowed_mechs(sasl, "PLAIN");
        pn_connection_t *conn = evproton_get_connection(node->evp);
        if (node->type == AMQP_NODE_TYPE_SENDER)
            pn_connection_set_container(conn, "amqp-send");
        else if (node->type == AMQP_NODE_TYPE_RECEIVER)
            pn_connection_set_container(conn, "amqp-recv");
        else
            pn_connection_set_container(conn, "amqp-null");
        pn_connection_set_hostname(conn, "loopback");
        pn_connection_set_user(conn, "user");
        pn_connection_set_password(conn, "my-secret-password");
        pn_connection_open(conn);
    }
    else
    {
        amqp_node_done(node);
    }
}

struct amqp_node *amqp_node_new(
    struct event_base *base,
    amqp_node_done_cb done_cb,
    void *arg)
{
    const static char *addr_str = "127.0.0.1:5672";
    struct sockaddr_in addr;
    int socklen = sizeof(addr);

    struct amqp_node *node = calloc(1, sizeof(struct amqp_node));
    node->type = AMQP_NODE_TYPE_NULL;
    node->done_cb = done_cb;
    node->done_arg = arg;
    node->evp = NULL;

    struct bufferevent *bev = bufferevent_socket_new(base, -1, BEV_OPT_CLOSE_ON_FREE);
    evutil_parse_sockaddr_port(addr_str, (struct sockaddr *)&addr, &socklen);
    bufferevent_setcb(bev, NULL, NULL, _bev_callback, node);
    bufferevent_socket_connect(bev, (struct sockaddr *)&addr, socklen);
    return node;
}

void amqp_node_free(struct amqp_node *node)
{
    struct bufferevent *bev = evproton_get_bufferevent(node->evp);
    free(node);
    free(node->evp);
    bufferevent_free(bev);
}

void amqp_node_send(
    struct amqp_node *node,
    const char *message,
    amqp_node_send_cb cb,
    void *arg)
{
    node->type = AMQP_NODE_TYPE_SENDER;
    node->cb.send_ = cb;
    node->arg = arg;
    node->buf.cstr = message;
    node->len = strlen(message);
}

void amqp_node_recv(
    struct amqp_node *node,
    amqp_node_recv_cb cb,
    void *arg)
{
    node->type = AMQP_NODE_TYPE_RECEIVER;
    node->cb.recv_ = cb;
    node->arg = arg;
    node->len = 0;
}

void amqp_node_done(struct amqp_node *node)
{
    pn_connection_close(evproton_get_connection(node->evp));
}