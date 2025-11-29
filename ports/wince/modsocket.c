/*
 * modsocket.c - usocket module for MicroPython (v1.26+) on Windows CE
 *
 * Compatible with MicroPython >= v1.23 (uses MP_DEFINE_CONST_OBJ_TYPE)
 */

#include <stdio.h>
#include <string.h>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>

#include "py/runtime.h"
#include "py/obj.h"
#include "py/stream.h"
#include "py/mperrno.h"

// Set to 1 if your WinCE SDK supports getaddrinfo(), else 0
#ifndef MICROPY_WINCE_HAVE_GETADDRINFO
#define MICROPY_WINCE_HAVE_GETADDRINFO (0)
#endif
 const mp_obj_type_t socket_type;
static bool wsa_initialized = false;
static void ensure_wsa_init(void) {
    if (!wsa_initialized) {
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            mp_raise_OSError(MP_EINVAL);
        }
        wsa_initialized = true;
    }
}

typedef struct _mp_obj_socket_t {
    mp_obj_base_t base;
    SOCKET sock;
    uint8_t domain;
    uint8_t type;
    bool blocking;
    mp_float_t timeout;
} mp_obj_socket_t;

static int wserr_to_errno(int err) {
    switch (err) {
        case WSAEWOULDBLOCK: return MP_EAGAIN;
        case WSAEINPROGRESS: return MP_EAGAIN;
        case WSAECONNRESET:  return MP_ECONNRESET;
        case WSAETIMEDOUT:   return MP_ETIMEDOUT;
        case WSAECONNREFUSED:return MP_ECONNREFUSED;
        case WSAEADDRINUSE:  return MP_EADDRINUSE;
        case WSAENOTCONN:    return MP_ENOTCONN;
        case WSAEISCONN:     return MP_EISCONN;
        case WSAEALREADY:    return MP_EALREADY;
        default:             return MP_EIO;
    }
}

static void socket_set_error(void) {
    int err = WSAGetLastError();
    mp_raise_OSError(wserr_to_errno(err));
}

// --- getaddrinfo ---
#if MICROPY_WINCE_HAVE_GETADDRINFO

static mp_obj_t mod_getaddrinfo(size_t n_args, const mp_obj_t *args) {
    const char *host = mp_obj_str_get_str(args[0]);
    mp_int_t port = mp_obj_get_int(args[1]);

    struct addrinfo hints = {0};
    struct addrinfo *res = NULL;

    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
     if (n_args > 2) {
        mp_int_t family = mp_obj_get_int(args[2]);
        mp_int_t type = 0;
        mp_int_t proto = 0;
        mp_int_t flags = 0;
        if (n_args > 3) {
            type = mp_obj_get_int(args[3]);
            hints.ai_socktype = type;
            if (n_args > 4) {
                proto = mp_obj_get_int(args[4]);
                hints.ai_protocol=proto;
                if (n_args > 5) {
                    flags = mp_obj_get_int(args[5]);
                    hints.ai_flags=flags;
                }
            }
        }
    }

    ensure_wsa_init();
    int ret = getaddrinfo(host, NULL, &hints, &res);
    if (ret != 0) {
        mp_raise_OSError(MP_EINVAL);
    }

    mp_obj_t list = mp_obj_new_list(0, NULL);
    if (res && res->ai_family == AF_INET) {
        struct sockaddr_in *addr = (struct sockaddr_in *)res->ai_addr;
        char ip_str[16];
        struct in_addr in = addr->sin_addr;
        strcpy(ip_str, inet_ntoa(in));

        mp_obj_t tuple[5] = {
            mp_obj_new_int(AF_INET),
            mp_obj_new_int(res->ai_socktype),
            mp_obj_new_int(res->ai_protocol),
            mp_obj_new_str("", 0),
            mp_obj_new_tuple(2, (mp_obj_t[]){ mp_obj_new_str(ip_str, strlen(ip_str)), mp_obj_new_int(port) })
        };
        mp_obj_list_append(list, mp_obj_new_tuple(5, tuple));
    }

    freeaddrinfo(res);
    return list;
}

#else // Fallback getaddrinfo

static mp_obj_t mod_getaddrinfo(size_t n_args, const mp_obj_t *args) {
    const char *host = mp_obj_str_get_str(args[0]);
    mp_int_t port = mp_obj_get_int(args[1]);

    uint32_t ip = 0;
    if (strcmp(host, "") == 0 || strcmp(host, "0.0.0.0") == 0) {
        ip = 0;
    } else if (strcmp(host, "localhost") == 0) {
        ip = htonl(INADDR_LOOPBACK);
    } else {
        ip = inet_addr(host);
        if (ip == INADDR_NONE) {
            mp_raise_OSError(MP_ENOENT); // Name or service not known
        }
    }

    char ip_str[16];
    struct in_addr in;
    in.s_addr = ip;
    strcpy(ip_str, inet_ntoa(in));

    int socktype = SOCK_STREAM;
    if (n_args >= 3) socktype = mp_obj_get_int(args[2]);

    mp_obj_t tuple[5] = {
        mp_obj_new_int(AF_INET),
        mp_obj_new_int(socktype),
        mp_obj_new_int(0),
        mp_obj_new_str("", 0),
        mp_obj_new_tuple(2, (mp_obj_t[]){ mp_obj_new_str(ip_str, strlen(ip_str)), mp_obj_new_int(port) })
    };

    mp_obj_t list = mp_obj_new_list(0, NULL);
    mp_obj_list_append(list, mp_obj_new_tuple(5, tuple));
    return list;
}

#endif

static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(mod_getaddrinfo_obj, 2, 5, mod_getaddrinfo);

// --- Helper: addr tuple to sockaddr_in ---
static void addr_tuple_to_sockaddr(mp_obj_t addr_in, struct sockaddr_in *out) {
    mp_obj_t *items;
    mp_obj_get_array_fixed_n(addr_in, 2, &items);
    const char *host = mp_obj_str_get_str(items[0]);
    int port = mp_obj_get_int(items[1]);

    out->sin_family = AF_INET;
    out->sin_port = htons((u_short)port);
    out->sin_addr.s_addr = inet_addr(host);
    if (out->sin_addr.s_addr == INADDR_NONE) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid IP address"));
    }
}

// --- Socket methods ---

static mp_obj_t socket_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args) {
    mp_arg_check_num(n_args, n_kw, 0, 3, false);

    int family = AF_INET;
    int socktype = SOCK_STREAM;
    int proto = 0;

    if (n_args >= 1) family = mp_obj_get_int(args[0]);
    if (n_args >= 2) socktype = mp_obj_get_int(args[1]);
    if (n_args >= 3) proto = mp_obj_get_int(args[2]);

    ensure_wsa_init();
    SOCKET s = socket(family, socktype, proto);
    if (s == INVALID_SOCKET) {
        socket_set_error();
    }

    // Set blocking by default
    u_long mode = 0;
    ioctlsocket(s, FIONBIO, &mode);

    mp_obj_socket_t *o = m_new_obj(mp_obj_socket_t);
    o->base.type = type;
    o->sock = s;
    o->domain = family;
    o->type = socktype;
    o->blocking = true;
    o->timeout = -1.0;
    return MP_OBJ_FROM_PTR(o);
}
static mp_obj_t socket_settimeout(mp_obj_t self_in, mp_obj_t timeout_in) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);

    mp_float_t timeout;
    if (timeout_in == mp_const_none) {
        timeout = -1.0;  
    } else {
        timeout = mp_obj_get_float(timeout_in);
        if (timeout < 0.0) {
            mp_raise_ValueError(MP_ERROR_TEXT("timeout must be non-negative"));
        }
    }

    self->timeout = timeout;

  
    u_long mode = 1; 
    ioctlsocket(self->sock, FIONBIO, &mode);

    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(socket_settimeout_obj, socket_settimeout);

static mp_obj_t socket_bind(mp_obj_t self_in, mp_obj_t addr_in) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);
    struct sockaddr_in addr = {0};
    addr_tuple_to_sockaddr(addr_in, &addr);
    if (bind(self->sock, (struct sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        socket_set_error();
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(socket_bind_obj, socket_bind);

static mp_obj_t socket_listen(size_t n_args, const mp_obj_t *args) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(args[0]);
    int backlog = (n_args > 1) ? mp_obj_get_int(args[1]) : 5;
    if (listen(self->sock, backlog) == SOCKET_ERROR) {
        socket_set_error();
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(socket_listen_obj, 1, 2, socket_listen);

static mp_obj_t socket_accept(mp_obj_t self_in) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);
    struct sockaddr_in client_addr;
    int addr_len = sizeof(client_addr);
    SOCKET client_sock = accept(self->sock, (struct sockaddr*)&client_addr, &addr_len);
    if (client_sock == INVALID_SOCKET) {
        socket_set_error();
    }

    mp_obj_socket_t *client_o = m_new_obj(mp_obj_socket_t);
    client_o->base.type = &socket_type;
    client_o->sock = client_sock;
    client_o->domain = self->domain;
    client_o->type = self->type;
    client_o->blocking = true;
    client_o->timeout = -1.0;

    char ip_str[16];
    strcpy(ip_str, inet_ntoa(client_addr.sin_addr));
    mp_obj_t addr_tuple[2] = {
        mp_obj_new_str(ip_str, strlen(ip_str)),
        mp_obj_new_int(ntohs(client_addr.sin_port))
    };

    mp_obj_t ret[2] = {
        MP_OBJ_FROM_PTR(client_o),
        mp_obj_new_tuple(2, addr_tuple)
    };
    return mp_obj_new_tuple(2, ret);
}
static MP_DEFINE_CONST_FUN_OBJ_1(socket_accept_obj, socket_accept);

static mp_obj_t socket_connect(mp_obj_t self_in, mp_obj_t addr_in) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);
    struct sockaddr_in addr = {0};
    addr_tuple_to_sockaddr(addr_in, &addr);
    if (connect(self->sock, (struct sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        socket_set_error();
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(socket_connect_obj, socket_connect);

static mp_obj_t socket_send(mp_obj_t self_in, mp_obj_t buf_in) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);
    mp_buffer_info_t bufinfo;
    mp_get_buffer_raise(buf_in, &bufinfo, MP_BUFFER_READ);
    int ret = send(self->sock, bufinfo.buf, bufinfo.len, 0);
    if (ret == SOCKET_ERROR) {
        socket_set_error();
    }
    return mp_obj_new_int(ret);
}
static MP_DEFINE_CONST_FUN_OBJ_2(socket_send_obj, socket_send);

static mp_obj_t socket_recv(mp_obj_t self_in, mp_obj_t len_in) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);
    int len = mp_obj_get_int(len_in);
    vstr_t vstr;
    vstr_init_len(&vstr, len);
    int ret = recv(self->sock, vstr.buf, len, 0);
    if (ret == SOCKET_ERROR) {
        vstr_clear(&vstr);
        socket_set_error();
    }
    vstr.len = ret;
    return mp_obj_new_str_from_vstr(&vstr); 
}
static MP_DEFINE_CONST_FUN_OBJ_2(socket_recv_obj, socket_recv);

static mp_obj_t socket_sendto(mp_obj_t self_in, mp_obj_t data_in, mp_obj_t addr_in) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);
    mp_buffer_info_t bufinfo;
    mp_get_buffer_raise(data_in, &bufinfo, MP_BUFFER_READ);
    struct sockaddr_in addr = {0};
    addr_tuple_to_sockaddr(addr_in, &addr);
    int ret = sendto(self->sock, bufinfo.buf, bufinfo.len, 0, (struct sockaddr*)&addr, sizeof(addr));
    if (ret == SOCKET_ERROR) {
        socket_set_error();
    }
    return mp_obj_new_int(ret);
}
static MP_DEFINE_CONST_FUN_OBJ_3(socket_sendto_obj, socket_sendto);

static mp_obj_t socket_recvfrom(mp_obj_t self_in, mp_obj_t len_in) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);
    int len = mp_obj_get_int(len_in);
    vstr_t vstr;
    vstr_init_len(&vstr, len);
    struct sockaddr_in from_addr;
    int from_len = sizeof(from_addr);
    int ret = recvfrom(self->sock, vstr.buf, len, 0, (struct sockaddr*)&from_addr, &from_len);
    if (ret == SOCKET_ERROR) {
        vstr_clear(&vstr);
        socket_set_error();
    }
    vstr.len = ret;

    char ip_str[16];
    strcpy(ip_str, inet_ntoa(from_addr.sin_addr));
    mp_obj_t addr_tuple[2] = {
        mp_obj_new_str(ip_str, strlen(ip_str)),
        mp_obj_new_int(ntohs(from_addr.sin_port))
    };

    mp_obj_t result[2] = {
        mp_obj_new_str_from_vstr(&vstr), 
        mp_obj_new_tuple(2, addr_tuple)
    };
    return mp_obj_new_tuple(2, result);
}
static MP_DEFINE_CONST_FUN_OBJ_2(socket_recvfrom_obj, socket_recvfrom);

static mp_obj_t socket_setblocking(mp_obj_t self_in, mp_obj_t blocking_in) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);
    bool blocking = mp_obj_is_true(blocking_in);
    u_long mode = blocking ? 0 : 1;
    if (ioctlsocket(self->sock, FIONBIO, &mode) != 0) {
        socket_set_error();
    }
    self->blocking = blocking;
    return mp_const_none;
}
// --- socket.setsockopt(level, optname, value) ---
static mp_obj_t socket_setsockopt(size_t n_args, const mp_obj_t *args) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(args[0]);

    
    int level = mp_obj_get_int(args[1]);
    int optname = mp_obj_get_int(args[2]);

    
    void *optval;
    socklen_t optlen;

    if (mp_obj_is_small_int(args[3])) {
    
        int intval; 
        intval = mp_obj_get_int(args[3]);
        optval = &intval;
        optlen = sizeof(intval);
    } else {
        
        mp_buffer_info_t bufinfo;
        mp_get_buffer_raise(args[3], &bufinfo, MP_BUFFER_READ);
        optval = bufinfo.buf;
        optlen = bufinfo.len;
    }

    int ret = setsockopt(self->sock, level, optname, (const char *)optval, optlen);
    if (ret == SOCKET_ERROR) {
        socket_set_error();
    }

    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(socket_setsockopt_obj, 4, 4, socket_setsockopt);

static MP_DEFINE_CONST_FUN_OBJ_2(socket_setblocking_obj, socket_setblocking);

static mp_obj_t socket_close(mp_obj_t self_in) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);
    if (self->sock != INVALID_SOCKET) {
        closesocket(self->sock);
        self->sock = INVALID_SOCKET;
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(socket_close_obj, socket_close);
/*
// --- Stream protocol ---
static mp_uint_t socket_read(mp_obj_t self_in, void *buf, mp_uint_t size, int *errcode) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);

    if (self->sock == INVALID_SOCKET) {
        *errcode = MP_EINVAL;
        return MP_STREAM_ERROR;
    }

    int ret = recv(self->sock, (char *)buf, (int)size, 0);
    if (ret == SOCKET_ERROR) {
        int wsa_err = WSAGetLastError();
        if (wsa_err == WSAEWOULDBLOCK || wsa_err == WSAEINPROGRESS) {
            return 0;
        }
        *errcode = wserr_to_errno(wsa_err);
        return MP_STREAM_ERROR;
    }

    
    return (mp_uint_t)ret;
}

static mp_uint_t socket_write(mp_obj_t self_in, const void *buf, mp_uint_t size, int *errcode) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);

    if (self->sock == INVALID_SOCKET) {
        *errcode = MP_EINVAL;
        return MP_STREAM_ERROR;
    }

    int ret = send(self->sock, (const char *)buf, (int)size, 0);
    if (ret == SOCKET_ERROR) {
        int wsa_err = WSAGetLastError();
        if (wsa_err == WSAEWOULDBLOCK || wsa_err == WSAEINPROGRESS) {
            return 0;
        }
        *errcode = wserr_to_errno(wsa_err);
        return MP_STREAM_ERROR;
    }
    return (mp_uint_t)ret;
}
*/
static mp_uint_t socket_read(mp_obj_t self_in, void *buf, mp_uint_t size, int *errcode) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);

    if (self->sock == INVALID_SOCKET) {
        *errcode = MP_EINVAL;
        return MP_STREAM_ERROR;
    }

    
    if (self->timeout >= 0.0) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(self->sock, &rfds);

        struct timeval tv;
        if (self->timeout == 0.0) {
            
            tv.tv_sec = 0;
            tv.tv_usec = 0;
        } else {
    
            double t = self->timeout;
            tv.tv_sec = (long)t;
            tv.tv_usec = (long)((t - tv.tv_sec) * 1000000);
        }

        int sel_ret = select(1, &rfds, NULL, NULL, &tv);
        if (sel_ret == 0) {
            
            *errcode = MP_ETIMEDOUT;
            return MP_STREAM_ERROR;
        } else if (sel_ret == SOCKET_ERROR) {
            *errcode = wserr_to_errno(WSAGetLastError());
            return MP_STREAM_ERROR;
        }
        
    }else{
          fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(self->sock, &rfds);
         int sel_ret = select(1, &rfds, NULL, NULL, NULL);
        if (sel_ret == 0) {
            
            *errcode = MP_ETIMEDOUT;
            return MP_STREAM_ERROR;
        } else if (sel_ret == SOCKET_ERROR) {
            *errcode = wserr_to_errno(WSAGetLastError());
            return MP_STREAM_ERROR;
        }

    }

    int ret = recv(self->sock, (char *)buf, (int)size, 0);
    if (ret == SOCKET_ERROR) {
        int wsa_err = WSAGetLastError();
        if (wsa_err == WSAEWOULDBLOCK || wsa_err == WSAEINPROGRESS) {
            
            *errcode = MP_ETIMEDOUT;
            return MP_STREAM_ERROR;
        }
        *errcode = wserr_to_errno(wsa_err);
        return MP_STREAM_ERROR;
    }

    if (ret == 0) {
        // EOF
        return 0;
    }

    return (mp_uint_t)ret;
}
static mp_uint_t socket_write(mp_obj_t self_in, const void *buf, mp_uint_t size, int *errcode) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);

    if (self->sock == INVALID_SOCKET) {
        *errcode = MP_EINVAL;
        return MP_STREAM_ERROR;
    }

    if (self->timeout >= 0.0) {
        fd_set wfds;
        FD_ZERO(&wfds);
        FD_SET(self->sock, &wfds);

        struct timeval tv;
        if (self->timeout == 0.0) {
            tv.tv_sec = 0;
            tv.tv_usec = 0;
        } else {
            double t = self->timeout;
            tv.tv_sec = (long)t;
            tv.tv_usec = (long)((t - tv.tv_sec) * 1000000);
        }

        int sel_ret = select(1, NULL, &wfds, NULL, &tv);
        if (sel_ret == 0) {
            *errcode = MP_ETIMEDOUT;
            return MP_STREAM_ERROR;
        } else if (sel_ret == SOCKET_ERROR) {
            *errcode = wserr_to_errno(WSAGetLastError());
            return MP_STREAM_ERROR;
        }
    }else{
           fd_set wfds;
        FD_ZERO(&wfds);
        FD_SET(self->sock, &wfds);
          int sel_ret = select(1, NULL, &wfds, NULL, NULL);
        if (sel_ret == 0) {
            *errcode = MP_ETIMEDOUT;
            return MP_STREAM_ERROR;
        } else if (sel_ret == SOCKET_ERROR) {
            *errcode = wserr_to_errno(WSAGetLastError());
            return MP_STREAM_ERROR;
        }
    }

    int ret = send(self->sock, (const char *)buf, (int)size, 0);
    if (ret == SOCKET_ERROR) {
        int wsa_err = WSAGetLastError();
        if (wsa_err == WSAEWOULDBLOCK || wsa_err == WSAEINPROGRESS) {
            *errcode = MP_ETIMEDOUT;
            return MP_STREAM_ERROR;
        }
        *errcode = wserr_to_errno(wsa_err);
        return MP_STREAM_ERROR;
    }

    return (mp_uint_t)ret;
}
// --- socket ioctl for stream protocol ---
static mp_uint_t socket_ioctl(mp_obj_t self_in, mp_uint_t request, uintptr_t arg, int *errcode) {
    mp_obj_socket_t *self = MP_OBJ_TO_PTR(self_in);

    if (request == MP_STREAM_CLOSE) {
        
        if (self->sock != INVALID_SOCKET) {
            closesocket(self->sock);
            self->sock = INVALID_SOCKET;
        }
        return 0;
    }

    if (request == MP_STREAM_POLL) {
       
        fd_set rfds, wfds, xfds;
        FD_ZERO(&rfds);
        FD_ZERO(&wfds);
        FD_ZERO(&xfds);
        FD_SET(self->sock, &rfds);
        FD_SET(self->sock, &wfds);
        FD_SET(self->sock, &xfds);

       
        struct timeval timeout = {0, 0};

        int ret = select(1, &rfds, &wfds, &xfds, &timeout);
        if (ret == SOCKET_ERROR) {
            *errcode = wserr_to_errno(WSAGetLastError());
            return MP_STREAM_ERROR;
        }

        mp_uint_t poll_flags = 0;
        if (FD_ISSET(self->sock, &rfds)) {
            poll_flags |= MP_STREAM_POLL_RD;
        }
        if (FD_ISSET(self->sock, &wfds)) {
            poll_flags |= MP_STREAM_POLL_WR;
        }
        if (FD_ISSET(self->sock, &xfds)) {
            poll_flags |= MP_STREAM_POLL_HUP;
        }

        

        return poll_flags;
    }

    *errcode = MP_EINVAL;
    return MP_STREAM_ERROR;
}
static mp_obj_t socket_makefile(size_t n_args, const mp_obj_t *args) {
    (void)n_args;
    return args[0];
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(socket_makefile_obj, 1, 3, socket_makefile);

static const mp_stream_p_t socket_stream_p = {
    .read = socket_read,
    .write = socket_write,
    .ioctl = socket_ioctl,
    .is_text = false,
};



// --- Module globals ---
static const mp_rom_map_elem_t socket_locals_dict_table[] = {
    { MP_ROM_QSTR(MP_QSTR_bind), MP_ROM_PTR(&socket_bind_obj) },
    { MP_ROM_QSTR(MP_QSTR_listen), MP_ROM_PTR(&socket_listen_obj) },
    { MP_ROM_QSTR(MP_QSTR_accept), MP_ROM_PTR(&socket_accept_obj) },
    { MP_ROM_QSTR(MP_QSTR_connect), MP_ROM_PTR(&socket_connect_obj) },
    { MP_ROM_QSTR(MP_QSTR_send), MP_ROM_PTR(&socket_send_obj) },
    { MP_ROM_QSTR(MP_QSTR_recv), MP_ROM_PTR(&socket_recv_obj) },
    { MP_ROM_QSTR(MP_QSTR_makefile), MP_ROM_PTR(&socket_makefile_obj) },
    { MP_ROM_QSTR(MP_QSTR___del__), MP_ROM_PTR(&mp_stream_close_obj) },
    { MP_ROM_QSTR(MP_QSTR_close), MP_ROM_PTR(&mp_stream_close_obj) },

    { MP_ROM_QSTR(MP_QSTR_read), MP_ROM_PTR(&mp_stream_read_obj) },
    { MP_ROM_QSTR(MP_QSTR_readinto), MP_ROM_PTR(&mp_stream_readinto_obj) },
    { MP_ROM_QSTR(MP_QSTR_readline), MP_ROM_PTR(&mp_stream_unbuffered_readline_obj) },
    { MP_ROM_QSTR(MP_QSTR_write), MP_ROM_PTR(&mp_stream_write_obj) },

    { MP_ROM_QSTR(MP_QSTR_sendto), MP_ROM_PTR(&socket_sendto_obj) },
    { MP_ROM_QSTR(MP_QSTR_recvfrom), MP_ROM_PTR(&socket_recvfrom_obj) },
    { MP_ROM_QSTR(MP_QSTR_setblocking), MP_ROM_PTR(&socket_setblocking_obj) },
     { MP_ROM_QSTR(MP_QSTR_setsockopt), MP_ROM_PTR(&socket_setsockopt_obj) },
     { MP_ROM_QSTR(MP_QSTR_settimeout), MP_ROM_PTR(&socket_settimeout_obj) },

    //{ MP_ROM_QSTR(MP_QSTR_close), MP_ROM_PTR(&socket_close_obj) },
};
static MP_DEFINE_CONST_DICT(socket_locals_dict, socket_locals_dict_table);

static const mp_rom_map_elem_t mp_module_socket_globals_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_usocket) },
    { MP_ROM_QSTR(MP_QSTR_socket), MP_ROM_PTR(&socket_type) },
    { MP_ROM_QSTR(MP_QSTR_getaddrinfo), MP_ROM_PTR(&mod_getaddrinfo_obj) },

    { MP_ROM_QSTR(MP_QSTR_SOL_SOCKET), MP_ROM_INT(SOL_SOCKET) },
    { MP_ROM_QSTR(MP_QSTR_SO_REUSEADDR), MP_ROM_INT(SO_REUSEADDR) },
    { MP_ROM_QSTR(MP_QSTR_IPPROTO_TCP), MP_ROM_INT(IPPROTO_TCP) },
    { MP_ROM_QSTR(MP_QSTR_TCP_NODELAY), MP_ROM_INT(TCP_NODELAY) },
    { MP_ROM_QSTR(MP_QSTR_AF_INET), MP_ROM_INT(AF_INET) },
    { MP_ROM_QSTR(MP_QSTR_SOCK_STREAM), MP_ROM_INT(SOCK_STREAM) },
    { MP_ROM_QSTR(MP_QSTR_SOCK_DGRAM), MP_ROM_INT(SOCK_DGRAM) },
};
static MP_DEFINE_CONST_DICT(mp_module_socket_globals, mp_module_socket_globals_table);
// --- Type definition using modern macro (v1.23+) ---
MP_DEFINE_CONST_OBJ_TYPE(
    socket_type,
    MP_QSTR_socket,
    MP_TYPE_FLAG_NONE,
    make_new, socket_make_new,
    protocol, &socket_stream_p,
    locals_dict, &socket_locals_dict
);
const mp_obj_module_t mp_module_socket = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t*)&mp_module_socket_globals,
};
MP_REGISTER_MODULE(MP_QSTR_socket, mp_module_socket);