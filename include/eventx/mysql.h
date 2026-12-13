#ifndef EVENTX_MYSQL_H
#define EVENTX_MYSQL_H

#include <event2/event.h>
#include <mysql/mysql.h>

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

struct evmysql_config
{
    unsigned int connect_timeout;
    unsigned int read_timeout;
    unsigned int write_timeout;
};
struct evmysql;
struct evmysql_pool;

typedef void (*evmysql_connect_cb)(struct evmysql *conn, unsigned int err, void *arg);

// Note: Caller owns `result` if non-NULL and must call mysql_free_result(result)
typedef void (*evmysql_query_cb)(struct evmysql *conn, MYSQL_RES *result, unsigned int err, void *arg);

// Note: Caller owns conn iff acquired from the pool. Will be NULL if no connection is available.
typedef void (*evmysql_pool_cb)(struct evmysql_pool *pool, struct evmysql *conn, void *arg);

struct evmysql *evmysql_new(struct event_base *base, const struct evmysql_config *config);

void evmysql_free(struct evmysql *client);

void evmysql_connect(struct evmysql *client, const char *host, unsigned int port,
                     const char *user, const char *pass, const char *db, evmysql_connect_cb cb, void *arg);

void evmysql_query(struct evmysql *client, const char *sql, 
                   size_t len, evmysql_query_cb cb, void *arg);

struct event_base *evmysql_get_base(struct evmysql *client);

MYSQL *evmysql_get_handle(struct evmysql *client);

struct evmysql_pool *evmysql_pool_new(
    struct event_base *base, 
    const struct evmysql_config *config, 
    const struct timeval *timeout,
    size_t size);

void evmysql_pool_free(struct evmysql_pool *pool);

int evmysql_pool_connect(struct evmysql_pool *pool, const char *host, unsigned int port,
                          const char *user, const char *pass, const char *db);

void evmysql_pool_acquire(struct evmysql_pool *pool, 
                          evmysql_pool_cb cb, void *arg);

void evmysql_pool_release(struct evmysql *client);

#ifdef __cplusplus
}
#endif

#endif // EVENTX_MYSQL_H