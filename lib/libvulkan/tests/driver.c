/* SPDX-License-Identifier: 0BSD */
/* A driver that can't draw, for testing the loader. How it's built says what
 * kind it is:
 *	INTERFACE	how it speaks with the loader; 0 and 1 are the first ones
 *	TYPE		of its cards, of which there are CARDS
 *	OLD		it's from before Vulkan 1.1
 *	REFUSE		it wants a newer loader
 *	BROKEN		it can't start
 * It stops the program if it gets something that isn't its own. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VK_USE_PLATFORM_WAYLAND_KHR
#include "../vulkan/vulkan.h"

#ifndef INTERFACE
#define INTERFACE 7
#endif
#ifndef TYPE
#define TYPE VK_PHYSICAL_DEVICE_TYPE_CPU
#endif
#ifndef CARDS
#define CARDS 1
#endif

#define CHECK(x) do { if (!(x)) { \
	fprintf(stderr, "driver, line %d: %s\n", __LINE__, #x); abort(); \
} } while (0)
#define EXPORT __attribute__((visibility("default")))
#define MINE 0x6d696e65

/* What handles lead to begins with this, as drivers have to do it. */
struct thing {
	uintptr_t word;
	uint32_t mine, number;
};
static struct thing cards[CARDS], instance, queue, buffers[4];

__attribute__((constructor)) static void
prepare(void)
{
	uint32_t i;

	instance.mine = MINE;
	for (i = 0; i < CARDS; i++) {
		cards[i].mine = MINE;
		cards[i].number = i;
	}
}

static void
check(const void *handle, const struct thing *from, size_t n)
{
	const struct thing *t = handle;

	CHECK(t >= from && t < from + n && t->mine == MINE);
}
#define IS_INSTANCE(h) check(h, &instance, 1)
#define IS_CARD(h) check(h, cards, CARDS)

static VkResult
list(uint32_t *count, uint32_t n, uint32_t *room)
{
	*room = *count < n ? *count : n;
	*count = *room;
	return *room < n ? VK_INCOMPLETE : VK_SUCCESS;
}

static VkResult
extensions(const char *layer, uint32_t *count, VkExtensionProperties *to)
{
	static const VkExtensionProperties all[] = {
		{ "VK_KHR_surface", 25 }, { "VK_KHR_wayland_surface", 6 },
		{ "VK_EXT_debug_utils", 2 }, { "VK_EXT_debug_report", 9 },
		{ "VK_TEST_never_heard_of_it", 1 },
#ifndef OLD
		{ "VK_KHR_device_group_creation", 1 },
#endif
	};
	uint32_t i, room, n = sizeof(all) / sizeof(*all);
	VkResult r;

	CHECK(layer == NULL);
	if (to == NULL) {
		*count = n;
		return VK_SUCCESS;
	}
	r = list(count, n, &room);
	for (i = 0; i < room; i++)
		to[i] = all[i];
	return r;
}

static VkResult
create_instance(const VkInstanceCreateInfo *info,
    const VkAllocationCallbacks *a, VkInstance *to)
{
	uint32_t i;

	(void)a;
	CHECK(info->enabledLayerCount == 0);
	CHECK(info->flags == 0);
	for (i = 0; i < info->enabledExtensionCount; i++)
		CHECK(strcmp(info->ppEnabledExtensionNames[i],
		    "VK_KHR_portability_enumeration") != 0 &&
		    strcmp(info->ppEnabledExtensionNames[i],
		    "VK_KHR_display") != 0);
#ifdef OLD
	CHECK(info->pApplicationInfo == NULL ||
	    info->pApplicationInfo->apiVersion == VK_API_VERSION_1_0);
#else
	CHECK(info->pApplicationInfo == NULL ||
	    info->pApplicationInfo->apiVersion == VK_API_VERSION_1_3);
#endif
#ifdef BROKEN
	return VK_ERROR_INITIALIZATION_FAILED;
#endif
	*to = (VkInstance)&instance;
	return VK_SUCCESS;
}

static void
destroy_instance(VkInstance in, const VkAllocationCallbacks *a)
{
	(void)a;
	IS_INSTANCE(in);
}

static VkResult
enumerate(VkInstance in, uint32_t *count, VkPhysicalDevice *to)
{
	uint32_t i, room;
	VkResult r;

	IS_INSTANCE(in);
	if (to == NULL) {
		*count = CARDS;
		return VK_SUCCESS;
	}
	r = list(count, CARDS, &room);
	for (i = 0; i < room; i++)
		to[i] = (VkPhysicalDevice)&cards[i];
	return r;
}

static void
properties(VkPhysicalDevice card, VkPhysicalDeviceProperties *to)
{
	IS_CARD(card);
	memset(to, 0, sizeof(*to));
	to->deviceType = TYPE;
	to->deviceID = ((struct thing *)card)->number;
	snprintf(to->deviceName, sizeof(to->deviceName), "test %d.%u", TYPE,
	    to->deviceID);
}

static VkResult
device_extensions(VkPhysicalDevice card, const char *layer, uint32_t *count,
    VkExtensionProperties *to)
{
	(void)layer;
	(void)to;
	IS_CARD(card);
	*count = 0;
	return VK_SUCCESS;
}

#ifndef OLD
/* All its cards in one group */
static VkResult
groups(VkInstance in, uint32_t *count, VkPhysicalDeviceGroupProperties *to)
{
	uint32_t i;

	IS_INSTANCE(in);
	if (to != NULL) {
		CHECK(*count >= 1 && to->sType ==
		    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GROUP_PROPERTIES);
		to->physicalDeviceCount = CARDS;
		to->subsetAllocation = VK_TRUE;
		for (i = 0; i < CARDS; i++)
			to->physicalDevices[i] = (VkPhysicalDevice)&cards[i];
	}
	*count = 1;
	return VK_SUCCESS;
}

static VkResult
version(uint32_t *to)
{
	*to = VK_API_VERSION_1_3;
	return VK_SUCCESS;
}
#endif

/* ---- Devices ---- */

static VkResult
create_device(VkPhysicalDevice card, const VkDeviceCreateInfo *info,
    const VkAllocationCallbacks *a, VkDevice *to)
{
	const VkBaseInStructure *at;
	const VkDeviceGroupDeviceCreateInfo *group;
	struct thing *d = calloc(1, sizeof(*d));
	uint32_t i, features = 0;

	(void)a;
	IS_CARD(card);
	CHECK(d != NULL);
	CHECK(info->enabledLayerCount == 0);
	for (at = info->pNext; at != NULL; at = at->pNext) {
		group = (const VkDeviceGroupDeviceCreateInfo *)at;
		if (at->sType ==
		    VK_STRUCTURE_TYPE_DEVICE_GROUP_DEVICE_CREATE_INFO)
			for (i = 0; i < group->physicalDeviceCount; i++)
				IS_CARD(group->pPhysicalDevices[i]);
		else {
			CHECK(((const VkPhysicalDeviceVulkan11Features *)at)->
			    shaderDrawParameters == VK_TRUE || at->sType !=
			    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES);
			features++;
		}
	}
	d->word = 0x01cdc0de;
	/* So that a test can see that everything came through */
	d->number = features;
	d->mine = MINE;
	*to = (VkDevice)d;
	return VK_SUCCESS;
}

static void
destroy_device(VkDevice device, const VkAllocationCallbacks *a)
{
	(void)a;
	CHECK(((struct thing *)device)->mine == MINE);
	free(device);
}

static void
get_queue(VkDevice device, uint32_t family, uint32_t index, VkQueue *to)
{
	(void)family;
	(void)index;
	CHECK(((struct thing *)device)->mine == MINE);
	if (queue.mine == 0)
		queue.word = 0x01cdc0de;
	queue.mine = MINE;
	*to = (VkQueue)&queue;
}

static VkResult
queue_wait(VkQueue q)
{
	check(q, &queue, 1);
	return VK_NOT_READY;	/* to see that it arrived */
}

static VkResult
allocate(VkDevice device, const VkCommandBufferAllocateInfo *info,
    VkCommandBuffer *to)
{
	uint32_t i;

	(void)device;
	for (i = 0; i < info->commandBufferCount; i++) {
		buffers[i].word = 0x01cdc0de;
		buffers[i].mine = MINE;
		to[i] = (VkCommandBuffer)&buffers[i];
	}
	return VK_SUCCESS;
}

static VkResult
buffer_end(VkCommandBuffer buffer)
{
	check(buffer, buffers, 4);
	return VK_EVENT_SET;
}

/* It only knows this by the older one of its names. */
static void
trim(VkDevice device, VkCommandPool pool, VkCommandPoolTrimFlags flags)
{
	(void)pool;
	(void)flags;
	((struct thing *)device)->number = 77;
}

static VkResult
name_object(VkDevice device, const VkDebugUtilsObjectNameInfoEXT *info)
{
	void *object = (void *)(uintptr_t)info->objectHandle;

	(void)device;
	if (info->objectType == VK_OBJECT_TYPE_INSTANCE)
		IS_INSTANCE(object);
	else if (info->objectType == VK_OBJECT_TYPE_PHYSICAL_DEVICE)
		IS_CARD(object);
	else if (info->objectType == VK_OBJECT_TYPE_SURFACE_KHR)
#if INTERFACE >= 3
		CHECK(info->objectHandle == 0x5000);
#else
		CHECK(*(const int *)object == 1);
#endif
	else
		CHECK(info->objectHandle == 1234);
	return VK_EVENT_RESET;
}

/* ---- Windows ---- */

/* A driver of the third interface makes its own. Those before get ours, which
 * says first that it's for Wayland. */
static void
check_surface(VkSurfaceKHR surface)
{
#if INTERFACE >= 3
	CHECK((uintptr_t)surface == 0x5000);
#else
	const struct { int system; void *display, *surface; } *s =
	    (const void *)surface;

	CHECK(s->system == 1 && s->display == (void *)0x11 && s->surface ==
	    (void *)0x22);
#endif
}

#if INTERFACE >= 3
static int surfaces;

static VkResult
create_surface(VkInstance in, const VkWaylandSurfaceCreateInfoKHR *info,
    const VkAllocationCallbacks *a, VkSurfaceKHR *to)
{
	(void)a;
	IS_INSTANCE(in);
	CHECK(info->display == (void *)0x11 && info->surface == (void *)0x22);
	surfaces++;
	*to = (VkSurfaceKHR)0x5000;
	return VK_SUCCESS;
}

static void
destroy_surface(VkInstance in, VkSurfaceKHR surface,
    const VkAllocationCallbacks *a)
{
	(void)a;
	IS_INSTANCE(in);
	check_surface(surface);
	CHECK(surfaces-- > 0);
}
#endif

static VkResult
surface_support(VkPhysicalDevice card, uint32_t family, VkSurfaceKHR surface,
    VkBool32 *to)
{
	IS_CARD(card);
	check_surface(surface);
	*to = family == 0;
	return VK_SUCCESS;
}

static VkResult
surface_capabilities(VkPhysicalDevice card, VkSurfaceKHR surface,
    VkSurfaceCapabilitiesKHR *to)
{
	IS_CARD(card);
	check_surface(surface);
	to->minImageCount = 3;
	return VK_SUCCESS;
}

static VkResult
create_swapchain(VkDevice device, const VkSwapchainCreateInfoKHR *info,
    const VkAllocationCallbacks *a, VkSwapchainKHR *to)
{
	(void)device;
	(void)a;
	check_surface(info->surface);
	*to = (VkSwapchainKHR)0x6000;
	return VK_SUCCESS;
}

/* ---- Reports ---- */

static PFN_vkDebugUtilsMessengerCallbackEXT report;

static VkResult
create_messenger(VkInstance in, const VkDebugUtilsMessengerCreateInfoEXT *info,
    const VkAllocationCallbacks *a, VkDebugUtilsMessengerEXT *to)
{
	(void)a;
	IS_INSTANCE(in);
	report = info->pfnUserCallback;
	*to = (VkDebugUtilsMessengerEXT)0x7000;
	return VK_SUCCESS;
}

static void
destroy_messenger(VkInstance in, VkDebugUtilsMessengerEXT messenger,
    const VkAllocationCallbacks *a)
{
	(void)a;
	IS_INSTANCE(in);
	CHECK((uintptr_t)messenger == 0x7000);
	report = NULL;
}

static void
submit(VkInstance in, VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT types,
    const VkDebugUtilsMessengerCallbackDataEXT *data)
{
	IS_INSTANCE(in);
	CHECK(report != NULL);
	report(severity, types, data, NULL);
}

/* ---- Names ---- */

static PFN_vkVoidFunction device_get(VkDevice device, const char *name);

EXPORT PFN_vkVoidFunction vk_icdGetInstanceProcAddr(VkInstance in,
    const char *name);

static PFN_vkVoidFunction
get(VkInstance in, const char *name)
{
	static const struct {
		const char *name;
		PFN_vkVoidFunction function;
		int kind;	/* 0: without an instance, 2: of a device */
	} all[] = {
#define F(name, function, kind) \
	{ "vk" #name, (PFN_vkVoidFunction)function, kind }
		F(EnumerateInstanceExtensionProperties, extensions, 0),
		F(CreateInstance, create_instance, 0),
#ifndef OLD
		F(EnumerateInstanceVersion, version, 0),
		F(EnumeratePhysicalDeviceGroups, groups, 1),
#endif
		F(DestroyInstance, destroy_instance, 1),
		F(EnumeratePhysicalDevices, enumerate, 1),
		F(GetPhysicalDeviceProperties, properties, 1),
		F(EnumerateDeviceExtensionProperties, device_extensions, 1),
		F(CreateDevice, create_device, 1),
		F(GetDeviceProcAddr, device_get, 1),
#if INTERFACE >= 3
		F(CreateWaylandSurfaceKHR, create_surface, 1),
		F(DestroySurfaceKHR, destroy_surface, 1),
#endif
		F(GetPhysicalDeviceSurfaceSupportKHR, surface_support, 1),
		F(GetPhysicalDeviceSurfaceCapabilitiesKHR,
		    surface_capabilities, 1),
		F(CreateDebugUtilsMessengerEXT, create_messenger, 1),
		F(DestroyDebugUtilsMessengerEXT, destroy_messenger, 1),
		F(SubmitDebugUtilsMessageEXT, submit, 1),
		F(DestroyDevice, destroy_device, 2),
		F(GetDeviceQueue, get_queue, 2),
		F(QueueWaitIdle, queue_wait, 2),
		F(AllocateCommandBuffers, allocate, 2),
		F(EndCommandBuffer, buffer_end, 2),
		F(TrimCommandPoolKHR, trim, 2),
		F(SetDebugUtilsObjectNameEXT, name_object, 2),
		F(CreateSwapchainKHR, create_swapchain, 2),
		F(NobodyKnowsThisTEST, buffer_end, 2),
	};
	size_t i;

	if (in != NULL)
		IS_INSTANCE(in);
	for (i = 0; i < sizeof(all) / sizeof(*all); i++)
		if (strcmp(all[i].name, name) == 0) {
#if INTERFACE == 0
			/* The first ones may not even say these. */
			if (in == NULL)
				return NULL;
#endif
			return in == NULL && all[i].kind != 0 ? NULL :
			    all[i].function;
		}
	return NULL;
}

static PFN_vkVoidFunction
device_get(VkDevice device, const char *name)
{
	CHECK(((struct thing *)device)->mine == MINE);
	return strcmp(name, "vkCreateInstance") == 0 ? NULL :
	    get((VkInstance)&instance, name);
}

#if INTERFACE == 0
EXPORT PFN_vkVoidFunction
vkGetInstanceProcAddr(VkInstance in, const char *name)
{
	return get(in, name);
}

EXPORT VkResult
vkCreateInstance(const VkInstanceCreateInfo *info,
    const VkAllocationCallbacks *a, VkInstance *to)
{
	return create_instance(info, a, to);
}

EXPORT VkResult
vkEnumerateInstanceExtensionProperties(const char *layer, uint32_t *count,
    VkExtensionProperties *to)
{
	return extensions(layer, count, to);
}
#else
#if INTERFACE >= 2
#if INTERFACE < 7
EXPORT
#else
static
#endif
VkResult
vk_icdNegotiateLoaderICDInterfaceVersion(uint32_t *with)
{
#ifdef REFUSE
	return VK_ERROR_INCOMPATIBLE_DRIVER;
#endif
	CHECK(*with >= INTERFACE);
	*with = INTERFACE;
	return VK_SUCCESS;
}
#endif

EXPORT PFN_vkVoidFunction
vk_icdGetInstanceProcAddr(VkInstance in, const char *name)
{
#if INTERFACE >= 7
	/* This one doesn't have it as a name in the library. */
	if (strcmp(name, "vk_icdNegotiateLoaderICDInterfaceVersion") == 0)
		return (PFN_vkVoidFunction)
		    vk_icdNegotiateLoaderICDInterfaceVersion;
#endif
	return get(in, name);
}
#endif
