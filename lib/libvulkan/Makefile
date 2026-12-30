# SPDX-License-Identifier: 0BSD
# Vulkan's loader: finds the drivers that are installed. See make-vulkan.py for
# where the headers, calls.c and calls.h come from.

PACKAGE=	vulkan
# Drivers are libraries that are opened while it runs, so only a shared one
# makes sense.
SHLIB=		vulkan
SHLIB_MAJOR=	1
SRCS=		loader.c drivers.c calls.c
LIBADD=		pthread
MAN=		libvulkan.3
PCFILES=	vulkan.pc

INCSDIR=	${INCLUDEDIR}/vulkan
INCS=		vulkan/vk_platform.h \
		vulkan/vulkan.h \
		vulkan/vulkan_core.h \
		vulkan/vulkan_wayland.h \
		vulkan/vulkan_xcb.h \
		vulkan/vulkan_xlib.h \
		vulkan/vulkan_xlib_xrandr.h

WARNS?=		6
CSTD=		c11
CFLAGS+=	-I${.CURDIR} -fvisibility=hidden
# Programs often have variables with the names of our functions.
LDFLAGS+=	-Wl,-Bsymbolic

CLEANFILES+=	vulkan.pc
vulkan.pc: vulkan.pc.in
	sed -e 's,@libdir@,${LIBDIR},' -e 's,@sharedlibdir@,${SHLIBDIR},' \
	    -e 's,@includedir@,${INCLUDEDIR},' ${.ALLSRC} > ${.TARGET}

.include <bsd.lib.mk>
