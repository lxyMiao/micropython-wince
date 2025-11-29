#include <stdio.h>
#include "py/obj.h"      
#include "py/ringbuf.h"
#include "extmod/misc.h"
#if MICROPY_HW_ENABLE_UART_REPL || MICROPY_HW_USB_CDC || MICROPY_PY_OS_DUPTERM_NOTIFY

#ifndef MICROPY_HW_STDIN_BUFFER_LEN
#define MICROPY_HW_STDIN_BUFFER_LEN 512
#endif

static uint8_t stdin_ringbuf_array[MICROPY_HW_STDIN_BUFFER_LEN];
ringbuf_t stdin_ringbuf = { stdin_ringbuf_array, sizeof(stdin_ringbuf_array) };

#endif
uintptr_t mp_hal_stdio_poll(uintptr_t poll_flags) {
    uintptr_t ret = 0;
    #if MICROPY_PY_OS_DUPTERM
    ret |= mp_os_dupterm_poll(poll_flags);
    #endif
    return ret;
}
// Receive single character, blocking until one is available.
int mp_hal_stdin_rx_chr(void) {
    for (;;) {
    //unsigned char c = 0;
    //c=getchar();
    #if MICROPY_HW_USB_CDC || MICROPY_HW_ENABLE_UART_REPL || MICROPY_PY_OS_DUPTERM_NOTIFY
        int ch = ringbuf_get(&stdin_ringbuf);
        if (ch != -1) {
            return ch;
        }
        #endif
      #if MICROPY_PY_OS_DUPTERM
        int dupterm_c = mp_os_dupterm_rx_chr();
        if (dupterm_c >= 0) {
            return dupterm_c;
        }
        #endif
     mp_event_wait_indefinite();
    }
}

// Send the string of given length.
mp_uint_t mp_hal_stdout_tx_strn(const char *str, mp_uint_t len) {
        bool did_write = false;
    int r = fwrite(str, len,1,stdout);
     #if MICROPY_PY_OS_DUPTERM
    int dupterm_res = mp_os_dupterm_tx_strn(str, len);
    if (dupterm_res >= 0) {
        did_write = true;
        r = MIN((mp_uint_t)dupterm_res, r);
    }
    #endif
     return did_write ? r : 0;
}
#ifndef HAVE_NEARBYINTF
float __cdecl  nearbyintf(float x) {
    return __builtin_nearbyintf(x);
}
#endif

