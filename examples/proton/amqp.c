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

#include <eventx/qpid_proton.h>

#include <proton/condition.h>
#include <proton/delivery.h>
#include <proton/disposition.h>
#include <proton/link.h>
#include <proton/message.h>
#include <proton/sasl.h>
#include <proton/session.h>
#include <proton/terminus.h>

/**
 * There is enough overlap in how the sender and receiver connect and 
 * receive events that we can use a single type to represent both.
 */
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
        // the sender will just use arv[1] for its buffer
        const char *cstr;
        // the receiver will malloc and free this buffer
        char *str;
    } buf;
    size_t len;
    void *arg;

    amqp_node_done_cb done_cb;
    void *done_arg;

    // TODO: I think we can remove this
    pn_link_t *link;

    // TODO: There is probably a way to pass this around through callbacks
    struct evproton *evp;
};

/**
 * This is called after we have connected over TCP and established a proton 
 * connection. It is not clear where the `amqp-sender` or `amqp-receiver` shows 
 * up in the RabbitMQ management interface, but from what I can tell it corresponds 
 * to something worth tracking, so they have different names.
 */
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
        /**
         * The address corresponds to the queue name in RabbitMQ, it will probably 
         * bind to something different if we are using Service Bus or another AMQP 
         * broker, since RabbitMQ is not natively an AMQP 1.0 broker. Not sure if 
         * it can be created on the fly, but the example tells the user to create 
         * it beforehand.
         */
        pn_terminus_set_address(terminus, "/queues/libeventx-example");
        pn_link_open(node->link);
        if (node->type == AMQP_NODE_TYPE_RECEIVER)
        {
            /**
             * Receivers get a certain number of credits up front to control 
             * the flow of incoming messages. Senders get credits from the broker, 
             * so we don't want to give them any upfront credits.
             */
            pn_link_flow(node->link, 10);
        }
    }
}

/**
 * This is triggered on PN_LINK_FLOW, and is only relevant to the sender.
 */
static void _send_message(struct amqp_node *node)
{
    pn_message_t *message;
    if (node->type == AMQP_NODE_TYPE_SENDER && pn_link_credit(node->link) > 0 && node->buf.cstr)
    {
        message = pn_message();
        pn_data_put_string(pn_message_body(message), pn_bytes(node->len, node->buf.cstr));
        pn_delivery(node->link, pn_dtag("1", 1));
        pn_message_send(message, node->link, NULL);
        pn_message_free(message);
        /**
         * Clear the buffer so we know not to send it again when the sender gets more credit. In 
         * the case of a persistent sender node, more complex logic will probably be required, but 
         * for this example it's a one-shot send and then exit so we just clear it and call it a 
         * day.
         */
        node->buf.cstr = NULL;
    }
}

/**
 * This is for handling deliveries on the receiver side. It will only return a full message 
 * if it has been fully received and not aborted.
 */
static pn_message_t *_recv_message(struct amqp_node *node, pn_delivery_t *delivery)
{
    pn_message_t *result = NULL;
    if (pn_delivery_readable(delivery))
    {
        if (!pn_delivery_aborted(delivery))
        {
            if (!pn_delivery_partial(delivery))
            {
                /**
                 * If a full message is available, we allocate check the pending size and 
                 * allocate the buffer.
                 */
                node->len = pn_delivery_pending(delivery);
                node->buf.str = malloc(node->len);
                result = pn_message();
                // not sure if pn_link_recv will ever deliver a size smaller than pending
                node->len = pn_link_recv(node->link, node->buf.str, node->len);
                /**
                 * Decode the message and move the pointer to the start of the body. I am assuming 
                 * this rewind() exists because messages are supposed to be buffered incrementally, 
                 * but for simplicity we wait until the whole message is available.
                 */
                pn_message_decode(result, node->buf.str, node->len);
                pn_data_rewind(pn_message_body(result));
                
                // clear the read buffer, since the message copies the data.
                free(node->buf.str);
                node->len = 0;
                node->buf.str = NULL;
            }
        }
        else
        {
            // move things along if the delivery was aborted
            pn_delivery_settle(delivery);
            pn_link_flow(node->link, 1);
        }
    }
    return result;
}

/**
 * Handle a PN_DELIVERY event for the given AMQP node.
 */
static void _handle_delivery(struct amqp_node *node, pn_event_t *event)
{
    if (node->type == AMQP_NODE_TYPE_SENDER)
    {
        /**
         * The sender will get PN_ACCEPTED or another status from 
         * the broker.
         */
        pn_delivery_t *delivery = pn_event_delivery(event);
        uint64_t result = pn_delivery_remote_state(delivery);
        node->cb.send_(node, result, node->arg);
        pn_delivery_settle(delivery);
    }
    else if (node->type == AMQP_NODE_TYPE_RECEIVER)
    {
        /**
         * The receiver will be notified that a specific link has a 
         * message available, either partial or full.
         */
        pn_delivery_t *delivery = pn_link_current(node->link);
        pn_message_t *message = _recv_message(node, delivery);
        if (message)
        {
            // Grab the body of the message and pass it to the callback
            pn_data_t *body = pn_message_body(message);
            if (pn_data_next(body) && pn_data_type(body) == PN_STRING)
            {
                pn_bytes_t bytes = pn_data_get_string(body);
                uint64_t result;
                node->cb.recv_(node, bytes.start, bytes.size, &result, node->arg);
                // tell the broker we are done with this message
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
        /**
         * The TCP connection has been established, so we can now set up the AMQP 
         * connection layer. If this works the way we want it to, it will pass a 
         * PN_CONNECTION_INIT event.
         */
        node->evp = evproton_new(bev, _evproton_cb, node);
        /**
         * By default we aren't supposed to send a username and password over a 
         * plaintext connection, but for this example we enable it.
         */
        pn_sasl_t *sasl = pn_sasl(evproton_get_transport(node->evp));
        pn_sasl_set_allow_insecure_mechs(sasl, true);
        pn_sasl_allowed_mechs(sasl, "PLAIN");

        // get the connection associated with the evproton instance
        pn_connection_t *conn = evproton_get_connection(node->evp);
        
        // The container name will show up in the RabbitMQ management interface.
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
        // some error occurred and it is time to shut down and clean up.
        amqp_node_done(node);
    }
}

struct amqp_node *amqp_node_new(
    struct event_base *base,
    amqp_node_done_cb done_cb,
    void *arg)
{
    // change this if the broker is on another machine or using another port.
    const static char *addr_str = "127.0.0.1:5672";
    struct sockaddr_in addr;
    int socklen = sizeof(addr);

    struct amqp_node *node = calloc(1, sizeof(struct amqp_node));
    node->type = AMQP_NODE_TYPE_NULL;
    node->done_cb = done_cb;
    node->done_arg = arg;
    node->evp = NULL;

    /**
     * We don't have to do things this way, but this example is written to keep all of 
     * the libevent and Proton calls in the same file. It is perfectly acceptable to use 
     * a bufferevent that is already connected, but doing it this way allows us to cleanly 
     * chain the process of connecting to TCP before setting up the AMQP layer.
     */
    struct bufferevent *bev = bufferevent_socket_new(base, -1, BEV_OPT_CLOSE_ON_FREE);
    evutil_parse_sockaddr_port(addr_str, (struct sockaddr *)&addr, &socklen);
    bufferevent_setcb(bev, NULL, NULL, _bev_callback, node);
    bufferevent_socket_connect(bev, (struct sockaddr *)&addr, socklen);
    return node;
}

void amqp_node_free(struct amqp_node *node)
{
    // Free the resources in this order.
    struct bufferevent *bev = evproton_get_bufferevent(node->evp);
    evproton_free(node->evp);
    free(node);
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
    node->buf.str = NULL;
    node->len = 0;
}

void amqp_node_done(struct amqp_node *node)
{
    // This will be called from one of send.c or recv.c and will result in a PN_TRANSPORT_CLOSED event.
    pn_connection_close(evproton_get_connection(node->evp));
}