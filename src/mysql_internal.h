#ifndef MYSQL_INTERNAL_H
#define MYSQL_INTERNAL_H

#include <stdint.h>

uintptr_t evmysql_mutex_new();
void evmysql_mutex_free(uintptr_t lock);
void evmysql_mutex_lock(uintptr_t lock);
void evmysql_mutex_unlock(uintptr_t lock);

#endif // MYSQL_INTERNAL_H