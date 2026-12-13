#include <mysql_internal.h>

#include <string.h>

struct evmysql_connection_node
{
    struct evmysql conn;
    union
    {
        struct link_info {
            struct evmysql_connection_node *prev;
            struct evmysql_connection_node *next;
        } _link;
        struct alloc_info {
            struct evmysql_pool *pool;
            intptr_t reserved;
        } _alloc;
    } _meta;    
};

struct evmysql_listener_node
{
    struct event ev;
    evmysql_pool_cb cb;
    void *arg;
    struct evmysql_pool *pool;
    struct evmysql_listener_node *next;
};

struct evmysql_pool
{
    struct event_base *base;
    struct evmysql_connection_node *head;
    struct evmysql_connection_node *tail;
    struct evmysql_connection_node *data;
    size_t size;
    struct evmysql_listener_node *queue;
    struct timeval *timeout;
};

static void _evmysql_pool_timeout(evutil_socket_t /*fd*/, short /*events*/, void *arg)
{
    struct evmysql_listener_node *node = arg;
    struct evmysql_pool *pool = node->pool;
}

static struct evmysql_connection_node * _evmysql_pool_pop(struct evmysql_pool *pool)
{
    if (!pool->head)
        return NULL;
    struct evmysql_connection_node *node = pool->head;
    pool->head = node->_meta._link.next;
    if (!pool->head)
        pool->tail = NULL;
    node->_meta._alloc.pool = pool;
    return node;
}

struct evmysql_pool *evmysql_pool_new(struct event_base *base, 
    const struct evmysql_config *config, 
    const struct timeval *timeout,
    size_t size)
{
    struct evmysql_pool *pool = malloc(sizeof(struct evmysql_pool));
    pool->base = base;
    pool->data = calloc(size, sizeof(struct evmysql_connection_node));
    pool->head = NULL;
    pool->tail = NULL;
    pool->size = size;
    pool->queue = NULL;

    if (timeout)
    {
        pool->timeout = malloc(sizeof(struct timeval));
        memcpy(pool->timeout, timeout, sizeof(struct timeval));
    }
    else
        pool->timeout = NULL;
    
    for (size_t i = 0; i < size; ++i)
    {
        struct evmysql_connection_node *node = (pool->data + i);
        node->conn.base = base;
        node->conn.handle = mysql_init(NULL);
        mysql_options(node->conn.handle, MYSQL_OPT_NONBLOCK, NULL);
        if (config)
        {
            mysql_options(node->conn.handle, MYSQL_OPT_CONNECT_TIMEOUT, &config->connect_timeout);
            mysql_options(node->conn.handle, MYSQL_OPT_READ_TIMEOUT, &config->read_timeout);
            mysql_options(node->conn.handle, MYSQL_OPT_WRITE_TIMEOUT, &config->write_timeout);    
        }
        node->_meta._alloc.pool = pool;
    }

    return pool;
}

void evmysql_pool_free(struct evmysql_pool *pool)
{
    if (pool->timeout)
        free(pool->timeout);
    if (pool->data)
    {
        for (size_t i = 0; i < pool->size; ++i)
        {
            struct evmysql_connection_node *node = (pool->data + i);
            if (node->conn.handle)
                mysql_close(node->conn.handle);
        }
        free(pool->data);
    }
    if (pool->queue)
    {
        struct evmysql_listener_node *node = pool->queue;
        while (node)
        {
            struct evmysql_listener_node *next = node->next;
            evtimer_del(&node->ev);
            free(node);
            node = next;
        }
    }
    free(pool);
}

int evmysql_pool_connect(struct evmysql_pool *pool, const char *host, unsigned int port,
                          const char *user, const char *pass, const char *db)
{
    int result = 0;
    size_t offset = 0;
    while (!result && offset < pool->size)
    {
        struct evmysql_connection_node *node = (pool->data + offset);
        if(!mysql_real_connect(node->conn.handle, host, user, pass, db, port, NULL, 0))
            result = mysql_errno(node->conn.handle);
        else
            evmysql_pool_release(&node->conn);
        ++offset;
    }
    return result;

}

void evmysql_pool_acquire(struct evmysql_pool *pool, evmysql_pool_cb cb, void *arg)
{
    struct evmysql *conn = (struct evmysql *)_evmysql_pool_pop(pool);
    if (conn)
    {
        cb(pool, conn, arg);
    }
    else if (pool->timeout)
    {
        struct evmysql_listener_node *node = malloc(sizeof(struct evmysql_listener_node));
        node->cb = cb;
        node->arg = arg;
        node->pool = pool;
        node->next = NULL;
        event_assign(&node->ev, pool->base, -1, EV_TIMEOUT, _evmysql_pool_timeout, node);
        evtimer_add(&node->ev, pool->timeout);
        if (pool->queue)
        {
            struct evmysql_listener_node *tail = pool->queue;
            while (tail->next)
                tail = tail->next;
            tail->next = node;
        }
        else
            pool->queue = node;
    }
    else
    {
        cb(pool, NULL, arg);
    }
}

void evmysql_pool_release(struct evmysql *conn)
{
    struct evmysql_connection_node *node = (struct evmysql_connection_node *)conn;
    struct evmysql_pool *pool = node->_meta._alloc.pool;
    if (pool->queue)
    {
        struct evmysql_listener_node *node = pool->queue;
        pool->queue = node->next;
        evtimer_del(&node->ev);
        node->cb(pool, conn, node->arg);
        free(node);
    }
    else
    {
        if (pool->tail)
        {
            pool->tail->_meta._link.next = node;
            node->_meta._link.prev = pool->tail;
            node->_meta._link.next = NULL;
            pool->tail = node;
        }
        else
        {
            pool->head = node;
            pool->tail = node;
            node->_meta._link.prev = NULL;
            node->_meta._link.next = NULL;
        }
    }
}