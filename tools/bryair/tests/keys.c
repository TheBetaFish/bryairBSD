/* SPDX-License-Identifier: 0BSD */
/* For keys.py: reads lines with a word and arguments in hex, "-" for none, and
 * answers each with a line. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "crypto.h"
#include "nist.h"
#include "rsa.h"

enum { MOST = 8, SIZE = 5000 };

static uint8_t in[MOST][SIZE], out[2][SIZE];
static size_t n[MOST];

static void
say(const uint8_t *p, size_t many, const char *end)
{
	while (many--)
		printf("%02x", *p++);
	printf("%s", end);
}

static void
read_rsa(struct rsa *k, int from, int many)
{
	struct rsa_number *all[] = { &k->n, &k->e, &k->d, &k->p, &k->q };

	memset(k, 0, sizeof(*k));
	for (int i = 0; i < many; i++)
		rsa_set(all[i], in[from + i], n[from + i]);
}

int
main(void)
{
	static char line[40000];

	while (fgets(line, sizeof(line), stdin)) {
		char *save, *word = strtok_r(line, " \n", &save), *s;
		const struct nist *c;
		struct rsa k;
		unsigned v;
		int a, b;

		a = atoi(strtok_r(NULL, " \n", &save));
		b = atoi(strtok_r(NULL, " \n", &save));
		for (int i = 0; i < MOST && (s = strtok_r(NULL, " \n", &save)); i++)
			for (n[i] = 0; *s != '-' && sscanf(s, "%2x", &v) == 1; s += 2)
				in[i][n[i]++] = (uint8_t)v;
		c = nist_get(a);
		if (!strcmp(word, "power")) {		/* m a e */
			if (mod_power_bytes(in[0], n[0], in[1], n[1], in[2], n[2], out[0]))
				say(out[0], n[0], "\n");
			else
				puts("no");
		} else if (!strcmp(word, "prime")) {
			static uint64_t t[BIG_MOST];

			big_read(t, BIG_MOST, in[0], n[0]);
			printf("%d\n", big_is_prime(t, (int)(n[0] + 7) / 8));
		} else if (!strcmp(word, "public")) {
			if (nist_public(c, in[0], out[0], out[1])) {
				say(out[0], (size_t)c->size, " ");
				say(out[1], (size_t)c->size, "\n");
			} else
				puts("no");
		} else if (!strcmp(word, "shared")) {	/* secret x y */
			if (nist_shared(c, in[0], in[1], in[2], out[0]))
				say(out[0], (size_t)c->size, "\n");
			else
				puts("no");
		} else if (!strcmp(word, "sign")) {	/* secret digest; b: hash */
			if (nist_sign(c, in[0], b, in[1], out[0], out[1])) {
				say(out[0], (size_t)c->size, " ");
				say(out[1], (size_t)c->size, "\n");
			} else
				puts("no");
		} else if (!strcmp(word, "fits")) {	/* x y digest r s */
			printf("%d\n", nist_fits(c, in[0], in[1], in[2], n[2], in[3], in[4]));
		} else if (!strcmp(word, "secret")) {
			nist_new_secret(c, out[0]);
			say(out[0], (size_t)c->size, "\n");
		} else if (!strcmp(word, "rsamake")) {
			memset(&k, 0, sizeof(k));
			if (rsa_make(&k, a)) {
				say(k.n.p, k.n.n, " ");
				say(k.e.p, k.e.n, " ");
				say(k.d.p, k.d.n, " ");
				say(k.p.p, k.p.n, " ");
				say(k.q.p, k.q.n, " ");
				say(k.part.p, k.part.n, "\n");
			} else
				puts("no");
			rsa_clear(&k);
		} else if (!strcmp(word, "rsasign")) {	/* n e d p q digest */
			read_rsa(&k, 0, 5);
			if (rsa_complete(&k) && rsa_sign(&k, b, in[5], out[0]))
				say(out[0], k.n.n, "\n");
			else
				puts("no");
			rsa_clear(&k);
		} else if (!strcmp(word, "rsafits")) {	/* n e digest sig */
			read_rsa(&k, 0, 2);
			printf("%d\n", rsa_fits(&k, b, in[2], in[3], n[3]));
			rsa_clear(&k);
		} else if (!strcmp(word, "hash")) {
			hash_of(a, in[0], n[0], out[0]);
			say(out[0], (size_t)a, "\n");
		} else if (!strcmp(word, "hmac")) {	/* key text */
			struct hmac h;

			hmac_start(&h, a, in[0], n[0]);
			hmac_add(&h, in[1], n[1]);
			hmac_end(&h, out[0]);
			say(out[0], (size_t)a, "\n");
		} else if (!strcmp(word, "word")) {	/* word salt; b: rounds */
			key_from_text(a, in[0], n[0], in[1], n[1], (uint32_t)b, out[0],
			    77);
			say(out[0], 77, "\n");
		} else if (!strcmp(word, "aes")) {	/* key at text; in two parts */
			struct aes aes;
			size_t half = n[2] / 32 * 16;

			aes_start(&aes, in[0], n[0]);
			if (a == 0) {
				aes_seal(&aes, in[2], n[2] / 16, out[0]);
			} else if (a == 1) {
				aes_open(&aes, in[2], n[2] / 16, out[0]);
			} else {
				void (*cbc)(const struct aes *, uint8_t *, const uint8_t *,
				    size_t, uint8_t *) = a == 2 ? aes_cbc_seal :
				    a == 3 ? aes_cbc_open : aes_count;
				size_t unit = a == 4 ? 1 : 16;

				memcpy(out[0], in[2], n[2]);
				cbc(&aes, in[1], out[0], half / unit, out[0]);
				cbc(&aes, in[1], out[0] + half, (n[2] - half) / unit,
				    out[0] + half);
			}
			say(out[0], n[2], "\n");
		}
		fflush(stdout);
	}
	return 0;
}
