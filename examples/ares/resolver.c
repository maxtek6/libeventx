#include <eventx/evares.h>

#include <event2/event_struct.h>

#include <string.h>

struct evresolver_record
{
    const char *hostname;
    struct ares_addrinfo *result;
};

struct evresolver
{
    struct evares *ev;
    struct ares_addrinfo_hints hints;
    const char **batch;
    size_t count;
};

static void evresolver_record_cb(void *arg, int status, int timeouts, struct ares_addrinfo *result)
{
    
}

static void on_addrinfo(void *arg, int status, int timeouts, struct ares_addrinfo *result) {
    struct evresolver *resolver = (struct evresolver *)arg;
    (void)timeouts;

    if (status == ARES_SUCCESS) 
    {
        for (struct ares_addrinfo_node *node = result->nodes; node != NULL; node = node->ai_next) {
            char ip[INET6_ADDRSTRLEN] = {0};
            const void *addr_ptr = NULL;

            if (node->ai_family == AF_INET) {
                addr_ptr = &((struct sockaddr_in *)node->ai_addr)->sin_addr;
            } else if (node->ai_family == AF_INET6) {
                addr_ptr = &((struct sockaddr_in6 *)node->ai_addr)->sin6_addr;
            }

            if (addr_ptr && ares_inet_ntop(node->ai_family, addr_ptr, ip, sizeof(ip))) {
                printf("Resolved IP: %s\n", ip);
            }
        }
    }
    else
    {
        fprintf(stderr, "Lookup failed: %s\n", ares_strerror(status));
    }
    ares_freeaddrinfo(result);

    resolver->count--;
    if (resolver->count == 0)
    {
        event_base_loopbreak(evares_get_base(resolver->ev));
    }
}

static void start_cb(evutil_socket_t /*fd*/, short /*what*/, void *arg)
{
    struct evresolver *resolver = (struct evresolver *)arg;
    if (resolver->count > 0)
    {
        ares_channel_t *channel = evares_get_channel(resolver->ev);
        memset(&resolver->hints, 0, sizeof(resolver->hints));
        resolver->hints.ai_family = AF_UNSPEC;
        for (size_t i = 0; i < resolver->count; ++i)
        {
            ares_getaddrinfo(channel, resolver->batch[i], NULL, &resolver->hints, on_addrinfo, resolver);
        }
    }
    else
    {
        event_base_loopbreak(evares_get_base(resolver->ev));
    }
}

int main(int argc, const char **argv)
{
    const struct timeval immediate = { 0, 0 };
    struct event_base *base = event_base_new(); 
    struct event start_event;
    struct evresolver resolver =
    {
        .ev = evares_new(base, NULL, 0),
        .batch = (argc > 1 ? &argv[1] : NULL),
        .count = (argc > 1 ? (size_t)(argc - 1) : 0),
    };
    event_assign(&start_event, base, -1, 0, start_cb, &resolver);
    evtimer_add(&start_event, &immediate);
    event_base_loop(base, EVLOOP_NO_EXIT_ON_EMPTY);
    evares_free(resolver.ev);
    event_base_free(base);
    return 0;
}