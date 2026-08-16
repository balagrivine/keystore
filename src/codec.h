#include <stdint.h>

#include "../external/xxhash.h"

#define BITMASK 0xFF

/*
 * encode_uint32_record
 * encodes a 32-but value into buf in Little Endian order
 * We use the hexadecimal value 0xFF as a bitmask to isolate
 * a single byte (8 bits) from a larger integer.
 * @param buf the byte array to pack the value fields into
 * @param value the value to be encoded
 */
static void encode_uint32_record(uint8_t *buf, uint32_t value){
    buf[0] = (uint8_t)(value & BITMASK);
    buf[1] = (uint8_t)((value >> 8) & BITMASK);
    buf[2] = (uint8_t)((value >> 16) & BITMASK);
    buf[3] = (uint8_t)((value >> 24) & BITMASK);
}

static inline void encode_uint64_record(uint8_t *buf, uint64_t value){
    buf[0] = (uint8_t)(value & BITMASK);
    buf[1] = (uint8_t)((value >> 8) & BITMASK);
    buf[2] = (uint8_t)((value >> 16) & BITMASK);
    buf[3] = (uint8_t)((value >> 24) & BITMASK);
    buf[4] = (uint8_t)((value >> 32) & BITMASK);
    buf[5] = (uint8_t)((value >> 40) & BITMASK);
    buf[6] = (uint8_t)((value >> 48) & BITMASK);
    buf[7] = (uint8_t)((value >> 56) & BITMASK);
}

static inline uint32_t compute_checksum(const void *data, const uint32_t size){
    return XXH32(data, size, 0);
}
