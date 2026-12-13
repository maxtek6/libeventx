#ifndef MYSQL_INTERNAL_H
#define MYSQL_INTERNAL_H

#include <eventx/mysql.h>

#include <event2/event_struct.h>

#include <stdlib.h>

enum evmysql_state {
    EVMYSQL_STATE_IDLE,
    EVMYSQL_STATE_CONNECT,
    EVMYSQL_STATE_QUERY,
    EVMYSQL_STATE_RESULT
};

struct evmysql 
{
    struct event_base *base;
    MYSQL *handle;
    enum evmysql_state state;
    int query_status;
    struct event ev;

    evmysql_connect_cb connect_cb;
    evmysql_query_cb query_cb;
    void *arg;
};



#endif // MYSQL_INTERNAL_H