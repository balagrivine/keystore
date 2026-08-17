#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>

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

void test_txn_get(){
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

    uint8_t *stored_value = NULL;
    uint32_t stored_value_size = 0;
    // Trying to get a key that is not in the txn's read/write set or not committed should fail
    assert(txn_get(txn, key, 5, &stored_value, &stored_value_size) == -1);

    assert(txn_put(txn, key, value, 5, 5) == 0);

    assert(txn_get(txn, key, 5, &stored_value, &stored_value_size) == 0);
    assert(memcmp(stored_value, value, stored_value_size) == 0);

    /* Transactions should preserve read your own writes consistency
     * if a transaction is commited, a subsequent read of the key should
     * first search through the active write-set then fall back to the database
     */
    assert(txn_commit(txn) == 0);

    txn = NULL;
    assert(txn_begin(&txn, wal, memtable) == 0);

    uint8_t *value2 = malloc(6);
    memcpy(value2, "world2", 6);

    uint32_t stored_value_size2 = 0;

    assert(txn_put(txn, key, value2, 5, 6) == 0);
    assert(txn_get(txn, key, 5, &stored_value, &stored_value_size2) == 0);
    assert(stored_value_size2 == 6);
    assert(memcmp(stored_value, value2, stored_value_size2) == 0);

    /* Read transaction should return the most recent value if the
     * same key was modified more than once
     */
    uint8_t *value3 = malloc(6);
    memcpy(value3, "world3", 6);

    uint32_t stored_value_size3 = 0;

    assert(txn_put(txn, key, value3, 5, 6) == 0);
    assert(txn_get(txn, key, 5, &stored_value, &stored_value_size3) == 0);
    assert(stored_value_size3 == 6);
    assert(memcmp(stored_value, value2, stored_value_size2) > 0);
    assert(memcmp(stored_value, value3, stored_value_size3) == 0);

    free(key);
    free(value);
    free(value2);
    free(stored_value);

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
    assert(txn_get(txn, key, 5, &stored_value, &stored_value_size) == 0);
    assert(memcmp(stored_value, value, stored_value_size) == 0);

    free(key);
    free(value);
    free(stored_value);
    assert(wal_close(wal) == 0);
    assert(txn_free(&txn) == 0);

    unlink(wal_path);
}

void test_txn_abort(){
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

    assert(txn_put(txn, key, value, 5, 5) == 0);

    assert(txn_abort(txn) == 0);
    assert(txn->state == ABORTED);

    // Trying to abort a transaction in one of the below states should fail
    txn_state_t invalid_states[4] = {COMMITED, COMMITTING, ABORTED, ABORTING};

    for (int state = 0; state < 4; state++){
        atomic_store(&txn->state, invalid_states[state]);
        assert(txn_abort(txn) == -1);
    }

    atomic_store(&txn->state, ABORTED);

    free(key);
    free(value);

    assert(wal_close(wal) == 0);
    assert(txn_free(&txn) == 0);
}

void test_txn_free(){
    char *wal_path = "test.wal";
    write_ahead_log_t *wal = NULL;
    memtable_t *memtable = NULL;
    txn_t *txn = NULL;

    assert(wal_open(&wal, wal_path) == 0);
    assert(memtable_create(&memtable) == 0);

    assert(txn_begin(&txn, wal, memtable) == 0);
    assert(txn != NULL);

    // Trying to free a transaction that is currently aborting / committing should fail
    txn_state_t invalid_states[2] = {COMMITTING, ABORTING};

    for (int state = 0; state < 2; state++){
        atomic_store(&txn->state, invalid_states[state]);
        assert(txn_free(&txn) == -1);
    }

    atomic_store(&txn->state, COMMITED);

    assert(wal_close(wal) == 0);
    assert(txn_free(&txn) == 0);

    unlink(wal_path);
}

int main(void){
    printf("Running transaction tests...\n");
    test_txn_begin();
    test_txn_put();
    test_txn_get();
    test_txn_commit();
    test_txn_abort();
    test_txn_free();
    printf("All tests completed successfully\n");
}
