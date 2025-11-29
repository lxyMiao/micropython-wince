#include <stdint.h>
#define MICROPY_ENABLE_COMPILER     (1)
#define MICROPY_EMIT_ARM            (1)
 #define MICROPY_EMIT_INLINE_THUMB   (1)
// Python internal features.
#define MICROPY_ENABLE_GC                       (1)
#define MICROPY_HELPER_REPL                     (1)
#define MICROPY_ENABLE_FINALISER    (1)
#define MICROPY_ENABLE_PYSTACK      (1)
//#define MICROPY_STACK_CHECK         (1)
#define MICROPY_PY_BUILTINS_MEMORYVIEW  (1)
#define MICROPY_PY_BUILTINS_STR_UNICODE (1)
#define MICROPY_PY_SYS_PLATFORM     "wince"

#define MICROPY_ERROR_REPORTING                 (MICROPY_ERROR_REPORTING_TERSE)
#define MICROPY_LONGINT_IMPL        (MICROPY_LONGINT_IMPL_MPZ)
#define MICROPY_FLOAT_IMPL                      (MICROPY_FLOAT_IMPL_FLOAT)

// Fine control over Python builtins, classes, modules, etc.
#define MICROPY_PY_ASYNC_AWAIT                  (1)
#define MICROPY_PY_BUILTINS_SET                 (1)
#define MICROPY_PY_ATTRTUPLE                    (1)
#define MICROPY_PY_COLLECTIONS                  (1)
#define MICROPY_PY_MATH                         (1)
#define MICROPY_PY_STRUCT                       (1)
#define MICROPY_USE_INTERNAL_ERRNO              (1)
#define MICROPY_ENABLE_SOURCE_LINE          (1)
#define MICROPY_VFS                      (1)
#define MICROPY_READER_VFS                      (1)

#define MICROPY_PY_THREAD           (1)
#define MICROPY_PY_TIME               (1)
#define MICROPY_PY_TIME_INCLUDEFILE             "ports/wince/modtime.c"
#define MICROPY_PY_UOS_VFS               (1)
#define MICROPY_PY_IO                    (1)
#define MICROPY_PY_IO_FILEIO             (1)

#define MICROPY_PY_UCTYPES          (1)
#define MICROPY_PY_DEFLATE          (1)
#define MICROPY_PY_DEFLATE_COMPRESS (1)
#define MICROPY_PY_JSON             (1)
#define MICROPY_PY_RE               (1)
#define MICROPY_PY_HEAPQ            (1)
#define MICROPY_PY_HASHLIB          (1)
#define MICROPY_PY_BINASCII         (1)
#define MICROPY_PY_BINASCII_CRC32   (1)

#define MICROPY_WINCE_HAVE_GETADDRINFO      (1)

#define MICROPY_PY_HASHLIB_SHA1         (1)
#define MICROPY_KBD_EXCEPTION           (1)
#define MICROPY_ENABLE_SCHEDULER        (1)
#define MICROPY_PY_OS                   (1)
#define MICROPY_PY_OS_DUPTERM                   (1)
#define MICROPY_PY_OS_DUPTERM_NOTIFY        (1)
#define MICROPY_PY_WEBSOCKET            (1)
#define MICROPY_PY_WEBREPL            (1)






#define MICROPY_ALLOC_PATH_MAX      (260) 


// Type definitions for the specific machine.
typedef int32_t mp_int_t;
typedef uint32_t mp_uint_t;
typedef uint64_t mp_off_t;

#define alloca(x) __builtin_alloca(x)
#define signbit(x) __builtin_signbit(x)


// Define the port's name and hardware.
#define MICROPY_HW_BOARD_NAME "WindowsCE"
#define MICROPY_HW_MCU_NAME   "armv4t"

#define MP_STATE_PORT MP_STATE_VM

