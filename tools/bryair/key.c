/* SPDX-License-Identifier: 0BSD */
/*
 * The key that updates are signed with. release.sh builds and runs this:
 *
 *   key new FILE		make one, which only its owner can read
 *   key public FILE		say the part that everyone may know
 *   key sign FILE <TEXT	sign that
 */
#include <sys/stat.h>

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "base.h"
#include "crypto.h"
#include "sign.h"

static int
fail(const char *what, const char *why)
{
	fprintf(stderr, "key: %s %s\n", what, why);
	return 1;
}

static int
new(const char *path)
{
	uint8_t key[KEY_SIZE];
	char pem[PEM_MOST];
	int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
	size_t n;
	bool good;

	if (fd < 0)
		return fail(path, "can't be made");
	random_bytes(key, sizeof(key));
	key_write(pem, true, key);
	n = strlen(pem);
	good = write(fd, pem, n) == (ssize_t)n && fsync(fd) == 0;
	wipe(key, sizeof(key));
	wipe(pem, sizeof(pem));
	if (close(fd) == 0 && good)
		return 0;
	unlink(path);
	return fail(path, "can't be written");
}

int
main(int argc, char **argv)
{
	uint8_t key[KEY_SIZE], public[KEY_SIZE], sign[SIGN_SIZE];
	char pem[4096], part[65536];
	struct buf text = { 0 };
	FILE *f;
	size_t n;
	bool good;

	if (argc != 3)
		return fail("usage:", "key new|public|sign FILE");
	if (strcmp(argv[1], "new") == 0)
		return new(argv[2]);
	f = fopen(argv[2], "r");
	if (f == NULL)
		return fail(argv[2], "can't be read");
	n = fread(pem, 1, sizeof(pem) - 1, f);
	pem[n] = '\0';
	fclose(f);
	good = key_read(pem, true, key);
	wipe(pem, sizeof(pem));
	if (!good)
		return fail(argv[2], "isn't such a key");
	sign_public(key, public);
	if (strcmp(argv[1], "public") == 0) {
		key_write(pem, false, public);
		fputs(pem, stdout);
	} else if (strcmp(argv[1], "sign") == 0) {
		while ((n = fread(part, 1, sizeof(part), stdin)) > 0)
			buf_add(&text, part, n);
		if (ferror(stdin) || text.n == 0)
			return fail("the text", "can't be read");
		sign_make(key, text.p, text.n, sign);
		/* If something went wrong with it, nobody gets to see it. */
		if (!sign_fits(public, text.p, text.n, sign))
			return fail("the signature", "doesn't fit");
		fwrite(sign, 1, sizeof(sign), stdout);
		buf_free(&text);
	} else
		return fail("usage:", "key new|public|sign FILE");
	wipe(key, sizeof(key));
	return fflush(stdout) == 0 ? 0 : fail("the output", "can't be written");
}
