#ifndef __STORAGE_H__
#define __STORAGE_H__

#include <stdint.h>
#include <unistd.h>

/* Check if already defined because we might need to override in tests
 * to capture edge cases
 */
#ifndef FILE_PATH_MAX
#define FILE_PATH_MAX 4096
#endif

#define WAL_FILE_MODE 0644
#define WAL_RECORD_HEADER_SIZE 16 /* 4-byte payload length + 4-byte checksum + 8-byte lsn */
#define WAL_RECORD_FOOTER_SIZE 8
#define WAL_RECORD_SIZE_FIELD_SIZE 4
#define WAL_RECORD_CHECKSUM_SIZE 4
#define WAL_RECORD_MAGIC 0x42445442
#define WAL_RECORD_MAGIC_SIZE 3
#define WAL_RECORD_IOVECS 3 /* Scatter gather I/O; header, data block, and footer */

/*
 * write_ahead_log_t
 * the WAL structure for managing WAL IO operations
 * @param fd the file desctiptor representing the current open WAL file
 * @param wal_path the file path to the current open WAL file
 * @param file_size current size tracker of the log file to trigger rotations
 */
typedef struct write_ahead_log{
    int fd;
    char wal_path[FILE_PATH_MAX];
    _Atomic uint64_t file_size;
} write_ahead_log_t;

/*
 * wal_close
 * closes the WAL, releasing any resources it had held
 * @param wal the caller passed wal pointer
 * @return 0 on success, -1 of failure
 */
int wal_close(write_ahead_log_t *wal);

/*
 * wal_open
 * initializes a write ahead log structure for logging operations
 * @param wal the caller passed wal pointer
 * @wal_path the path to the first wal file created when intitializing the wal structure
 * @return 0 on success, -1 of failure
 */
int wal_open(write_ahead_log_t **wal, char *wal_path);

/*
 * wal_write
 * writes upto buf_size length from buf to the WAL file
 * @param wal the write ahead log
 * @buf the buffer from which to write from
 * @buf_size the number of bytes that will be written from buf to stable storage
 * @param lsn a monotonically increasing log sequence number for each log record
 * @return 0 on success, -1 on failure
 */
int wal_write(write_ahead_log_t *wal, void *buf, uint32_t buf_size, uint64_t lsn);

/*
 * wal_read
 * read upto buf_size bytes from the a block offset into buf
 * @param wal the write ahead log
 * @param buf the buffer to read data into
 * @param buf_size the amount of data to be read in bytes
 * @param offset the block offset to read from in the WAL file
 */
int wal_read(write_ahead_log_t *wal, void *buf, uint32_t buf_size, uint64_t offset);

#endif /* __STORAGE_H__ */
