#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../src/storage.h"

void test_wal_open_success(){
    write_ahead_log_t *wal = NULL;
    char *wal_path = "test.wal";

    assert(wal_open(&wal, wal_path) == 0);
    assert(wal != NULL);
    assert(wal->fd != 0);
    assert(strcmp(wal->wal_path, "test.wal") == 0);

    assert(wal_close(wal) == 0);
    unlink(wal_path);
}

void test_wal_open_file_path_too_long(){
    char long_wal_path[5000];
    memset(long_wal_path, 'a', 4999);
    long_wal_path[4999] = '\0';

    write_ahead_log_t *wal = NULL;

    assert(wal_open(&wal, long_wal_path) == -1);
}

void test_wal_close_success(){
    write_ahead_log_t *wal = NULL;
    char *wal_path = "test.wal";

    assert(wal_open(&wal, wal_path) == 0);

    assert(wal_close(wal) == 0);
    unlink(wal_path);
}

int main(void){
    printf("Running storage tests...\n");
    test_wal_open_success();
    test_wal_close_success();
    test_wal_open_file_path_too_long();
}
