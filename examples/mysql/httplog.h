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

#ifndef EXAMPLES_MYSQL_HTTPLOG_H
#define EXAMPLES_MYSQL_HTTPLOG_H

#include <event2/event.h>
#include <event2/http.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum httplog_cmd_type
{
    HTTPLOG_REQ_LIST,
    HTTPLOG_REQ_CREATE,
    HTTPLOG_REQ_READ,
    HTTPLOG_REQ_DELETE
};

struct httplog_client;
struct httplog_server;
struct httplog_req;

typedef void (*httplog_client_cb)(int status, const char *body, size_t len, void *arg);
typedef void (*httplog_server_cb)(struct httplog_server *server, struct httplog_req *req, void *arg);

// server side request functions
enum httplog_cmd_type httplog_req_get_command(struct httplog_req *req);
const char *httplog_req_get_id(struct httplog_req *req);
const char *httplog_req_get_content(struct httplog_req *req);
void httplog_req_add_id(struct httplog_req *req, const char *id);
void httplog_req_set_id(struct httplog_req *req, const char *id);
void httplog_req_set_content(struct httplog_req *req, const char *content);
void httplog_req_reply(struct httplog_req *req, int status);
char *httplog_req_get_buffer(struct httplog_req *req);

struct httplog_client *httplog_client_new(
    struct event_base *base,
    const char *host, short port,
    httplog_client_cb cb,
    void *arg);
void httplog_client_free(struct httplog_client *client);
void httplog_client_list(struct httplog_client *client);
void httplog_client_create(struct httplog_client *client, const char *content);
void httplog_client_read(struct httplog_client *client,  const char *id);
void httplog_client_delete(struct httplog_client *client, const char *id);


struct httplog_server *httplog_server_new(
    struct event_base *base,
    const char *host, short port);
void httplog_server_free(struct httplog_server *server);
struct event_base *httplog_server_get_base(struct httplog_server *server);
void httplog_server_set_cb(struct httplog_server *server, httplog_server_cb cb, void *arg);

#endif // EXAMPLES_MYSQL_HTTPLOG_H