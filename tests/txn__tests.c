#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "../src/txn.h"
#include "../src/storage.h"

void test_txn_begin(){
    char *wal_path = "test.wal";
    write_ahead_log_t *wal = NULL;
    memtable_t *memtable = NULL;
    txn_t *txn = NULL;

    assert(wal_open(&wal, wal_path) == 0);
    assert(memtable_create(&memtable) == 0);

    int ret = txn_begin(&txn, wal, memtable);
    assert(ret == 0);
    assert(txn != NULL);
    assert(txn->wal == wal);
    assert(txn->memtable == memtable);

    assert(txn_free(&txn) == 0);
}

void test_txn_put(){
    char *wal_path = "test.wal";
    write_ahead_log_t *wal = NULL;
    memtable_t *memtable = NULL;
    txn_t *txn = NULL;

    assert(wal_open(&wal, wal_path) == 0);
    assert(memtable_create(&memtable) == 0);

    assert(txn_begin(&txn, wal, memtable) == 0);
    assert(txn != NULL);

    uint8_t *key = malloc(5);
    memcpy(key, "hello", 5);

    uint8_t *value = malloc(5);
    memcpy(value, "world", 5);

    int ret = txn_put(txn, key, value, 5, 5);
    assert(ret == 0);

    free(key);
    free(value);

    assert(wal_close(wal) == 0);
    assert(txn_free(&txn) == 0);
}

void test_txn_commit(){
    char *wal_path = "test.wal";
    write_ahead_log_t *wal = NULL;
    memtable_t *memtable = NULL;
    txn_t *txn = NULL;

    assert(wal_open(&wal, wal_path) == 0);
    assert(memtable_create(&memtable) == 0);

    assert(txn_begin(&txn, wal, memtable) == 0);
    assert(txn != NULL);

    uint8_t *key = malloc(5);
    memcpy(key, "hello\0", 5);

    uint8_t *value = malloc(5);
    memcpy(value, "world\0", 5);

    assert(txn_put(txn, key, value, 5, 5) == 0);

    int ret = txn_commit(txn);
    assert(ret == 0);

    uint8_t *stored_value = NULL;
    uint32_t stored_value_size = 0;
    assert(memtable_get(txn->memtable, key, 5, &stored_value, &stored_value_size) == 0);
    assert(memcmp(stored_value, value, stored_value_size) == 0);

    free(key);
    free(value);
    free(stored_value);
    assert(wal_close(wal) == 0);
    assert(txn_free(&txn) == 0);

    unlink(wal_path);
}

int main(void){
    printf("Running transaction tests...\n");
    test_txn_begin();
    test_txn_put();
    test_txn_commit();
    printf("All tests completed successfully\n");
}
