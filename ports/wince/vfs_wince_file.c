// ports/wince/vfs_wince_file.c
#include <windows.h>
#include "py/mphal.h"
#include "py/runtime.h"
#include "py/stream.h"
#include "ports/wince/vfs_wince.h"

typedef struct _mp_obj_vfs_wince_file_t {
    mp_obj_base_t base;
    HANDLE fd;
} mp_obj_vfs_wince_file_t;

static void check_fd_is_open(const mp_obj_vfs_wince_file_t *o) {
    if (o->fd == INVALID_HANDLE_VALUE) {
        mp_raise_ValueError(MP_ERROR_TEXT("I/O operation on closed file"));
    }
}

static void vfs_wince_file_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind) {
    (void)kind;
    mp_obj_vfs_wince_file_t *self = MP_OBJ_TO_PTR(self_in);
    mp_printf(print, "<io.FileIO %p>", self->fd);
}

// --- UTF-8 to UTF-16 helper (inline for file.c) ---
static WCHAR *utf8_to_utf16(const char *utf8) {
    size_t len = strlen(utf8);
    char *norm = m_new(char, len + 1);
    for (size_t i = 0; i <= len; i++) {
        norm[i] = (utf8[i] == '/') ? '\\' : utf8[i];
    }

    int wlen = MultiByteToWideChar(CP_UTF8, 0, norm, -1, NULL, 0);
    WCHAR *w = m_new(WCHAR, wlen);
    MultiByteToWideChar(CP_UTF8, 0, norm, -1, w, wlen);
    m_free(norm);
    return w;
}
mp_obj_t mp_vfs_wince_file_open(const mp_obj_type_t *type, mp_obj_t file_in, mp_obj_t mode_in) {
    const char *mode_s = mp_obj_str_get_str(mode_in);
    DWORD access = 0, disposition = 0;

    while (*mode_s) {
        switch (*mode_s++) {
            case 'r': access = GENERIC_READ; disposition = OPEN_EXISTING; break;
            case 'w': access = GENERIC_WRITE; disposition = CREATE_ALWAYS; break;
            case 'a': access = GENERIC_WRITE; disposition = OPEN_ALWAYS; break;
            case '+': access |= GENERIC_READ | GENERIC_WRITE; break;
            case 'b': type = &mp_type_vfs_wince_fileio; break;
        }
    }

    mp_obj_vfs_wince_file_t *o = mp_obj_malloc_with_finaliser(mp_obj_vfs_wince_file_t, type);
    o->fd = INVALID_HANDLE_VALUE;

    if (mp_obj_is_small_int(file_in)) {
        // Not supported on WinCE (no fd inheritance like Unix)
        mp_raise_NotImplementedError(MP_ERROR_TEXT("integer file descriptor"));
    }

    const char *fname = mp_obj_str_get_str(file_in);
    WCHAR *wname = utf8_to_utf16(fname);

    HANDLE h = CreateFileW(
        wname,
        access,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        disposition,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );
    m_free(wname);

    if (h == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND) mp_raise_OSError(MP_ENOENT);
        else if (err == ERROR_ACCESS_DENIED) mp_raise_OSError(MP_EACCES);
        else mp_raise_OSError(MP_EIO);
    }

    if (access & GENERIC_WRITE && disposition == OPEN_ALWAYS) {
        // For 'a' mode, seek to end
        SetFilePointer(h, 0, NULL, FILE_END);
    }

    o->fd = h;
    return MP_OBJ_FROM_PTR(o);
}

static mp_obj_t vfs_wince_file_fileno(mp_obj_t self_in) {
    // WinCE has no fileno concept; return handle as int (for debugging)
    mp_obj_vfs_wince_file_t *self = MP_OBJ_TO_PTR(self_in);
    check_fd_is_open(self);
    return mp_obj_new_int((mp_int_t)(uintptr_t)self->fd);
}
static MP_DEFINE_CONST_FUN_OBJ_1(vfs_wince_file_fileno_obj, vfs_wince_file_fileno);

static mp_uint_t vfs_wince_file_read(mp_obj_t o_in, void *buf, mp_uint_t size, int *errcode) {
    mp_obj_vfs_wince_file_t *o = MP_OBJ_TO_PTR(o_in);
    check_fd_is_open(o);
    DWORD nread;
    if (!ReadFile(o->fd, buf, size, &nread, NULL)) {
        *errcode = MP_EIO;
        return MP_STREAM_ERROR;
    }
    return nread;
}

static mp_uint_t vfs_wince_file_write(mp_obj_t o_in, const void *buf, mp_uint_t size, int *errcode) {
    mp_obj_vfs_wince_file_t *o = MP_OBJ_TO_PTR(o_in);
    check_fd_is_open(o);
    DWORD nwrite;
    if (!WriteFile(o->fd, buf, size, &nwrite, NULL)) {
        *errcode = MP_EIO;
        return MP_STREAM_ERROR;
    }
    return nwrite;
}

static mp_uint_t vfs_wince_file_ioctl(mp_obj_t o_in, mp_uint_t request, uintptr_t arg, int *errcode) {
    mp_obj_vfs_wince_file_t *o = MP_OBJ_TO_PTR(o_in);
    switch (request) {
        case MP_STREAM_FLUSH:
            if (!FlushFileBuffers(o->fd)) {
                *errcode = MP_EIO;
                return MP_STREAM_ERROR;
            }
            return 0;

        case MP_STREAM_SEEK: {
            struct mp_stream_seek_t *s = (struct mp_stream_seek_t *)arg;
            DWORD whence;
            switch (s->whence) {
                case SEEK_SET: whence = FILE_BEGIN; break;
                case SEEK_CUR: whence = FILE_CURRENT; break;
                case SEEK_END: whence = FILE_END; break;
                default: *errcode = MP_EINVAL; return MP_STREAM_ERROR;
            }
            LONG high = 0;
            DWORD low = SetFilePointer(o->fd, (LONG)s->offset, &high, whence);
            if (low == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR) {
                *errcode = MP_EIO;
                return MP_STREAM_ERROR;
            }
            s->offset = ((mp_off_t)high << 32) | low;
            return 0;
        }

        case MP_STREAM_CLOSE:
            if (o->fd != INVALID_HANDLE_VALUE) {
                CloseHandle(o->fd);
                o->fd = INVALID_HANDLE_VALUE;
            }
            return 0;

        case MP_STREAM_GET_FILENO:
            return (mp_uint_t)(uintptr_t)o->fd;

        default:
            *errcode = MP_EINVAL;
            return MP_STREAM_ERROR;
    }
}

static const mp_rom_map_elem_t vfs_wince_rawfile_locals_dict_table[] = {
    { MP_ROM_QSTR(MP_QSTR_fileno), MP_ROM_PTR(&vfs_wince_file_fileno_obj) },
    { MP_ROM_QSTR(MP_QSTR_read), MP_ROM_PTR(&mp_stream_read_obj) },
    { MP_ROM_QSTR(MP_QSTR_readinto), MP_ROM_PTR(&mp_stream_readinto_obj) },
    { MP_ROM_QSTR(MP_QSTR_readline), MP_ROM_PTR(&mp_stream_unbuffered_readline_obj) },
    { MP_ROM_QSTR(MP_QSTR_write), MP_ROM_PTR(&mp_stream_write_obj) },
    { MP_ROM_QSTR(MP_QSTR_seek), MP_ROM_PTR(&mp_stream_seek_obj) },
    { MP_ROM_QSTR(MP_QSTR_tell), MP_ROM_PTR(&mp_stream_tell_obj) },
    { MP_ROM_QSTR(MP_QSTR_flush), MP_ROM_PTR(&mp_stream_flush_obj) },
    { MP_ROM_QSTR(MP_QSTR_close), MP_ROM_PTR(&mp_stream_close_obj) },
    { MP_ROM_QSTR(MP_QSTR___del__), MP_ROM_PTR(&mp_stream_close_obj) },
    { MP_ROM_QSTR(MP_QSTR___enter__), MP_ROM_PTR(&mp_identity_obj) },
    { MP_ROM_QSTR(MP_QSTR___exit__), MP_ROM_PTR(&mp_stream___exit___obj) },
};
static MP_DEFINE_CONST_DICT(vfs_wince_rawfile_locals_dict, vfs_wince_rawfile_locals_dict_table);

static const mp_stream_p_t vfs_wince_fileio_stream_p = {
    .read = vfs_wince_file_read,
    .write = vfs_wince_file_write,
    .ioctl = vfs_wince_file_ioctl,
};

MP_DEFINE_CONST_OBJ_TYPE(
    mp_type_vfs_wince_fileio,
    MP_QSTR_FileIO,
    MP_TYPE_FLAG_ITER_IS_STREAM,
    print, vfs_wince_file_print,
    protocol, &vfs_wince_fileio_stream_p,
    locals_dict, &vfs_wince_rawfile_locals_dict
);