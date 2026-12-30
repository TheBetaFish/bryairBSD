/* SPDX-License-Identifier: 0BSD */
/* Written by make-vulkan.py. Change that instead. */
#ifndef VULKAN_XCB_H_
#define VULKAN_XCB_H_ 1

#ifdef __cplusplus
extern "C" {
#endif

typedef struct VkXcbSurfaceCreateInfoKHR VkXcbSurfaceCreateInfoKHR;
typedef VkFlags VkXcbSurfaceCreateFlagsKHR;

struct VkXcbSurfaceCreateInfoKHR {
	VkStructureType sType;
	const void* pNext;
	VkXcbSurfaceCreateFlagsKHR flags;
	xcb_connection_t* connection;
	xcb_window_t window;
};

#define VK_KHR_xcb_surface 1
#define VK_KHR_XCB_SURFACE_SPEC_VERSION 6
#define VK_KHR_XCB_SURFACE_EXTENSION_NAME "VK_KHR_xcb_surface"
typedef VkResult (VKAPI_PTR *PFN_vkCreateXcbSurfaceKHR)(VkInstance instance,
    const VkXcbSurfaceCreateInfoKHR* pCreateInfo, const VkAllocationCallbacks*
    pAllocator, VkSurfaceKHR* pSurface);
typedef VkBool32 (VKAPI_PTR
    *PFN_vkGetPhysicalDeviceXcbPresentationSupportKHR)(VkPhysicalDevice
    physicalDevice, uint32_t queueFamilyIndex, xcb_connection_t* connection,
    xcb_visualid_t visual_id);
#ifndef VK_NO_PROTOTYPES
VKAPI_ATTR VkResult VKAPI_CALL vkCreateXcbSurfaceKHR(VkInstance instance, const
    VkXcbSurfaceCreateInfoKHR* pCreateInfo, const VkAllocationCallbacks*
    pAllocator, VkSurfaceKHR* pSurface);
VKAPI_ATTR VkBool32 VKAPI_CALL
    vkGetPhysicalDeviceXcbPresentationSupportKHR(VkPhysicalDevice
    physicalDevice, uint32_t queueFamilyIndex, xcb_connection_t* connection,
    xcb_visualid_t visual_id);
#endif

#ifdef __cplusplus
}
#endif

#endif
