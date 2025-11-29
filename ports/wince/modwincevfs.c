// ports/wince/modwincevfs.c
#include "py/obj.h"
#include "py/runtime.h"
#include "ports/wince/vfs_wince.h"

static const mp_rom_map_elem_t mp_module_wincevfs_globals_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_wincevfs) },
    { MP_ROM_QSTR(MP_QSTR_VfsWinCE), MP_ROM_PTR(&mp_type_vfs_wince) },
};

static MP_DEFINE_CONST_DICT(mp_module_wincevfs_globals, mp_module_wincevfs_globals_table);

const mp_obj_module_t mp_module_wincevfs = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t *)&mp_module_wincevfs_globals,
};

MP_REGISTER_MODULE(MP_QSTR_wincevfs, mp_module_wincevfs);