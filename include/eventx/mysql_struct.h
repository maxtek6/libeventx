#ifndef EVENTX_MYSQL_STRUCT_H
#define EVENTX_MYSQL_STRUCT_H

#include <mysql/mysql.h>
#include <event2/event_struct.h>


#ifdef __cplusplus
extern "C" {
#endif

enum evmysql_state {
    EVMYSQL_STATE_IDLE,
    EVMYSQL_STATE_QUERY,
    EVMYSQL_STATE_RESULT
};

struct evmysql
{
    struct event ev;
    enum evmysql_state state;
    int status;
    MYSQL *handle;
    MYSQL_RES *result;
    void (*cb)(struct evmysql *ev, void *arg);
    void *arg;
};

#ifdef __cplusplus
}
#endif

#endif // EVENTX_MYSQL_STRUCT_H