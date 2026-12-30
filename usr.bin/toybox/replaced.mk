# SPDX-License-Identifier: 0BSD
#
# The commands of toybox that are used instead of FreeBSD's. bin/Makefile and
# usr.bin/Makefile leave these out. Before one is added here, compare.sh has to
# show that it does the same, and make-man.py has to know it.

REPLACED_BIN=	echo link mkdir pwd rmdir sleep sync unlink
REPLACED_USRBIN= basename comm cut dirname expand false fsync groups head \
		logname mkfifo nice nl nohup paste printenv rev seq tee true \
		truncate tsort tty uname unexpand uniq wc whoami yes
