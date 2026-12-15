#ifndef _PS5_HASH_H
#define _PS5_HASH_H

#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hash_table Hash_table;
typedef size_t (*Hash_hasher)(const void *, size_t);
typedef bool (*Hash_comparator)(const void *, const void *);
typedef void (*Hash_data_freer)(void *);
typedef bool (*Hash_processor)(void *, void *);

struct hash_tuning {
    float shrink_threshold;
    float shrink_factor;
    float growth_threshold;
    float growth_factor;
    bool is_n_buckets;
};
typedef struct hash_tuning Hash_tuning;

Hash_table *hash_initialize(size_t candidate, const Hash_tuning *tuning,
                            Hash_hasher hasher, Hash_comparator comparator,
                            Hash_data_freer data_freer);
void hash_free(Hash_table *table);
void *hash_lookup(const Hash_table *table, const void *entry);
void *hash_insert(Hash_table *table, const void *entry);
void *hash_delete(Hash_table *table, const void *entry);
size_t hash_get_n_entries(const Hash_table *table);
size_t hash_do_for_each(const Hash_table *table, Hash_processor processor, void *processor_data);
size_t hash_string(const char *string, size_t n_buckets);

#ifdef __cplusplus
}
#endif

#endif
