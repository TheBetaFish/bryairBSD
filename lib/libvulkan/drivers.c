/* SPDX-License-Identifier: 0BSD */
/* Finds the drivers that are installed. Each has a small file in JSON that says
 * where its library is; the documents of Vulkan's loader interface say where
 * these files are, and what's in them. */
#include <sys/stat.h>
#ifdef __linux__
#include <sys/auxv.h>
#endif
#include <dirent.h>
#include <dlfcn.h>
#include <fnmatch.h>
#include <limits.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "loader.h"

enum { FILE_MOST = 1 << 20, DEPTH_MOST = 32, INTERFACE = 7 };

void
complain(const char *format, ...)
{
	const char *debug = getenv("VK_LOADER_DEBUG");
	va_list ap;

	if (debug == NULL || debug[0] == '\0' || strcmp(debug, "none") == 0)
		return;
	va_start(ap, format);
	fputs("vulkan: ", stderr);
	vfprintf(stderr, format, ap);
	fputc('\n', stderr);
	va_end(ap);
}

/* Does it have more rights than who started it? Then what they say about where
 * libraries are doesn't count. */
static bool
elevated(void)
{
#ifdef __linux__
	return getauxval(AT_SECURE) != 0;
#else
	return issetugid() != 0;
#endif
}

static const char *
said(const char *name)
{
	const char *s = elevated() ? NULL : getenv(name);

	return s != NULL && s[0] != '\0' ? s : NULL;
}

/* ---- What a file says ---- */

struct manifest {
	char path[PATH_MAX], version[32], arch[8];
	bool portability;
};

/* Reads a string after its quote, and leaves out what doesn't fit. */
static const char *
json_string(const char *s, char *to, size_t room)
{
	size_t n = 0;

	for (; *s != '"'; s++) {
		char c = *s;

		if (c == '\0')
			return NULL;
		if (c == '\\') {
			c = *++s;
			if (c == '\0')
				return NULL;
			/* Names of files with these don't exist in practice. */
			if (c == 'u')
				c = '?';
			else
				c = c == 'n' ? '\n' : c == 't' ? '\t' : c;
		}
		if (n + 1 < room)
			to[n++] = c;
	}
	if (room > 0)
		to[n] = '\0';
	return s + 1;
}

static const char *
blanks(const char *s)
{
	return s + strspn(s, " \t\r\n");
}

/* Reads any value. "in" is 0 for all of the file, 1 for what's in "ICD", and
 * more for what doesn't matter. */
static const char *
json_value(const char *s, int in, const char *name, struct manifest *m)
{
	char key[64], word[16];
	char end;
	size_t n;

	s = blanks(s);
	if (in > DEPTH_MOST)
		return NULL;
	if (*s == '"') {
		if (in != 2)
			return json_string(s + 1, NULL, 0);
		if (strcmp(name, "library_path") == 0)
			return json_string(s + 1, m->path, sizeof(m->path));
		if (strcmp(name, "api_version") == 0)
			return json_string(s + 1, m->version,
			    sizeof(m->version));
		if (strcmp(name, "library_arch") == 0)
			return json_string(s + 1, m->arch, sizeof(m->arch));
		return json_string(s + 1, NULL, 0);
	}
	if (*s != '{' && *s != '[') {
		n = strcspn(s, " \t\r\n,]}");
		if (n == 0)
			return NULL;
		snprintf(word, sizeof(word), "%.*s", n < 15 ? (int)n : 15, s);
		if (in == 2 && strcmp(name, "is_portability_driver") == 0)
			m->portability = strcmp(word, "true") == 0;
		return s + n;
	}
	end = *s == '{' ? '}' : ']';
	s = blanks(s + 1);
	if (*s == end)
		return s + 1;
	for (;;) {
		key[0] = '\0';
		if (end == '}') {
			if (*s != '"' || (s = json_string(s + 1, key,
			    sizeof(key))) == NULL)
				return NULL;
			s = blanks(s);
			if (*s++ != ':')
				return NULL;
		}
		/* Only in the "ICD" of the outermost one is what's looked for. */
		s = json_value(s, in == 0 && strcmp(key, "ICD") == 0 ? 1 :
		    in == 1 ? 2 : in + 3, key, m);
		if (s == NULL)
			return NULL;
		s = blanks(s);
		if (*s == end)
			return s + 1;
		if (*s != ',')
			return NULL;
		s = blanks(s + 1);
	}
}

static bool
manifest_read(const char *file, struct manifest *m)
{
	FILE *f = fopen(file, "r");
	char *text, path[PATH_MAX * 2];
	const char *slash = strrchr(file, '/');
	size_t n;
	bool ok;

	if (f == NULL)
		return false;
	text = malloc(FILE_MOST);
	if (text == NULL) {
		fclose(f);
		return false;
	}
	n = fread(text, 1, FILE_MOST - 1, f);
	text[n] = '\0';
	fclose(f);
	*m = (struct manifest){ .version = "1.0.0" };
	ok = json_value(text, 0, "", m) != NULL && m->path[0] != '\0';
	free(text);
	/* A name alone is looked for where libraries are. */
	if (ok && m->path[0] != '/' && strchr(m->path, '/') != NULL) {
		snprintf(path, sizeof(path), "%.*s%s", slash != NULL ?
		    (int)(slash + 1 - file) : 0, file, m->path);
		if (strlen(path) >= sizeof(m->path))
			return false;
		strcpy(m->path, path);
	}
	return ok;
}

/* ---- Libraries ---- */

static uint32_t
version_read(const char *s)
{
	unsigned major = 0, minor = 0, patch = 0;

	if (sscanf(s, "%u.%u.%u", &major, &minor, &patch) < 2 || major > 127 ||
	    minor > 1023 || patch > 4095)
		return VK_API_VERSION_1_0;
	return VK_MAKE_API_VERSION(0, major, minor, patch);
}

static bool
known(const char *extension)
{
	int i;

	for (i = 0; instance_extensions[i] != NULL; i++)
		if (strcmp(instance_extensions[i], extension) == 0)
			return true;
	return false;
}

/* The first drivers only had these as names in their library. */
static PFN_vkVoidFunction
function(const struct library *l, void *so, const char *name)
{
	PFN_vkVoidFunction f = l->get(NULL, name);

	if (f == NULL && l->interface == 0) {
		*(void **)&f = dlsym(so, name);
		if (f == vkGetInstanceProcAddr(NULL, name))
			f = NULL;	/* it's ours, not the driver's */
	}
	return f;
}

/* Drivers may offer what we've never heard of. Its functions couldn't be
 * called, so it isn't passed on. */
static bool
extensions_read(struct library *l, void *so)
{
	PFN_vkEnumerateInstanceExtensionProperties list =
	    (PFN_vkEnumerateInstanceExtensionProperties)function(l, so,
	    "vkEnumerateInstanceExtensionProperties");
	uint32_t n = 0, i, kept = 0;
	VkResult r;

	if (list == NULL)
		return false;
	do {
		if (list(NULL, &n, NULL) != VK_SUCCESS)
			return false;
		free(l->extensions);
		l->extensions = calloc(n + 1, sizeof(*l->extensions));
		if (l->extensions == NULL)
			return false;
		r = list(NULL, &n, l->extensions);
	} while (r == VK_INCOMPLETE);
	if (r != VK_SUCCESS)
		return false;
	for (i = 0; i < n; i++)
		if (known(l->extensions[i].extensionName))
			l->extensions[kept++] = l->extensions[i];
	l->nextensions = kept;
	return true;
}

static struct library *
library_open(const char *file, const struct manifest *m)
{
	PFN_vkEnumerateInstanceVersion version;
	VkResult (VKAPI_CALL *negotiate)(uint32_t *);
	struct library *l;
	void *so = dlopen(m->path, RTLD_NOW | RTLD_LOCAL);
	uint32_t number;

	if (so == NULL) {
		complain("%s: %s", file, dlerror());
		return NULL;
	}
	l = calloc(1, sizeof(*l));
	if (l == NULL)
		goto bad;
	l->interface = INTERFACE;
	*(void **)&l->get = dlsym(so, "vk_icdGetInstanceProcAddr");
	*(void **)&negotiate = dlsym(so,
	    "vk_icdNegotiateLoaderICDInterfaceVersion");
	if (negotiate == NULL && l->get != NULL)
		negotiate = (VkResult (VKAPI_CALL *)(uint32_t *))l->get(NULL,
		    "vk_icdNegotiateLoaderICDInterfaceVersion");
	if (negotiate == NULL)
		l->interface = l->get != NULL ? 1 : 0;
	else if (negotiate(&l->interface) != VK_SUCCESS || l->interface >
	    INTERFACE) {
		complain("%s: its driver needs another loader", file);
		goto bad;
	}
	if (l->get == NULL)
		*(void **)&l->get = dlsym(so, "vkGetInstanceProcAddr");
	/* If the driver itself was linked with us, that found ourselves. */
	if (l->get == NULL || l->get == vkGetInstanceProcAddr) {
		complain("%s: %s isn't a driver", file, m->path);
		goto bad;
	}
	l->version = VK_API_VERSION_1_0;
	if (version_read(m->version) >= VK_API_VERSION_1_1) {
		version = (PFN_vkEnumerateInstanceVersion)l->get(NULL,
		    "vkEnumerateInstanceVersion");
		if (version != NULL && version(&number) == VK_SUCCESS &&
		    number >= VK_API_VERSION_1_1)
			l->version = number;
	}
	if (VK_API_VERSION_VARIANT(l->version) != 0 ||
	    VK_API_VERSION_VARIANT(version_read(m->version)) != 0) {
		complain("%s: it's for another kind of Vulkan", file);
		goto bad;
	}
	l->portability = m->portability;
	l->file = strdup(file);
	l->create = (PFN_vkCreateInstance)function(l, so, "vkCreateInstance");
	if (l->file == NULL || l->create == NULL || !extensions_read(l, so)) {
		complain("%s: its driver doesn't say what it can", file);
		goto bad;
	}
	complain("%s: %s, version %u.%u.%u, interface %u", file, m->path,
	    VK_API_VERSION_MAJOR(l->version), VK_API_VERSION_MINOR(l->version),
	    VK_API_VERSION_PATCH(l->version), l->interface);
	return l;
bad:
	if (l != NULL) {
		free(l->extensions);
		free(l->file);
	}
	free(l);
	dlclose(so);
	return NULL;
}

/* ---- Where they are ---- */

static struct library *found, **last = &found;

/* Is it in a list of patterns with commas between them? */
static bool
in_list(const char *list, const char *file)
{
	const char *name = strrchr(file, '/');
	char pattern[256];
	size_t n;

	name = name != NULL ? name + 1 : file;
	for (; *list != '\0'; list += n + (list[n] == ',')) {
		n = strcspn(list, ",");
		snprintf(pattern, sizeof(pattern), "%.*s", (int)n, list);
		if (strcmp(pattern, "~all~") == 0 || fnmatch(pattern, name, 0)
		    == 0)
			return true;
	}
	return false;
}

static void
add_file(const char *file)
{
	const char *select = said("VK_LOADER_DRIVERS_SELECT");
	const char *disable = said("VK_LOADER_DRIVERS_DISABLE");
	struct manifest m;
	struct library *l;

	for (l = found; l != NULL; l = l->next)
		if (strcmp(l->file, file) == 0)
			return;
	/* What's selected can't be disabled at the same time. */
	if (select != NULL ? !in_list(select, file) : disable != NULL &&
	    in_list(disable, file)) {
		complain("%s: left out, as asked for", file);
		return;
	}
	if (!manifest_read(file, &m)) {
		complain("%s: can't be read", file);
		return;
	}
	if (m.arch[0] != '\0' && strcmp(m.arch, sizeof(void *) == 8 ? "64" :
	    "32") != 0)
		return;
	l = library_open(file, &m);
	if (l == NULL)
		return;
	*last = l;
	last = &l->next;
}

static int
is_json(const struct dirent *d)
{
	size_t n = strlen(d->d_name);

	return n > 5 && strcmp(d->d_name + n - 5, ".json") == 0;
}

static void
add_folder(const char *folder)
{
	struct dirent **list;
	char file[PATH_MAX];
	int i, n = scandir(folder, &list, is_json, alphasort);

	for (i = 0; i < n; i++) {
		if (snprintf(file, sizeof(file), "%s/%s", folder,
		    list[i]->d_name) < (int)sizeof(file))
			add_file(file);
		free(list[i]);
	}
	if (n >= 0)
		free(list);
}

/* Files and folders with colons between them, or folders that have a certain
 * one inside. */
static void
add_list(const char *list, const char *inside)
{
	char path[PATH_MAX];
	struct stat st;
	size_t n;

	for (; *list != '\0'; list += n + (list[n] == ':')) {
		n = strcspn(list, ":");
		if (n == 0 || snprintf(path, sizeof(path), "%.*s%s", (int)n,
		    list, inside) >= (int)sizeof(path))
			continue;
		if (inside[0] == '\0' && stat(path, &st) == 0 &&
		    !S_ISDIR(st.st_mode))
			add_file(path);
		else
			add_folder(path);
	}
}

static void
add_home(const char *name, const char *otherwise)
{
	static const char inside[] = "/vulkan/icd.d";
	const char *at = said(name), *home = said("HOME");
	char path[PATH_MAX];

	if (at != NULL)
		snprintf(path, sizeof(path), "%s%s", at, inside);
	else if (home != NULL)
		snprintf(path, sizeof(path), "%s/%s%s", home, otherwise,
		    inside);
	else
		return;
	add_folder(path);
}

static void
look(void)
{
	static const char inside[] = "/vulkan/icd.d";
	const char *only = said("VK_DRIVER_FILES"), *s;

	if (only == NULL)
		only = said("VK_ICD_FILENAMES");
	if (only != NULL) {
		add_list(only, "");
		return;
	}
	if ((s = said("VK_ADD_DRIVER_FILES")) != NULL)
		add_list(s, "");
	add_home("XDG_CONFIG_HOME", ".config");
	s = said("XDG_CONFIG_DIRS");
	add_list(s != NULL ? s : "/etc/xdg", inside);
	add_list("/usr/local/etc:/etc", inside);
	add_home("XDG_DATA_HOME", ".local/share");
	s = said("XDG_DATA_DIRS");
	add_list(s != NULL ? s : "/usr/local/share:/usr/share", inside);
}

struct library *
libraries(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;

	pthread_once(&once, look);
	return found;
}
