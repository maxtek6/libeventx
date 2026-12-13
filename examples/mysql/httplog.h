#ifndef EXAMPLES_MYSQL_HTTPLOG_H
#define EXAMPLES_MYSQL_HTTPLOG_H

#include <event2/event.h>
#include <event2/http.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct httplog_client;
struct httplog_server;

struct httplog_res;

struct httplog_service
{
    void (*handle_list)(struct httplog_res *list, void *arg);
    void (*handle_create)(struct httplog_res *res, const char *content, void *arg);
    void (*handle_read)(struct httplog_res *res, const char *id, void *arg);
    void (*handle_delete)(struct httplog_res *res, const char *id, void *arg);
};

typedef void (*httplog_client_cb)(struct httplog_client *client, int status, const char *body, size_t len, void *arg);

struct httplog_client *httplog_client_new(
    struct event_base *base,
    const char *host,
    short port,
    httplog_client_cb cb,
    void *arg);

void httplog_client_free(struct httplog_client *client);
void httplog_list(struct httplog_client *client);
void httplog_create(struct httplog_client *client, const char *content);
void httplog_read(struct httplog_client *client, const char *id);
void httplog_delete(struct httplog_client *client, const char *id);


struct httplog_server *httplog_server_new(
    struct event_base *base,
    const char *host, short port, 
    const struct httplog_service *service, 
    void *arg);

void httplog_server_free(struct httplog_server *server);

void httplog_res_add_id(struct httplog_res *res, const char *id);
void httplog_res_set_id(struct httplog_res *res, const char *id);
void httplog_res_set_content(struct httplog_res *res, const char *content);
void httplog_res_send(struct httplog_res *res, int status);


#endif // EXAMPLES_MYSQL_HTTPLOG_H