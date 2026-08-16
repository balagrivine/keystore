# Keystore

Keystore is a simple transactional engine that exercises atomicity in database operations.

Current implementation covers:

`txn_begin` to begin a transaction,

`txn_put` to append operations to an active transaction,

`txn_commit` serializes the transaction operations and writes them to a write-ahead-log,

`txn_abort` to roll back an active transaction,

`txn_free` to free all resources(memory) refereced by the transaction

A transaction's entire lifetime **should** be local to only one thread at a time(that is the thread that called `txn_begin`). Opening transactions in one thread and performing transaction operations in different threads introduce subtle concurrency problems, and we currently don't have any synchronization primitives to avoid race conditions.

The engine uses an in-memory hashmap in place of an actual memtable. This is done to keep the implementation simple and constrain the scope to transactions only.
