/* SPDX-License-Identifier: 0BSD */
/* For net.py: "net get URL [FROM]" says what's there. "net sign" reads lines of
 * "V KEY TEXT SIGNATURE" or "S SECRET TEXT -" in hex, and says 1 or 0 if the
 * signature fits, or the key that belongs to it and the signature. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "http.h"
#include "sign.h"

enum { MOST = 20000 };

static size_t
hex(const char *s, uint8_t *to)
{
	unsigned v;
	size_t n = 0;

	for (; *s != '-' && sscanf(s, "%2x", &v) == 1; s += 2)
		to[n++] = (uint8_t)v;
	return n;
}

static void
say(const uint8_t *p, size_t n)
{
	while (n-- > 0)
		printf("%02x", *p++);
}

static int
signs(void)
{
	static char kind[2], word[3][2 * MOST + 1];
	static uint8_t key[MOST], text[MOST], sign[MOST];
	size_t nkey, n, nsign;

	while (scanf("%1s %40000s %40000s %40000s", kind, word[0], word[1],
	    word[2]) == 4) {
		nkey = hex(word[0], key);
		n = hex(word[1], text);
		nsign = hex(word[2], sign);
		if (kind[0] == 'V')
			printf("%d\n", nkey == KEY_SIZE && nsign == SIGN_SIZE &&
			    sign_fits(key, text, n, sign));
		else {
			sign_public(key, sign);
			say(sign, KEY_SIZE);
			putchar(' ');
			sign_make(key, text, n, sign);
			say(sign, SIGN_SIZE);
			putchar('\n');
		}
	}
	return 0;
}

int
main(int argc, char **argv)
{
	static char part[7001];
	const char *why = "";
	struct http *h;
	int status;
	ssize_t n;

	if (argc < 3)
		return signs();
	h = http_get(argv[2], argc > 3 ? strtoull(argv[3], NULL, 10) : 0,
	    &status, &why);
	if (h == NULL) {
		printf("%d %s", status, why);
		return 1;
	}
	while ((n = http_read(h, part, sizeof(part))) > 0)
		fwrite(part, 1, (size_t)n, stdout);
	http_close(h);
	return n < 0 ? 2 : 0;
}
