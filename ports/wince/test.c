#include <windows.h>
#include <stdio.h>

void diag_buf(unsigned char *buf, size_t len, const char *name) {
    uintptr_t a = (uintptr_t)buf;
    printf("[%s] addr=%p\n", name, buf);
    printf("  align mod4=%u mod2=%u\n", (unsigned)(a % 4), (unsigned)(a % 2));

    // 检查可写性（尝试保存 original，写入并恢复）
    unsigned char save0 = 0;
    __try {
        save0 = buf[0];
        buf[0] = (unsigned char)(save0 ^ 0xAA);
        buf[0] = save0;
        printf("  writable: yes\n");
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        printf("  writable: NO (exception on write)\n");
    }
}

int main(void) {
    unsigned char stack_buf[32];
    unsigned char *heap_buf = (unsigned char*)malloc(32);

    // make an intentionally unaligned pointer for test
    unsigned char *unaligned = stack_buf + 1;

    diag_buf(stack_buf, sizeof(stack_buf), "stack_buf");
    diag_buf(heap_buf, 32, "heap_buf");
    diag_buf(unaligned, 31, "unaligned");

    // Try calling CryptGenRandom on aligned and unaligned to reproduce
    HCRYPTPROV prov;
    if (!CryptAcquireContext(&prov, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) {
        printf("CryptAcquireContext failed: 0x%08x\n", GetLastError());
        return 1;
    }

    // Try on aligned heap
    if (!CryptGenRandom(prov, 16, heap_buf)) {
        printf("CryptGenRandom(heap) failed: 0x%08x\n", GetLastError());
    } else {
        printf("CryptGenRandom(heap) ok\n");
    }

    // Try on *unaligned* pointer
    __try {
        if (!CryptGenRandom(prov, 16, unaligned)) {
            printf("CryptGenRandom(unaligned) failed: 0x%08x\n", GetLastError());
        } else {
            printf("CryptGenRandom(unaligned) ok\n");
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        printf("CryptGenRandom(unaligned) caused exception\n");
    }

    CryptReleaseContext(prov, 0);
    free(heap_buf);
    return 0;
}
