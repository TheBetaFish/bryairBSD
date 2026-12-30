/* SPDX-License-Identifier: 0BSD */
/* libvulkan: what programs call, and passes it on to the right driver.
 *
 * There can be several drivers, and an instance is one in each of them. So a
 * VkInstance, a VkPhysicalDevice and a VkSurfaceKHR are ours, and have what the
 * drivers gave us inside. Everything that belongs to a device is the driver's
 * own, and only its first word is ours: it leads to the driver's functions.
 *
 * Most of the functions do nothing more than that, and are in calls.c. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "loader.h"

/* Drivers put this where our word goes, so that we know it's one of theirs. */
#define MAGIC 0x01cdc0de

struct instance {
	void *unused;		/* where others would have their word */
	pthread_mutex_t lock;
	struct physical *physicals, **last;
	int ndrivers;
	struct driver drivers[];
};

/* For drivers that don't make surfaces themselves, this begins like it's
 * described for them. The numbers are those of the systems there. */
enum { ON_WAYLAND = 1, ON_XCB = 3, ON_XLIB = 4, ON_DISPLAY = 8,
	ON_NOTHING = 9 };
struct surface {
	union {
		int system;
		struct {
			int system;
			struct wl_display *display;
			struct wl_surface *surface;
		} wayland;
		struct {
			int system;
			xcb_connection_t *connection;
			xcb_window_t window;
		} xcb;
		struct {
			int system;
			Display *display;
			Window window;
		} xlib;
		struct {
			int system;
			VkDisplayModeKHR mode;
			uint32_t plane, stack;
			VkSurfaceTransformFlagBitsKHR transform;
			float alpha;
			VkDisplayPlaneAlphaFlagBitsKHR alpha_mode;
			VkExtent2D size;
		} display;
	} as;
	VkSurfaceKHR real[];	/* by the driver's number */
};

/* The same for what reports mistakes */
struct reporter {
	uint64_t real[1];
};

static struct instance *
ours(VkInstance instance)
{
	return (struct instance *)instance;
}

/* ---- Functions by their name ---- */

/* It's in the place of functions that a driver doesn't have. Programs shouldn't
 * call these, but if one does, it's better to know why it went wrong. */
static VkResult VKAPI_CALL
missing(void)
{
	static bool told;

	if (!told)
		fprintf(stderr, "vulkan: a function was called that the driver "
		    "doesn't have\n");
	told = true;
	return VK_ERROR_EXTENSION_NOT_PRESENT;
}

static bool
has(const void *function)
{
	PFN_vkVoidFunction f;

	memcpy(&f, function, sizeof(f));
	return f != (PFN_vkVoidFunction)missing;
}
/* Is there a function of this name in a driver's, or a device's, calls? */
#define HAS(calls, name) has(&(calls)->name)

static int
by_name(const void *name, const void *call)
{
	return strcmp(name, ((const struct call *)call)->name);
}

static const struct call *
find(const char *name)
{
	return bsearch(name, calls, (size_t)ncalls, sizeof(*calls), by_name);
}

/* Fills a table. What a driver only knows by another name is the same. */
static void
fill(void *table, bool devices, PFN_vkVoidFunction (VKAPI_CALL *get)(void *,
    const char *), void *of)
{
	PFN_vkVoidFunction f;
	uint8_t *to = table;
	int i, k;

	for (i = 0; i < ncalls; i++) {
		if (calls[i].kind == GLOBAL || (calls[i].kind == DEVICE) !=
		    devices)
			continue;
		f = get(of, calls[i].name);
		memcpy(to + calls[i].place, &f, sizeof(f));
	}
	for (i = 0; i < ncalls; i++) {
		if (calls[i].kind == GLOBAL || (calls[i].kind == DEVICE) !=
		    devices)
			continue;
		memcpy(&f, to + calls[i].place, sizeof(f));
		for (k = calls[i].same; f == NULL && k != i; k = calls[k].same)
			memcpy(&f, to + calls[k].place, sizeof(f));
		if (f == NULL)
			f = (PFN_vkVoidFunction)missing;
		memcpy(to + calls[i].place, &f, sizeof(f));
	}
}

SHOWN PFN_vkVoidFunction VKAPI_CALL
vkGetInstanceProcAddr(VkInstance instance, const char *name)
{
	const struct call *c = name != NULL ? find(name) : NULL;
	const struct driver *d;
	int i;

	if (c == NULL)
		return NULL;
	if (c->kind == GLOBAL)
		return c->here;
	if (instance == VK_NULL_HANDLE)
		return NULL;
	/* If one of the drivers can do it */
	for (i = 0; i < ours(instance)->ndrivers; i++) {
		d = &ours(instance)->drivers[i];
		if (c->kind == DEVICE ? d->library->get(d->real, name) != NULL :
		    has((const uint8_t *)&d->calls + c->place))
			return c->here;
	}
	return NULL;
}

SHOWN PFN_vkVoidFunction VKAPI_CALL
vkGetDeviceProcAddr(VkDevice device, const char *name)
{
	const struct device *d = (const struct device *)DEVICE(device);
	const struct call *c = name != NULL ? find(name) : NULL;
	PFN_vkVoidFunction f;

	/* What isn't known here belongs to a device, too: there's nothing else
	 * that this may be asked for. */
	if (name == NULL || (c != NULL && c->kind != DEVICE))
		return NULL;
	f = d->get(device, name);
	return f != NULL && c != NULL && c->own ? c->here : f;
}

/* ---- What there is ---- */

/* The way that Vulkan gives lists: first how many, and then those */
#define GIVE(from, n, count, to) do { \
	uint32_t give_room = *(count), give_i; \
	if ((to) == NULL) { \
		*(count) = (n); \
		return VK_SUCCESS; \
	} \
	*(count) = give_room < (n) ? give_room : (n); \
	for (give_i = 0; give_i < *(count); give_i++) \
		(to)[give_i] = (from)[give_i]; \
	return give_room < (n) ? VK_INCOMPLETE : VK_SUCCESS; \
} while (0)

SHOWN VkResult VKAPI_CALL
vkEnumerateInstanceVersion(uint32_t *version)
{
	*version = VK_HEADER_VERSION_COMPLETE;
	return VK_SUCCESS;
}

/* There are no layers yet. */
SHOWN VkResult VKAPI_CALL
vkEnumerateInstanceLayerProperties(uint32_t *count, VkLayerProperties *layers)
{
	(void)layers;
	*count = 0;
	return VK_SUCCESS;
}

SHOWN VkResult VKAPI_CALL
vkEnumerateDeviceLayerProperties(VkPhysicalDevice physicalDevice,
    uint32_t *count, VkLayerProperties *layers)
{
	(void)physicalDevice;
	return vkEnumerateInstanceLayerProperties(count, layers);
}

static bool
offers(const struct library *l, const char *extension)
{
	uint32_t i;

	for (i = 0; i < l->nextensions; i++)
		if (strcmp(l->extensions[i].extensionName, extension) == 0)
			return true;
	return false;
}

static const VkExtensionProperties portability = {
	VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME,
	VK_KHR_PORTABILITY_ENUMERATION_SPEC_VERSION };

SHOWN VkResult VKAPI_CALL
vkEnumerateInstanceExtensionProperties(const char *layer, uint32_t *count,
    VkExtensionProperties *properties)
{
	/* No more than there are known ones, and ours */
	static VkExtensionProperties all[256];
	static uint32_t n;
	static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
	const struct library *l;
	uint32_t i, k;

	if (layer != NULL)
		return VK_ERROR_LAYER_NOT_PRESENT;
	pthread_mutex_lock(&lock);
	if (n == 0) {
		for (l = libraries(); l != NULL; l = l->next)
			for (i = 0; i < l->nextensions; i++) {
				for (k = 0; k < n; k++)
					if (strcmp(all[k].extensionName,
					    l->extensions[i].extensionName) ==
					    0)
						break;
				if (k < n) {
					if (all[k].specVersion <
					    l->extensions[i].specVersion)
						all[k] = l->extensions[i];
				} else if (n < 255)
					all[n++] = l->extensions[i];
			}
		for (k = 0; k < n; k++)
			if (strcmp(all[k].extensionName,
			    portability.extensionName) == 0)
				break;
		if (k == n)
			all[n++] = portability;
	}
	pthread_mutex_unlock(&lock);
	GIVE(all, n, count, properties);
}

SHOWN VkResult VKAPI_CALL
vkEnumerateDeviceExtensionProperties(VkPhysicalDevice physicalDevice,
    const char *layer, uint32_t *count, VkExtensionProperties *properties)
{
	const struct physical *p = PHYSICAL(physicalDevice);

	if (layer != NULL)
		return VK_ERROR_LAYER_NOT_PRESENT;
	return p->calls->EnumerateDeviceExtensionProperties(p->real, NULL,
	    count, properties);
}

/* ---- Instances ---- */

static VkResult
driver_start(struct driver *d, const struct library *l,
    const VkInstanceCreateInfo *asked, const VkAllocationCallbacks *allocator)
{
	VkInstanceCreateInfo info = *asked;
	VkApplicationInfo app;
	const char **names;
	uint32_t i, n = 0;
	VkResult r;

	/* It's only told what it knows. */
	names = calloc(asked->enabledExtensionCount + 1, sizeof(*names));
	if (names == NULL)
		return VK_ERROR_OUT_OF_HOST_MEMORY;
	for (i = 0; i < asked->enabledExtensionCount; i++)
		if (offers(l, asked->ppEnabledExtensionNames[i]))
			names[n++] = asked->ppEnabledExtensionNames[i];
	info.ppEnabledExtensionNames = names;
	info.enabledExtensionCount = n;
	info.flags &= ~(VkInstanceCreateFlags)
	    VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
	if (l->version < VK_API_VERSION_1_1 && asked->pApplicationInfo !=
	    NULL) {
		app = *asked->pApplicationInfo;
		app.apiVersion = VK_API_VERSION_1_0;
		info.pApplicationInfo = &app;
	}
	d->library = l;
	r = l->create(&info, allocator, &d->real);
	free(names);
	if (r != VK_SUCCESS) {
		complain("%s: its driver can't start: %d", l->file, r);
		return r;
	}
	fill(&d->calls, false, (PFN_vkVoidFunction (VKAPI_CALL *)(void *,
	    const char *))l->get, d->real);
	return VK_SUCCESS;
}

SHOWN VkResult VKAPI_CALL
vkCreateInstance(const VkInstanceCreateInfo *info,
    const VkAllocationCallbacks *allocator, VkInstance *instance)
{
	const struct library *l;
	struct instance *in;
	bool all = info->flags &
	    VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
	const char *name;
	uint32_t i;
	int n = 0;

	*instance = VK_NULL_HANDLE;
	if (info->enabledLayerCount > 0)
		return VK_ERROR_LAYER_NOT_PRESENT;
	for (i = 0; i < info->enabledExtensionCount; i++) {
		name = info->ppEnabledExtensionNames[i];
		for (l = libraries(); l != NULL && !offers(l, name); l =
		    l->next)
			;
		if (l == NULL && strcmp(name, portability.extensionName) != 0) {
			if (libraries() == NULL)
				break;
			return VK_ERROR_EXTENSION_NOT_PRESENT;
		}
	}
	for (l = libraries(); l != NULL; l = l->next)
		n++;
	if (n == 0) {
		complain("no driver is installed");
		return VK_ERROR_INCOMPATIBLE_DRIVER;
	}
	in = calloc(1, sizeof(*in) + (size_t)n * sizeof(in->drivers[0]));
	if (in == NULL)
		return VK_ERROR_OUT_OF_HOST_MEMORY;
	in->last = &in->physicals;
	pthread_mutex_init(&in->lock, NULL);
	for (l = libraries(); l != NULL; l = l->next) {
		struct driver *d = &in->drivers[in->ndrivers];

		if (l->portability && !all)
			continue;
		if (driver_start(d, l, info, allocator) != VK_SUCCESS)
			continue;
		d->instance = in;
		d->number = in->ndrivers++;
	}
	if (in->ndrivers == 0) {
		pthread_mutex_destroy(&in->lock);
		free(in);
		return VK_ERROR_INCOMPATIBLE_DRIVER;
	}
	*instance = (VkInstance)in;
	return VK_SUCCESS;
}

SHOWN void VKAPI_CALL
vkDestroyInstance(VkInstance instance, const VkAllocationCallbacks *allocator)
{
	struct instance *in = ours(instance);
	struct physical *p;
	int i;

	if (in == NULL)
		return;
	for (i = 0; i < in->ndrivers; i++)
		in->drivers[i].calls.DestroyInstance(in->drivers[i].real,
		    allocator);
	while ((p = in->physicals) != NULL) {
		in->physicals = p->next;
		free(p);
	}
	pthread_mutex_destroy(&in->lock);
	free(in);
}

/* ---- Graphics cards ---- */

/* Always the same one for the same card. The instance is locked. */
static struct physical *
physical_get(struct driver *d, VkPhysicalDevice real)
{
	VkPhysicalDeviceProperties about;
	struct instance *in = d->instance;
	struct physical *p;

	for (p = in->physicals; p != NULL; p = p->next)
		if (p->driver == d && p->real == real)
			return p;
	p = calloc(1, sizeof(*p));
	if (p == NULL)
		return NULL;
	p->calls = &d->calls;
	p->real = real;
	p->driver = d;
	/* Many programs take the first, so that should be the fastest one, and
	 * one that draws with the processor the last. */
	d->calls.GetPhysicalDeviceProperties(real, &about);
	switch (about.deviceType) {
	case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
		p->rank = 0;
		break;
	case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
		p->rank = 1;
		break;
	case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
		p->rank = 2;
		break;
	case VK_PHYSICAL_DEVICE_TYPE_CPU:
		p->rank = 4;
		break;
	default:
		p->rank = 3;
	}
	*in->last = p;
	in->last = &p->next;
	return p;
}

/* All that a driver has. It has to be freed. */
static VkResult
driver_cards(struct driver *d, VkPhysicalDevice **cards, uint32_t *n)
{
	VkResult r;

	*cards = NULL;
	do {
		*n = 0;
		r = d->calls.EnumeratePhysicalDevices(d->real, n, NULL);
		if (r != VK_SUCCESS)
			break;
		free(*cards);
		*cards = calloc(*n + 1, sizeof(**cards));
		if (*cards == NULL)
			return VK_ERROR_OUT_OF_HOST_MEMORY;
		r = d->calls.EnumeratePhysicalDevices(d->real, n, *cards);
	} while (r == VK_INCOMPLETE);
	if (r != VK_SUCCESS) {
		complain("%s: its driver doesn't say what cards there are: %d",
		    d->library->file, r);
		free(*cards);
		*cards = NULL;
		*n = 0;
	}
	return r;
}

/* In groups. Most drivers have one for each card. */
static VkResult
driver_groups(struct driver *d, VkPhysicalDeviceGroupProperties **groups,
    uint32_t *n)
{
	VkPhysicalDevice *cards;
	VkResult r;
	uint32_t i;

	*groups = NULL;
	if (!HAS(&d->calls, EnumeratePhysicalDeviceGroups) ||
	    d->library->version < VK_API_VERSION_1_1) {
		r = driver_cards(d, &cards, n);
		if (r != VK_SUCCESS)
			return r;
		*groups = calloc(*n + 1, sizeof(**groups));
		for (i = 0; *groups != NULL && i < *n; i++) {
			(*groups)[i].physicalDeviceCount = 1;
			(*groups)[i].physicalDevices[0] = cards[i];
		}
		free(cards);
		return *groups != NULL ? VK_SUCCESS :
		    VK_ERROR_OUT_OF_HOST_MEMORY;
	}
	do {
		*n = 0;
		r = d->calls.EnumeratePhysicalDeviceGroups(d->real, n, NULL);
		if (r != VK_SUCCESS)
			break;
		free(*groups);
		*groups = calloc(*n + 1, sizeof(**groups));
		if (*groups == NULL)
			return VK_ERROR_OUT_OF_HOST_MEMORY;
		for (i = 0; i < *n; i++)
			(*groups)[i].sType =
			    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GROUP_PROPERTIES;
		r = d->calls.EnumeratePhysicalDeviceGroups(d->real, n, *groups);
	} while (r == VK_INCOMPLETE);
	if (r != VK_SUCCESS) {
		free(*groups);
		*groups = NULL;
		*n = 0;
	}
	return r;
}

/* Everything that there is: groups, with our cards in them, the best first */
static VkResult
all_groups(struct instance *in, bool alone, VkPhysicalDeviceGroupProperties
    **all, uint32_t *n)
{
	VkPhysicalDeviceGroupProperties *part, *more, one;
	VkPhysicalDevice *cards;
	VkResult r, why = VK_SUCCESS;
	uint32_t count, i, k;
	bool any = false;
	int d;

	*all = calloc(1, sizeof(**all));
	*n = 0;
	if (*all == NULL)
		return VK_ERROR_OUT_OF_HOST_MEMORY;
	for (d = 0; d < in->ndrivers; d++) {
		part = NULL;
		if (alone) {
			r = driver_cards(&in->drivers[d], &cards, &count);
			if (r == VK_SUCCESS)
				part = calloc(count + 1, sizeof(*part));
			for (i = 0; part != NULL && i < count; i++) {
				part[i].physicalDeviceCount = 1;
				part[i].physicalDevices[0] = cards[i];
			}
			free(cards);
		} else
			r = driver_groups(&in->drivers[d], &part, &count);
		if (r != VK_SUCCESS) {
			why = r;	/* the others may still work */
			continue;
		}
		more = part == NULL ? NULL : realloc(*all, (*n + count + 1) *
		    sizeof(**all));
		if (more == NULL) {
			free(part);
			goto full;
		}
		*all = more;
		any = true;
		for (i = 0; i < count; i++) {
			one = part[i];
			for (k = 0; k < one.physicalDeviceCount; k++) {
				one.physicalDevices[k] = (VkPhysicalDevice)
				    physical_get(&in->drivers[d],
				    one.physicalDevices[k]);
				if (one.physicalDevices[k] == NULL) {
					free(part);
					goto full;
				}
			}
			for (k = (*n)++; k > 0 && PHYSICAL((*all)[k - 1].
			    physicalDevices[0])->rank > PHYSICAL(one.
			    physicalDevices[0])->rank; k--)
				(*all)[k] = (*all)[k - 1];
			(*all)[k] = one;
		}
		free(part);
	}
	if (any || why == VK_SUCCESS)
		return VK_SUCCESS;
	free(*all);
	*all = NULL;
	return why;
full:
	free(*all);
	*all = NULL;
	return VK_ERROR_OUT_OF_HOST_MEMORY;
}

SHOWN VkResult VKAPI_CALL
vkEnumeratePhysicalDevices(VkInstance instance, uint32_t *count,
    VkPhysicalDevice *devices)
{
	struct instance *in = ours(instance);
	VkPhysicalDeviceGroupProperties *all;
	uint32_t n, i, room = *count;
	VkResult r;

	pthread_mutex_lock(&in->lock);
	r = all_groups(in, true, &all, &n);
	pthread_mutex_unlock(&in->lock);
	if (r != VK_SUCCESS)
		return r;
	if (devices != NULL) {
		for (i = 0; i < n && i < room; i++)
			devices[i] = all[i].physicalDevices[0];
		*count = i;
		if (i < n)
			r = VK_INCOMPLETE;
	} else
		*count = n;
	free(all);
	return r;
}

SHOWN VkResult VKAPI_CALL
vkEnumeratePhysicalDeviceGroups(VkInstance instance, uint32_t *count,
    VkPhysicalDeviceGroupProperties *groups)
{
	struct instance *in = ours(instance);
	VkPhysicalDeviceGroupProperties *all;
	uint32_t n, i, room = *count;
	VkResult r;

	pthread_mutex_lock(&in->lock);
	r = all_groups(in, false, &all, &n);
	pthread_mutex_unlock(&in->lock);
	if (r != VK_SUCCESS)
		return r;
	if (groups != NULL) {
		for (i = 0; i < n && i < room; i++) {
			all[i].sType = groups[i].sType;
			all[i].pNext = groups[i].pNext;
			groups[i] = all[i];
		}
		*count = i;
		if (i < n)
			r = VK_INCOMPLETE;
	} else
		*count = n;
	free(all);
	return r;
}

SHOWN VkResult VKAPI_CALL
vkGetPhysicalDeviceToolProperties(VkPhysicalDevice physicalDevice,
    uint32_t *count, VkPhysicalDeviceToolProperties *tools)
{
	const struct physical *p = PHYSICAL(physicalDevice);

	if (!HAS(p->calls, GetPhysicalDeviceToolProperties)) {
		*count = 0;	/* it doesn't know of any */
		return VK_SUCCESS;
	}
	return p->calls->GetPhysicalDeviceToolProperties(p->real, count, tools);
}

/* ---- Devices ---- */

/* The driver has to get its own cards in a group, but what the program gave us
 * can't be changed. So everything up to there is copied. */
static VkResult
group_copy(const VkDeviceCreateInfo *info, const void **list,
    VkBaseOutStructure **copies)
{
	const VkBaseInStructure *at;
	VkBaseOutStructure *copy, **to = copies;
	VkDeviceGroupDeviceCreateInfo *group;
	VkPhysicalDevice *cards;
	size_t size;
	uint32_t i;

	*copies = NULL;
	*list = info->pNext;
	for (at = info->pNext; at != NULL; at = at->pNext)
		if (at->sType ==
		    VK_STRUCTURE_TYPE_DEVICE_GROUP_DEVICE_CREATE_INFO)
			break;
	if (at == NULL || ((const VkDeviceGroupDeviceCreateInfo *)at)->
	    physicalDeviceCount == 0)
		return VK_SUCCESS;
	for (at = info->pNext; ; at = at->pNext) {
		for (i = 0; part_sizes[i].size != 0; i++)
			if (part_sizes[i].type == at->sType)
				break;
		size = part_sizes[i].size;
		if (size == 0) {
			fprintf(stderr, "vulkan: a group of cards can't be used "
			    "together with structure %d\n", at->sType);
			return VK_ERROR_INITIALIZATION_FAILED;
		}
		i = at->sType ==
		    VK_STRUCTURE_TYPE_DEVICE_GROUP_DEVICE_CREATE_INFO ?
		    ((const VkDeviceGroupDeviceCreateInfo *)at)->
		    physicalDeviceCount : 0;
		/* The list of cards comes behind the group. */
		copy = malloc(size + i * sizeof(*cards));
		if (copy == NULL)
			return VK_ERROR_OUT_OF_HOST_MEMORY;
		memcpy(copy, at, size);
		copy->pNext = NULL;
		*to = copy;
		to = &copy->pNext;
		if (i > 0)
			break;
	}
	group = (VkDeviceGroupDeviceCreateInfo *)copy;
	cards = (VkPhysicalDevice *)(group + 1);
	for (i = 0; i < group->physicalDeviceCount; i++)
		cards[i] = PHYSICAL(group->pPhysicalDevices[i])->real;
	group->pPhysicalDevices = cards;
	*list = *copies;
	return VK_SUCCESS;
}

/* Everything of a device leads to its functions. */
static void
mark(const void *handle, const struct device *d)
{
	uintptr_t word;

	memcpy(&word, handle, sizeof(word));
	if ((word & 0xffffffff) != MAGIC && word != (uintptr_t)d)
		complain("%s: its driver doesn't leave room for the loader",
		    d->driver->library->file);
	*(const struct device **)(uintptr_t)handle = d;
}

SHOWN VkResult VKAPI_CALL
vkCreateDevice(VkPhysicalDevice physicalDevice, const VkDeviceCreateInfo *asked,
    const VkAllocationCallbacks *allocator, VkDevice *device)
{
	const struct physical *p = PHYSICAL(physicalDevice);
	VkDeviceCreateInfo info = *asked;
	VkBaseOutStructure *copies, *next;
	const void *rest = NULL;
	struct device *d = calloc(1, sizeof(*d));
	VkResult r;

	if (d == NULL)
		return VK_ERROR_OUT_OF_HOST_MEMORY;
	d->driver = p->driver;
	d->get = (PFN_vkGetDeviceProcAddr)p->driver->library->get(
	    p->driver->real, "vkGetDeviceProcAddr");
	/* These are from when devices had layers of their own. */
	info.enabledLayerCount = 0;
	info.ppEnabledLayerNames = NULL;
	r = d->get == NULL ? VK_ERROR_INITIALIZATION_FAILED :
	    group_copy(asked, &info.pNext, &copies);
	if (d->get == NULL)
		copies = NULL;
	if (r == VK_SUCCESS && copies != NULL) {
		/* What comes after the group stays as it is. */
		const VkBaseInStructure *at = asked->pNext;

		for (next = copies; next->pNext != NULL; next = next->pNext)
			at = at->pNext;
		rest = at->pNext;
		next->pNext = (VkBaseOutStructure *)(uintptr_t)rest;
	}
	if (r == VK_SUCCESS)
		r = p->calls->CreateDevice(p->real, &info, allocator, device);
	for (; copies != NULL && (const void *)copies != rest; copies = next) {
		next = copies->pNext;
		free(copies);
	}
	if (r != VK_SUCCESS) {
		free(d);
		return r;
	}
	fill(&d->calls, true, (PFN_vkVoidFunction (VKAPI_CALL *)(void *,
	    const char *))d->get, *device);
	mark(*device, d);
	return VK_SUCCESS;
}

SHOWN void VKAPI_CALL
vkDestroyDevice(VkDevice device, const VkAllocationCallbacks *allocator)
{
	struct device *d;

	if (device == VK_NULL_HANDLE)
		return;
	d = (struct device *)(uintptr_t)DEVICE(device);
	d->calls.DestroyDevice(device, allocator);
	free(d);
}

SHOWN void VKAPI_CALL
vkGetDeviceQueue(VkDevice device, uint32_t family, uint32_t index,
    VkQueue *queue)
{
	const struct device *d = (const struct device *)DEVICE(device);

	d->calls.GetDeviceQueue(device, family, index, queue);
	if (*queue != VK_NULL_HANDLE)
		mark(*queue, d);
}

SHOWN void VKAPI_CALL
vkGetDeviceQueue2(VkDevice device, const VkDeviceQueueInfo2 *info,
    VkQueue *queue)
{
	const struct device *d = (const struct device *)DEVICE(device);

	d->calls.GetDeviceQueue2(device, info, queue);
	if (*queue != VK_NULL_HANDLE)
		mark(*queue, d);
}

SHOWN VkResult VKAPI_CALL
vkAllocateCommandBuffers(VkDevice device,
    const VkCommandBufferAllocateInfo *info, VkCommandBuffer *buffers)
{
	const struct device *d = (const struct device *)DEVICE(device);
	VkResult r = d->calls.AllocateCommandBuffers(device, info, buffers);
	uint32_t i;

	for (i = 0; r == VK_SUCCESS && i < info->commandBufferCount; i++)
		mark(buffers[i], d);
	return r;
}

VkResult VKAPI_CALL
vkCreateExternalComputeQueueNV(VkDevice device,
    const VkExternalComputeQueueCreateInfoNV *info,
    const VkAllocationCallbacks *allocator, VkExternalComputeQueueNV *queue)
{
	const struct device *d = (const struct device *)DEVICE(device);
	VkResult r = d->calls.CreateExternalComputeQueueNV(device, info,
	    allocator, queue);

	if (r == VK_SUCCESS)
		mark(*queue, d);
	return r;
}

/* ---- Surfaces ---- */

static struct surface *
our_surface(VkSurfaceKHR surface)
{
	return (struct surface *)(uintptr_t)surface;
}

/* Does the driver want to make them itself? */
static bool
makes_surfaces(const struct driver *d)
{
	return d->library->interface >= 3 && HAS(&d->calls, DestroySurfaceKHR);
}

/* What a driver gets instead of ours: nothing if it can't draw there. */
static VkSurfaceKHR
real_surface(const struct driver *d, VkSurfaceKHR surface)
{
	if (surface == VK_NULL_HANDLE || !makes_surfaces(d))
		return surface;
	return our_surface(surface)->real[d->number];
}

VkResult
surface_create(VkInstance instance, const void *info,
    const VkAllocationCallbacks *allocator, VkSurfaceKHR *surface, size_t place)
{
	struct instance *in = ours(instance);
	struct surface *s = calloc(1, sizeof(*s) + (size_t)in->ndrivers *
	    sizeof(s->real[0]));
	const VkBaseInStructure *kind = info;
	PFN_vkCreateHeadlessSurfaceEXT create;	/* like all the others */
	VkResult r = VK_ERROR_EXTENSION_NOT_PRESENT, one;
	bool any = false;
	int i;

	if (s == NULL)
		return VK_ERROR_OUT_OF_HOST_MEMORY;
	if (kind->sType == VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR) {
		const VkWaylandSurfaceCreateInfoKHR *w = info;

		s->as.wayland.display = w->display;
		s->as.wayland.surface = w->surface;
		s->as.system = ON_WAYLAND;
	} else if (kind->sType ==
	    VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR) {
		const VkXcbSurfaceCreateInfoKHR *x = info;

		s->as.xcb.connection = x->connection;
		s->as.xcb.window = x->window;
		s->as.system = ON_XCB;
	} else if (kind->sType ==
	    VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR) {
		const VkXlibSurfaceCreateInfoKHR *x = info;

		s->as.xlib.display = x->dpy;
		s->as.xlib.window = x->window;
		s->as.system = ON_XLIB;
	} else if (kind->sType ==
	    VK_STRUCTURE_TYPE_DISPLAY_SURFACE_CREATE_INFO_KHR) {
		const VkDisplaySurfaceCreateInfoKHR *d = info;

		s->as.display.mode = d->displayMode;
		s->as.display.plane = d->planeIndex;
		s->as.display.stack = d->planeStackIndex;
		s->as.display.transform = d->transform;
		s->as.display.alpha = d->globalAlpha;
		s->as.display.alpha_mode = d->alphaMode;
		s->as.display.size = d->imageExtent;
		s->as.system = ON_DISPLAY;
	} else
		s->as.system = ON_NOTHING;
	for (i = 0; i < in->ndrivers; i++) {
		const struct driver *d = &in->drivers[i];

		if (!makes_surfaces(d)) {
			/* If it can use ours, it has this function. */
			any |= HAS(&d->calls, GetPhysicalDeviceSurfaceSupportKHR);
			continue;
		}
		memcpy(&create, (const uint8_t *)&d->calls + place,
		    sizeof(create));
		if (!has(&create))
			continue;
		one = create(d->real, info, allocator, &s->real[i]);
		if (one == VK_SUCCESS)
			any = true;
		else {
			s->real[i] = VK_NULL_HANDLE;
			r = one;
		}
	}
	if (!any) {
		free(s);
		return r;
	}
	*surface = (VkSurfaceKHR)(uintptr_t)s;
	return VK_SUCCESS;
}

SHOWN void VKAPI_CALL
vkDestroySurfaceKHR(VkInstance instance, VkSurfaceKHR surface,
    const VkAllocationCallbacks *allocator)
{
	struct instance *in = ours(instance);
	struct surface *s = our_surface(surface);
	int i;

	if (s == NULL)
		return;
	for (i = 0; i < in->ndrivers; i++)
		if (s->real[i] != VK_NULL_HANDLE)
			in->drivers[i].calls.DestroySurfaceKHR(
			    in->drivers[i].real, s->real[i], allocator);
	free(s);
}

SHOWN VkResult VKAPI_CALL
vkGetPhysicalDeviceSurfaceSupportKHR(VkPhysicalDevice physicalDevice,
    uint32_t family, VkSurfaceKHR surface, VkBool32 *supported)
{
	const struct physical *p = PHYSICAL(physicalDevice);
	VkSurfaceKHR real = real_surface(p->driver, surface);

	if (real == VK_NULL_HANDLE || !HAS(p->calls,
	    GetPhysicalDeviceSurfaceSupportKHR)) {
		*supported = VK_FALSE;
		return VK_SUCCESS;
	}
	return p->calls->GetPhysicalDeviceSurfaceSupportKHR(p->real, family,
	    real, supported);
}

/* All others are only for those that said yes to that. */
#define REAL_SURFACE(real, driver, surface) \
	VkSurfaceKHR real = real_surface(driver, surface); \
	if (real == VK_NULL_HANDLE && (surface) != VK_NULL_HANDLE) \
		return VK_ERROR_SURFACE_LOST_KHR

SHOWN VkResult VKAPI_CALL
vkGetPhysicalDeviceSurfaceCapabilitiesKHR(VkPhysicalDevice physicalDevice,
    VkSurfaceKHR surface, VkSurfaceCapabilitiesKHR *capabilities)
{
	const struct physical *p = PHYSICAL(physicalDevice);
	REAL_SURFACE(real, p->driver, surface);

	return p->calls->GetPhysicalDeviceSurfaceCapabilitiesKHR(p->real, real,
	    capabilities);
}

SHOWN VkResult VKAPI_CALL
vkGetPhysicalDeviceSurfaceFormatsKHR(VkPhysicalDevice physicalDevice,
    VkSurfaceKHR surface, uint32_t *count, VkSurfaceFormatKHR *formats)
{
	const struct physical *p = PHYSICAL(physicalDevice);
	REAL_SURFACE(real, p->driver, surface);

	return p->calls->GetPhysicalDeviceSurfaceFormatsKHR(p->real, real,
	    count, formats);
}

SHOWN VkResult VKAPI_CALL
vkGetPhysicalDeviceSurfacePresentModesKHR(VkPhysicalDevice physicalDevice,
    VkSurfaceKHR surface, uint32_t *count, VkPresentModeKHR *modes)
{
	const struct physical *p = PHYSICAL(physicalDevice);
	REAL_SURFACE(real, p->driver, surface);

	return p->calls->GetPhysicalDeviceSurfacePresentModesKHR(p->real, real,
	    count, modes);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceSurfaceCapabilities2EXT(VkPhysicalDevice physicalDevice,
    VkSurfaceKHR surface, VkSurfaceCapabilities2EXT *capabilities)
{
	const struct physical *p = PHYSICAL(physicalDevice);
	REAL_SURFACE(real, p->driver, surface);

	return p->calls->GetPhysicalDeviceSurfaceCapabilities2EXT(p->real, real,
	    capabilities);
}

SHOWN VkResult VKAPI_CALL
vkGetPhysicalDevicePresentRectanglesKHR(VkPhysicalDevice physicalDevice,
    VkSurfaceKHR surface, uint32_t *count, VkRect2D *rects)
{
	const struct physical *p = PHYSICAL(physicalDevice);
	REAL_SURFACE(real, p->driver, surface);

	return p->calls->GetPhysicalDevicePresentRectanglesKHR(p->real, real,
	    count, rects);
}

SHOWN VkResult VKAPI_CALL
vkGetPhysicalDeviceSurfaceCapabilities2KHR(VkPhysicalDevice physicalDevice,
    const VkPhysicalDeviceSurfaceInfo2KHR *asked,
    VkSurfaceCapabilities2KHR *capabilities)
{
	const struct physical *p = PHYSICAL(physicalDevice);
	VkPhysicalDeviceSurfaceInfo2KHR info = *asked;
	REAL_SURFACE(real, p->driver, asked->surface);

	info.surface = real;
	return p->calls->GetPhysicalDeviceSurfaceCapabilities2KHR(p->real,
	    &info, capabilities);
}

SHOWN VkResult VKAPI_CALL
vkGetPhysicalDeviceSurfaceFormats2KHR(VkPhysicalDevice physicalDevice,
    const VkPhysicalDeviceSurfaceInfo2KHR *asked, uint32_t *count,
    VkSurfaceFormat2KHR *formats)
{
	const struct physical *p = PHYSICAL(physicalDevice);
	VkPhysicalDeviceSurfaceInfo2KHR info = *asked;
	REAL_SURFACE(real, p->driver, asked->surface);

	info.surface = real;
	return p->calls->GetPhysicalDeviceSurfaceFormats2KHR(p->real, &info,
	    count, formats);
}

SHOWN VkResult VKAPI_CALL
vkGetDeviceGroupSurfacePresentModesKHR(VkDevice device, VkSurfaceKHR surface,
    VkDeviceGroupPresentModeFlagsKHR *modes)
{
	const struct device *d = (const struct device *)DEVICE(device);
	REAL_SURFACE(real, d->driver, surface);

	return d->calls.GetDeviceGroupSurfacePresentModesKHR(device, real,
	    modes);
}

SHOWN VkResult VKAPI_CALL
vkCreateSwapchainKHR(VkDevice device, const VkSwapchainCreateInfoKHR *asked,
    const VkAllocationCallbacks *allocator, VkSwapchainKHR *swapchain)
{
	const struct device *d = (const struct device *)DEVICE(device);
	VkSwapchainCreateInfoKHR info = *asked;
	REAL_SURFACE(real, d->driver, asked->surface);

	info.surface = real;
	return d->calls.CreateSwapchainKHR(device, &info, allocator, swapchain);
}

SHOWN VkResult VKAPI_CALL
vkCreateSharedSwapchainsKHR(VkDevice device, uint32_t count,
    const VkSwapchainCreateInfoKHR *asked,
    const VkAllocationCallbacks *allocator, VkSwapchainKHR *swapchains)
{
	const struct device *d = (const struct device *)DEVICE(device);
	VkSwapchainCreateInfoKHR *info = calloc(count + 1, sizeof(*info));
	VkResult r;
	uint32_t i;

	if (info == NULL)
		return VK_ERROR_OUT_OF_HOST_MEMORY;
	for (i = 0; i < count; i++) {
		info[i] = asked[i];
		info[i].surface = real_surface(d->driver, asked[i].surface);
	}
	r = d->calls.CreateSharedSwapchainsKHR(device, count, info, allocator,
	    swapchains);
	free(info);
	return r;
}

/* ---- Reports of mistakes ---- */

/* A program gives a function to call. Every driver has to know it. */
static VkResult
reporter_create(VkInstance instance, const void *info,
    const VkAllocationCallbacks *allocator, uint64_t *out, bool utils)
{
	struct instance *in = ours(instance);
	struct reporter *s = calloc((size_t)in->ndrivers + 1,
	    sizeof(s->real[0]));
	VkResult r = VK_ERROR_EXTENSION_NOT_PRESENT, one;
	bool any = false;
	int i;

	if (s == NULL)
		return VK_ERROR_OUT_OF_HOST_MEMORY;
	for (i = 0; i < in->ndrivers; i++) {
		const struct driver *d = &in->drivers[i];
		VkDebugUtilsMessengerEXT messenger = VK_NULL_HANDLE;
		VkDebugReportCallbackEXT callback = VK_NULL_HANDLE;

		if (utils ? !HAS(&d->calls, CreateDebugUtilsMessengerEXT) :
		    !HAS(&d->calls, CreateDebugReportCallbackEXT))
			continue;
		one = utils ? d->calls.CreateDebugUtilsMessengerEXT(d->real,
		    info, allocator, &messenger) :
		    d->calls.CreateDebugReportCallbackEXT(d->real, info,
		    allocator, &callback);
		if (one == VK_SUCCESS)
			any = true;
		else
			r = one;
		s->real[i] = one != VK_SUCCESS ? 0 : utils ?
		    (uint64_t)(uintptr_t)messenger :
		    (uint64_t)(uintptr_t)callback;
	}
	if (!any) {
		free(s);
		return r;
	}
	*out = (uint64_t)(uintptr_t)s;
	return VK_SUCCESS;
}

VkResult VKAPI_CALL
vkCreateDebugUtilsMessengerEXT(VkInstance instance,
    const VkDebugUtilsMessengerCreateInfoEXT *info,
    const VkAllocationCallbacks *allocator, VkDebugUtilsMessengerEXT *messenger)
{
	uint64_t made = 0;
	VkResult r = reporter_create(instance, info, allocator, &made, true);

	*messenger = (VkDebugUtilsMessengerEXT)(uintptr_t)made;
	return r;
}

VkResult VKAPI_CALL
vkCreateDebugReportCallbackEXT(VkInstance instance,
    const VkDebugReportCallbackCreateInfoEXT *info,
    const VkAllocationCallbacks *allocator, VkDebugReportCallbackEXT *callback)
{
	uint64_t made = 0;
	VkResult r = reporter_create(instance, info, allocator, &made, false);

	*callback = (VkDebugReportCallbackEXT)(uintptr_t)made;
	return r;
}

void VKAPI_CALL
vkDestroyDebugUtilsMessengerEXT(VkInstance instance,
    VkDebugUtilsMessengerEXT messenger, const VkAllocationCallbacks *allocator)
{
	struct reporter *s = (struct reporter *)(uintptr_t)messenger;
	int i;

	for (i = 0; s != NULL && i < ours(instance)->ndrivers; i++)
		if (s->real[i] != 0)
			ours(instance)->drivers[i].calls.
			    DestroyDebugUtilsMessengerEXT(ours(instance)->
			    drivers[i].real, (VkDebugUtilsMessengerEXT)
			    (uintptr_t)s->real[i], allocator);
	free(s);
}

void VKAPI_CALL
vkDestroyDebugReportCallbackEXT(VkInstance instance,
    VkDebugReportCallbackEXT callback, const VkAllocationCallbacks *allocator)
{
	struct reporter *s = (struct reporter *)(uintptr_t)callback;
	int i;

	for (i = 0; s != NULL && i < ours(instance)->ndrivers; i++)
		if (s->real[i] != 0)
			ours(instance)->drivers[i].calls.
			    DestroyDebugReportCallbackEXT(ours(instance)->
			    drivers[i].real, (VkDebugReportCallbackEXT)
			    (uintptr_t)s->real[i], allocator);
	free(s);
}

/* A program's own message goes to the same functions, so one driver is enough:
 * otherwise it would come more than once. */
void VKAPI_CALL
vkSubmitDebugUtilsMessageEXT(VkInstance instance,
    VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT types,
    const VkDebugUtilsMessengerCallbackDataEXT *data)
{
	const struct driver *d = ours(instance)->drivers;
	int i;

	for (i = 0; i < ours(instance)->ndrivers; i++)
		if (HAS(&d[i].calls, SubmitDebugUtilsMessageEXT)) {
			d[i].calls.SubmitDebugUtilsMessageEXT(d[i].real,
			    severity, types, data);
			return;
		}
}

void VKAPI_CALL
vkDebugReportMessageEXT(VkInstance instance, VkDebugReportFlagsEXT flags,
    VkDebugReportObjectTypeEXT type, uint64_t object, size_t location,
    int32_t code, const char *layer, const char *message)
{
	const struct driver *d = ours(instance)->drivers;
	int i;

	for (i = 0; i < ours(instance)->ndrivers; i++)
		if (HAS(&d[i].calls, DebugReportMessageEXT)) {
			d[i].calls.DebugReportMessageEXT(d[i].real, flags, type,
			    object, location, code, layer, message);
			return;
		}
}

/* Names can be given to anything, also to what's ours. */
static uint64_t
real_object(const struct device *d, bool instance, bool physical, bool surface,
    uint64_t object)
{
	if (instance)
		return (uint64_t)(uintptr_t)d->driver->real;
	if (physical)
		return (uint64_t)(uintptr_t)PHYSICAL((uintptr_t)object)->real;
	if (surface)
		return (uint64_t)(uintptr_t)real_surface(d->driver,
		    (VkSurfaceKHR)(uintptr_t)object);
	return object;
}

static uint64_t
real_named(const struct device *d, VkObjectType type, uint64_t object)
{
	return real_object(d, type == VK_OBJECT_TYPE_INSTANCE, type ==
	    VK_OBJECT_TYPE_PHYSICAL_DEVICE, type == VK_OBJECT_TYPE_SURFACE_KHR,
	    object);
}

static uint64_t
real_marked(const struct device *d, VkDebugReportObjectTypeEXT type,
    uint64_t object)
{
	return real_object(d, type == VK_DEBUG_REPORT_OBJECT_TYPE_INSTANCE_EXT,
	    type == VK_DEBUG_REPORT_OBJECT_TYPE_PHYSICAL_DEVICE_EXT, type ==
	    VK_DEBUG_REPORT_OBJECT_TYPE_SURFACE_KHR_EXT, object);
}

VkResult VKAPI_CALL
vkSetDebugUtilsObjectNameEXT(VkDevice device,
    const VkDebugUtilsObjectNameInfoEXT *asked)
{
	const struct device *d = (const struct device *)DEVICE(device);
	VkDebugUtilsObjectNameInfoEXT info = *asked;

	info.objectHandle = real_named(d, info.objectType, info.objectHandle);
	return d->calls.SetDebugUtilsObjectNameEXT(device, &info);
}

VkResult VKAPI_CALL
vkSetDebugUtilsObjectTagEXT(VkDevice device,
    const VkDebugUtilsObjectTagInfoEXT *asked)
{
	const struct device *d = (const struct device *)DEVICE(device);
	VkDebugUtilsObjectTagInfoEXT info = *asked;

	info.objectHandle = real_named(d, info.objectType, info.objectHandle);
	return d->calls.SetDebugUtilsObjectTagEXT(device, &info);
}

VkResult VKAPI_CALL
vkDebugMarkerSetObjectNameEXT(VkDevice device,
    const VkDebugMarkerObjectNameInfoEXT *asked)
{
	const struct device *d = (const struct device *)DEVICE(device);
	VkDebugMarkerObjectNameInfoEXT info = *asked;

	info.object = real_marked(d, info.objectType, info.object);
	return d->calls.DebugMarkerSetObjectNameEXT(device, &info);
}

VkResult VKAPI_CALL
vkDebugMarkerSetObjectTagEXT(VkDevice device,
    const VkDebugMarkerObjectTagInfoEXT *asked)
{
	const struct device *d = (const struct device *)DEVICE(device);
	VkDebugMarkerObjectTagInfoEXT info = *asked;

	info.object = real_marked(d, info.objectType, info.object);
	return d->calls.DebugMarkerSetObjectTagEXT(device, &info);
}
