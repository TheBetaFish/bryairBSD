# SPDX-License-Identifier: 0BSD
# Shared by all of bryairBSD's own utilities.

PACKAGE=	bryair-utils
BINDIR?=	/usr/bin

.PATH:	${.CURDIR:H}/common
CFLAGS+=	-I${.CURDIR:H}/common
WARNS?=	6
