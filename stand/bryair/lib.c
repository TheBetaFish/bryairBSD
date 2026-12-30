/* SPDX-License-Identifier: 0BSD */
#include "boot.h"

void *
memmove(void *to, const void *from, size_t n)
{
	uint8_t *t = to;
	const uint8_t *f = from;

	if (t < f || t >= f + n)
		return memcpy(to, from, n);
	while (n-- > 0)
		t[n] = f[n];
	return to;
}

/* The instructions of the processor for these are quick for big blocks. */
void *
memcpy(void *to, const void *from, size_t n)
{
	void *t = to;

	__asm__ volatile("cld; rep movsb" : "+D"(t), "+S"(from), "+c"(n) : :
	    "memory");
	return to;
}

void *
memset(void *to, int byte, size_t n)
{
	void *t = to;

	__asm__ volatile("cld; rep stosb" : "+D"(t), "+c"(n) : "a"(byte) :
	    "memory");
	return to;
}

int
memcmp(const void *a, const void *b, size_t n)
{
	const uint8_t *p = a, *q = b;

	for (; n > 0; n--, p++, q++)
		if (*p != *q)
			return *p - *q;
	return 0;
}

size_t
strlen(const char *s)
{
	size_t n = 0;

	while (s[n] != '\0')
		n++;
	return n;
}

int
strcmp(const char *a, const char *b)
{
	while (*a != '\0' && *a == *b)
		a++, b++;
	return (unsigned char)*a - (unsigned char)*b;
}

bool
begins(const char *s, const char *with)
{
	while (*with != '\0')
		if (*s++ != *with++)
			return false;
	return true;
}

bool
ends(const char *s, const char *with)
{
	size_t n = strlen(s), m = strlen(with);

	return n >= m && strcmp(s + n - m, with) == 0;
}

void
copy_text(char *to, size_t room, const char *from)
{
	to[0] = '\0';
	add_text(to, room, from);
}

void
add_text(char *to, size_t room, const char *more)
{
	size_t n = strlen(to);

	while (*more != '\0' && n + 1 < room)
		to[n++] = *more++;
	to[n] = '\0';
}

/* Dividing 64 bits needs a library on 32-bit processors, so base is 10 only for
 * numbers that fit in 32, and any other is 16. */
void
add_number(char *to, size_t room, uint64_t n, int base)
{
	char s[24];
	int i = sizeof(s) - 1;

	s[i] = '\0';
	do {
		uint32_t digit = base == 10 ? (uint32_t)n % 10 : n & 15;

		s[--i] = "0123456789abcdef"[digit];
		n = base == 10 ? (uint32_t)n / 10 : n >> 4;
	} while (n != 0);
	add_text(to, room, s + i);
}

int
number(const char *s)
{
	int n = 0;

	while (*s >= '0' && *s <= '9' && n < 100000000)
		n = n * 10 + *s++ - '0';
	return n;
}
