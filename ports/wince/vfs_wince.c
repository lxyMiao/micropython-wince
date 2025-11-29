// ports/wince/vfs_wince.c
#include <windows.h>
#include "py/runtime.h"
#include "py/mperrno.h"
#include "extmod/vfs.h"
#include "ports/wince/vfs_wince.h"

typedef struct _mp_obj_vfs_wince_t {
    mp_obj_base_t base;
    // WinCE doesn't have mount root like POSIX, so we leave it simple
} mp_obj_vfs_wince_t;

static mp_obj_t vfs_wince_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args) {
    mp_arg_check_num(n_args, n_kw, 0, 0, false);
    mp_obj_vfs_wince_t *o = mp_obj_malloc(mp_obj_vfs_wince_t, type);
    return MP_OBJ_FROM_PTR(o);
}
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

static mp_obj_t vfs_wince_mount(mp_obj_t self_in, mp_obj_t readonly, mp_obj_t mkfs) {
    mp_obj_vfs_wince_t *self = MP_OBJ_TO_PTR(self_in);
    if (mp_obj_is_true(readonly)) {
       // self->readonly = true;
    }
    if (mp_obj_is_true(mkfs)) {
        mp_raise_OSError(MP_EPERM);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_3(vfs_wince_mount_obj, vfs_wince_mount);

static mp_obj_t vfs_wince_umount(mp_obj_t self_in) {
    (void)self_in;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(vfs_wince_umount_obj, vfs_wince_umount);

static mp_obj_t vfs_wince_open(mp_obj_t self_in, mp_obj_t path_in, mp_obj_t mode_in) {
    // Delegate to shared open function
    return mp_vfs_wince_file_open(&mp_type_vfs_wince_fileio, path_in, mode_in);
}
static MP_DEFINE_CONST_FUN_OBJ_3(vfs_wince_open_obj, vfs_wince_open);

// Helper: UTF-8 path → WIN32_FIND_DATAW
static void get_find_data(const char *path_utf8, WIN32_FIND_DATAW *findData) {
    WCHAR *wpath = utf8_to_utf16(path_utf8);
    HANDLE h = FindFirstFileW(wpath, findData);
    m_free(wpath);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND) mp_raise_OSError(MP_ENOENT);
        else mp_raise_OSError(MP_EIO);
    }
    FindClose(h);
}

static mp_obj_t vfs_wince_stat(mp_obj_t self_in, mp_obj_t path_in) {
    const char *path = mp_obj_str_get_str(path_in);
    WIN32_FIND_DATAW fd;
    get_find_data(path, &fd);

    mp_obj_tuple_t *t = MP_OBJ_TO_PTR(mp_obj_new_tuple(10, NULL));
    mp_int_t mode = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? 0x4000 : 0x8000;
    t->items[0] = MP_OBJ_NEW_SMALL_INT(mode);
    t->items[6] = mp_obj_new_int_from_uint(fd.nFileSizeLow); // st_size
    for (int i = 1; i < 10; i++) if (i != 6) t->items[i] = MP_OBJ_NEW_SMALL_INT(0);
    return MP_OBJ_FROM_PTR(t);
}
static MP_DEFINE_CONST_FUN_OBJ_2(vfs_wince_stat_obj, vfs_wince_stat);

static mp_obj_t vfs_wince_ilistdir(mp_obj_t self_in, mp_obj_t path_in) {
    const char *path_utf8 = mp_obj_str_get_str(path_in);
    WCHAR *base = utf8_to_utf16(path_utf8);
    size_t len = wcslen(base);
    WCHAR *pattern = m_new(WCHAR, len + 3);
    wcscpy(pattern, base);
    if (len > 0 && base[len - 1] != L'\\') wcscat(pattern, L"\\");
    wcscat(pattern, L"*");
    m_free(base);

    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    m_free(pattern);
    if (h == INVALID_HANDLE_VALUE) mp_raise_OSError(MP_ENOENT);

    mp_obj_t list = mp_obj_new_list(0, NULL);
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;

        int utf8_len = WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, NULL, 0, NULL, NULL);
        char *name = m_new(char, utf8_len);
        WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, name, utf8_len, NULL, NULL);

        mp_int_t mode = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? 0x4000 : 0x8000;
        mp_obj_tuple_t *t = MP_OBJ_TO_PTR(mp_obj_new_tuple(3, NULL));
        t->items[0] = mp_obj_new_str(name, strlen(name));
        t->items[1] = MP_OBJ_NEW_SMALL_INT(mode);
        t->items[2] = MP_OBJ_NEW_SMALL_INT(fd.nFileSizeLow);
        m_free(name);

        mp_obj_list_append(list, MP_OBJ_FROM_PTR(t));
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return list;
}
static MP_DEFINE_CONST_FUN_OBJ_2(vfs_wince_ilistdir_obj, vfs_wince_ilistdir);

static const mp_rom_map_elem_t vfs_wince_locals_dict_table[] = {
    { MP_ROM_QSTR(MP_QSTR_mount), MP_ROM_PTR(&vfs_wince_mount_obj) },
     { MP_ROM_QSTR(MP_QSTR_umount), MP_ROM_PTR(&vfs_wince_umount_obj) },
    { MP_ROM_QSTR(MP_QSTR_open), MP_ROM_PTR(&vfs_wince_open_obj) },
    { MP_ROM_QSTR(MP_QSTR_stat), MP_ROM_PTR(&vfs_wince_stat_obj) },
    { MP_ROM_QSTR(MP_QSTR_ilistdir), MP_ROM_PTR(&vfs_wince_ilistdir_obj) },
    // Add mkdir, remove, etc. if needed
};
static MP_DEFINE_CONST_DICT(vfs_wince_locals_dict, vfs_wince_locals_dict_table);

MP_DEFINE_CONST_OBJ_TYPE(
    mp_type_vfs_wince,
    MP_QSTR_VfsWinCE,
    MP_TYPE_FLAG_NONE,
    make_new, vfs_wince_make_new,
    locals_dict, &vfs_wince_locals_dict
);