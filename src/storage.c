#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <fcntl.h>
#include <string.h>
#include <stdio.h>
#include <stdatomic.h>
#include <sys/uio.h>
#include <sys/stat.h>

#include "storage.h"
#include "codec.h"

static ssize_t get_file_size(int fd){
    struct stat st;

    fstat(fd, &st);

    return st.st_size;
}

int wal_open(write_ahead_log_t **wal, char *wal_path){
    if (!wal || !wal_path){
        return -1;
    }

    write_ahead_log_t *new_wal = calloc(1, sizeof(**wal));
    if (new_wal == NULL){
        return -1;
    }

    strncpy(new_wal->wal_path, wal_path, FILE_PATH_MAX);
    new_wal->wal_path[FILE_PATH_MAX - 1] = '\0';

    int fd = open(new_wal->wal_path, O_CREAT | O_RDWR, WAL_FILE_MODE);
    if (fd == -1){
       free(new_wal);
       *wal = NULL;
      return -1;
    }

    new_wal->fd = fd;

    ssize_t file_size = get_file_size(fd);
    atomic_store(&new_wal->file_size, file_size);

    *wal = new_wal;

    return 0;
}

int wal_write(write_ahead_log_t *wal, void *buf, uint32_t buf_size, uint64_t lsn){
    if(!wal || !buf || !buf_size){
        return -1;
    }

    uint32_t checksum = compute_checksum(buf, buf_size);

    unsigned char header[WAL_RECORD_HEADER_SIZE];
    encode_uint32_record(header, buf_size);
    encode_uint32_record(header + WAL_RECORD_SIZE_FIELD_SIZE, checksum);
    encode_uint64_record(header + WAL_RECORD_CHECKSUM_SIZE, lsn);

    unsigned char footer[WAL_RECORD_FOOTER_SIZE];
    encode_uint32_record(footer, buf_size);
    encode_uint32_record(footer + WAL_RECORD_SIZE_FIELD_SIZE, WAL_RECORD_MAGIC);

    struct iovec iov[3];
    iov[0].iov_base = header;
    iov[0].iov_len = 16;
    iov[1].iov_base = buf;
    iov[1].iov_len = buf_size;
    iov[2].iov_base = footer;
    iov[2].iov_len = 8;

    uint32_t total_size = buf_size + WAL_RECORD_HEADER_SIZE + WAL_RECORD_FOOTER_SIZE;

    ssize_t written = pwritev(wal->fd, iov, 3, wal->file_size);
    if ((uint32_t)written != total_size){
        return -1;
    }

    wal->file_size += total_size;

    return 0;
}

int wal_close(write_ahead_log_t *wal){
    if (!wal){
        return -1;
    }

    int close_res = 0;
    if (wal->fd != 0){
        if(close(wal->fd) != 0){
            close_res =  -1;
        }
    }

    free(wal);

    return close_res;
}
