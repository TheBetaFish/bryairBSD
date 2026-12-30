/* SPDX-License-Identifier: 0BSD */
#ifndef LOADER_H
#define LOADER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* These would come from the headers of X11, which aren't needed for more. */
typedef struct _XDisplay Display;
typedef unsigned long Window, VisualID, RROutput;
typedef struct xcb_connection_t xcb_connection_t;
typedef uint32_t xcb_window_t, xcb_visualid_t;

#define VK_USE_PLATFORM_WAYLAND_KHR
#include "vulkan/vulkan.h"
#include "vulkan/vulkan_xcb.h"
#include "vulkan/vulkan_xlib.h"
#include "vulkan/vulkan_xlib_xrandr.h"
#include "calls.h"

/* Programs may link with these. */
#define SHOWN __attribute__((visibility("default")))

/* By what comes first in its parameters. This says who can do it. */
enum kind { GLOBAL, INSTANCE, PHYSICAL, DEVICE };

struct call {
	const char *name;
	enum kind kind;
	size_t place;		/* in driver_calls or device_calls */
	PFN_vkVoidFunction here;
	int same;		/* the next of its names, all in a circle */
	bool own;		/* it does more than calling the driver */
};
extern const struct call calls[];	/* by name */
extern const int ncalls;
extern const char *const instance_extensions[];	/* those that are known */

/* What can be in the list of a VkDeviceCreateInfo */
struct part_size {
	VkStructureType type;
	size_t size;
};
extern const struct part_size part_sizes[];

/* From drivers.c: what's installed. It's looked up once. */
struct library {
	struct library *next;
	char *file;		/* the .json that names it */
	PFN_vkGetInstanceProcAddr get;
	PFN_vkCreateInstance create;
	uint32_t interface, version;
	bool portability;	/* it can't do all of Vulkan, and says so */
	VkExtensionProperties *extensions;
	uint32_t nextensions;
};
struct library *libraries(void);
void complain(const char *format, ...)	/* if VK_LOADER_DEBUG is set */
    __attribute__((format(printf, 1, 2)));

/* An instance is one in each of the drivers. */
struct driver {
	struct instance *instance;
	const struct library *library;
	int number;
	VkInstance real;
	struct driver_calls calls;
};

/* What programs get as a VkPhysicalDevice */
struct physical {
	const struct driver_calls *calls;
	VkPhysicalDevice real;
	struct driver *driver;
	struct physical *next;
	int rank;
};
#define PHYSICAL(p) ((const struct physical *)(p))

/* A VkDevice, and what belongs to one, is the driver's own. They all begin with
 * a pointer that's left for us. */
struct device {
	struct device_calls calls;	/* has to be the first */
	struct driver *driver;
	PFN_vkGetDeviceProcAddr get;
};
#define DEVICE(handle) (*(const struct device_calls *const *)(handle))

VkResult surface_create(VkInstance instance, const void *info,
    const VkAllocationCallbacks *allocator, VkSurfaceKHR *surface,
    size_t place);

#endif
