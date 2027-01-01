/* SPDX-License-Identifier: 0BSD */
/* Numbers with thousands of bits. They're arrays of 64-bit parts, the lowest
 * first, and n is always how many parts there are. What is done with secrets
 * takes the same time whatever they are, unless it says otherwise. */
#ifndef BIG_H
#define BIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { BIG_MOST = 256 };		/* parts, so 16384 bits */

/* Bytes are with the highest first, as everything sends them. Reading is false
 * if it doesn't fit, and so is writing. */
bool big_read(uint64_t *to, int n, const uint8_t *p, size_t size);
bool big_write(const uint64_t *a, int n, uint8_t *p, size_t size);

uint64_t big_add(uint64_t *r, const uint64_t *a, const uint64_t *b, int n);
uint64_t big_sub(uint64_t *r, const uint64_t *a, const uint64_t *b, int n);
/* r has 2 * n parts, and can't be a or b. */
void big_mul(uint64_t *r, const uint64_t *a, const uint64_t *b, int n);
/* r = a if yes, else b */
void big_pick(uint64_t *r, bool yes, const uint64_t *a, const uint64_t *b, int n);
bool big_is_zero(const uint64_t *a, int n);
bool big_less(const uint64_t *a, const uint64_t *b, int n);	/* a < b */
bool big_same(const uint64_t *a, const uint64_t *b, int n);
/* These two don't hide a. */
int big_bits(const uint64_t *a, int n);
uint64_t big_small_rest(const uint64_t *a, int n, uint64_t by);

/* a mod m. It doesn't hide the sizes. r has m_n parts. */
void big_rest(uint64_t *r, const uint64_t *a, int a_n, const uint64_t *m, int m_n);
/* *a /= by, and the rest. by is less than 2^32. */
uint32_t big_small_divide(uint64_t *a, int n, uint32_t by);

/* Calculating modulo an odd number, by Montgomery's method: numbers are in there
 * times 2^(64 * n). */
struct modulus {
	int n;
	uint64_t k;			/* -1/m mod 2^64 */
	uint64_t m[BIG_MOST], one[BIG_MOST], rr[BIG_MOST];
};

bool mod_start(struct modulus *m, const uint64_t *number, int n);
void mod_in(const struct modulus *m, uint64_t *r, const uint64_t *a);
void mod_out(const struct modulus *m, uint64_t *r, const uint64_t *a);
void mod_mul(const struct modulus *m, uint64_t *r, const uint64_t *a,
    const uint64_t *b);
void mod_add(const struct modulus *m, uint64_t *r, const uint64_t *a,
    const uint64_t *b);
void mod_sub(const struct modulus *m, uint64_t *r, const uint64_t *a,
    const uint64_t *b);
/* r = a^e, inside as above. Only how many parts e has can be noticed. */
void mod_power(const struct modulus *m, uint64_t *r, const uint64_t *a,
    const uint64_t *e, int e_n);
/* The same for plain numbers as bytes, all of the size of m: for Diffie-Hellman */
bool mod_power_bytes(const uint8_t *m, size_t size, const uint8_t *a, size_t a_n,
    const uint8_t *e, size_t e_n, uint8_t *out);

/* Is that a prime? Wrong once in 2^80 times at most, for a number by chance. */
bool big_is_prime(const uint64_t *a, int n);
/* A random prime with this many bits, a multiple of 64. The highest two are set,
 * so that two of them multiplied have twice as many. */
void big_prime(uint64_t *p, int bits);

#endif
