/* SPDX-License-Identifier: 0BSD */
#include "table.h"

#include <err.h>
#include <stdlib.h>

#define TABLE "/etc/gettytab"

static char *records[2];	/* the entry, and the default */

static char *
find(const char *name)
{
	static char path[] = TABLE;
	char *files[] = { path, NULL }, *record = NULL;
	int got = cgetent(&record, files, name);

	/* 1 is a record that mentions one that isn't there. */
	return got == 0 || got == 1 ? record : NULL;
}

bool
table_open(const char *type)
{
	for (int i = 0; i < 2; i++) {
		free(records[i]);
		records[i] = NULL;
	}
	if (type)
		records[0] = find(type);
	records[1] = find("default");
	return !type || records[0];
}

/* The one that decides about this, or NULL. "np@" says that it isn't so, whatever the
 * default is. */
static char *
decides(const char *what, char kind)
{
	for (int i = 0; i < 2; i++) {
		if (!records[i])
			continue;
		if (cgetcap(records[i], what, kind))
			return records[i];
		if (cgetcap(records[i], what, '@'))
			return NULL;
	}
	return NULL;
}

bool
table_has(const char *what)
{
	return decides(what, ':');
}

bool
table_number(const char *what, long *n)
{
	char *record = decides(what, '#');

	return record && !cgetnum(record, what, n);
}

const char *
table_text(const char *what)
{
	char *record = decides(what, '='), *text;

	if (!record)
		return NULL;
	/* They're few, and as long as this process is. */
	if (cgetstr(record, what, &text) < 0)
		err(1, TABLE);
	return text;
}
