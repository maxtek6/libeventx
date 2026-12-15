#ifndef _WIN32
#include <mysql_internal.h>

#include <pthread.h>
#include <stdlib.h>

uintptr_t evmysql_mutex_new()
{
    pthread_mutex_t* lock = malloc(sizeof(pthread_mutex_t));
    pthread_mutex_init(lock, NULL);
    return (uintptr_t)lock;
}

void evmysql_mutex_free(uintptr_t lock)
{
    pthread_mutex_destroy((pthread_mutex_t*)lock);
    free((pthread_mutex_t*)lock);
}

void evmysql_mutex_lock(uintptr_t lock)
{
    pthread_mutex_lock((pthread_mutex_t*)lock);
}

void evmysql_mutex_unlock(uintptr_t lock)
{
    pthread_mutex_unlock((pthread_mutex_t*)lock);
}

#endif