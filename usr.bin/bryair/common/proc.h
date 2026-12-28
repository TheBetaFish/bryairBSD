/* SPDX-License-Identifier: 0BSD */
/* Reading the process table with sysctl(3), for pidof, killall and ps. */
#ifndef BRYAIR_PROC_H
#define BRYAIR_PROC_H

#include <sys/param.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <sys/user.h>

/* Every process, or with threads set every thread. Free the result. */
struct kinfo_proc *proc_list(int threads, size_t *count);

/*
 * A per-process string or list of strings: what is KERN_PROC_ARGS, KERN_PROC_ENV
 * or KERN_PROC_PATHNAME. Always ends in an extra '\0'. Null if there is none.
 */
char *proc_strings(pid_t pid, int what, size_t *len);

/* Whether p is what somebody means by name: a command name or a full path. */
int proc_named(const struct kinfo_proc *p, const char *name);

/* These exit with a message if there is no such thing. */
uid_t parse_user(const char *s);
gid_t parse_group(const char *s);
int parse_jail(const char *s);
dev_t parse_tty(const char *s);
pid_t parse_pid(const char *s);

const char *base_name(const char *path);
void *xrealloc(void *old, size_t count, size_t size);

#endif
