/* SPDX-License-Identifier: 0BSD */
/* Uses everything that the loader does by itself. The drivers complain if they
 * get something wrong. Says what cards there are; with a number, it expects
 * that vkCreateInstance returns it. With one more word, it also wants drivers
 * that can't do everything. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VK_USE_PLATFORM_WAYLAND_KHR
#include "../vulkan/vulkan.h"

#define CHECK(x) do { if (!(x)) { \
	fprintf(stderr, "program, line %d: %s\n", __LINE__, #x); exit(1); \
} } while (0)
#define GET(from, of, name) PFN_vk##name name = \
	(PFN_vk##name)vkGet##from##ProcAddr(of, "vk" #name)

static int reports;
static VkInstanceCreateFlags flags;

static VkBool32 VKAPI_CALL
report(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT types,
    const VkDebugUtilsMessengerCallbackDataEXT *data, void *mine)
{
	(void)severity;
	(void)types;
	(void)mine;
	CHECK(strcmp(data->pMessage, "hello") == 0);
	reports++;
	return VK_FALSE;
}

static VkResult
start(VkInstance *in)
{
	const char *names[] = { "VK_KHR_surface", "VK_KHR_wayland_surface",
		"VK_EXT_debug_utils", "VK_KHR_portability_enumeration" };
	VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
		.apiVersion = VK_API_VERSION_1_3 };
	VkInstanceCreateInfo info = {
		.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
		.flags = flags, .pApplicationInfo = &app,
		.enabledExtensionCount = 4, .ppEnabledExtensionNames = names };

	return vkCreateInstance(&info, NULL, in);
}

/* Many at once, to see if they get in each other's way */
static void *
hurry(void *shared)
{
	VkPhysicalDevice cards[16], again[16];
	VkInstance in;
	uint32_t n, i;
	int k;

	for (k = 0; k < 200; k++) {
		CHECK(start(&in) == VK_SUCCESS);
		n = 16;
		CHECK(vkEnumeratePhysicalDevices(in, &n, cards) == VK_SUCCESS);
		vkDestroyInstance(in, NULL);
		CHECK(vkEnumeratePhysicalDevices(shared, &n, cards) ==
		    VK_SUCCESS);
		CHECK(vkEnumeratePhysicalDevices(shared, &n, again) ==
		    VK_SUCCESS);
		for (i = 0; i < n; i++)
			CHECK(cards[i] == again[i]);
	}
	return NULL;
}

static void
use(VkInstance in, VkPhysicalDevice card, VkSurfaceKHR surface)
{
	float one = 1;
	VkDeviceQueueCreateInfo queues = {
		.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
		.queueCount = 1, .pQueuePriorities = &one };
	const char *layer = "VK_LAYER_old";
	VkPhysicalDeviceVulkan12Features after = { .sType =
		VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
	VkDeviceGroupDeviceCreateInfo group = { .sType =
		VK_STRUCTURE_TYPE_DEVICE_GROUP_DEVICE_CREATE_INFO,
		.pNext = &after, .physicalDeviceCount = 1, .pPhysicalDevices =
		&card };
	VkPhysicalDeviceVulkan11Features before = { .sType =
		VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
		.pNext = &group, .shaderDrawParameters = VK_TRUE };
	VkDeviceCreateInfo info = {
		.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = &before,
		.queueCreateInfoCount = 1, .pQueueCreateInfos = &queues,
		.enabledLayerCount = 1, .ppEnabledLayerNames = &layer };
	VkCommandBufferAllocateInfo many = {
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
		.commandBufferCount = 4 };
	VkDebugUtilsObjectNameInfoEXT name = {
		.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT,
		.pObjectName = "name" };
	VkSwapchainCreateInfoKHR chain = {
		.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
		.surface = surface };
	VkCommandBuffer buffers[4];
	VkSurfaceCapabilitiesKHR can;
	VkSwapchainKHR swapchain;
	VkDevice device;
	VkQueue queue;
	VkBool32 yes;
	int i;

	CHECK(vkGetPhysicalDeviceSurfaceSupportKHR(card, 0, surface, &yes) ==
	    VK_SUCCESS && yes == VK_TRUE);
	CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(card, surface, &can) ==
	    VK_SUCCESS && can.minImageCount == 3);

	CHECK(vkCreateDevice(card, &info, NULL, &device) == VK_SUCCESS);
	/* The driver counted what it got besides the group. */
	CHECK(((uint32_t *)device)[3] == 2);
	CHECK(before.pNext == &group && group.pNext == &after &&
	    group.pPhysicalDevices == &card);

	vkGetDeviceQueue(device, 0, 0, &queue);
	vkGetDeviceQueue(device, 0, 0, &queue);
	CHECK(vkQueueWaitIdle(queue) == VK_NOT_READY);
	CHECK(vkAllocateCommandBuffers(device, &many, buffers) == VK_SUCCESS);
	for (i = 0; i < 4; i++)
		CHECK(vkEndCommandBuffer(buffers[i]) == VK_EVENT_SET);
	/* By either name, though the driver only has one */
	vkTrimCommandPool(device, VK_NULL_HANDLE, 0);
	CHECK(((uint32_t *)device)[3] == 77);
	CHECK(vkCreateSwapchainKHR(device, &chain, NULL, &swapchain) ==
	    VK_SUCCESS && (uintptr_t)swapchain == 0x6000);
	CHECK(chain.surface == surface);
	/* The driver doesn't have this. */
	CHECK(vkDeviceWaitIdle(device) < 0);

	GET(Device, device, SetDebugUtilsObjectNameEXT);
	CHECK(SetDebugUtilsObjectNameEXT != NULL);
	name.objectType = VK_OBJECT_TYPE_INSTANCE;
	name.objectHandle = (uintptr_t)in;
	CHECK(SetDebugUtilsObjectNameEXT(device, &name) == VK_EVENT_RESET);
	name.objectType = VK_OBJECT_TYPE_PHYSICAL_DEVICE;
	name.objectHandle = (uintptr_t)card;
	CHECK(SetDebugUtilsObjectNameEXT(device, &name) == VK_EVENT_RESET);
	name.objectType = VK_OBJECT_TYPE_SURFACE_KHR;
	name.objectHandle = (uintptr_t)surface;
	CHECK(SetDebugUtilsObjectNameEXT(device, &name) == VK_EVENT_RESET);
	name.objectType = VK_OBJECT_TYPE_IMAGE;
	name.objectHandle = 1234;
	CHECK(SetDebugUtilsObjectNameEXT(device, &name) == VK_EVENT_RESET);

	/* The driver's own function, so that there's nothing in between. (What
	 * the program sees as vkQueueWaitIdle can be at another place.) */
	CHECK(vkGetDeviceProcAddr(device, "vkQueueWaitIdle") !=
	    vkGetInstanceProcAddr(in, "vkQueueWaitIdle"));
	CHECK(vkGetDeviceProcAddr(device, "vkCreateSwapchainKHR") ==
	    vkGetInstanceProcAddr(in, "vkCreateSwapchainKHR"));
	CHECK(vkGetDeviceProcAddr(device, "vkNobodyKnowsThisTEST") != NULL);
	CHECK(vkGetDeviceProcAddr(device, "vkDeviceWaitIdle") == NULL);
	CHECK(vkGetDeviceProcAddr(device, "vkCreateDevice") == NULL);
	CHECK(vkGetDeviceProcAddr(device, "nothing") == NULL);
	vkDestroyDevice(device, NULL);
}

int
main(int argc, char **argv)
{
	VkWaylandSurfaceCreateInfoKHR window = {
		.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR,
		.display = (void *)0x11, .surface = (void *)0x22 };
	VkDebugUtilsMessengerCreateInfoEXT listen = {
		.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
		.pfnUserCallback = report };
	VkDebugUtilsMessengerCallbackDataEXT hello = { .sType =
		VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CALLBACK_DATA_EXT,
		.pMessage = "hello" };
	VkInstanceCreateInfo wrong = {
		.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
	const char *nonsense = "VK_KHR_nonsense";
	VkPhysicalDeviceGroupProperties groups[16];
	VkPhysicalDeviceProperties about;
	VkExtensionProperties *all;
	VkPhysicalDevice cards[16], few[16];
	VkDebugUtilsMessengerEXT messenger;
	VkSurfaceKHR surface;
	VkInstance in = VK_NULL_HANDLE;
	pthread_t threads[8];
	uint32_t version, n, i, k, ngroups, sum = 0;
	int want = argc > 1 ? atoi(argv[1]) : 0;
	VkResult r;

	CHECK(vkEnumerateInstanceVersion(&version) == VK_SUCCESS && version >=
	    VK_API_VERSION_1_4);
	if (argc > 2)
		flags = VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
	setvbuf(stdout, NULL, _IOLBF, 0);
	r = start(&in);
	if (r != want) {
		fprintf(stderr, "vkCreateInstance: %d\n", r);
		return 1;
	}
	if (r != VK_SUCCESS) {
		CHECK(in == VK_NULL_HANDLE);
		return 0;
	}

	/* What's there: never what nobody knows, and nothing twice */
	n = 0;
	CHECK(vkEnumerateInstanceExtensionProperties(NULL, &n, NULL) ==
	    VK_SUCCESS && n >= 5);
	all = calloc(n, sizeof(*all));
	i = n - 1;
	CHECK(vkEnumerateInstanceExtensionProperties(NULL, &i, all) ==
	    VK_INCOMPLETE && i == n - 1);
	CHECK(vkEnumerateInstanceExtensionProperties(NULL, &n, all) ==
	    VK_SUCCESS);
	for (i = 0; i < n; i++) {
		CHECK(strncmp(all[i].extensionName, "VK_TEST", 7) != 0);
		for (k = 0; k < i; k++)
			CHECK(strcmp(all[i].extensionName,
			    all[k].extensionName) != 0);
	}
	free(all);
	wrong.enabledExtensionCount = 1;
	wrong.ppEnabledExtensionNames = &nonsense;
	CHECK(vkCreateInstance(&wrong, NULL, &(VkInstance){ 0 }) ==
	    VK_ERROR_EXTENSION_NOT_PRESENT);
	wrong.enabledExtensionCount = 0;
	wrong.enabledLayerCount = 1;
	wrong.ppEnabledLayerNames = &nonsense;
	CHECK(vkCreateInstance(&wrong, NULL, &(VkInstance){ 0 }) ==
	    VK_ERROR_LAYER_NOT_PRESENT);

	/* Functions by name */
	CHECK(vkGetInstanceProcAddr(NULL, "vkCreateInstance") != NULL);
	CHECK(vkGetInstanceProcAddr(NULL, "vkCreateDevice") == NULL);
	CHECK(vkGetInstanceProcAddr(in, "vkCreateDevice") != NULL);
	CHECK(vkGetInstanceProcAddr(in, "vkQueueWaitIdle") != NULL);
	CHECK(vkGetInstanceProcAddr(in, "vkGetDeviceProcAddr") != NULL);
	CHECK(vkGetInstanceProcAddr(in, "vkCmdTraceRaysKHR") == NULL);
	CHECK(vkGetInstanceProcAddr(in, "vkCreateXcbSurfaceKHR") == NULL);
	CHECK(vkGetInstanceProcAddr(in, "nothing") == NULL);
	CHECK(vkGetInstanceProcAddr(in, "") == NULL);

	/* Cards, and the same again */
	n = 0;
	CHECK(vkEnumeratePhysicalDevices(in, &n, NULL) == VK_SUCCESS);
	CHECK(n <= 16);
	CHECK(vkEnumeratePhysicalDevices(in, &n, cards) == VK_SUCCESS);
	k = n - 1;
	CHECK(vkEnumeratePhysicalDevices(in, &k, few) == VK_INCOMPLETE &&
	    k == n - 1 && memcmp(few, cards, k * sizeof(*few)) == 0);
	for (i = 0; i < n; i++) {
		vkGetPhysicalDeviceProperties(cards[i], &about);
		printf("%s%s", i > 0 ? ", " : "", about.deviceName);
	}
	memset(groups, 0, sizeof(groups));
	for (i = 0; i < 16; i++) {
		groups[i].sType =
		    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GROUP_PROPERTIES;
		groups[i].pNext = &groups[i];
	}
	ngroups = 16;
	CHECK(vkEnumeratePhysicalDeviceGroups(in, &ngroups, groups) ==
	    VK_SUCCESS);
	for (i = 0; i < ngroups; i++) {
		CHECK(groups[i].pNext == &groups[i]);
		sum += groups[i].physicalDeviceCount;
		CHECK(groups[i].physicalDeviceCount > 0);
		for (k = 0; k < n; k++)
			if (cards[k] == groups[i].physicalDevices[0])
				break;
		CHECK(k < n);
	}
	CHECK(sum == n);
	printf("; %u groups\n", ngroups);

	CHECK(vkCreateWaylandSurfaceKHR(in, &window, NULL, &surface) ==
	    VK_SUCCESS);
	for (i = 0; i < n; i++)
		use(in, cards[i], surface);
	vkDestroySurfaceKHR(in, surface, NULL);
	vkDestroySurfaceKHR(in, VK_NULL_HANDLE, NULL);

	/* A message comes once, however many drivers there are. */
	GET(Instance, in, CreateDebugUtilsMessengerEXT);
	GET(Instance, in, SubmitDebugUtilsMessageEXT);
	GET(Instance, in, DestroyDebugUtilsMessengerEXT);
	CHECK(CreateDebugUtilsMessengerEXT(in, &listen, NULL, &messenger) ==
	    VK_SUCCESS);
	SubmitDebugUtilsMessageEXT(in, 1, 1, &hello);
	CHECK(reports == 1);
	DestroyDebugUtilsMessengerEXT(in, messenger, NULL);

	for (i = 0; i < 8; i++)
		CHECK(pthread_create(&threads[i], NULL, hurry, in) == 0);
	for (i = 0; i < 8; i++)
		pthread_join(threads[i], NULL);
	vkDestroyInstance(in, NULL);
	vkDestroyInstance(VK_NULL_HANDLE, NULL);
	return 0;
}
