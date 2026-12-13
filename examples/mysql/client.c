#include <httplog.h>

static void client_callback(struct httplog_client *client, int status, const char *body, size_t len, void *arg)
{
    struct event_base *base = (struct event_base *)arg;
    fprintf(stderr, "status: %d\n", status);
    fprintf(stderr, "body: %.*s\n", (int)len, body);
    event_base_loopbreak(base);
}

int main(int argc, const char **argv)
{
    int rc = 0;
    if (argc > 1)
    {
        struct event_base *base = event_base_new();
        struct httplog_client *client = httplog_client_new(base, "127.0.0.1", 8080, client_callback, base);
        if (strcmp(argv[1], "list") == 0)
        {
            httplog_list(client);
        }
        else if (strcmp(argv[1], "create") == 0)
        {
            httplog_create(client, argv[2]);
        }
        else if (strcmp(argv[1], "read") == 0)
        {
            httplog_read(client, argv[2]);
        }
        else if (strcmp(argv[1], "delete") == 0)
        {
            httplog_delete(client, argv[2]);
        }
        else
        {
            rc = 1; // unknown command
        }
        
        if (rc == 0)
        {
            event_base_dispatch(base);
        }

        httplog_client_free(client);
        event_base_free(base);
    }
    else
    {
        fprintf(stderr, "Usage: %s <list|create|read|delete> [args]\n", argv[0]);
    }
    return rc;
}