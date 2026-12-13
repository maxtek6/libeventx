#include <httplog.h>

#include <eventx/mysql.h>
#include <event2/event_struct.h>

#include <signal.h>

enum request_type
{
    REQUEST_CREATE,
    REQUEST_LIST,
    REQUEST_READ,
    REQUEST_DELETE
};

struct request_context
{
    enum request_type type;
    struct httplog_res *res;
    char query_buffer[512];
};

static void send_list_response(struct request_context *ctx, MYSQL_RES *result)
{
    MYSQL_ROW row = mysql_fetch_row(result);
    while(row)
    {
        fprintf(stderr, "Adding ID: %s\n", row[0]);
        httplog_res_add_id(ctx->res, row[0]);
        row = mysql_fetch_row(result);
    }
    httplog_res_send(ctx->res, HTTP_OK);
    free(ctx);
}

static void send_create_response(struct request_context *ctx, MYSQL *handle)
{
    char buf[32];
    sprintf(buf, "%llu", mysql_insert_id(handle));
    httplog_res_set_id(ctx->res, buf);
    httplog_res_send(ctx->res, HTTP_OK);
    free(ctx);
}

static void send_read_response(struct request_context *ctx, MYSQL_RES *result)
{
    MYSQL_ROW row = mysql_fetch_row(result);
    if (row)
    {
        httplog_res_set_content(ctx->res, row[0]);
        httplog_res_send(ctx->res, HTTP_OK);
    }
    else
    {
        httplog_res_send(ctx->res, HTTP_NOTFOUND);
    }
    free(ctx);
}

static void send_delete_response(struct request_context *ctx)
{
    httplog_res_send(ctx->res, HTTP_OK);
    free(ctx);
}

static void send_error_response(struct request_context *ctx, int status)
{
    httplog_res_send(ctx->res, status);        
    free(ctx);
}

static void query_cb(struct evmysql *conn, MYSQL_RES *result, unsigned int err, void *arg)
{
    struct request_context *ctx = (struct request_context *)arg;
    if (!err)
    {
        switch(ctx->type)
        {
            case REQUEST_CREATE:
                send_create_response(ctx, evmysql_get_handle(conn));
                break;
            case REQUEST_LIST:
                send_list_response(ctx, result);
                break;
            case REQUEST_READ:
                send_read_response(ctx, result);
                break;
            case REQUEST_DELETE:
                send_delete_response(ctx);
                break;
        }
        if (result)
            mysql_free_result(result);
    }
    else
    {
        send_error_response(ctx, HTTP_INTERNAL);
    }
    evmysql_pool_release(conn);
}

static void pool_cb(struct evmysql_pool *pool, struct evmysql *conn, void *arg)
{
    struct request_context *ctx = (struct request_context *)arg;
    if (conn)
    {
        evmysql_query(conn, &ctx->query_buffer[0], strlen(&ctx->query_buffer[0]), query_cb, ctx);
    }
    else
    {
        send_error_response(ctx, HTTP_SERVUNAVAIL);
    }
}

static void handle_list(struct httplog_res *res, void *arg)
{
    struct evmysql_pool *pool = (struct evmysql_pool *)arg;
    struct request_context *ctx = malloc(sizeof(struct request_context));
    ctx->type = REQUEST_LIST;
    ctx->res = res;
    sprintf(&ctx->query_buffer[0], "SELECT (id) FROM app_db.logs;");
    evmysql_pool_acquire(pool, pool_cb, ctx);
}

static void handle_create(struct httplog_res *res, const char *content, void *arg)
{
    struct evmysql_pool *pool = (struct evmysql_pool *)arg;
    struct request_context *ctx = malloc(sizeof(struct request_context));
    ctx->type = REQUEST_CREATE;
    ctx->res = res;
    sprintf(&ctx->query_buffer[0], "INSERT INTO app_db.logs (content) VALUES (\'%s\');", content);
    evmysql_pool_acquire(pool, pool_cb, ctx);
}

static void handle_read(struct httplog_res *res, const char *id, void *arg)
{
    struct evmysql_pool *pool = (struct evmysql_pool *)arg;
    struct request_context *ctx = malloc(sizeof(struct request_context));
    ctx->type = REQUEST_READ;
    ctx->res = res;
    sprintf(&ctx->query_buffer[0], "SELECT (content) FROM app_db.logs WHERE id = %s;", id);
    evmysql_pool_acquire(pool, pool_cb, ctx);
}

static void handle_delete(struct httplog_res *res, const char *id, void *arg)
{
    struct evmysql_pool *pool = (struct evmysql_pool *)arg;
    struct request_context *ctx = malloc(sizeof(struct request_context));
    ctx->type = REQUEST_DELETE;
    ctx->res = res;
    sprintf(&ctx->query_buffer[0], "DELETE FROM app_db.logs WHERE id = %s;", id);
    evmysql_pool_acquire(pool, pool_cb, ctx);
}

static void signal_cb(evutil_socket_t sig, short /* events */, void *arg)
{
    fprintf(stderr, "signal: %d\n", sig);
    struct event_base *base = arg;
    event_base_loopbreak(base);
}

int main()
{
    mysql_library_init(0, NULL, NULL);
    const struct timeval pool_timeout = { .tv_sec = 2, .tv_usec = 0 };
    const struct evmysql_config config = {
        .connect_timeout = 3,
        .read_timeout = 5,
        .write_timeout = 5
    };
    struct event sigint_event;
    struct event sigterm_event;
    struct event_base *base = event_base_new();
    struct evmysql_pool *pool = evmysql_pool_new(base, &config, &pool_timeout, 10);
    struct httplog_server *server = NULL;
    evsignal_assign(&sigint_event, base, SIGINT, signal_cb, base);
    evsignal_assign(&sigterm_event, base, SIGTERM, signal_cb, base);
    evsignal_add(&sigint_event, NULL);
    evsignal_add(&sigterm_event, NULL);
    
    int err = evmysql_pool_connect(pool, "127.0.0.1", 3306, "app_user", "user-secret-pw", "app_db");
    if (!err)
    {
        fprintf(stderr, "Connected to MySQL server successfully\n");
        const struct httplog_service service = {
            .handle_create = &handle_create,
            .handle_list = &handle_list,
            .handle_read = &handle_read,
            .handle_delete = &handle_delete
        };
        server = httplog_server_new(base, "0.0.0.0", 8080, &service, pool);
        event_base_dispatch(base);
    }
    else
    {
        fprintf(stderr, "Failed to connect to MySQL server(%d)\n", err);
    }
    httplog_server_free(server);
    evmysql_pool_free(pool);
    event_base_free(base);
    mysql_library_end();
    return 0;
}