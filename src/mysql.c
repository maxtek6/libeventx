#include <mysql_internal.h>

static void _evmysql_connect_step(struct evmysql *c, int status, MYSQL *ret);
static void _evmysql_query_step(struct evmysql *c, int status, int err);
static void _evmysql_store_step(struct evmysql *c, int status, MYSQL_RES *res);
static void _evmysql_submit_io(struct evmysql *c, int status);
static void _evmysql_event_cb(evutil_socket_t fd, short what, void *arg);

struct evmysql *evmysql_new(struct event_base *base, const struct evmysql_config *config)
{
    struct evmysql *c = calloc(1, sizeof(struct evmysql));
    c->base = base;
    c->handle = mysql_init(NULL);
    c->state = EVMYSQL_STATE_IDLE;
    mysql_options(c->handle, MYSQL_OPT_NONBLOCK, NULL);
    if (config)
    {
        mysql_options(c->handle, MYSQL_OPT_CONNECT_TIMEOUT, &config->connect_timeout);
        mysql_options(c->handle, MYSQL_OPT_READ_TIMEOUT, &config->read_timeout);
        mysql_options(c->handle, MYSQL_OPT_WRITE_TIMEOUT, &config->write_timeout);
    }
    return c;
}

void evmysql_free(struct evmysql *client)
{
    event_del(&client->ev);
    if (client->handle) {
        mysql_close(client->handle);
    }
    free(client);
}

void evmysql_connect(struct evmysql *client, const char *host, unsigned int port,
                     const char *user, const char *pass, const char *db, evmysql_connect_cb cb, void *arg)
{
    client->connect_cb = cb;
    client->arg = arg;
    MYSQL *ret;
    int status = mysql_real_connect_start(&ret, client->handle, host, user, pass, db, port, NULL, 0);
    _evmysql_connect_step(client, status, ret);
}

void evmysql_query(struct evmysql *client, const char *sql, 
                   size_t len, evmysql_query_cb cb, void *arg)
{
    int err;
    client->query_cb = cb;
    client->arg = arg;
    client->query_status = mysql_real_query_start(&err, client->handle, sql, len);
    _evmysql_query_step(client, client->query_status, err);
}

struct event_base *evmysql_get_base(struct evmysql *client)
{
    return client->base;
}

MYSQL *evmysql_get_handle(struct evmysql *client)
{
    return client->handle;
}

void _evmysql_connect_step(struct evmysql *c, int status, MYSQL *ret)
{
    if (status != 0)
    {
        c->state = EVMYSQL_STATE_CONNECT;
        _evmysql_submit_io(c, status);
    }
    else
    {
        c->state = EVMYSQL_STATE_IDLE;
        if (ret)
        {
            c->connect_cb(c, 0, c->arg);
        }
        else
        {
            c->connect_cb(c, mysql_errno(c->handle), c->arg);
        }
    }
}

void _evmysql_query_step(struct evmysql *c, int status, int err)
{
    if (status != 0)
    {
        c->state = EVMYSQL_STATE_QUERY;
        _evmysql_submit_io(c, status);
    }
    else
    {
        if (err != 0)
        {
            c->state = EVMYSQL_STATE_IDLE;
            c->query_cb(c, NULL, mysql_errno(c->handle), c->arg);
        }
        else
        {
            MYSQL_RES *res;
            int status = mysql_store_result_start(&res, c->handle);
            _evmysql_store_step(c, status, res);
        }
    }
}

void _evmysql_store_step(struct evmysql *c, int status, MYSQL_RES *res)
{
    if (status != 0) 
    {
        c->state = EVMYSQL_STATE_RESULT;
        _evmysql_submit_io(c, status);
    }
    else
    {
        int err = mysql_errno(c->handle);
        c->state = EVMYSQL_STATE_IDLE;
        c->query_cb(c, res, err, c->arg);
    }
}

void _evmysql_submit_io(struct evmysql *c, int status)
{
    short events = 0;
    events |= (status & MYSQL_WAIT_READ) ? EV_READ : 0;
    events |= (status & MYSQL_WAIT_WRITE) ? EV_WRITE : 0;

    struct timeval tv,*tvp = NULL;
    if (status & MYSQL_WAIT_TIMEOUT) {
        const unsigned int timeout_ms = mysql_get_timeout_value_ms(c->handle);
        tv.tv_sec = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;
        tvp = &tv;
    }
    event_assign(&c->ev, evmysql_get_base(c), mysql_get_socket(c->handle), events, _evmysql_event_cb, c);
    event_add(&c->ev, tvp);
}

void _evmysql_event_cb(evutil_socket_t /*fd*/, short what, void *arg)
{
    struct evmysql *c = (struct evmysql *)arg;
    int wait_status = 0;

    wait_status |= (what & EV_READ) ? MYSQL_WAIT_READ : 0;
    wait_status |= (what & EV_WRITE) ? MYSQL_WAIT_WRITE : 0;
    wait_status |= (what & EV_TIMEOUT) ? MYSQL_WAIT_TIMEOUT : 0;
    if (c->state == EVMYSQL_STATE_CONNECT)
    {
        MYSQL *ret = NULL;
        int status = mysql_real_connect_cont(&ret, c->handle, wait_status);
        _evmysql_connect_step(c, status, ret);
    }
    else if (c->state == EVMYSQL_STATE_QUERY)
    {
        int err = 0;
        int status = mysql_query_cont(&err, c->handle, wait_status);
        _evmysql_query_step(c, status, err);
    }
    else if (c->state == EVMYSQL_STATE_RESULT)
    {
        MYSQL_RES *res;
        int status = mysql_store_result_cont(&res, c->handle, wait_status);
        _evmysql_store_step(c, status, res);
    }
}