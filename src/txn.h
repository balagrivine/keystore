#ifndef __TXN_H__
#define __TXN_H__

#include "engine.h"
#include "storage.h"
#include <stdint.h>
#include <unistd.h>

#define TXN_BUF_SIZE 4096
#define DEFAULT_TXN_CAPACITY 16

/* Type of transaction */
typedef enum txn_op_type{
    OP_TYPE_GET = 0,
    OP_TYPE_PUT = 1,
    OP_TYPE_DELETE = 2
} txn_op_type_t;

/* txn_state records the state of a trasaction.
 * Operations are only permitted on active transactions
 */
typedef enum txn_state{
    ACTIVE = 0,
    COMMITTING = 1,
    COMMITED = 2,
    ABORTING = 3,
    ABORTED = 4,
} txn_state_t;

/*
 * txn_op_t represents a valid operation within a transaction
 * @param op_type is the type of operation(get / put)
 * @param kv_buf the buffer holding the operation's key / value pair
 * @param key_size the size of the key
 * @param value_size the size of the value
 */
typedef struct txn_op{
    txn_op_type_t op_type;
    uint8_t *kv_buf;
    size_t key_size;
    size_t value_size;
} txn_op_t;

/*
 * txn_t represents a transaction
 * the transaction should be owned by one thread in such a manner that
 * all operations happen in the thread that began the transaction
 * - Rule 1: Only ACTIVE transactions accept PUT/DELETE
 * - Rule 2: Only ACTIVE transactions may transition to COMMITTING
 * - Rule 3: Only ACTIVE transactions may transition to ABORTING
 * - Rule 4: Only one thread can transition ACTIVE → COMMITTING/ABORTING
 * the caller must invoke txn_free for every successguk txn_begin
 * to avoid memory leak
 * @param txn_id the id uniquely identifying this transaction
 * @param current_lsn lopg sequence number of ops within this transaction
 * @param ops_capacity size of the space allocated for operations
 * within the transaction
 * @param num_ops number of already recorded operations
 * @param state the state of this transaction
 * @param ops operations performed within this transaction
 * @param wal the write ahead log backing this transaction for
 * durability at commit time
 */
typedef struct txn {
    uint64_t txn_id;
    uint64_t current_lsn;
    int ops_capacity;
    int num_ops;
    _Atomic(txn_state_t) state;
    txn_op_t *ops;
    write_ahead_log_t *wal;
    memtable_t *memtable;
} txn_t;

/*
 * txn_begin
 * initializes a transaction, making it ready for operations
 * @param transaction the transaction
 * @param wal write ahead log for durability
 * @param memtable the in-memory hashmap to insert transaction ops on commit
 * return 0 on success, -1 on failure
 */
int txn_begin(txn_t ** transaction, write_ahead_log_t *wal, memtable_t *memtable);

/*
 * txn_put
 * inserts an operation into the transaction
 * @param txn the transaction to insert a  operation into
 * @param key the key to be stored in the operation
 * @param value the value to be stored in the operation
 * @param key_size size of the key
 * @param value_size size of the value
 * return 0 on success, -1 on failure
 */
int txn_put(txn_t *txn, uint8_t *key, uint8_t *value, size_t key_size, size_t value_size);

/*
 * txn_get
 * gets a value associated with the key from an in-memory hashmap
 * @param an active transaction
 * @param key the key whose value is going to be fetched
 * @param key_size size of the key on bytes
 * @param value address where the value is going to be stored
 * @param value_size size of the value in bytes
 * return 0 on success, -1 on failure
 */
int txn_get(txn_t *txn, uint8_t *key, uint32_t key_size, uint8_t **value, uint32_t *value_size);

/*
 * txn_commit
 * commits a transaction, making its operation durable in a
 * write ahead log, and make changes made during this
 * transaction visible to other transactions
 * @param txn the transaction to be commited
 * return 0 on success, -1 on failure
 */
int txn_commit(txn_t *txn);

/*
 * txn_abort
 * aborts a transaction, freeing all held memory
 * @param txn the transaction to be freed
 * return 0 on success, -1 on failure(even if the txn is already aborted)
 */
int txn_abort(txn_t *txn);

int txn_free(txn_t **txn);

#endif /*__TXN_H__*/
