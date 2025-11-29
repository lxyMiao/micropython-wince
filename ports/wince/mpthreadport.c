// mpthreadport.c
#include <windows.h>
#include <stdlib.h>
#include "py/mpconfig.h"
#include "py/mpstate.h"
#include "py/mpthread.h"      
#include "mpthreadport.h"

static DWORD tls_index = TLS_OUT_OF_INDEXES;
 typedef struct {
        void *(*entry)(void*);
        void *arg;
    } thread_params_t;
static DWORD WINAPI thread_wrapper(LPVOID arg) {
   

    thread_params_t *params = (thread_params_t*)arg;
    void *(*entry)(void*) = params->entry;
    void *thread_arg = params->arg;
    free(params);

    
    TlsSetValue(tls_index, NULL);

    entry(thread_arg);

    return 0;
}



mp_uint_t mp_thread_create(void *(*entry)(void*), void *arg, size_t *stack_size) {
    thread_params_t *params = malloc(sizeof(thread_params_t));
    if (!params) {
        return 1; 
    }
    params->entry = entry;
    params->arg = arg;

    DWORD dwStackSize = stack_size ? (DWORD)*stack_size : 0;
    HANDLE hThread = CreateThread(
        NULL,
        dwStackSize,
        thread_wrapper,
        params,
        0,
        NULL
    );

    if (hThread == NULL) {
        free(params);
        return 1; 
    }

    CloseHandle(hThread);
    return 0; 
}

void mp_thread_init(void) {
    tls_index = TlsAlloc();
    if (tls_index == TLS_OUT_OF_INDEXES) {
       
        while (1);
    }
   
    TlsSetValue(tls_index, NULL);
}

void mp_thread_deinit(void) {
    if (tls_index != TLS_OUT_OF_INDEXES) {
        TlsFree(tls_index);
        tls_index = TLS_OUT_OF_INDEXES;
    }
}

struct _mp_state_thread_t *mp_thread_get_state(void) {
    if (tls_index == TLS_OUT_OF_INDEXES) {
        return NULL;
    }
    return (struct _mp_state_thread_t *)TlsGetValue(tls_index);
}

void mp_thread_set_state(struct _mp_state_thread_t *state) {
    if (tls_index != TLS_OUT_OF_INDEXES) {
        TlsSetValue(tls_index, state);
    }
}

mp_uint_t mp_thread_get_id(void) {
    return (mp_uint_t)GetCurrentThreadId();
}


void mp_thread_mutex_init(mp_thread_mutex_t *mutex) {
    mutex->handle = CreateMutex(NULL, FALSE, NULL);
}

int mp_thread_mutex_lock(mp_thread_mutex_t *mutex, int wait) {
    if (wait) {
        WaitForSingleObject(mutex->handle, INFINITE);
        return 1;
    } else {
        DWORD ret = WaitForSingleObject(mutex->handle, 0);
        return (ret == WAIT_OBJECT_0) ? 1 : 0;
    }
}

void mp_thread_mutex_unlock(mp_thread_mutex_t *mutex) {
    ReleaseMutex(mutex->handle);
}

void mp_thread_mutex_deinit(mp_thread_mutex_t *mutex) {
    CloseHandle(mutex->handle);
}
void mp_thread_start(void) {
}

void mp_thread_finish(void) {
}