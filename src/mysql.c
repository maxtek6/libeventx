#include <eventx/mysql_struct.h>
#include <eventx/mysql.h>
#include <stdlib.h>

static void _evmysql_query_step(struct evmysql *c, struct event_base *base, int err);
static void _evmysql_store_step(struct evmysql *c);
static void _evmysql_submit_io(struct evmysql *c, struct event_base *base);
static void _evmysql_event_cb(evutil_socket_t fd, short what, void *arg);
static void _evmysql_invoke(struct evmysql *ev);

struct evmysql *evmysql_new()
{
    struct evmysql *c = calloc(1, sizeof(struct evmysql));
    return c;
}

void evmysql_query(
    struct evmysql *ev, 
    struct event_base *base, 
    MYSQL *handle, 
    const char *sql,
    size_t len,
    evmysql_cb cb, 
    void *arg)
{
    ev->state = EVMYSQL_STATE_QUERY;
    ev->handle = handle;
    ev->cb = cb;
    ev->arg = arg;
    int err = 0;
    ev->status = mysql_real_query_start(&err, handle, sql, len);
    _evmysql_query_step(ev, base, err);
}

void evmysql_free(struct evmysql *ev)
{
    event_del(&ev->ev);
    free(ev);
}

struct event_base *evmysql_get_base(struct evmysql *ev)
{
    return ev->ev.ev_base;
}

MYSQL *evmysql_get_handle(struct evmysql *ev)
{
    return ev->handle;
}

MYSQL_RES *evmysql_get_result(struct evmysql *ev)
{
    return ev->result;
}

MYSQL_RES *evmysql_own_result(struct evmysql *ev)
{
    MYSQL_RES *res = ev->result;
    ev->result = NULL;
    return res;
}

const char *evmysql_get_error(struct evmysql *ev)
{
    const char *result = NULL;
    int err = mysql_errno(ev->handle);
    if (err != 0)
        result = mysql_error(ev->handle);
    return result;
}

void _evmysql_query_step(struct evmysql *ev, struct event_base *base, int err)
{
    fprintf(stderr, "_evmysql_query_step\n");
    if (ev->status != 0)
    {
        _evmysql_submit_io(ev, base);
    }
    else
    {
        if (err != 0)
        {
            ev->state = EVMYSQL_STATE_IDLE;
            ev->cb(ev, ev->arg);
        }
        else
        {
            ev->state = EVMYSQL_STATE_RESULT;
            ev->result = NULL;
            ev->status = mysql_store_result_start(&ev->result, ev->handle);
            _evmysql_store_step(ev);
        }
    }
}

void _evmysql_store_step(struct evmysql *ev)
{
    fprintf(stderr, "_evmysql_store_step\n");
    if (ev->status != 0) 
    {
        _evmysql_submit_io(ev, NULL);
    }
    else
    {
        ev->state = EVMYSQL_STATE_IDLE;
        ev->cb(ev, ev->arg);
        if (ev->result)
        {
            mysql_free_result(ev->result);
            ev->result = NULL;
        }
    }
}

void _evmysql_submit_io(struct evmysql *ev, struct event_base *base)
{
    fprintf(stderr, "_evmysql_submit_io\n");
    short events = 0;
    events |= (ev->status & MYSQL_WAIT_READ) ? EV_READ : 0;
    events |= (ev->status & MYSQL_WAIT_WRITE) ? EV_WRITE : 0;

    struct timeval tv,*tvp = NULL;
    if (ev->status & MYSQL_WAIT_TIMEOUT) {
        const unsigned int timeout_ms = mysql_get_timeout_value_ms(ev->handle);
        tv.tv_sec = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;
        tvp = &tv;
    }
    struct event_base *next_base = (base) ? base : evmysql_get_base(ev);
    event_assign(&ev->ev, next_base, mysql_get_socket(ev->handle), events, _evmysql_event_cb, ev);
    event_add(&ev->ev, tvp);
}

void _evmysql_event_cb(evutil_socket_t /*fd*/, short what, void *arg)
{
    fprintf(stderr, "_evmysql_event_cb\n");
    struct evmysql *c = (struct evmysql *)arg;
    int wait_status = 0;

    wait_status |= (what & EV_READ) ? MYSQL_WAIT_READ : 0;
    wait_status |= (what & EV_WRITE) ? MYSQL_WAIT_WRITE : 0;
    wait_status |= (what & EV_TIMEOUT) ? MYSQL_WAIT_TIMEOUT : 0;
    if (c->state == EVMYSQL_STATE_QUERY)
    {
        int err = 0;
        c->status = mysql_query_cont(&err, c->handle, wait_status);
        _evmysql_query_step(c, NULL, err);
    }
    else if (c->state == EVMYSQL_STATE_RESULT)
    {
        c->result = NULL;
        c->status = mysql_store_result_cont(&c->result, c->handle, wait_status);
        _evmysql_store_step(c);
    }
}

void _evmysql_invoke(struct evmysql *ev)
{
    ev->cb(ev, ev->arg);
    if (ev->result)
    {
        mysql_free_result(ev->result);
        ev->result = NULL;
    }
}