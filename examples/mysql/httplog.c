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

#include <eventx/yyjson.h>

struct httplog_client
{
    struct evhttp_connection *conn;
    httplog_client_cb cb;
    void *arg;
};

struct httplog_server
{
    struct event_base *base;
    struct evhttp *http;
    httplog_server_cb cb;
    void *arg;
};

struct httplog_req
{
    char buf[256];
    struct evhttp_request *http_req;
    enum httplog_cmd_type cmd;
    const char *id;
    yyjson_doc *input_doc;
    yyjson_val *input_root;
    yyjson_mut_doc *output_doc;
    yyjson_mut_val *output_root;
};

static struct httplog_req *_httplog_req_list(struct evhttp_request *http_req)
{
    struct httplog_req *req = calloc(1, sizeof(struct httplog_req));
    req->http_req = http_req;
    req->cmd = HTTPLOG_REQ_LIST;
    req->id = NULL;
    req->input_doc = NULL;
    req->output_doc = yyjson_mut_doc_new(NULL);
    req->output_root = yyjson_mut_arr(req->output_doc);
    yyjson_mut_doc_set_root(req->output_doc, req->output_root);
    return req;
}

static struct httplog_req *_httplog_req_create(struct evhttp_request *http_req)
{
    struct httplog_req *req = calloc(1, sizeof(struct httplog_req));
    req->http_req = http_req;
    req->cmd = HTTPLOG_REQ_CREATE;
    req->id = NULL;
    req->input_doc = evbuffer_yyjson_read(evhttp_request_get_input_buffer(http_req), 0, NULL, NULL);
    req->input_root = yyjson_doc_get_root(req->input_doc);
    req->output_doc = yyjson_mut_doc_new(NULL);
    req->output_root = yyjson_mut_obj(req->output_doc);
    yyjson_mut_doc_set_root(req->output_doc, req->output_root);
    return req;
}

static struct httplog_req *_httplog_req_read(struct evhttp_request *http_req, const char *id)
{
    struct httplog_req *req = calloc(1, sizeof(struct httplog_req));
    req->http_req = http_req;
    req->cmd = HTTPLOG_REQ_READ;
    req->id = id;
    req->input_doc = NULL;
    req->output_doc = yyjson_mut_doc_new(NULL);
    req->output_root = yyjson_mut_obj(req->output_doc);
    yyjson_mut_doc_set_root(req->output_doc, req->output_root);
    return req;
}

static struct httplog_req *_httplog_req_delete(struct evhttp_request *http_req, const char *id)
{
    struct httplog_req *req = calloc(1, sizeof(struct httplog_req));
    req->http_req = http_req;
    req->cmd = HTTPLOG_REQ_DELETE;
    req->id = id;
    req->input_doc = NULL;
    req->output_doc = NULL;
    return req;
}

static void _httplog_req_free(struct httplog_req *req)
{
    if (req->input_doc)
        yyjson_doc_free(req->input_doc);
    if (req->output_doc)
        yyjson_mut_doc_free(req->output_doc);
    free(req);
}

static void _httplog_client_req_cb(struct evhttp_request *http_req, void *arg)
{
    struct httplog_client *client = (struct httplog_client *)arg;
    int status = evhttp_request_get_response_code(http_req);
    const char *body;
    size_t size;
    if (status == 200)
    {
        struct evbuffer *buffer = evhttp_request_get_input_buffer(http_req);
        size = evbuffer_get_length(buffer);
        if (size > 0)
            body = (const char *)evbuffer_pullup(buffer, size);
        else
        {    
            body = "(empty response body)";
            size = strlen(body);
        }    
    }
    else
    {
        body = evhttp_request_get_response_code_line(http_req);
        size = strlen(body);
    }

    client->cb(status, body, size, client->arg);
}

static void _httplog_server_req_cb(struct evhttp_request *http_req, void *arg)
{
    struct httplog_server *server = (struct httplog_server *)arg;
    const char *path = evhttp_uri_get_path(evhttp_request_get_evhttp_uri(http_req));
    enum evhttp_cmd_type method = evhttp_request_get_command(http_req);
    if (strcmp(path, "/logs") == 0 && strlen(path) == 5)
    {
        if (method == EVHTTP_REQ_GET)
        {
            struct httplog_req *req = _httplog_req_list(http_req);
            server->cb(server, req, server->arg);
        }
        else if (method == EVHTTP_REQ_POST)
        {
            struct httplog_req *req = _httplog_req_create(http_req);
            server->cb(server, req, server->arg);
        }
        else
        {
            evhttp_send_error(http_req, HTTP_BADMETHOD, NULL);
        }
    }
    else if (strncmp(path, "/logs/", 6) == 0 && strlen(path) > 6)
    {
        char buffer[20];
        sscanf(path, "/logs/%19s", buffer);
        if (method == EVHTTP_REQ_GET)
        {
            struct httplog_req *req = _httplog_req_read(http_req, buffer);
            server->cb(server, req, server->arg);
        }
        else if (method == EVHTTP_REQ_DELETE)
        {
            struct httplog_req *req = _httplog_req_delete(http_req, buffer);
            server->cb(server, req, server->arg);
        }
        else
        {
            evhttp_send_error(http_req, HTTP_BADMETHOD, NULL);
        }
    }
    else
    {
        evhttp_send_error(http_req, HTTP_BADREQUEST, NULL);
    }
}

// server side request functions
enum httplog_cmd_type httplog_req_get_command(struct httplog_req *req)
{
    return req->cmd;
}

const char *httplog_req_get_id(struct httplog_req *req)
{
    return req->id;
}

const char *httplog_req_get_content(struct httplog_req *req)
{
    const char *result = NULL;
    if (req->cmd == HTTPLOG_REQ_CREATE)
        result = yyjson_get_str(yyjson_obj_get(req->input_root, "content"));
    return result;
}

void httplog_req_add_id(struct httplog_req *req, const char *id)
{
    if (req->cmd == HTTPLOG_REQ_LIST)
        yyjson_mut_arr_add_str(req->output_doc, req->output_root, id);
}

void httplog_req_set_id(struct httplog_req *req, const char *id)
{
    if (req->cmd == HTTPLOG_REQ_CREATE)
        yyjson_mut_obj_add_str(req->output_doc, req->output_root, "id", id);
}

void httplog_req_set_content(struct httplog_req *req, const char *content)
{
    if (req->cmd == HTTPLOG_REQ_READ)
        yyjson_mut_obj_add_str(req->output_doc, req->output_root, "content", content);
}

void httplog_req_reply(struct httplog_req *req, int status)
{
    if (status == 200)
    {
        struct evbuffer *buf = NULL;
        if (req->cmd != HTTPLOG_REQ_DELETE)
        {
            buf = evhttp_request_get_output_buffer(req->http_req);
            evbuffer_yyjson_mut_write(buf, req->output_doc, 0, NULL, NULL);
        }
        evhttp_send_reply(req->http_req, status, "OK", buf);
    }
    else
    {
        evhttp_send_error(req->http_req, status, NULL);
    }
    _httplog_req_free(req);
}

char *httplog_req_get_buffer(struct httplog_req *req)
{
    return &req->buf[0];
}

struct httplog_client *httplog_client_new(
    struct event_base *base,
    const char *host, short port,
    httplog_client_cb cb,
    void *arg)
{
    struct httplog_client *client = malloc(sizeof(struct httplog_client));
    client->conn = evhttp_connection_base_new(base, NULL, host, port);
    client->cb = cb;
    client->arg = arg;
    return client;
}

void httplog_client_free(struct httplog_client *client)
{
    evhttp_connection_free(client->conn);
    free(client);
}

void httplog_client_list(struct httplog_client *client)
{
    struct evhttp_request *req = evhttp_request_new(_httplog_client_req_cb, client);
    evhttp_make_request(client->conn, req, EVHTTP_REQ_GET, "/logs");
}

void httplog_client_create(struct httplog_client *client, const char *content)
{
    struct evhttp_request *req = evhttp_request_new(_httplog_client_req_cb, client);
    yyjson_mut_doc *doc = yyjson_mut_doc_new(NULL);
    yyjson_mut_val *root = yyjson_mut_obj(doc);
    yyjson_mut_obj_add_str(doc, root, "content", content);
    evbuffer_yyjson_mut_write(evhttp_request_get_output_buffer(req), doc, 0, NULL, NULL);
    evhttp_make_request(client->conn, req, EVHTTP_REQ_POST, "/logs");
    yyjson_mut_doc_free(doc);
}

void httplog_client_read(struct httplog_client *client,  const char *id)
{
    char buffer[32];
    sprintf(buffer, "/logs/%s", id);
    struct evhttp_request *req = evhttp_request_new(_httplog_client_req_cb, client);
    evhttp_make_request(client->conn, req, EVHTTP_REQ_GET, buffer);
}

void httplog_client_delete(struct httplog_client *client, const char *id)
{
    char buffer[32];
    sprintf(buffer, "/logs/%s", id);
    struct evhttp_request *req = evhttp_request_new(_httplog_client_req_cb, client);
    evhttp_make_request(client->conn, req, EVHTTP_REQ_DELETE, buffer);
}


struct httplog_server *httplog_server_new(
    struct event_base *base,
    const char *host, short port)
{
    struct httplog_server *server = malloc(sizeof(struct httplog_server));
    server->http = evhttp_new(base);
    server->base = base;
    server->cb = NULL;
    server->arg = NULL;
    evhttp_bind_socket(server->http, host, port);
    return server;
}


void httplog_server_free(struct httplog_server *server)
{
    evhttp_free(server->http);
    free(server);
}
struct event_base *httplog_server_get_base(struct httplog_server *server)
{
    return server->base;
}

void httplog_server_set_cb(struct httplog_server *server, httplog_server_cb cb, void *arg)
{
    server->cb = cb;
    server->arg = arg;
    evhttp_set_gencb(server->http, _httplog_server_req_cb, server);
}
