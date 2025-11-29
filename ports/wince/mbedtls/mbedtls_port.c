/*
 * This file is part of the MicroPython project, http://micropython.org/
 *
 * The MIT License (MIT)
 *
 * Copyright (c) 2019 Damien P. George
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "py/runtime.h"

#ifdef MICROPY_SSL_MBEDTLS

#include "mbedtls_config_port.h"
#include "mbedtls/error.h"
#include <windows.h>
#include <wincrypt.h>
#if defined(MBEDTLS_HAVE_TIME) || defined(MBEDTLS_HAVE_TIME_DATE)
#include "shared/timeutils/timeutils.h"
#include "mbedtls/platform_time.h"
#endif



int mbedtls_hardware_poll(void *data, unsigned char *output, size_t len, size_t *olen) {

     HCRYPTPROV provider;
    ((void) data);
    *olen = 0;

    if (CryptAcquireContext(&provider, NULL, NULL,
                            PROV_RSA_FULL, CRYPT_VERIFYCONTEXT) == FALSE) {
        return MBEDTLS_ERR_PLATFORM_HW_ACCEL_FAILED;
    }
    BYTE buf[32];
    signed long buflen=len;
    size_t off=0;
    while (buflen > 0) {
          unsigned long bytes =
            (buflen > 16) ? 16 : (unsigned long) buflen;
        if (CryptGenRandom(provider, (DWORD) 16,buf) == FALSE) {
            CryptReleaseContext(provider, 0);
            return MBEDTLS_ERR_PLATFORM_HW_ACCEL_FAILED;
        }
        memcpy(output+off,buf,bytes);
        buflen-=bytes;
        off+=bytes;
    }
    CryptReleaseContext(provider, 0);
    *olen=len;

    return 0;
}

#if defined(MBEDTLS_HAVE_TIME)

mbedtls_ms_time_t mbedtls_ms_time(void) {
      FILETIME ct;
    mbedtls_ms_time_t current_ms;
    SYSTEMTIME sysTime;
    BOOL res;

    GetSystemTime(&sysTime);

     SystemTimeToFileTime(&sysTime, &ct);
    
    current_ms = ((mbedtls_ms_time_t)ct.dwLowDateTime +
                  ((mbedtls_ms_time_t)(ct.dwHighDateTime) << 32LL)) /
                 10000;
    return current_ms;
}
#endif



#endif