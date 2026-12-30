/*
 * SHA-256, as FIPS 180-4 has it: https://csrc.nist.gov/pubs/fips/180-4/upd1/final
 */
#ifndef HUB_SHA256_H
#define HUB_SHA256_H

#include <stddef.h>

/* The digest of the data, in 64 hexadecimal digits and a 0 */
void sha256(const void *data, size_t size, char hex[65]);

#endif
