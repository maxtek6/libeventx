#include <amqp.h>

#include <event2/event.h>
#include <event2/event_struct.h>

#include <signal.h>

static void recv_cb(struct amqp_node *node, const uint8_t *buf, size_t len, uint64_t *result, void *arg)
{
    (void)node;
    (void)arg;
    printf("Received message: %.*s\n", (int)len, (const char *)buf);
    *result = PN_ACCEPTED;
}

static void signal_cb(evutil_socket_t sig, short events, void *arg)
{
    (void)events;
    struct event_base *base = arg;
    event_base_loopbreak(base);
    printf("signal received: %d\n", (int)sig);
}

int main()
{
    struct event sigint_event;
    struct event sigterm_event;
    struct event_base *base = event_base_new();
    struct amqp_node *node = amqp_node_new(base);
    
    evsignal_assign(&sigint_event, base, SIGINT, signal_cb, base);
    evsignal_assign(&sigterm_event, base, SIGTERM, signal_cb, base);
    amqp_node_recv(node, recv_cb, NULL);

    event_add(&sigint_event, NULL);
    event_add(&sigterm_event, NULL);
    event_base_dispatch(base);
    
    amqp_node_free(node);
    event_base_free(base);
    return 0;
}