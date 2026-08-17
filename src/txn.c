#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "codec.h"
#include "engine.h"
#include "storage.h"
#include "txn.h"

_Atomic(uint64_t) global_txn_id_sequence = 0;
_Atomic(uint64_t) global_lsn = 0; /* Global counter for log sequence numbers */

int txn_begin(txn_t **txn, write_ahead_log_t *wal, memtable_t *memtable){
    if (!txn || !wal || !memtable) return -1;

    *txn = calloc(1, sizeof(txn_t));
    if (!(*txn)) return -1;

    (*txn)->txn_id = atomic_fetch_add_explicit(&global_txn_id_sequence, 1, memory_order_relaxed);
    (*txn)->current_lsn = atomic_fetch_add_explicit(&global_lsn, 1, memory_order_relaxed);

    (*txn)->num_ops = 0;
    (*txn)->ops_capacity = DEFAULT_TXN_CAPACITY;

    (*txn)->ops = calloc((*txn)->ops_capacity, sizeof(txn_op_t));
    if (!(*txn)->ops){
        free(*txn);
        *txn = NULL;

        return -1;
    }

    (*txn)->state = ACTIVE;
    (*txn)->wal = wal;
    (*txn)->memtable = memtable;

    return 0;
}

static int resize_txn_capacity(txn_t *txn){
    int new_capacity = txn->ops_capacity * 2;

    txn_op_t *new_ops = realloc(txn->ops, new_capacity * sizeof(txn_op_t));
    if (!new_ops){
        return -1;
    }

    txn->ops_capacity = new_capacity;
    txn->ops = new_ops;

    return 0;
}

int txn_put(txn_t *txn, uint8_t *key, uint8_t *value, size_t key_size, size_t value_size){
    if (!txn || !key || !value || !key_size || !value_size){
        return -1;
    }

    if (txn->state != ACTIVE){
        return -1;
    }

    if (txn->num_ops >= txn->ops_capacity){
        if(resize_txn_capacity(txn) != 0) return -1;
    }

    txn_op_t *txn_op = &txn->ops[txn->num_ops];
    memset(txn_op, 0, sizeof(txn_op_t));

    txn_op->op_type = OP_TYPE_PUT;

    uint8_t *op_buffer = malloc(sizeof(uint8_t) * (key_size + value_size));
    if (!op_buffer) return -1;

    memcpy(op_buffer, key, key_size);
    memcpy(op_buffer + key_size, value, value_size);
    txn_op->kv_buf = op_buffer;

    txn_op->value_size = value_size;
    txn_op->key_size = key_size;

    txn->num_ops++;

    return 0;
}

int txn_get(txn_t *txn, uint8_t *key, uint32_t key_size, uint8_t **value, uint32_t *value_size){
    if(!txn || !key || key_size == 0 || !value || !value_size){
        return -1;
    }

    if(atomic_load(&txn->state) == ABORTED){
        return -1;
    }

    /* Traverse from newest -> oldest ops to find the most recently updated key
     * within this transaction(read your own writes)
     */
    for(int op = txn->num_ops - 1; op >= 0; op--){
        txn_op_t *txn_op = &txn->ops[op];
        if (!txn_op){
            continue;
        }

        if (memcmp(txn_op->kv_buf, key, key_size) == 0){
            *value_size = txn_op->value_size;
            *value = malloc(*value_size);
            if (!*value) return -1;

            memcpy(*value, txn_op->kv_buf + txn_op->key_size, *value_size);
            return 0;
        }
    }

    return memtable_get(txn->memtable, key, key_size, value, value_size);
}

int txn_commit(txn_t *txn){
    if (!txn){
        return -1;
    }

    txn_state_t expected = ACTIVE;
    if (!atomic_compare_exchange_strong(&txn->state, &expected, COMMITTING)){
        return -1;
    }

    uint32_t buf_size = 0;
    for (int op_index = 0; op_index < txn->num_ops; op_index++){
        txn_op_t *op = &txn->ops[op_index];
        // Actual length of key and value + encoded key_size and value_size
        buf_size += (op->key_size + op->value_size + sizeof(uint32_t) * 2);
    }

    uint8_t *commit_buf = malloc(buf_size);
    if (!commit_buf){
        return -1;
    }

    uint8_t *buf = commit_buf;

    for (int op_index = 0; op_index < txn->num_ops; op_index++){
        txn_op_t *op = &txn->ops[op_index];

        encode_uint32_record(buf, (uint32_t)op->key_size);
        buf += sizeof(uint32_t);

        encode_uint32_record(buf, (uint32_t)op->value_size);
        buf += sizeof(uint32_t);

        memcpy(buf, op->kv_buf, op->key_size);
        buf += op->key_size;

        memcpy(buf, op->kv_buf + op->key_size, op->value_size);
        buf += op->value_size;
    }

    if (wal_write(txn->wal, commit_buf, buf_size, txn->current_lsn) == -1){
        free(commit_buf);

        return -1;
    }

    atomic_store(&txn->state, COMMITED);

    for (int i = 0; i < txn->num_ops; i++){
        txn_op_t *op = &txn->ops[i];
        int ret = memtable_insert(txn->memtable, op->kv_buf, op->kv_buf+op->key_size,
                                    op->key_size, op->value_size);
        if (ret < 0){
            return -1;
        }
    }

    free(commit_buf);

    return 0;
}

int txn_abort(txn_t *txn){
    if(!txn){
        return -1;
    }

    txn_state_t expected = ACTIVE;
    if(!atomic_compare_exchange_strong(&txn->state, &expected, ABORTING)){
        return -1;
    }

    for (int i = 0; i < txn->num_ops; i++){
        free(txn->ops[i].kv_buf);
        txn->ops[i].kv_buf = NULL;
    }

    atomic_store(&txn->state, ABORTED);

    return 0;
}

int txn_free(txn_t **txn){
    if (!txn || !(*txn)){
        return -1;
    }

    txn_state_t state = atomic_load(&(*txn)->state);
    if (state == ABORTING || state == COMMITTING){
        return -1;
    }

    for (int i = 0; i < (*txn)->num_ops; i++){
        free((*txn)->ops[i].kv_buf);
        (*txn)->ops[i].kv_buf = NULL;
    }

    free((*txn));
    (*txn) = NULL;

    return 0;
}
