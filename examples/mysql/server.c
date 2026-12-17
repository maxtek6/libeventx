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

#include <eventx/mysql.h>
#include <event2/event_struct.h>
#include <event2/thread.h>

#include <signal.h>

static int process_list(struct httplog_req *req, struct evmysql *ev)
{
    MYSQL_RES *res = evmysql_get_result(ev);
    MYSQL_ROW row = mysql_fetch_row(res);
    while (row)
    {
        httplog_req_add_id(req, row[0]);
        row = mysql_fetch_row(res);
    }
    return HTTP_OK;
}

static int process_create(struct httplog_req *req, struct evmysql *ev)
{
    char buf[32];
    MYSQL *handle = evmysql_get_handle(ev);
    sprintf(buf, "%lld", mysql_insert_id(handle));
    httplog_req_set_id(req, &buf[0]);
    return HTTP_OK;
}

static int process_read(struct httplog_req *req, struct evmysql *ev)
{
    int status = HTTP_OK;
    MYSQL_RES *res = evmysql_get_result(ev);
    MYSQL_ROW row = mysql_fetch_row(res);
    if (row)
        httplog_req_set_content(req, row[0]);
    else
        status = HTTP_NOTFOUND;
    return status;
}

static int process_delete(struct httplog_req */*req*/, struct evmysql *ev)
{
    int status = HTTP_OK;
    MYSQL *handle = evmysql_get_handle(ev);
    if (mysql_affected_rows(handle) < 1)
        status = HTTP_NOTFOUND;
    return status;
}

/**
 * This callback is triggered when the query has completed. It processes the 
 * result and buffers the response.
 */
static void on_query(struct evmysql_pool */*unused*/, struct evmysql *ev, void *arg)
{
    int status = HTTP_OK;
    struct httplog_req *req = (struct httplog_req *)arg;
    if (ev)
    {
        const char *err = evmysql_get_error(ev);
        if (!err)
        {
            switch (httplog_req_get_command(req))
            {
            case HTTPLOG_REQ_LIST:
                status = process_list(req, ev);
                break;
            case HTTPLOG_REQ_CREATE:
                status = process_create(req, ev);
                break;
            case HTTPLOG_REQ_READ:
                status = process_read(req, ev);
                break;
            case HTTPLOG_REQ_DELETE:
                status = process_delete(req, ev);
                break;
            }
        }
        else
        {
            /**
             * The query completed with an error. In most cases, it would be useful to 
             * log the error here.
             */
            status = HTTP_INTERNAL;
        }
    }
    else
    {
        /**
         * The query is not submitted with a timeout, so this is not reachable 
         * currently, but this would be the path taken if the query had timed out.
         */
        status = HTTP_SERVUNAVAIL;
    }
    httplog_req_reply(req, status);
}

static void on_request(struct httplog_server *server, struct httplog_req *req, void *arg)
{
    struct evmysql_pool *pool = (struct evmysql_pool *)arg;
    char *buffer = httplog_req_get_buffer(req);
    switch (httplog_req_get_command(req))
    {
    case HTTPLOG_REQ_LIST:
        sprintf(buffer, "SELECT (id) FROM app_db.logs;");
        break;
    case HTTPLOG_REQ_CREATE:
        sprintf(buffer, "INSERT INTO app_db.logs (content) VALUES (\'%s\');", httplog_req_get_content(req));
        break;
    case HTTPLOG_REQ_READ:
        sprintf(buffer, "SELECT (content) FROM app_db.logs WHERE id = '%s';", httplog_req_get_id(req));
        break;
    case HTTPLOG_REQ_DELETE:
        sprintf(buffer, "DELETE FROM app_db.logs WHERE id = '%s';", httplog_req_get_id(req));
        break;
    }
    evmysql_pool_query(pool, httplog_server_get_base(server), NULL, buffer, strlen(buffer), on_query, req);
}

static void on_signal(evutil_socket_t sig, short /*events*/, void *arg)
{
    fprintf(stderr, "Signal %d received, shutting down...\n", sig);
    struct event_base *base = (struct event_base *)arg;
    event_base_loopbreak(base);
}

int main()
{
    mysql_library_init(0, NULL, NULL);
    evthread_use_pthreads();
    const struct evmysql_config config = {
        .connect_timeout = 3,
        .read_timeout = 5,
        .write_timeout = 5
    };
    struct event sigint_event;
    struct event sigterm_event;
    struct event_base *base = event_base_new();
    struct evmysql_pool *pool = evmysql_pool_new(base, &config, 10);
    struct httplog_server *server = httplog_server_new(base, "0.0.0.0", 8080);
    evsignal_assign(&sigint_event, base, SIGINT, on_signal, base);
    evsignal_assign(&sigterm_event, base, SIGTERM, on_signal, base);
    event_add(&sigint_event, NULL);
    event_add(&sigterm_event, NULL);    
    if (0 == evmysql_pool_connect(pool, "127.0.0.1", 3306, "app_user", "user-secret-pw", "app_db"))
    {
        httplog_server_set_cb(server, on_request, pool);
        event_base_dispatch(base);
    }
    event_del(&sigint_event);
    event_del(&sigterm_event);
    httplog_server_free(server);
    evmysql_pool_free(pool);
    event_base_free(base);
    libevent_global_shutdown();
    mysql_library_end();
    return 0;
}