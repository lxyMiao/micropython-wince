#include <windows.h>
void mp_hal_delay_ms(mp_uint_t ms) {
    Sleep(ms);
}
void mp_hal_delay_us(mp_uint_t us) {
    Sleep(us/1000);
}
uint64_t mp_hal_time_ns(void) {
    
    return GetTickCount()*1000000;
}

mp_uint_t mp_hal_ticks_ms(void) {
    return (mp_uint_t)(GetTickCount());
}

mp_uint_t mp_hal_ticks_us(void) {
    return (mp_uint_t)(mp_hal_time_ns() / 1000);
}

mp_uint_t mp_hal_ticks_cpu(void) {
    return (mp_uint_t)(mp_hal_time_ns() & UINT32_MAX);
}
