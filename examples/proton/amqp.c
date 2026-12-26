#include <amqp.h>
#include <event2/event_struct.h>
#include <event2/util.h>

enum amqp_node_type
{
    AMQP_NODE_TYPE_NULL,
    AMQP_NODE_TYPE_SENDER,
    AMQP_NODE_TYPE_RECEIVER
};

struct amqp_sender
{
    pn_message_t *msg;
    struct event timer;
};

struct amqp_receiver
{

    pn_message_t *msg;
};

struct amqp_node
{
    enum amqp_node_type type;
    struct evproton *ev;
    pn_link_t *link;
};

static void amqp_evproton_event_cb(struct evproton *ev, pn_event_t *event, void *arg)
{

}

static void amqp_node_bev_cb(struct bufferevent *bev, short events, void *arg)
{
    struct amqp_node *node = arg;
    const char *container_name;
    if (node->type == AMQP_NODE_TYPE_SENDER)
    {
        container_name = "amqp-example-send";
    }
    else if (node->type == AMQP_NODE_TYPE_RECEIVER)
    {
        container_name = "amqp-example-recv";
    }
    else
    {
        // hopefully this is unreachable
        container_name = "amqp-example";
    }

    if (events & BEV_EVENT_CONNECTED) 
    {
        node->ev = evproton_new(bev, NULL, NULL, NULL);
        pn_connection_t *conn = evproton_get_connection(node->ev);
        pn_connection_set_container(conn, container_name);
        pn_connection_set_hostname(conn, "localhost");
        pn_connection_set_user(conn, "user");
        pn_connection_set_password(conn, "my-secret-password");
        pn_connection_open(conn);
    }
    else
    {
        event_base_loopbreak(bufferevent_get_base(bev));
    }
}

static void amqp_node_connect(struct amqp_node *node, struct bufferevent *bev)
{
    struct sockaddr_storage addr;
    int addrlen = sizeof(addr);
    (void)evutil_parse_sockaddr_port("127.0.0.1:5672", (struct sockaddr *)&addr, &addrlen);
    bufferevent_setcb(bev, NULL, NULL, amqp_node_bev_cb, node);
    bufferevent_socket_connect(bev, (struct sockaddr *)&addr, addrlen);
}

struct amqp_node *amqp_node_new(struct event_base *base)
{
    struct amqp_node *node = calloc(1, sizeof(*node));
    struct bufferevent *bev = bufferevent_socket_new(base, -1, BEV_OPT_CLOSE_ON_FREE);
    amqp_node_connect(node, bev);
    return node;
}