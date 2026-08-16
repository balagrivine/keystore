#ifndef __ENGINE_H__
#define __ENGINE_H__

#include "../external/hashmap.h"

#include <stdint.h>
#include <unistd.h>

typedef struct hashmap hashmap_t;

/*
 * memtable_t
 * represents a memtable structure stroring key-value pairs in memory
 * @param data the hashmap storing key-value pairs
 */
typedef struct memtable_t{
    hashmap_t *data;
} memtable_t;

/*
 * kv_pair is an in-memory representation of a stored key-value pair
 * @param key the key
 * @param value the value
 * @param key_size size of the stored key
 */
typedef struct{
    uint8_t *key;
    uint8_t *value;
    size_t key_size;
    size_t value_size;
} kv_pair;

/*
 * kv_hash
 * hashes the key bytes of a key-value pair
 * @param item the pair whose key is hashed
 * @param seed0 the first hash seed
 * @param seed1 the second hash seed
 * return the 64-bit hash of the key
 */
uint64_t kv_hash(const void *item, uint64_t seed0, uint64_t seed1);

/*
 * kv_compare
 * orders two key-value pairs by their key bytes, lexicographically
 * @param a the left-hand pair
 * @param b the right-hand pair
 * @param udata unused
 * return <0 if a sorts before b, 0 if the keys are equal, >0 otherwise
 */
int kv_compare(const void *a, const void *b, void *udata);

/*
 * memtable_create
 * initializes a memtable structure to hold all key-value pairs in memory
 * @param memtable the memtable stucture
 * return 0 on success, -1 on failure
 */
int memtable_create(memtable_t **memtable);

/*
 * memtable_insert
 * inserts a key-value pair entry into an in-memory hashmap
 * @param memtable the memtable to insert data to
 * @param key the key to be inserted
 * @param key_size the size of the key in bytes
 * @param value the value to be inserted
 * @param value_size the size of the value in bytes
 * returns 0 on success, -1 on failure
 */
int memtable_insert(memtable_t *memtable, uint8_t *key, uint8_t *value, uint32_t key_size, uint32_t value_size);

/*
 * memtable_get
 * gets a value corresponding to a key from the in-memory structure
 * @param memtable the memtable to retrieve value from
 * @param key the key whose value is to be retrieved
 * @param key_size size of the key in bytes
 * @param value where the retrieved key is going to be stored into
 * @param value_size size of the retrieved value
 * returns 0 on success, -1 on failure
 */
int memtable_get(memtable_t *memtable, uint8_t *key, uint32_t key_size, uint8_t **value, uint32_t *value_size);

#endif /*__ENGINE__H*/
