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

#include <eventx/evares.h>

#include <event2/event_struct.h>

#include <stdlib.h>
#include <string.h>

struct evresolver;

/**
 * There are many ways to do this, but this is structured 
 * to hold both input and output data so we can limit the 
 * callback to pulling data out of the result structure. We 
 * will then print all of our results at the end.
 */
struct evresolver_lookup
{
    const char *hostname;
    struct ares_addrinfo *result;
    struct evresolver *resolver;
};

/**
 * The resolver is just a simple context wrapper with a batch 
 * of lookups. It is nothing fancy, just a bunch of host names 
 * that will be resolved to IPv4 addresses.
 */
struct evresolver
{
    struct evares *ev;
    struct ares_addrinfo_hints hints;
    struct evresolver_lookup *lookups;
    size_t count;
    size_t pending;
};

/**
 * Callback for ares_getaddrinfo. This is fired exactly once for each 
 * IPv4 address resolution. We decrement the pending count and break 
 * the loop when there are no pending lookups.
 */
static void on_addrinfo(void *arg, int status, int timeouts, struct ares_addrinfo *res)
{
    struct evresolver_lookup *lookup = arg;
    if (status == ARES_SUCCESS)
        lookup->result = res;
    else if (res)
        ares_freeaddrinfo(res);
    if (--lookup->resolver->pending == 0)
        event_base_loopbreak(evares_get_base(lookup->resolver->ev));
}

static struct evresolver *evresolver_new(struct evares *ev, const char **hostnames, size_t count)
{
    struct evresolver *resolver = malloc(sizeof(*resolver));
    resolver->ev = ev;
    resolver->lookups = calloc(count, sizeof(struct evresolver_lookup));
    memset(&resolver->hints, 0, sizeof(resolver->hints));
    resolver->hints.ai_family = AF_INET;
    resolver->count = count;
    resolver->pending = count;
    for (size_t i = 0; i < count; i++)
    {
        resolver->lookups[i].hostname = hostnames[i];
        resolver->lookups[i].result = NULL;
        resolver->lookups[i].resolver = resolver;
    }
    return resolver;
}

static void evresolver_free(struct evresolver *resolver)
{
    if (!resolver)
        return;
    for (size_t i = 0; i < resolver->count; i++)
    {
        if (resolver->lookups[i].result)
            ares_freeaddrinfo(resolver->lookups[i].result);
    }
    free(resolver->lookups);
    free(resolver);
}

static void evresolver_resolve(struct evresolver *resolver)
{
    for (size_t i = 0; i < resolver->count; i++)
    {
        struct evresolver_lookup *lookup = &resolver->lookups[i];
        ares_getaddrinfo(evares_get_channel(resolver->ev), lookup->hostname, NULL, &resolver->hints, on_addrinfo, lookup);
    }
}

static void evresolver_print(struct evresolver *resolver)
{
    char ip[INET6_ADDRSTRLEN] = {0};
    for (size_t i = 0; i < resolver->count; i++)
    {
        struct evresolver_lookup *lookup = &resolver->lookups[i];
        printf("Hostname: %s\n", lookup->hostname);
        if (lookup->result)
        {
            for (struct ares_addrinfo_node *node = lookup->result->nodes; node != NULL; node = node->ai_next)
            {
                memset(&ip[0], 0, sizeof(ip));
                if (node->ai_family == AF_INET)
                {
                    const void *addr_ptr = &((struct sockaddr_in *)node->ai_addr)->sin_addr;
                    if (ares_inet_ntop(AF_INET, addr_ptr, ip, sizeof(ip)))
                        printf("Resolved IP: %s\n", ip);
                }
            }
        }
        else
        {
            printf("  Resolution failed\n");
        }
    }
}

/**
 * The flow of this example is very simple to keep the scope 
 * limited to how we can use ares with libevent. After the 
 * initial loop setup and dispatch, there is no interaction 
 * with the event loop until we are ready to exit.
 */
int main(int argc, const char **argv)
{
    struct event_base *base = event_base_new();
    struct evares *ev = evares_new(base, NULL, 0);
    struct evresolver *resolver = NULL;
    if (argc > 1)
        resolver = evresolver_new(ev, &argv[1], argc - 1);
    else
        fprintf(stderr, "Usage: %s <hostname>...\n", argv[0]);

    if (resolver)
    {
        evresolver_resolve(resolver);
        event_base_loop(base, EVLOOP_NO_EXIT_ON_EMPTY);
        evresolver_print(resolver);
        evresolver_free(resolver);
    }
    evares_free(ev);
    event_base_free(base);
    return 0;
}