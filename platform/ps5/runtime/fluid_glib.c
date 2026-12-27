// SPDX-License-Identifier: GPL-3.0-or-later
// The few GLib functions FluidSynth 2.4.8 calls, over pthreads, so that a title does not need GLib, PCRE2 and libffi.
// GLib itself wants process, user-account and locale functions that a title does not have.
// Locks hold a pointer to their pthread object in GLib's own `p` field, created on first use: zeroed locks are valid.
#include <glib.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#undef g_mutex_lock
#undef g_clear_error
#undef g_free
#undef g_strfreev
#undef g_thread_new

static void die(const char *what, int rc) { fprintf(stderr, "[fluid-glib] %s failed: %d\n", what, rc); abort(); }
#define MUST(call) do { int rc_ = call; if (rc_) die(#call, rc_); } while (0)

gpointer g_malloc(gsize n) { if (!n) return NULL; void *p = malloc(n); if (!p) die("malloc", ENOMEM); return p; }
void g_free(gpointer p) { free(p); }
void g_strfreev(gchar **v) { if (v) { for (gchar **s = v; *s; ++s) free(*s); free(v); } }
void g_clear_error(GError **e) { if (e && *e) { free((*e)->message); free(*e); *e = NULL; } }
void g_return_if_fail_warning(const char *domain, const char *function, const char *expression) {
	fprintf(stderr, "[fluid-glib] %s: %s: check '%s' failed\n", domain ? domain : "", function, expression);
}
gboolean g_file_test(const gchar *path, GFileTest t) {
	struct stat s; if (!path || stat(path, &s)) return FALSE;
	return (t & G_FILE_TEST_EXISTS) || ((t & G_FILE_TEST_IS_REGULAR) && S_ISREG(s.st_mode)) || ((t & G_FILE_TEST_IS_DIR) && S_ISDIR(s.st_mode));
}
// Only FluidSynth's command shell parses text; FreeDink does not use it.
gboolean g_shell_parse_argv(const gchar *line, gint *argc, gchar ***argv, GError **e) {
	(void)line; if (argc) *argc = 0; if (argv) *argv = NULL; if (e) *e = NULL; return FALSE;
}
gint64 g_get_monotonic_time(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * (gint64)1000000 + t.tv_nsec / 1000; }
void g_usleep(gulong us) { struct timespec t = {us / 1000000, us % 1000000 * 1000}; while (nanosleep(&t, &t) && errno == EINTR) {} }

static void *publish(gpointer *slot, void *fresh, void (*drop)(void *)) {
	gpointer none = NULL;
	if (__atomic_compare_exchange_n(slot, &none, fresh, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return fresh;
	drop(fresh); return none;
}
static void drop_mutex(void *p) { pthread_mutex_destroy(p); free(p); }
static void drop_cond(void *p) { pthread_cond_destroy(p); free(p); }
static pthread_mutex_t *mutex(gpointer *slot, int type) {
	void *p = __atomic_load_n(slot, __ATOMIC_ACQUIRE); if (p) return p;
	pthread_mutexattr_t a; pthread_mutex_t *m = g_malloc(sizeof *m);
	MUST(pthread_mutexattr_init(&a)); MUST(pthread_mutexattr_settype(&a, type)); MUST(pthread_mutex_init(m, &a)); pthread_mutexattr_destroy(&a);
	return publish(slot, m, drop_mutex);
}
static pthread_cond_t *cond(GCond *c) {
	void *p = __atomic_load_n(&c->p, __ATOMIC_ACQUIRE); if (p) return p;
	pthread_cond_t *n = g_malloc(sizeof *n); MUST(pthread_cond_init(n, NULL)); return publish(&c->p, n, drop_cond);
}
void g_mutex_init(GMutex *m) { m->p = NULL; }
void g_mutex_clear(GMutex *m) { if (m->p) drop_mutex(m->p); m->p = NULL; }
void g_mutex_lock(GMutex *m) { MUST(pthread_mutex_lock(mutex(&m->p, PTHREAD_MUTEX_NORMAL))); }
void g_mutex_unlock(GMutex *m) { MUST(pthread_mutex_unlock(mutex(&m->p, PTHREAD_MUTEX_NORMAL))); }
void g_rec_mutex_init(GRecMutex *m) { m->p = NULL; }
void g_rec_mutex_clear(GRecMutex *m) { if (m->p) drop_mutex(m->p); m->p = NULL; }
void g_rec_mutex_lock(GRecMutex *m) { MUST(pthread_mutex_lock(mutex(&m->p, PTHREAD_MUTEX_RECURSIVE))); }
void g_rec_mutex_unlock(GRecMutex *m) { MUST(pthread_mutex_unlock(mutex(&m->p, PTHREAD_MUTEX_RECURSIVE))); }
void g_cond_init(GCond *c) { c->p = NULL; }
void g_cond_clear(GCond *c) { if (c->p) drop_cond(c->p); c->p = NULL; }
void g_cond_signal(GCond *c) { MUST(pthread_cond_signal(cond(c))); }
void g_cond_broadcast(GCond *c) { MUST(pthread_cond_broadcast(cond(c))); }
void g_cond_wait(GCond *c, GMutex *m) { MUST(pthread_cond_wait(cond(c), mutex(&m->p, PTHREAD_MUTEX_NORMAL))); }

static pthread_mutex_t key_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_key_t key(GPrivate *k) { // p holds key + 1
	void *p = __atomic_load_n(&k->p, __ATOMIC_ACQUIRE);
	if (!p) {
		pthread_mutex_lock(&key_lock);
		if (!(p = k->p)) { pthread_key_t n; MUST(pthread_key_create(&n, k->notify)); p = GSIZE_TO_POINTER((gsize)n + 1); __atomic_store_n(&k->p, p, __ATOMIC_RELEASE); }
		pthread_mutex_unlock(&key_lock);
	}
	return (pthread_key_t)(GPOINTER_TO_SIZE(p) - 1);
}
gpointer g_private_get(GPrivate *k) { return pthread_getspecific(key(k)); }
void g_private_set(GPrivate *k, gpointer v) { MUST(pthread_setspecific(key(k), v)); }

// References: the running thread and its creator. Join gives up the creator's, as in GLib.
typedef struct { pthread_t id; GThreadFunc run; gpointer data, result; int refs, joined; } Thread;
static void release(Thread *t, int creator) {
	if (creator && !t->joined) pthread_detach(t->id);
	if (__atomic_sub_fetch(&t->refs, 1, __ATOMIC_ACQ_REL) == 0) free(t);
}
static void *start(void *p) { Thread *t = p; t->result = t->run(t->data); release(t, 0); return NULL; }
GThread *g_thread_try_new(const gchar *name, GThreadFunc run, gpointer data, GError **e) {
	(void)name; Thread *t = g_malloc(sizeof *t); *t = (Thread){.run = run, .data = data, .refs = 2};
	int rc = pthread_create(&t->id, NULL, start, t);
	if (!rc) return (GThread *)t;
	free(t);
	if (e) { *e = g_malloc(sizeof **e); **e = (GError){.code = rc}; (*e)->message = g_malloc(32); snprintf((*e)->message, 32, "pthread_create: %d", rc); }
	return NULL;
}
GThread *g_thread_new(const gchar *name, GThreadFunc run, gpointer data) { GThread *t = g_thread_try_new(name, run, data, NULL); if (!t) die("thread", 0); return t; }
gpointer g_thread_join(GThread *h) { Thread *t = (Thread *)h; MUST(pthread_join(t->id, NULL)); t->joined = 1; gpointer r = t->result; release(t, 1); return r; }
void g_thread_unref(GThread *h) { release((Thread *)h, 1); }
