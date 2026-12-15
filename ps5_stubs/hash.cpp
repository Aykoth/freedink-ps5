#include "hash.h"
#include <vector>
#include <cstdlib>

struct hash_table {
    std::vector<void *> entries;
    Hash_hasher hasher;
    Hash_comparator comparator;
    Hash_data_freer data_freer;
};

Hash_table *hash_initialize(size_t candidate, const Hash_tuning *tuning,
                            Hash_hasher hasher, Hash_comparator comparator,
                            Hash_data_freer data_freer) {
    Hash_table *t = new Hash_table();
    t->entries.reserve(candidate > 0 ? candidate : 64);
    t->hasher = hasher;
    t->comparator = comparator;
    t->data_freer = data_freer;
    return t;
}

void hash_free(Hash_table *table) {
    if (!table) return;
    if (table->data_freer) {
        for (void *e : table->entries) {
            table->data_freer(e);
        }
    }
    delete table;
}

void *hash_lookup(const Hash_table *table, const void *entry) {
    if (!table || !entry) return NULL;
    for (void *e : table->entries) {
        if (table->comparator ? table->comparator(e, entry) : (e == entry))
            return e;
    }
    return NULL;
}

void *hash_insert(Hash_table *table, const void *entry) {
    if (!table || !entry) return NULL;
    void *existing = hash_lookup(table, entry);
    if (existing) return existing;
    table->entries.push_back(const_cast<void *>(entry));
    return const_cast<void *>(entry);
}

void *hash_delete(Hash_table *table, const void *entry) {
    if (!table || !entry) return NULL;
    for (size_t i = 0; i < table->entries.size(); ++i) {
        void *e = table->entries[i];
        if (table->comparator ? table->comparator(e, entry) : (e == entry)) {
            table->entries.erase(table->entries.begin() + i);
            return e;
        }
    }
    return NULL;
}

size_t hash_get_n_entries(const Hash_table *table) {
    return table ? table->entries.size() : 0;
}

size_t hash_do_for_each(const Hash_table *table, Hash_processor processor, void *processor_data) {
    if (!table || !processor) return 0;
    size_t count = 0;
    for (void *e : table->entries) {
        ++count;
        if (!processor(e, processor_data)) break;
    }
    return count;
}

size_t hash_string(const char *string, size_t n_buckets) {
    size_t value = 0;
    for (unsigned char ch; (ch = *string); string++)
        value = (value * 31 + ch) % (n_buckets ? n_buckets : 1);
    return value;
}
