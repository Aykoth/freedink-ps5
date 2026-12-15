#ifndef _PS5_XALLOC_H
#define _PS5_XALLOC_H

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

extern void xalloc_die(void);

static inline void *_ps5_xmalloc(size_t s) {
    void *p = malloc(s ? s : 1);
    if (!p) xalloc_die();
    return p;
}

static inline void *_ps5_xzalloc(size_t s) {
    void *p = calloc(1, s ? s : 1);
    if (!p) xalloc_die();
    return p;
}

static inline void *_ps5_xcalloc(size_t n, size_t s) {
    void *p = calloc(n ? n : 1, s ? s : 1);
    if (!p) xalloc_die();
    return p;
}

static inline void *_ps5_xrealloc(void *p, size_t s) {
    void *r = realloc(p, s ? s : 1);
    if (!r) xalloc_die();
    return r;
}

static inline char *xstrdup(const char *str) {
    if (!str) return NULL;
    char *p = strdup(str);
    if (!p) xalloc_die();
    return p;
}

#ifdef __cplusplus
struct _ps5_void_ptr {
    void *p;
    _ps5_void_ptr(void *ptr) : p(ptr) {}
    template <typename T> operator T*() const { return static_cast<T*>(p); }
};
#define xmalloc(s) _ps5_void_ptr(_ps5_xmalloc(s))
#define xzalloc(s) _ps5_void_ptr(_ps5_xzalloc(s))
#define xcalloc(n, s) _ps5_void_ptr(_ps5_xcalloc(n, s))
#define xrealloc(p, s) _ps5_void_ptr(_ps5_xrealloc(p, s))
#else
#define xmalloc _ps5_xmalloc
#define xzalloc _ps5_xzalloc
#define xcalloc _ps5_xcalloc
#define xrealloc _ps5_xrealloc
#endif

#define XMALLOC(type) ((type *) _ps5_xmalloc(sizeof(type)))
#define XZALLOC(type) ((type *) _ps5_xzalloc(sizeof(type)))
#define XCALLOC(n, type) ((type *) _ps5_xcalloc((n), sizeof(type)))
#define XREALLOC(p, n, type) ((type *) _ps5_xrealloc((p), (n) * sizeof(type)))

#endif
