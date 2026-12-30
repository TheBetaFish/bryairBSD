/* SPDX-License-Identifier: 0BSD */
/* Vulkan, and what it needs to draw in the windows of a system, if that's asked
 * for with one of these names. */
#ifndef VULKAN_H_
#define VULKAN_H_ 1

#include "vulkan_core.h"

#ifdef VK_USE_PLATFORM_WAYLAND_KHR
struct wl_display;
struct wl_surface;
#include "vulkan_wayland.h"
#endif

#ifdef VK_USE_PLATFORM_XCB_KHR
#include <xcb/xcb.h>
#include "vulkan_xcb.h"
#endif

#ifdef VK_USE_PLATFORM_XLIB_KHR
#include <X11/Xlib.h>
#include "vulkan_xlib.h"
#endif

#ifdef VK_USE_PLATFORM_XLIB_XRANDR_EXT
#include <X11/Xlib.h>
#include <X11/extensions/Xrandr.h>
#include "vulkan_xlib_xrandr.h"
#endif

#endif
