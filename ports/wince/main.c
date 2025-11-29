#include "py/builtin.h"
#include "py/compile.h"
#include "py/gc.h"
#include "py/mperrno.h"
#include "py/stackctrl.h"
#include "shared/runtime/gchelper.h"
#include "shared/runtime/pyexec.h"
#include <stdlib.h>
// Allocate memory for the MicroPython GC heap.
#define HEAP_SIZE 1024*1024*16

int main(int argc, char **argv) {
    
    mp_thread_init();
    static mp_state_thread_t main_ts;
    mp_thread_set_state(&main_ts);
    mp_cstack_init_with_sp_here(2048);
     mp_stack_set_limit(65535);
    // Initialise the MicroPython runtime.
    void* heap=malloc(HEAP_SIZE);
    gc_init(heap, heap+HEAP_SIZE);
    #if MICROPY_ENABLE_PYSTACK
    static mp_obj_t pystack[20480];
    mp_pystack_init(pystack, &pystack[20480]);
    #endif

    
  
    mp_init();
    //MP_STATE_VM(default_emit_opt) = MP_EMIT_OPT_NATIVE_PYTHON;
    pyexec_frozen_module("boot.py",false);
    pyexec_file_if_exists("/wince/Temp/main.py");
    pyexec_friendly_repl();

    // Deinitialise the runtime.
    mp_thread_deinit();
    gc_sweep_all();
    mp_deinit();
    free(heap);
    return 0;
}

// Handle uncaught exceptions (should never be reached in a correct C implementation).
void nlr_jump_fail(void *val) {
    for (;;) {
    }
}

// Do a garbage collection cycle.
void gc_collect(void) {
    gc_collect_start();
    gc_helper_collect_regs_and_stack();
    gc_collect_end();
}


