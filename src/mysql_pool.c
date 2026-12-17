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

#include <eventx/mysql.h>
#include <eventx/mysql_struct.h>
#include <mysql_internal.h>

#include <string.h>
#include <stdlib.h>

struct evmysql_node
{
    struct evmysql ev;
    evmysql_pool_cb cb;
    void *arg;
    union {
        struct {
            struct evmysql_node *prev;
            struct evmysql_node *next;
        } _link;
        struct {
            struct evmysql_pool *pool;
            uintptr_t reserved;
        } _alloc;
    } _meta;
};

struct evmysql_listener
{
    struct event timer;
    evmysql_pool_cb cb;
    void *arg;
    char *sql;
    size_t len;
    struct evmysql_pool *pool;
    struct evmysql_listener *prev;
    struct evmysql_listener *next;
};

struct evmysql_node_list
{
    struct evmysql_node *head;
    struct evmysql_node *tail;
    uintptr_t lock;
};

struct evmysql_listener_list
{
    struct evmysql_listener *head;
    struct evmysql_listener *tail;
    uintptr_t lock;
};

struct evmysql_listener *_evmysql_listener_new(
    struct evmysql_pool *pool, 
    struct event_base *base, 
    event_callback_fn cb_fn,
    evmysql_pool_cb cb,
    void *arg,
    const char *sql,
    size_t len
)
{
    struct evmysql_listener *listener = malloc(sizeof(struct evmysql_listener));
    listener->cb = cb;
    listener->arg = arg;
    listener->sql = strdup(sql);
    listener->len = len;
    listener->pool = pool;
    listener->prev = NULL;
    listener->next = NULL;
    event_assign(&listener->timer, base, -1, 0, cb_fn, listener);
    return listener;
}

void _evmysql_listener_free(struct evmysql_listener *listener)
{
    event_del(&listener->timer);
    free(listener->sql);
    free(listener);
}

struct evmysql_listener *_evmysql_listener_list_pop(struct evmysql_listener_list *list)
{
    evmysql_mutex_lock(list->lock);
    struct evmysql_listener *listener = list->head;
    if (listener) {
        list->head = listener->next;
        if (list->head) {
            list->head->prev = NULL;
        } else {
            list->tail = NULL;
        }
    }
    evmysql_mutex_unlock(list->lock);
    if (listener)
        event_del(&listener->timer);
    return listener;
}

void _evmysql_listener_list_push(struct evmysql_listener_list *list, struct evmysql_listener *listener, const struct timeval *tv)
{
    evmysql_mutex_lock(list->lock);
    listener->next = NULL;
    if (list->tail) {
        list->tail->next = listener;
        listener->prev = list->tail;
        list->tail = listener;
    } else {
        list->head = list->tail = listener;
        listener->prev = NULL;
    }
    evmysql_mutex_unlock(list->lock);
    event_add(&listener->timer, tv);
}

struct evmysql_pool
{
    struct event_base *base;
    struct evmysql_node *nodes;
    size_t size;
    struct evmysql_node_list free_nodes;
    struct evmysql_listener_list listeners;
};

static void _evmysql_node_list_push(struct evmysql_node_list *list, struct evmysql_node *node)
{
    evmysql_mutex_lock(list->lock);
    node->_meta._link.next = NULL;
    if (list->tail) {
        list->tail->_meta._link.next = node;
        node->_meta._link.prev = list->tail;
        list->tail = node;
    } else {
        list->head = list->tail = node;
        node->_meta._link.prev = NULL;
    }
    evmysql_mutex_unlock(list->lock);
}

static void _evmysql_listener_list_remove(struct evmysql_listener_list *list, struct evmysql_listener *listener)
{
    evmysql_mutex_lock(list->lock);
    if (listener->prev) {
        listener->prev->next = listener->next;
    } else {
        list->head = listener->next;
    }
    if (listener->next) {
        listener->next->prev = listener->prev;
    } else {
        list->tail = listener->prev;
    }
    evmysql_mutex_unlock(list->lock);
}

static struct evmysql_node *_evmysql_node_list_pop(struct evmysql_node_list *list)
{
    evmysql_mutex_lock(list->lock);
    struct evmysql_node *node = list->head;
    if (node) {
        list->head = node->_meta._link.next;
        if (list->head) {
            list->head->_meta._link.prev = NULL;
        } else {
            list->tail = NULL;
        }
    }
    evmysql_mutex_unlock(list->lock);
    return node;
}

static void _evmysql_listener_timeout_cb(evutil_socket_t /*fd*/, short /*what*/, void *arg)
{
    struct evmysql_listener *listener = (struct evmysql_listener *)(arg);
    _evmysql_listener_list_remove(&listener->pool->listeners, listener);
    listener->cb(listener->pool, NULL, listener->arg);
    _evmysql_listener_free(listener);
}

static void _evmysql_cb(struct evmysql *ev, void *arg)
{
    struct evmysql_node *node = (struct evmysql_node *)(arg);
    struct evmysql_pool *pool = node->_meta._alloc.pool;
    node->cb(pool, &node->ev, node->arg);
    struct evmysql_listener *listener = _evmysql_listener_list_pop(&pool->listeners);
    if (listener) 
    {
        node->cb = listener->cb;
        node->arg = listener->arg;
        node->_meta._alloc.pool = pool;
        evmysql_query(&node->ev, evmysql_get_base(&node->ev), node->ev.handle,listener->sql, listener->len, _evmysql_cb, node);
        _evmysql_listener_free(listener);
    }
    else
    {
        _evmysql_node_list_push(&pool->free_nodes, node);
    }
}

struct evmysql_pool *evmysql_pool_new(struct event_base *base, const struct evmysql_config *config, size_t size)
{
    struct evmysql_pool *pool = malloc(sizeof(struct evmysql_pool));
    pool->base = base;
    pool->size = size;
    pool->nodes = calloc(size, sizeof(struct evmysql_node));
    for (size_t i = 0; i < size; i++) 
    {
        struct evmysql_node *node = (pool->nodes + i);
        node->ev.handle = mysql_init(NULL);
        mysql_options(node->ev.handle, MYSQL_OPT_NONBLOCK, NULL);
        if (config)
        {
            mysql_options(node->ev.handle, MYSQL_OPT_CONNECT_TIMEOUT, &config->connect_timeout);
            mysql_options(node->ev.handle, MYSQL_OPT_READ_TIMEOUT, &config->read_timeout);
            mysql_options(node->ev.handle, MYSQL_OPT_WRITE_TIMEOUT, &config->write_timeout);
        }
    }
    pool->free_nodes.head = NULL;
    pool->free_nodes.tail = NULL;
    pool->listeners.head = NULL;
    pool->listeners.tail = NULL;
    pool->free_nodes.lock = evmysql_mutex_new();
    pool->listeners.lock = evmysql_mutex_new();
    return pool;
}

void evmysql_pool_free(struct evmysql_pool *pool)
{
    for (size_t i = 0; i < pool->size; i++)
    {
        struct evmysql_node *node = pool->nodes + i;
        if (node->ev.handle)
        {
            mysql_close(node->ev.handle);
        }
    }
    free(pool->nodes);
    evmysql_mutex_free(pool->free_nodes.lock);
    evmysql_mutex_free(pool->listeners.lock);
    free(pool);
}

int evmysql_pool_connect(
    struct evmysql_pool *pool,
    const char *host, short port,
    const char *user, const char *password, 
    const char *db)
{
    int result = 0;
    size_t offset = 0;
    while (!result && offset < pool->size)
    {
        struct evmysql_node *node = pool->nodes + offset;
        if (mysql_real_connect(node->ev.handle, host, user, password, db, port, NULL, 0))
        {
            _evmysql_node_list_push(&pool->free_nodes, node);
        }
        else
            result = mysql_errno(node->ev.handle);
        offset++;
    }
    return result;
}

void evmysql_pool_query(
    struct evmysql_pool *pool,
    struct event_base *base,
    const struct timeval *timeout,
    const char *sql, size_t len, 
    evmysql_pool_cb cb, void *arg)
{
    struct evmysql_node *node = _evmysql_node_list_pop(&pool->free_nodes);
    if (node)
    {
        node->cb = cb;
        node->arg = arg;
        node->_meta._alloc.pool = pool;
        evmysql_query(&node->ev, base ? base : pool->base, node->ev.handle, sql, len, _evmysql_cb, node);
    }
    else
    {
        struct evmysql_listener *listener = _evmysql_listener_new(pool,base ? base : pool->base, _evmysql_listener_timeout_cb, cb, arg,sql, len);
        _evmysql_listener_list_push(&pool->listeners, listener, timeout);
    }
}