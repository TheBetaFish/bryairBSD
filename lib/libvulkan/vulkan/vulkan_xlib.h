/* SPDX-License-Identifier: 0BSD */
/* Written by make-vulkan.py. Change that instead. */
#ifndef VULKAN_XLIB_H_
#define VULKAN_XLIB_H_ 1

#ifdef __cplusplus
extern "C" {
#endif

typedef struct VkXlibSurfaceCreateInfoKHR VkXlibSurfaceCreateInfoKHR;
typedef VkFlags VkXlibSurfaceCreateFlagsKHR;

struct VkXlibSurfaceCreateInfoKHR {
	VkStructureType sType;
	const void* pNext;
	VkXlibSurfaceCreateFlagsKHR flags;
	Display* dpy;
	Window window;
};

#define VK_KHR_xlib_surface 1
#define VK_KHR_XLIB_SURFACE_SPEC_VERSION 6
#define VK_KHR_XLIB_SURFACE_EXTENSION_NAME "VK_KHR_xlib_surface"
typedef VkResult (VKAPI_PTR *PFN_vkCreateXlibSurfaceKHR)(VkInstance instance,
    const VkXlibSurfaceCreateInfoKHR* pCreateInfo, const VkAllocationCallbacks*
    pAllocator, VkSurfaceKHR* pSurface);
typedef VkBool32 (VKAPI_PTR
    *PFN_vkGetPhysicalDeviceXlibPresentationSupportKHR)(VkPhysicalDevice
    physicalDevice, uint32_t queueFamilyIndex, Display* dpy, VisualID visualID);
#ifndef VK_NO_PROTOTYPES
VKAPI_ATTR VkResult VKAPI_CALL vkCreateXlibSurfaceKHR(VkInstance instance,
    const VkXlibSurfaceCreateInfoKHR* pCreateInfo, const VkAllocationCallbacks*
    pAllocator, VkSurfaceKHR* pSurface);
VKAPI_ATTR VkBool32 VKAPI_CALL
    vkGetPhysicalDeviceXlibPresentationSupportKHR(VkPhysicalDevice
    physicalDevice, uint32_t queueFamilyIndex, Display* dpy, VisualID visualID);
#endif

#ifdef __cplusplus
}
#endif

#endif
