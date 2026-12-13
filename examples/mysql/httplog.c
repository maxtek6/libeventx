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
    struct evhttp *http;
    struct httplog_service service;
    void *arg;
};

struct httplog_res
{
    struct evhttp_request *req;
    yyjson_mut_doc *body;
    yyjson_mut_val *root;
};

static void httplog_client_req_cb(struct evhttp_request *req, void *arg)
{
    struct httplog_client *client = (struct httplog_client *)arg;
    const char *body = NULL;
    size_t len = 0;
    int status = evhttp_request_get_response_code(req);
    if (status == HTTP_OK)
    {
        struct evbuffer *buffer = evhttp_request_get_input_buffer(req);
        if (evbuffer_get_length(buffer) > 0)
        {
            body = (const char *)evbuffer_pullup(buffer, -1);
            len = evbuffer_get_length(buffer);
        }
        else
        {
            body = "(empty body)";
            len = strlen(body);
        }
    }
    else
    {
        body = evhttp_request_get_response_code_line(req);
        len = strlen(body);
    }
    client->cb(client, status, body, len, client->arg);
}

struct httplog_client *httplog_client_new(
    struct event_base *base,
    const char *host,
    short port,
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

void httplog_list(struct httplog_client *client)
{
    struct evhttp_request *req = evhttp_request_new(httplog_client_req_cb, client);
    evhttp_make_request(client->conn, req, EVHTTP_REQ_GET, "/logs");
}

void httplog_create(struct httplog_client *client, const char *content)
{
    struct evhttp_request *req = evhttp_request_new(httplog_client_req_cb, client);
    yyjson_mut_doc *doc = yyjson_mut_doc_new(NULL);
    yyjson_mut_val *root = yyjson_mut_obj(doc);
    yyjson_mut_obj_add_str(doc, root, "content", content);
    yyjson_mut_doc_set_root(doc, root);
    evbuffer_yyjson_mut_write(evhttp_request_get_output_buffer(req), doc, 0, NULL, NULL);
    evhttp_make_request(client->conn, req, EVHTTP_REQ_POST, "/logs");
}

void httplog_read(struct httplog_client *client, const char *id)
{
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "/logs/%s", id);
    struct evhttp_request *req = evhttp_request_new(httplog_client_req_cb, client);
    evhttp_make_request(client->conn, req, EVHTTP_REQ_GET, buffer);
}

void httplog_delete(struct httplog_client *client, const char *id)
{
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "/logs/%s", id);
    struct evhttp_request *req = evhttp_request_new(httplog_client_req_cb, client);
    evhttp_make_request(client->conn, req, EVHTTP_REQ_DELETE, buffer);
}

static void httplog_server_req_cb(struct evhttp_request *req, void *arg)
{
    struct httplog_server *server = (struct httplog_server *)arg;
    struct httplog_res *res = malloc(sizeof(struct httplog_res));
    res->req = req;
    res->body = yyjson_mut_doc_new(NULL);
    res->root = NULL;
    enum evhttp_cmd_type method = evhttp_request_get_command(req);
    const char *path = evhttp_uri_get_path(evhttp_request_get_evhttp_uri(req));
    if (strcmp(path, "/logs") == 0 && strlen(path) == 5)
    {
        if (method == EVHTTP_REQ_GET)
        {
            res->root = yyjson_mut_arr(res->body);
            yyjson_mut_doc_set_root(res->body, res->root);
            server->service.handle_list(res, server->arg);
        }
        else if (method == EVHTTP_REQ_POST)
        {
            yyjson_doc *doc = evbuffer_yyjson_read(evhttp_request_get_input_buffer(req), 0, NULL, NULL);
            yyjson_val *root = yyjson_doc_get_root(doc);
            const char *content = yyjson_get_str(yyjson_obj_get(root, "content"));
            res->root = yyjson_mut_obj(res->body);
            server->service.handle_create(res,  content, server->arg);
            yyjson_doc_free(doc);
        }
        else
        {
            httplog_res_send(res, HTTP_BADMETHOD); // Method Not Allowed
        }
    }
    else if (strncmp(path, "/logs/", 6) == 0 && strlen(path) > 6)
    {
        if (method == EVHTTP_REQ_GET)
        {
            res->root = yyjson_mut_obj(res->body);
            yyjson_mut_doc_set_root(res->body, res->root);
            server->service.handle_read(res, path + 6, server->arg);
        }
        else if (method == EVHTTP_REQ_DELETE)
        {
            server->service.handle_delete(res, path + 6, server->arg);
        }
        else
        {
            httplog_res_send(res, HTTP_BADMETHOD); // Method Not Allowed
        }
    }
    else
    {
        httplog_res_send(res, HTTP_BADREQUEST); // Invalid request
    }

}

struct httplog_server *httplog_server_new(
    struct event_base *base,
    const char *host, short port, 
    const struct httplog_service *service, 
    void *arg)
{
    struct httplog_server *server = malloc(sizeof(struct httplog_server));
    server->http = evhttp_new(base);
    evhttp_bind_socket(server->http, host, port);
    memcpy(&server->service, service, sizeof(struct httplog_service));
    evhttp_set_gencb(server->http, httplog_server_req_cb, server);
    server->arg = arg;
    return server;
}

void httplog_server_free(struct httplog_server *server)
{
    evhttp_free(server->http);
    free(server);
}

void httplog_res_add_id(struct httplog_res *res, const char *id)
{
    if (res->root)
        yyjson_mut_arr_add_str(res->body, res->root, id);
}

void httplog_res_set_id(struct httplog_res *res, const char *id)
{
    if (res->root)
        yyjson_mut_obj_add_str(res->body, res->root, "id", id);
}

void httplog_res_set_content(struct httplog_res *res, const char *content)
{
    if (res->root)
        yyjson_mut_obj_add_str(res->body, res->root, "content", content);
}

void httplog_res_send(struct httplog_res *res, int status)
{
    if (status == 200)
    {
        if (res->root)
            evbuffer_yyjson_mut_write(evhttp_request_get_output_buffer(res->req), res->body, 0, NULL, NULL);
    }
    evhttp_send_reply(res->req, status, NULL, NULL);
    if (res->body)
        yyjson_mut_doc_free(res->body);
    free(res);
}