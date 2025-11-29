// mpthreadport.h
#ifndef _MPTHREADPORT_H_
#define _MPTHREADPORT_H_

//#include <windef.h>
#include <stddef.h>

typedef unsigned long DWORD;
typedef void *HANDLE;

typedef struct _mp_thread_mutex_t {
    HANDLE handle;
} mp_thread_mutex_t;
void mp_thread_init(void);
void mp_thread_deinit(void);
DWORD mp_thread_get_current_id(void);

#endif // _MPTHREADPORT_H_