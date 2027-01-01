/* SPDX-License-Identifier: 0BSD */
/* Compares our check of passwords with the system's crypt(3), on Linux or BSD:
 *   cc -I usr.bin/bryair/net -I usr.bin/bryair/common -o password \
 *       tools/bryair/tests/password.c usr.bin/bryair/common/password.c \
 *       usr.bin/bryair/net/hash.c -lcrypt && ./password */
#include <crypt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "password.h"

/* As OpenSSL writes them */
static const char *const known[][2] = {
	{ "Hello world!", "$5$saltstring$5B8vYYiY.CVt1RlTTf8KbXBH3h"
	    "sxY/GNooZaBBGWEc5" },
	{ "Hello world!", "$6$saltstring$svn8UoSVapNtMuq1ukKS4tPQd8iKwSMHWjl/O817G3"
	    "uBnIFNjnQJuesI68u4OTLiBFdcbYEdFCoEOfaS35inz1" },
};
/* None of these has a password that fits, and none may do harm. */
static const char *const broken[] = { "", "*", "!", "$", "$6", "$6$", "$6$$",
	"$6$salt", "$6$salt$", "$6$salt$short", "$6$rounds=$salt$x",
	"$6$rounds=-5$salt$x", "$6$rounds=99999999999999999999$salt$x",
	"$6$rounds=10$salt$x", "$1$salt$qJH7.N4xYta3aEG/dfqo/0",
	"*LOCKED*$6$a$b", "aaQSqAReePlq6", "$2a$04$x" };

static int wrong;

static void
check(int ok, const char *what, const char *more)
{
	if (!ok) {
		wrong++;
		printf("WRONG %s: %s\n", what, more);
	}
}

int
main(void)
{
	static const char letters[] = "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"
	    "abcdefghijklmnopqrstuvwxyz";
	char word[PASSWORD_MOST + 2], setting[64], hash[256], *p;
	int i, k, n, tried = 0;

	for (i = 0; i < 2; i++) {
		check(password_fits(known[i][0], known[i][1]), "known",
		    known[i][1]);
		check(!password_fits("Hello world", known[i][1]), "too short",
		    known[i][1]);
	}
	for (i = 0; i < (int)(sizeof(broken) / sizeof(*broken)); i++) {
		check(!password_known(broken[i]), "broken", broken[i]);
		check(!password_fits("", broken[i]), "broken", broken[i]);
	}
	srandom(1);
	for (i = 0; i < 700; i++) {
		/* All lengths up to 200, and then some long ones */
		n = i <= 200 ? i : i % 40 == 0 ? (int)(random() % 500) :
		    (int)(random() % 40);
		for (k = 0; k < n; k++)
			word[k] = (char)(random() % 255 + 1);
		word[n] = '\0';
		p = setting + sprintf(setting, "$%c$", i & 1 ? '5' : '6');
		if (i % 3 == 0)
			p += sprintf(p, "rounds=%d$", 1000 + (int)(random() %
			    3000));
		for (k = (int)(random() % 17); k > 0; k--)
			*p++ = letters[random() % 64];
		strcpy(p, "$");
		p = crypt(word, setting);
		if (p == NULL || *p != '$')
			continue;	/* too long for the system's */
		snprintf(hash, sizeof(hash), "%s", p);
		tried++;
		check(password_known(hash) && password_fits(word, hash),
		    "doesn't fit", hash);
		/* One letter of the password, and then of the hash, changed */
		if (n > 0) {
			k = (int)(random() % n);
			word[k] = word[k] == 'x' ? 'y' : 'x';
			if (strcmp(crypt(word, setting), hash) != 0)
				check(!password_fits(word, hash),
				    "another fits", hash);
		}
		p = crypt(word, setting);
		snprintf(hash, sizeof(hash), "%s", p);
		p = strrchr(hash, '$') + 1;
		p += random() % (int)strlen(p);
		*p = *p == '.' ? '/' : '.';
		check(!password_fits(word, hash), "changed hash fits", hash);
	}
	/* Ours, checked by the system's */
	for (i = 0; i < 200; i++) {
		char stored[PASSWORD_STORED];
		static char before[PASSWORD_STORED];

		snprintf(word, sizeof(word), "%.*s%ld", i % 120, known[1][1],
		    random());
		password_make(word, stored);
		p = crypt(word, stored);
		check(p != NULL && strcmp(p, stored) == 0 &&
		    password_fits(word, stored), "made", stored);
		check(strcmp(before, stored) != 0, "the same salt", stored);
		strcpy(before, stored);
	}
	memset(word, 'a', sizeof(word) - 1);
	word[PASSWORD_MOST + 1] = '\0';
	check(!password_fits(word, known[1][1]), "too long", "");
	printf("%d compared, %d wrong\n", tried + i, wrong);
	return wrong != 0;
}
