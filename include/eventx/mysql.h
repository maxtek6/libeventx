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
    int connect_timeout;
    int read_timeout;
    int write_timeout;
};

struct evmysql;
struct evmysql_pool;

/**
 * @brief Callback function for MySQL query results.
 * @param query The evmysql query event.
 * @param result The MySQL result set, or NULL if the query failed. The caller owns 
 * the result and must call mysql_free_result(result) if it is non-NULL.
 * @param arg User-defined argument passed to the callback.
 */
typedef void (*evmysql_cb)(struct evmysql *ev, void *arg);

/**
 * @brief Callback function for MySQL connection pool query results.
 * @param ev The evmysql query event associated with the result. NULL if the 
 * pool timed out.
 * @param arg User-defined argument passed to the callback.
 * @note The result is never NULL and will not outlive the callback.
 */
typedef void (*evmysql_pool_cb)(struct evmysql_pool *pool, struct evmysql *ev, void *arg);

/**
 * @brief Create a new evmysql query event.
 */
struct evmysql *evmysql_new();

/**
 * @brief Assign an existing evmysql query event to a new MySQL connection and callback.
 * @param ev The evmysql query event to assign.
 * @param base The libevent event base.
 * @param handle The MySQL connection handle.
 * @param cb The callback function to handle query results.
 * @param arg User-defined argument passed to the callback.
 * @note The caller owns the MYSQL handle.
 */
void evmysql_query(
    struct evmysql *ev, 
    struct event_base *base, 
    MYSQL *handle, 
    const char *sql,
    size_t len,
    evmysql_cb cb, 
    void *arg);

/**
 * @brief Free an evmysql query event.
 */
void evmysql_free(struct evmysql *ev);

/**
 * @brief Get the libevent event base associated with the evmysql query event.
 * @param ev The evmysql query event.
 * @return The libevent event base.
 * @note The returned event base may be NULL.
 */
struct event_base *evmysql_get_base(struct evmysql *ev);

/**
 * @brief Get the MySQL connection handle associated with the evmysql query event.
 * @param ev The evmysql query event.
 * @return The MySQL connection handle.
 * @note The returned handle may be NULL.
 */
MYSQL *evmysql_get_handle(struct evmysql *ev);

/**
 * @brief Get the raw MySQL result associated with the evmysql query event.
 * @param ev The evmysql query event.
 * @return The raw MySQL result.
 * @note The returned result may be NULL.
 */
MYSQL_RES *evmysql_get_result(struct evmysql *ev);

/**
 * @brief Take ownership of the raw MySQL result associated with the evmysql query event.
 * @param ev The evmysql query event.
 * @return The raw MySQL result.
 * @note Subsequent calls to evmysql_get_result() will return NULL. The caller 
 * is responsible for freeing the MYSQL_RES object.
 */
MYSQL_RES *evmysql_own_result(struct evmysql *ev);

/**
 * @brief Get the error message associated with the evmysql query event.
 * @param ev The evmysql query event.
 * @return The error message string.
 * @note The returned string may be NULL.
 */
const char *evmysql_get_error(struct evmysql *ev);

/**
 * @brief Create a new MySQL connection pool.
 * @param base The libevent event base. This is optional.
 * @param config The MySQL configuration. Also optional.
 * @param size The number of connections in the pool.
 * @return The newly created MySQL connection pool.
 * @note The caller is responsible for freeing the pool using evmysql_pool_free().
 */
struct evmysql_pool *evmysql_pool_new(struct event_base *base, const struct evmysql_config *config, size_t size);


/**
 * @brief Free a MySQL connection pool.
 * @param pool The MySQL connection pool to free.
 * @note This will close and free all connections in the pool.
 */
void evmysql_pool_free(struct evmysql_pool *pool);

/**
 * @brief Connect all MySQL connections in the pool to the specified database host.
 * @param pool The MySQL connection pool.
 * @param host The database host.
 * @param port The database port.
 * @param user The database user.
 * @param password The database password.
 * @param db The database name.
 * @return 0 on success, non-zero on failure.
 */
int evmysql_pool_connect(
    struct evmysql_pool *pool,
    const char *host, short port,
    const char *user, const char *password, 
    const char *db);

/**
 * @brief Execute a query on the MySQL connection pool.
 * @param pool The MySQL connection pool.
 * @param base The libevent event base. This is optional if the base was 
 * specified when creating the pool.
 * @param timeout The query timeout. The pool will wait indefinitely if this is NULL.
 * @param sql The SQL query string.
 * @param len The length of the SQL query string.
 * @param cb The callback function to be called when the query completes.
 * @param arg The argument to be passed to the callback function.
 * @note If a connection is not immediately available, the pool will allocate a 
 * temporary listener object until a connection is available or a timeout occurs.
 */
void evmysql_pool_query(
    struct evmysql_pool *pool,
    struct event_base *base,
    const struct timeval *timeout,
    const char *sql, size_t len, 
    evmysql_pool_cb cb, void *arg);

#ifdef __cplusplus
}
#endif

#endif // EVENTX_MYSQL_H