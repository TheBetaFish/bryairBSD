/* SPDX-License-Identifier: 0BSD */
/* What Vulkan's functions need from the compiler. On Unix, nothing. */
#ifndef VK_PLATFORM_H_
#define VK_PLATFORM_H_

#ifndef VKAPI_ATTR
#define VKAPI_ATTR
#endif
#ifndef VKAPI_CALL
#define VKAPI_CALL
#endif
#ifndef VKAPI_PTR
#define VKAPI_PTR VKAPI_CALL
#endif

#include <stddef.h>
#include <stdint.h>

#endif
