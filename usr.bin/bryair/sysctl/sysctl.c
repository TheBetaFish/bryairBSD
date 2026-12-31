/* SPDX-License-Identifier: 0BSD */
/*
 * sysctl: read and change kernel settings.
 *
 * The kernel describes its own settings through the CTL_SYSCTL branch: it turns
 * names into numbers and back, walks the tree, and gives each one's type, format
 * and description. See <sys/sysctl.h>.
 */
#include <sys/param.h>
#include <sys/jail.h>
#include <sys/resource.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <sys/vmmeter.h>

#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <inttypes.h>
#include <jail.h>
#include <limits.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sysexits.h>
#include <time.h>
#include <unistd.h>

struct oid {
	int id[CTL_MAXNAME];
	size_t n;
	char name[1024];
	u_int kind;
	char format[1024];
};

static struct {
	int all, raw, describe, equals, format, human, ignore, length;
	int names_only, no_names, opaque, hex, quiet, type;
	u_int need, refuse;	/* CTLFLAG_ values. */
	size_t buffer;
} opt;

static int failed;		/* How many; it's also what is returned. */

static const struct {
	const char *name;	/* What -t says. */
	int size, is_signed;
} types[CTLTYPE + 1] = {
	[CTLTYPE_NODE] = { "node", 0, 0 },
	[CTLTYPE_INT] = { "integer", sizeof(int), 1 },
	[CTLTYPE_STRING] = { "string", 0, 0 },
	[CTLTYPE_S64] = { "int64_t", 8, 1 },
	[CTLTYPE_OPAQUE] = { "opaque", 0, 0 },
	[CTLTYPE_UINT] = { "unsigned integer", sizeof(int), 0 },
	[CTLTYPE_LONG] = { "long integer", sizeof(long), 1 },
	[CTLTYPE_ULONG] = { "unsigned long", sizeof(long), 0 },
	[CTLTYPE_U64] = { "uint64_t", 8, 0 },
	[CTLTYPE_U8] = { "uint8_t", 1, 0 },
	[CTLTYPE_U16] = { "uint16_t", 2, 0 },
	[CTLTYPE_S8] = { "int8_t", 1, 1 },
	[CTLTYPE_S16] = { "int16_t", 2, 1 },
	[CTLTYPE_S32] = { "int32_t", 4, 1 },
	[CTLTYPE_U32] = { "uint32_t", 4, 0 },
};

/* Asks the kernel question about o. Returns the answer's size, or -1. */
static ssize_t
ask(int question, const struct oid *o, void *answer, size_t size)
{
	int mib[CTL_MAXNAME + 2] = { CTL_SYSCTL, question };

	if (o->n)
		memcpy(mib + 2, o->id, o->n * sizeof(int));
	return sysctl(mib, (u_int)o->n + 2, answer, &size, NULL, 0) ? -1 :
	    (ssize_t)size;
}

/* Fills in the rest of o from its numbers. */
static int
look_up(struct oid *o)
{
	struct {
		u_int kind;
		char format[sizeof(o->format)];
	} info;
	ssize_t n = ask(CTL_SYSCTL_NAME, o, o->name, sizeof(o->name) - 1);

	if (n < 0)
		return 0;
	o->name[n] = '\0';
	memset(&info, 0, sizeof(info));
	if (ask(CTL_SYSCTL_OIDFMT, o, &info, sizeof(info) - 1) < 0)
		return 0;
	o->kind = info.kind;
	memcpy(o->format, info.format, sizeof(o->format));
	return 1;
}

static int
find(const char *name, struct oid *o)
{
	int mib[] = { CTL_SYSCTL, CTL_SYSCTL_NAME2OID };
	size_t len = sizeof(o->id), n = strlen(name);

	/* "kern." is the same as "kern". */
	if (n && name[n - 1] == '.')
		n--;
	if (!n || sysctl(mib, 2, o->id, &len, name, n))
		return 0;
	o->n = len / sizeof(int);
	return look_up(o);
}

/*
 * Moves o to the setting after it. Some are marked to be left out of lists of
 * everything, and hidden asks for those as well.
 */
static int
next(struct oid *o, int hidden)
{
	int id[CTL_MAXNAME];
	ssize_t len = ask(hidden ? CTL_SYSCTL_NEXTNOSKIP : CTL_SYSCTL_NEXT, o,
	    id, sizeof(id));

	if (len <= 0)
		return 0;
	memcpy(o->id, id, (size_t)len);
	o->n = (size_t)len / sizeof(int);
	return 1;
}

/* Reads the value of o. Free the result. */
static char *
read_value(const struct oid *o, size_t *len)
{
	size_t size = opt.buffer;
	char *buf = NULL, *bigger;

	if (!size && sysctl(o->id, (u_int)o->n, NULL, &size, NULL, 0))
		return NULL;
	for (int tries = 0; tries < 20; tries++) {
		if (!opt.buffer)
			size += size / 4 + 16;	/* It can grow meanwhile. */
		if (!(bigger = realloc(buf, size + 1)))
			err(1, NULL);
		buf = bigger;
		*len = size;
		if (!sysctl(o->id, (u_int)o->n, buf, len, NULL, 0)) {
			buf[*len] = '\0';
			return buf;
		}
		if (errno != ENOMEM || opt.buffer)
			break;
	}
	free(buf);
	return NULL;
}

/* Printing values. */

static void
print_number(const char *p, int size, int is_signed, char how)
{
	uint64_t u = 0;
	int64_t s = 0;

	switch (size) {
	case 1: u = *(const uint8_t *)p; s = (int8_t)u; break;
	case 2: { uint16_t v; memcpy(&v, p, 2); u = v; s = (int16_t)v; break; }
	case 4: { uint32_t v; memcpy(&v, p, 4); u = v; s = (int32_t)v; break; }
	case 8: memcpy(&u, p, 8); s = (int64_t)u; break;
	}
	if (how == 'x')
		printf("%#0*" PRIx64, size * 2 + 2, u);
	else if (opt.human)
		is_signed ? printf("%'" PRId64, s) : printf("%'" PRIu64, u);
	else
		is_signed ? printf("%" PRId64, s) : printf("%" PRIu64, u);
}

/* "IK" is tenths of a kelvin, "IKn" is a kelvin divided by 10 to the n. */
static void
print_temperature(const char *p, const char *format)
{
	int v, power = 1;
	double scale = 1;

	memcpy(&v, p, sizeof(v));
	if (isdigit((unsigned char)format[2]))
		power = format[2] - '0';
	for (int i = 0; i < power; i++)
		scale *= 10;
	if (v < 0)
		printf("%d", v);
	else
		printf("%.*fC", power, v / scale - 273.15);
}

static int
print_clockinfo(const char *p, size_t len)
{
	struct clockinfo c;

	if (len != sizeof(c))
		return 0;
	memcpy(&c, p, len);
	printf("{ hz = %d, tick = %d, profhz = %d, stathz = %d }", c.hz, c.tick,
	    c.profhz, c.stathz);
	return 1;
}

static int
print_loadavg(const char *p, size_t len)
{
	struct loadavg l;

	if (len != sizeof(l))
		return 0;
	memcpy(&l, p, len);
	putchar('{');
	for (int i = 0; i < 3; i++)
		printf(" %.2f", (double)l.ldavg[i] / (double)l.fscale);
	printf(" }");
	return 1;
}

static int
print_timeval(const char *p, size_t len)
{
	struct timeval tv;
	char when[64];
	struct tm tm;

	if (len != sizeof(tv))
		return 0;
	memcpy(&tv, p, len);
	printf("{ sec = %jd, usec = %ld }", (intmax_t)tv.tv_sec, tv.tv_usec);
	if (localtime_r(&tv.tv_sec, &tm) &&
	    strftime(when, sizeof(when), "%a %b %e %T %Y", &tm))
		printf(" %s", when);
	return 1;
}

static int
print_vmtotal(const char *p, size_t len)
{
	struct vmtotal t;
	uintmax_t kib = (uintmax_t)getpagesize() / 1024;

	if (len != sizeof(t))
		return 0;
	memcpy(&t, p, len);
	printf("\nSystem wide totals computed every five seconds: (values in "
	    "kilobytes)\n"
	    "===============================================\n"
	    "Processes:\t\t(RUNQ: %d Disk Wait: %d Page Wait: %d Sleep: %d)\n",
	    t.t_rq, t.t_dw, t.t_pw, t.t_sl);
#define MEMORY(what, total, active) \
	printf(what "(Total: %juK Active: %juK)\n", \
	    (uintmax_t)(total) * kib, (uintmax_t)(active) * kib)
	MEMORY("Virtual Memory:\t\t", t.t_vm, t.t_avm);
	MEMORY("Real Memory:\t\t", t.t_rm, t.t_arm);
	MEMORY("Shared Virtual Memory:\t", t.t_vmshr, t.t_avmshr);
	MEMORY("Shared Real Memory:\t", t.t_rmshr, t.t_armshr);
	printf("Free Memory:\t%juK", (uintmax_t)t.t_free * kib);
	return 1;
}

static int
print_pagesizes(const char *p, size_t len)
{
	unsigned long size;

	if (len % sizeof(size))
		return 0;
	putchar('{');
	for (size_t i = 0; i < len; i += sizeof(size)) {
		memcpy(&size, p + i, sizeof(size));
		if (!size)
			break;
		printf("%s%lu", i ? ", " : " ", size);
	}
	printf(" }");
	return 1;
}

static int
print_input_id(const char *p, size_t len)
{
	static const char *const names[] = { "bustype", "vendor", "product",
	    "version" };
	uint16_t v[4];

	if (len != sizeof(v))
		return 0;
	memcpy(v, p, len);
	for (int i = 0; i < 4; i++)
		printf("%s%s = 0x%04x", i ? ", " : "{ ", names[i], v[i]);
	printf(" }");
	return 1;
}

/* The memory map of a PC. */
static int
print_smap(const char *p, size_t len)
{
	struct {
		uint64_t base, length;
		uint32_t type, xattr;
	} e;

	if (len % sizeof(e))
		return 0;
	for (; len; p += sizeof(e), len -= sizeof(e)) {
		memcpy(&e, p, sizeof(e));
		printf("\nSMAP type=%02x, xattr=%02x, base=%016jx, len=%016jx",
		    e.type, e.xattr, (uintmax_t)e.base, (uintmax_t)e.length);
	}
	return 1;
}

static const struct {
	const char *format;
	int (*print)(const char *, size_t);
} structs[] = {
	{ "S,clockinfo", print_clockinfo },
	{ "S,input_id", print_input_id },
	{ "S,loadavg", print_loadavg },
	{ "S,pagesizes", print_pagesizes },
	{ "S,bios_smap_xattr", print_smap },
	{ "S,timeval", print_timeval },
	{ "S,vmtotal", print_vmtotal },
};

static int
known_struct(const struct oid *o)
{
	for (size_t i = 0; i < nitems(structs); i++)
		if (!strcmp(o->format, structs[i].format))
			return (int)i;
	return -1;
}

static void
print_value(const struct oid *o, const char *p, size_t len)
{
	int type = o->kind & CTLTYPE, size = types[type].size;
	int known = known_struct(o);
	size_t show;

	if (type == CTLTYPE_STRING) {
		while (len && !p[len - 1])
			len--;
		fwrite(p, len, 1, stdout);
		return;
	}
	if (size) {
		if (!strncmp(o->format, "IK", 2) && len >= sizeof(int)) {
			print_temperature(p, o->format);
			return;
		}
		for (size_t i = 0; i + (size_t)size <= len; i += (size_t)size) {
			if (i)
				putchar(' ');
			print_number(p + i, size, types[type].is_signed,
			    opt.hex ? 'x' : 'd');
		}
		return;
	}
	if (known >= 0 && structs[known].print(p, len))
		return;
	show = opt.hex ? len : MIN(len, 16);
	printf("Format:%s Length:%zu Dump:0x", o->format, len);
	for (size_t i = 0; i < show; i++)
		printf("%02x", (unsigned char)p[i]);
	if (!opt.hex)
		printf("...");
}

static void
print_name(const struct oid *o)
{
	if (!opt.no_names)
		printf("%s%s", o->name, opt.equals ? "=" : ": ");
}

/* Shows one setting. listed means it came from a branch and not by its name. */
static void
show(const struct oid *o, int listed)
{
	int type = o->kind & CTLTYPE;
	char *value, text[4096];
	size_t len;

	if ((o->kind & opt.need) != opt.need || (o->kind & opt.refuse))
		return;
	if (opt.names_only) {
		puts(o->name);
		return;
	}
	if (opt.describe || opt.type || opt.format) {
		ssize_t n;

		print_name(o);
		if (opt.describe) {
			n = ask(CTL_SYSCTL_OIDDESCR, o, text, sizeof(text) - 1);
			text[MAX(n, 0)] = '\0';
			puts(text);
		} else
			puts(opt.type ? types[type].name : o->format);
		return;
	}
	if ((type == CTLTYPE_OPAQUE || type == CTLTYPE_NODE) &&
	    !opt.opaque && !opt.raw &&
	    known_struct(o) < 0) {
		len = 0;
		(void)sysctl(o->id, (u_int)o->n, NULL, &len, NULL, 0);
		if (!listed && !opt.quiet && len)
			warnx("%s: opaque; use -o or -x to see it", o->name);
		return;
	}
	if (!(value = read_value(o, &len))) {
		/* Things come and go while the whole tree is being listed. */
		if (!opt.quiet && !(listed && (!(o->kind & CTLFLAG_RD) ||
		    errno == ENOENT ||
		    errno == EPERM || errno == ENOTCONN || errno == EINVAL)))
			warn("%s", o->name);
		if (!listed)
			failed++;
		return;
	}
	if (!len && type != CTLTYPE_STRING) {
		free(value);
		return;
	}
	if (opt.raw)
		fwrite(value, len, 1, stdout);
	else {
		print_name(o);
		if (opt.length)
			printf("%zu%s", len, opt.no_names ? " " : ": ");
		print_value(o, value, len);
		putchar('\n');
	}
	free(value);
}

/* Shows everything under top, or everything there is. */
static void
show_branch(const struct oid *top)
{
	struct oid o = *top;

	if (!top->n) {
		/* The first real branch comes after CTL_SYSCTL itself. */
		o.id[0] = CTL_KERN;
		o.n = 1;
	}
	/* Values that are left out of lists are only named and described. */
	while (next(&o, opt.names_only || (top->n && (opt.describe ||
	    opt.type || opt.format)))) {
		if (o.n < top->n ||
		    memcmp(o.id, top->id, top->n * sizeof(int)))
			break;
		if (look_up(&o))
			show(&o, 1);
	}
}

/* Changing values. */

/* Turns text into the bytes for o. Returns the size, or -1. */
static ssize_t
parse_value(const struct oid *o, char *text, char *out, size_t size)
{
	int type = o->kind & CTLTYPE, width = types[type].size;
	size_t n = 0;
	char *word;

	if (type == CTLTYPE_STRING) {
		n = strlen(text) + 1;
		if (n > size)
			return -1;
		memcpy(out, text, n);
		return (ssize_t)n;
	}
	while ((word = strsep(&text, ", \t"))) {
		char *end;
		uint64_t bits;

		if (!*word)
			continue;
		if (n + (size_t)width > size)
			return -1;
		errno = 0;
		if (!strncmp(o->format, "IK", 2)) {
			/* 25.5C is Celsius; without a letter it's raw. */
			double d = strtod(word, &end), scale = 1;
			int power = isdigit((unsigned char)o->format[2]) ?
			    o->format[2] - '0' : 1;

			for (int i = 0; i < power; i++)
				scale *= 10;
			if (*end == 'C' || *end == 'c') {
				d = (d + 273.15) * scale;
				end++;
			} else if (*end == 'F' || *end == 'f') {
				d = ((d - 32) / 1.8 + 273.15) * scale;
				end++;
			}
			if (d < INT_MIN || d > INT_MAX)
				return -1;
			bits = (uint64_t)(int64_t)(d + (d < 0 ? -0.5 : 0.5));
		} else if (types[type].is_signed) {
			int64_t v = strtoimax(word, &end, 0);
			int64_t top = (int64_t)(UINT64_MAX >> (65 - 8 * width));

			if (v > top || v < -top - 1)
				errno = ERANGE;
			bits = (uint64_t)v;
		} else {
			bits = strtoumax(word, &end, 0);
			if (*word == '-' ||
			    bits > UINT64_MAX >> (64 - 8 * width))
				errno = ERANGE;
		}
		if (errno || *end || end == word)
			return -1;
		switch (width) {
		case 1: { uint8_t v = (uint8_t)bits; memcpy(out + n, &v, 1); break; }
		case 2: { uint16_t v = (uint16_t)bits; memcpy(out + n, &v, 2); break; }
		case 4: { uint32_t v = (uint32_t)bits; memcpy(out + n, &v, 4); break; }
		case 8: memcpy(out + n, &bits, 8); break;
		}
		n += (size_t)width;
	}
	return n ? (ssize_t)n : -1;
}

static void
set(const struct oid *o, char *text)
{
	int type = o->kind & CTLTYPE;
	char bytes[8192], *old;
	size_t old_len = 0, new_len;
	ssize_t len;

	if (!(o->kind & CTLFLAG_WR)) {
		warnx("%s: can't be changed%s", o->name,
		    o->kind & CTLFLAG_TUN ? " while the system runs; set it in "
		    "/boot/loader.conf and restart" : "");
		failed++;
		return;
	}
	if (type == CTLTYPE_OPAQUE) {
		warnx("%s: can't set this type", o->name);
		failed++;
		return;
	}
	if ((len = parse_value(o, text, bytes, sizeof(bytes))) < 0) {
		warnx("%s: that isn't a valid %s", o->name, types[type].name);
		failed++;
		return;
	}
	old = o->kind & CTLFLAG_RD ? read_value(o, &old_len) : NULL;
	if (sysctl(o->id, (u_int)o->n, NULL, NULL, bytes, (size_t)len)) {
		warn("%s", o->name);
		failed++;
	} else if (!opt.raw) {
		if (!opt.no_names)
			printf("%s%s", o->name, opt.equals ? "=" : ": ");
		if (old && !opt.equals) {
			print_value(o, old, old_len);
			printf(" -> ");
		}
		free(old);
		/* The kernel may have made something else of it. */
		old = o->kind & CTLFLAG_RD ? read_value(o, &new_len) : NULL;
		if (old)
			print_value(o, old, new_len);
		putchar('\n');
	}
	free(old);
}

/* Handles "name" or "name=value". place says where it was, for messages. */
static void
handle(char *arg, const char *place)
{
	char *value = strchr(arg, '=');
	struct oid o;

	if (value) {
		char *end = value;

		*value++ = '\0';
		while (end > arg && isspace((unsigned char)end[-1]))
			*--end = '\0';
	}
	if (!find(arg, &o)) {
		if (opt.ignore)
			return;
		if (!opt.quiet)
			warnx("%sunknown setting '%s'", place, arg);
		failed++;
		return;
	}
	if ((o.kind & CTLTYPE) == CTLTYPE_NODE) {
		if (value) {
			warnx("%s%s: is a branch, not a setting", place, o.name);
			failed++;
			return;
		}
		if (opt.describe && !opt.names_only)
			show(&o, 0);
		show_branch(&o);
	} else if (value)
		set(&o, value);
	else
		show(&o, 0);
}

static void
handle_file(FILE *f, const char *name)
{
	char *line = NULL, place[1100];
	size_t size = 0, number = 0;
	ssize_t len;

	while ((len = getline(&line, &size, f)) > 0) {
		char *s = line, *equals, *end;
		char quote = 0;

		number++;
		/* A # starts a comment, unless it's between quotes. */
		for (end = s; *end && (quote || *end != '#'); end++) {
			if (quote ? *end == quote : *end == '"' || *end == '\'')
				quote = quote ? 0 : *end;
		}
		while (end > s && isspace((unsigned char)end[-1]))
			end--;
		*end = '\0';
		while (isspace((unsigned char)*s))
			s++;
		if (!*s)
			continue;
		snprintf(place, sizeof(place), "%s line %zu: ", name, number);
		if ((equals = strchr(s, '='))) {
			char *v = equals + 1;

			while (isspace((unsigned char)*v))
				v++;
			if ((*v == '"' || *v == '\'') && end > v + 1 &&
			    end[-1] == *v) {
				end[-1] = '\0';
				v++;
			}
			memmove(equals + 1, v, strlen(v) + 1);
		}
		handle(s, place);
	}
	if (ferror(f))
		err(1, "%s", name);
	free(line);
}

static _Noreturn void
usage(void)
{
	fprintf(stderr,
	    "usage: sysctl [-bdeFhilNnoqTtVWJx] [-B size] [-f file] [-j jail] "
	    "name[=value] ...\n"
	    "       sysctl [-bdeFhlNnoqTtVWJx] [-B size] [-j jail] -a\n");
	exit(1);
}

int
main(int argc, char **argv)
{
	const char *jail = NULL, *problem;
	struct file {
		FILE *f;
		const char *name;
	} *files;
	size_t nfiles = 0;
	int ch;

	setlocale(LC_NUMERIC, "");
	setvbuf(stdout, NULL, _IOFBF, 0);
	if (!(files = calloc((size_t)argc, sizeof(*files))))
		err(1, NULL);

	while ((ch = getopt(argc, argv, "AaB:bdeFf:hiJj:lNnoqTtVWXx")) != -1) {
		switch (ch) {
		case 'A': opt.opaque = opt.all = 1; break;
		case 'a': opt.all = 1; break;
		case 'B':
			opt.buffer = (size_t)strtonum(optarg, 1, INT_MAX,
			    &problem);
			if (problem)
				errx(1, "%s: %s", optarg, problem);
			break;
		case 'b': opt.raw = 1; break;
		case 'd': opt.describe = 1; break;
		case 'e': opt.equals = 1; break;
		case 'F': opt.format = 1; break;
		case 'f':
			/* Opened now, because -j can hide it. */
			files[nfiles].name = optarg;
			files[nfiles].f = strcmp(optarg, "-") ?
			    fopen(optarg, "re") : stdin;
			if (!files[nfiles++].f)
				err(EX_NOINPUT, "%s", optarg);
			break;
		case 'h': opt.human = 1; break;
		case 'i': opt.ignore = 1; break;
		case 'J': opt.need |= CTLFLAG_PRISON; break;
		case 'j': jail = optarg; break;
		case 'l': opt.length = 1; break;
		case 'N': opt.names_only = 1; break;
		case 'n': opt.no_names = 1; break;
		case 'o': opt.opaque = 1; break;
		case 'q': opt.quiet = 1; break;
		case 'T': opt.need |= CTLFLAG_TUN; break;
		case 't': opt.type = 1; break;
		case 'V': opt.need |= CTLFLAG_VNET; break;
		case 'W':
			opt.need |= CTLFLAG_WR;
			opt.refuse |= CTLFLAG_STATS;
			break;
		case 'X': opt.hex = opt.opaque = opt.all = 1; break;
		case 'x': opt.hex = opt.opaque = 1; break;
		default: usage();
		}
	}
	argv += optind;
	if (opt.names_only && opt.no_names)
		usage();
	if (!*argv && !nfiles && !opt.all)
		usage();
	if (jail) {
		int id = jail_getid(jail);

		if (id < 0)
			errx(1, "%s: no such jail", jail);
		if (jail_attach(id))
			err(1, "can't enter jail %s", jail);
	}
	for (size_t i = 0; i < nfiles; i++)
		handle_file(files[i].f, files[i].name);
	if (!*argv && !nfiles) {
		struct oid everything = { .n = 0 };

		show_branch(&everything);
	}
	for (; *argv; argv++)
		handle(*argv, "");
	if (fflush(stdout))
		err(1, "stdout");
	return MIN(failed, EX__BASE - 1);
}
