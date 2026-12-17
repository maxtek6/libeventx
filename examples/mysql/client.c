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

#include <httplog.h>

static void client_callback(int status, const char *body, size_t len, void *arg)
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
            httplog_client_list(client);
        }
        else if (strcmp(argv[1], "create") == 0)
        {
            httplog_client_create(client, argv[2]);
        }
        else if (strcmp(argv[1], "read") == 0)
        {
            httplog_client_read(client, argv[2]);
        }
        else if (strcmp(argv[1], "delete") == 0)
        {
            httplog_client_delete(client, argv[2]);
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