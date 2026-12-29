#include <amqp.h>


static void amqp_send_cb(struct amqp_node *node, uint64_t result, void *arg)
{
    (void)node;
    struct event_base *base = (struct event_base*)arg;
    if (result == PN_ACCEPTED)
        puts("Message accepted");
    else
        printf("Message not accepted(%llu)\n", (unsigned long long)result);
    amqp_node_done(node);
}

static void amqp_done_cb(struct amqp_node *node, void *arg)
{
    (void)node;
    struct event_base *base = (struct event_base*)arg;
    event_base_loopbreak(base);
}

int main(int argc, const char **argv)
{
    struct event_base *base = event_base_new();
    struct amqp_node *node;
    if (argc > 1)
    {
        node = amqp_node_new(base, amqp_done_cb, base);
        amqp_node_send(node, argv[1], amqp_send_cb, base);
        event_base_dispatch(base);
        amqp_node_free(node);
    }
    else
        fprintf(stderr, "Usage: %s <message>\n", argv[0]);
    event_base_free(base);
    return 0;
}