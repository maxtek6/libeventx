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