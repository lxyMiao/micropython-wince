#include "py/mpconfig.h"
#include "py/ringbuf.h"
uintptr_t mp_hal_stdio_poll(uintptr_t poll_flags);
static inline void mp_hal_set_interrupt_char(char c) {}
extern ringbuf_t stdin_ringbuf;