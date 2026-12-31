/*
 * What a repository of Fossil takes beside SQLite: contents are packed as zlib does it, and they have their names from SHA3-256. A list
 * that names others ends with an MD5 of itself.
 */
#ifndef ADA_PACK_H
#define ADA_PACK_H

#include <stdbool.h>
#include <stddef.h>

/* zlib's format (RFC 1950), with one block of the fixed codes of deflate (RFC 1951): four fifths of a document in JSON go away, and zlib's
 * own would take a tenth more. Returns `packed` bytes, which are the caller's to free. */
unsigned char *pack_zlib(const void *data, size_t size, size_t *packed);

/* Any zlib format. True if it is whole, and gives exactly so many bytes. It can be from anywhere: nothing outside of either is touched. */
bool unpack_zlib(const void *packed, size_t n, void *data, size_t size);

/* In small letters, with a 0 at the end: FIPS 202, and RFC 1321 */
void hash_sha3(const void *data, size_t size, char hex[65]);
void hash_md5(const void *data, size_t size, char hex[33]);

#endif
