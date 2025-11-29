// ports/wince/vfs_wince.h
#ifndef MICROPY_INCLUDED_PORTS_WINCE_VFS_WINCE_H
#define MICROPY_INCLUDED_PORTS_WINCE_VFS_WINCE_H

#include "py/obj.h"

extern const mp_obj_type_t mp_type_vfs_wince;
extern const mp_obj_type_t mp_type_vfs_wince_fileio;

mp_obj_t mp_vfs_wince_file_open(const mp_obj_type_t *type, mp_obj_t file_in, mp_obj_t mode_in);

#endif // MICROPY_INCLUDED_PORTS_WINCE_VFS_WINCE_H