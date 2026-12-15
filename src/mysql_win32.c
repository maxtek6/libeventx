#ifdef _WIN32
#include <mysql_internal.h>

#include <windows.h>

uintptr_t evmysql_mutex_new()
{
    SRWLOCK* lock = malloc(sizeof(SRWLOCK));
    *lock = SRWLOCK_INIT;
    return (uintptr_t)lock;
}

void evmysql_mutex_free(uintptr_t lock)
{
    free((SRWLOCK*)lock);
}

void evmysql_mutex_lock(uintptr_t lock)
{
    AcquireSRWLockExclusive((SRWLOCK*)lock);
}

void evmysql_mutex_unlock(uintptr_t lock)
{
    ReleaseSRWLockExclusive((SRWLOCK*)lock);
}

#endif