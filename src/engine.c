#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "engine.h"

uint64_t kv_hash(const void *item, uint64_t seed0, uint64_t seed1) {
    const kv_pair *kv = (const kv_pair*)item;
    return hashmap_sip(kv->key, kv->key_size, seed0, seed1);
}

int kv_compare(const void *a, const void *b, void *udata){
    (void)udata;

    const kv_pair *kv_a = (const kv_pair*)a;
    const kv_pair *kv_b = (const kv_pair*)b;

    size_t min_len = kv_a->key_size < kv_b->key_size ? kv_a->key_size : kv_b->key_size;
    if (min_len > 0){
        int cmp = memcmp(kv_a->key, kv_b->key, min_len);
        if (cmp != 0){
            return cmp;
        }
    }

    if (kv_a->key_size < kv_b->key_size){
        return -1;
    } else if (kv_a->key_size > kv_b->key_size){
        return -1;
    } else{
        return 0;
    }
}

/* callback function to free data during cleanup */
static inline void kv_free(void *item){
    kv_pair *rec = (kv_pair*)item;
    if (rec && rec->key){
        free(rec->key);
    }
}

int memtable_create(memtable_t **memtable){
    if (!memtable){
        return -1;
    }

    (*memtable) = calloc(1, sizeof(memtable));
    if (!(*memtable)){
        return -1;
    }

    hashmap_t *data = hashmap_new(sizeof(kv_pair), 0, 0, 0, kv_hash, kv_compare, kv_free, NULL);
    if (!data){
        free(*memtable);
        *memtable = NULL;

        return -1;
    }

    (*memtable)->data = data;

    return 0;
}

int memtable_insert(memtable_t *memtable, uint8_t *key, uint8_t *value, uint32_t key_size, uint32_t value_size){
    if (!memtable || !key || !value || !key_size){
        return -1;
    }

    uint8_t *data = malloc(sizeof(uint8_t) * (key_size + value_size));

    kv_pair record = {
        .key = memcpy(data, key, key_size),
        .key_size = key_size,
        .value = value_size > 0 ? memcpy(data + key_size, value, value_size) : NULL,
        .value_size = value_size,
    };

    hashmap_set(memtable->data, &record);
    if (hashmap_oom(memtable->data)){
        free(data);
        return -1;
    }

    return 0;
}

int memtable_get(memtable_t *memtable, uint8_t *key, uint32_t key_size, uint8_t **value, uint32_t *value_size){
    if(!memtable || !key || key_size == 0 || !value || !value_size){
        return -1;
    }

    kv_pair probe = {
        .key = key,
        .key_size = key_size
    };

    const kv_pair *ret = (const kv_pair*)hashmap_get(memtable->data, &probe);
    if (!ret){
        return -1;
    }

    *value = malloc(ret->value_size);
    if(!*value){
        return -1;
    }

    memcpy(*value, ret->value, ret->value_size);
    *value_size = ret->value_size;

    return 0;
}
