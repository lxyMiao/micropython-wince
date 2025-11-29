// modgdi.c - GDI module for MicroPython (v1.20+) on Windows CE

#include "py/runtime.h"
#include "py/obj.h"
#include "py/mperrno.h"
#include "py/gc.h"
#include <windows.h>

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

static const WCHAR CLASS_NAME[] = L"MPGDIWindow";
static HINSTANCE g_hInst = NULL;

typedef struct _mp_obj_window_t {
    mp_obj_base_t base;
    HWND hwnd;
    HDC mem_dc;
    HBITMAP hbitmap;
    HBITMAP old_bitmap;
    HPEN current_pen;
    HPEN default_pen;
    int width, height;
    bool valid;
    mp_obj_t on_paint_cb;
} mp_obj_window_t;

// --- UTF-8 to wchar_t ---
static WCHAR* utf8_to_wchar(const char* utf8, size_t len) {
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, (int)len, NULL, 0);
    if (wlen <= 0) return NULL;
    WCHAR* wstr = m_new(WCHAR, wlen + 1);
    MultiByteToWideChar(CP_UTF8, 0, utf8, (int)len, wstr, wlen);
    wstr[wlen] = L'\0';
    return wstr;
}

// --- Double buffer ---
static bool create_double_buffer(mp_obj_window_t *win) {
    HDC screen_dc = GetDC(NULL);
    if (!screen_dc) return false;

    win->mem_dc = CreateCompatibleDC(screen_dc);
    win->hbitmap = CreateCompatibleBitmap(screen_dc, win->width, win->height);
    ReleaseDC(NULL, screen_dc);

    if (!win->mem_dc || !win->hbitmap) return false;

    win->old_bitmap = SelectObject(win->mem_dc, win->hbitmap);
    win->default_pen = (HPEN)GetCurrentObject(win->mem_dc, OBJ_PEN);
    win->current_pen = win->default_pen;
    PatBlt(win->mem_dc, 0, 0, win->width, win->height, WHITENESS);
    return true;
}

// --- Window proc ---
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    mp_obj_window_t *win = (mp_obj_window_t*)GetWindowLong(hwnd, GWL_USERDATA);
    switch (msg) {
        case WM_CREATE:
            SetWindowLong(hwnd, GWL_USERDATA, (LONG)((CREATESTRUCT*)lParam)->lpCreateParams);
            break;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            if (win && win->mem_dc && win->hbitmap) {
                BitBlt(hdc, 0, 0, win->width, win->height, win->mem_dc, 0, 0, SRCCOPY);
            }
            EndPaint(hwnd, &ps);
            break;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            break;
        default:
            return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

// --- Register class once ---
static void register_class_once(void) {
    static bool done = false;
    if (done) return;
    WNDCLASS wc = {0};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = g_hInst ? g_hInst : GetModuleHandle(NULL);
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClass(&wc);
    done = true;
}

// --- Drawing helpers ---
static void draw_line_to_memdc(mp_obj_window_t *win, int x1, int y1, int x2, int y2) {
    if (win->mem_dc) {
        MoveToEx(win->mem_dc, x1, y1, NULL);
        LineTo(win->mem_dc, x2, y2);
    }
}
static void draw_rect_to_memdc(mp_obj_window_t *win, int x, int y, int w, int h) {
    if (win->mem_dc) {
        Rectangle(win->mem_dc, x, y, x + w, y + h);
    }
}
static void draw_text_to_memdc(mp_obj_window_t *win, int x, int y, const char* utf8, size_t len) {
    if (!win->mem_dc) return;
    WCHAR* wstr = utf8_to_wchar(utf8, len);
    if (wstr) {
        
        ExtTextOutW(win->mem_dc, x, y,0,NULL, wstr, wcslen(wstr),NULL);
        m_del(WCHAR, wstr, wcslen(wstr) + 1);
    }
}

// --- Methods (define BEFORE MP_DEFINE_CONST_FUN_OBJ_X) ---

static mp_obj_t window_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args) {
    register_class_once();

    static const mp_arg_t allowed_args[] = {
        { MP_QSTR_title, MP_ARG_OBJ, {.u_obj = MP_OBJ_NEW_QSTR(MP_QSTR_Window)} },
        { MP_QSTR_width, MP_ARG_INT, {.u_int = 240} },
        { MP_QSTR_height, MP_ARG_INT, {.u_int = 320} },
    };
    mp_arg_val_t vals[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all_kw_array(n_args, n_kw, args, MP_ARRAY_SIZE(allowed_args), allowed_args, vals);

    size_t title_len;
    const char *title_utf8 = mp_obj_str_get_data(vals[0].u_obj, &title_len);
    WCHAR *title_w = utf8_to_wchar(title_utf8, title_len);
    if (!title_w) mp_raise_ValueError(MP_ERROR_TEXT("invalid UTF-8 title"));

    int width = vals[1].u_int;
    int height = vals[2].u_int;

    mp_obj_window_t *self = m_new_obj(mp_obj_window_t);  
    self->base.type = type;
    self->width = width;
    self->height = height;
    self->valid = false;
    self->on_paint_cb = mp_const_none;
    self->mem_dc = NULL;
    self->hbitmap = NULL;
    self->current_pen = NULL;
    self->default_pen = NULL;

    HWND hwnd = CreateWindowW(
        CLASS_NAME,
        title_w,
        WS_VISIBLE | WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        width, height,
        NULL, NULL,
        g_hInst ? g_hInst : GetModuleHandle(NULL),
        self
    );

    m_del(WCHAR, title_w, wcslen(title_w) + 1);

    if (!hwnd) {
        mp_raise_OSError(MP_ENOMEM);  
    }

    self->hwnd = hwnd;
    self->valid = true;

    if (!create_double_buffer(self)) {
        mp_raise_OSError(MP_ENOMEM);
    }

    ShowWindow(hwnd, SW_SHOWNORMAL);
    UpdateWindow(hwnd);
    return MP_OBJ_FROM_PTR(self);
}

static mp_obj_t window_clear(mp_obj_t self_in) {
    mp_obj_window_t *self = MP_OBJ_TO_PTR(self_in);
    if (self->valid && self->mem_dc) {
        PatBlt(self->mem_dc, 0, 0, self->width, self->height, WHITENESS);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(window_clear_obj, window_clear);
static mp_obj_t window_pixon_argb(size_t n_args, const mp_obj_t *args) {
    mp_obj_window_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!IsWindow(self->hwnd)) {
        mp_raise_ValueError(MP_ERROR_TEXT("window is closed"));
    }
    if (!self->valid || !self->mem_dc) return mp_const_none;

    int x = mp_obj_get_int(args[1]);
    int y = mp_obj_get_int(args[2]);
    uint32_t argb = mp_obj_get_int(args[3]);

    // Extract color components from the ARGB value.
    BYTE a = (argb >> 24) & 0xFF;
    BYTE r = (argb >> 16) & 0xFF;
    BYTE g = (argb >> 8) & 0xFF;
    BYTE b = argb & 0xFF;

    // Since GDI does not support alpha directly, we will ignore it here.
    // If you need transparency, consider using other methods or libraries.
    HDC hdc = self->mem_dc;
    COLORREF color = RGB(r, g, b);  // Ignore alpha channel for GDI.
    SetPixel(hdc, x, y, color);

    return mp_const_none;
}
static  MP_DEFINE_CONST_FUN_OBJ_VAR(window_pixon_argb_obj,4, window_pixon_argb);
static mp_obj_t window_set_pen_color(size_t n_args, const mp_obj_t *args) {
    mp_obj_window_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->valid || !self->mem_dc) return mp_const_none;

    int r = mp_obj_get_int(args[1]) & 0xFF;
    int g = mp_obj_get_int(args[2]) & 0xFF;
    int b = mp_obj_get_int(args[3]) & 0xFF;
    COLORREF color = RGB(r, g, b);

    if (self->current_pen && self->current_pen != self->default_pen) {
        DeleteObject(self->current_pen);
    }

    self->current_pen = CreatePen(PS_SOLID, 1, color);
    if (self->current_pen) {
        SelectObject(self->mem_dc, self->current_pen);
    }
    return mp_const_none;
};

static MP_DEFINE_CONST_FUN_OBJ_VAR(window_set_pen_color_obj,4, window_set_pen_color);

static mp_obj_t window_line(size_t n_args, const mp_obj_t *args) {
    mp_obj_window_t *self = MP_OBJ_TO_PTR(args[0]);
    draw_line_to_memdc(self,
        mp_obj_get_int(args[1]), mp_obj_get_int(args[2]),
        mp_obj_get_int(args[3]), mp_obj_get_int(args[4]));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR(window_line_obj, 5,window_line);

static mp_obj_t window_rect(size_t n_args, const mp_obj_t *args) {
    mp_obj_window_t *self = MP_OBJ_TO_PTR(args[0]);
    draw_rect_to_memdc(self,
        mp_obj_get_int(args[1]), mp_obj_get_int(args[2]),
        mp_obj_get_int(args[3]), mp_obj_get_int(args[4]));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR(window_rect_obj,5, window_rect);

static mp_obj_t window_text(size_t n_args, const mp_obj_t *args) {
    mp_obj_window_t *self = MP_OBJ_TO_PTR(args[0]);
    size_t len;
    const char *utf8 = mp_obj_str_get_data(args[3], &len);
    draw_text_to_memdc(self, mp_obj_get_int(args[1]), mp_obj_get_int(args[2]), utf8, len);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR(window_text_obj,4, window_text);

static mp_obj_t window_invalidate(mp_obj_t self_in) {
    mp_obj_window_t *self = MP_OBJ_TO_PTR(self_in);
    if (self->valid && IsWindow(self->hwnd)) {
        if (self->on_paint_cb != mp_const_none) {
            mp_call_function_1(self->on_paint_cb, self_in);
        }
        InvalidateRect(self->hwnd, NULL, TRUE);
        UpdateWindow(self->hwnd);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(window_invalidate_obj, window_invalidate);

static mp_obj_t window_close(mp_obj_t self_in) {
    mp_obj_window_t *self = MP_OBJ_TO_PTR(self_in);
    if (self->valid && IsWindow(self->hwnd)) {
        if (self->mem_dc) {
            if (self->old_bitmap) SelectObject(self->mem_dc, self->old_bitmap);
            if (self->current_pen && self->current_pen != self->default_pen) {
                DeleteObject(self->current_pen);
            }
            DeleteDC(self->mem_dc);
        }
        if (self->hbitmap) DeleteObject(self->hbitmap);
        DestroyWindow(self->hwnd);
        self->valid = false;
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(window_close_obj, window_close);

static mp_obj_t window_pump(mp_obj_t self_in) {
    MSG msg;
    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(window_pump_obj, window_pump);

// --- Attribute access ---
static void window_attr(mp_obj_t self_in, qstr attr, mp_obj_t *dest) {
    
    mp_obj_window_t *self = MP_OBJ_TO_PTR(self_in);
    if (dest[0] == MP_OBJ_NULL) {
        // Load
        if (attr == MP_QSTR_on_paint) {
            dest[0] = self->on_paint_cb;
        } else if (attr == MP_QSTR_hwnd) {
            dest[0] = mp_obj_new_int((mp_int_t)(uintptr_t)self->hwnd);
        }else if (attr == MP_QSTR_valid){
            dest[0] = mp_obj_new_bool(self->valid);
        }
        
    } else {
        // Store
        if (attr == MP_QSTR_on_paint) {
            self->on_paint_cb = dest[1];
            dest[0]=MP_OBJ_NULL;
        }
    }
      dest[1]= MP_OBJ_SENTINEL; 
}

// --- Print ---
static void window_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind) {
    mp_obj_window_t *self = MP_OBJ_TO_PTR(self_in);
    mp_printf(print, "<gdi.Window hwnd=0x%p>", self->hwnd);
}

// --- Locals dict ---
static const mp_rom_map_elem_t window_locals_dict_table[] = {
    { MP_ROM_QSTR(MP_QSTR_clear), MP_ROM_PTR(&window_clear_obj) },
    { MP_ROM_QSTR(MP_QSTR_set_pen_color), MP_ROM_PTR(&window_set_pen_color_obj) },
    { MP_ROM_QSTR(MP_QSTR_line), MP_ROM_PTR(&window_line_obj) },
    { MP_ROM_QSTR(MP_QSTR_rect), MP_ROM_PTR(&window_rect_obj) },
    { MP_ROM_QSTR(MP_QSTR_text), MP_ROM_PTR(&window_text_obj) },
    { MP_ROM_QSTR(MP_QSTR_invalidate), MP_ROM_PTR(&window_invalidate_obj) },
    { MP_ROM_QSTR(MP_QSTR_close), MP_ROM_PTR(&window_close_obj) },
    { MP_ROM_QSTR(MP_QSTR_pump), MP_ROM_PTR(&window_pump_obj) },
    { MP_ROM_QSTR(MP_QSTR_pixon_argb), MP_ROM_PTR(&window_pixon_argb_obj) },
};
static MP_DEFINE_CONST_DICT(window_locals_dict, window_locals_dict_table);

// --- Slots for v1.20+ ---
static MP_DEFINE_CONST_OBJ_TYPE(
    gdi_window_type,
    MP_QSTR_Window,
    MP_TYPE_FLAG_NONE,
    make_new, window_make_new,
    print, window_print,
    attr, window_attr,
    locals_dict, &window_locals_dict
);


// --- Module ---
static const mp_rom_map_elem_t gdi_module_globals_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_gdi) },
    { MP_ROM_QSTR(MP_QSTR_Window), MP_ROM_PTR(&gdi_window_type) },
};
static MP_DEFINE_CONST_DICT(gdi_module_globals, gdi_module_globals_table);

const mp_obj_module_t gdi_module = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t*)&gdi_module_globals,
};

MP_REGISTER_MODULE(MP_QSTR_gdi, gdi_module);