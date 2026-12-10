/* VCRUNTIME140: dukungan std::exception dan type_info (bagian non-EH; EH ada di rt_eh.c). */
#include "api.h"
#include "w32.h"

/* struct __std_exception_data { const char *_What; bool _DoFree; } */
/*@ VCRUNTIME140 __std_exception_copy */
API void v_std_exception_copy(const u8 *from, u8 *to) {
    const char *w = *(const char *const *)from;
    if (from[8] && w) {
        size_t n = strlen(w) + 1;
        char *d = (char *)(uintptr_t)w32_malloc(n);
        if (d) { memcpy(d, w, n); *(char **)to = d; to[8] = 1; return; }
        *(char **)to = 0; to[8] = 0; return;
    }
    *(const char **)to = w; to[8] = 0;
}

/*@ VCRUNTIME140 __std_exception_destroy */
API void v_std_exception_destroy(u8 *d) {
    if (d[8]) w32_free((u64)(uintptr_t)*(char **)d);
    *(char **)d = 0; d[8] = 0;
}

/* Daftar nama type_info yang di-undecorate (__std_type_info_name). Layer ini tidak membuat entri. */
/*@ VCRUNTIME140 __std_type_info_destroy_list */
API void v_std_type_info_destroy_list(void *head) { (void)head; }
