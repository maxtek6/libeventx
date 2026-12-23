/*
 * Copyright 2026 Maxtek Consulting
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

#include <event2/event.h>
#include <event2/http.h>
#include <eventx/yyjson.h>

static void client_request_cb(struct evhttp_request *req, void *arg)
{
    struct event_base *base = (struct event_base *)arg;
    if (evhttp_request_get_response_code(req) == HTTP_OK)
    {
        yyjson_doc *doc = evbuffer_yyjson_read(evhttp_request_get_input_buffer(req), 0, NULL, NULL);
        yyjson_val *root = yyjson_doc_get_root(doc);
        const char *message = yyjson_get_str(yyjson_obj_get(root, "message"));
        printf("Response: %s\n", message);
        yyjson_doc_free(doc);
    }
    else
    {
        fprintf(stderr, "Request failed with code %d\n", evhttp_request_get_response_code(req));
    }
    event_base_loopbreak(base);
}

static struct evhttp_request *client_request_new(struct event_base *base, const char *name)
{
    struct evhttp_request *req = evhttp_request_new(client_request_cb, base);
    yyjson_mut_doc *doc = yyjson_mut_doc_new(NULL);
    yyjson_mut_val *root = yyjson_mut_obj(doc);
    yyjson_mut_doc_set_root(doc, root);
    yyjson_mut_obj_add_str(doc, root, "name", name);
    evbuffer_yyjson_mut_write(evhttp_request_get_output_buffer(req), doc, 0, NULL, NULL);
    yyjson_mut_doc_free(doc);
    return req;
}

static void client_main(struct event_base *base, const char *name)
{
    struct evhttp_connection *conn = evhttp_connection_base_new(base, NULL, "127.0.0.1", 8080);
    struct evhttp_request *req = client_request_new(base, name);
    evhttp_make_request(conn, req, EVHTTP_REQ_POST, "/hello");
    event_base_dispatch(base);
}

int main(int argc, const char **argv)
{
    struct event_base *base = event_base_new();
    if (argc >= 2)
    {
        client_main(base, argv[1]);
    }
    else
    {
        fprintf(stderr, "Usage: hello %s\n", argv[0]);
    }
    event_base_free(base);
    return 0;
}