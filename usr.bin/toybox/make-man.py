#!/usr/bin/env python3
# SPDX-License-Identifier: 0BSD
"""Writes a manual page for each command in replaced.mk, into man/. What they
say comes from the help in toybox's source, so they're right for its version."""
import glob
import os
import re

SHORT = {
    "basename": "show the last part of a path",
    "comm": "show which lines two sorted files share",
    "cut": "show parts of each line",
    "dirname": "show a path without its last part",
    "echo": "print the arguments",
    "expand": "turn tabs into spaces",
    "false": "do nothing, and fail",
    "fsync": "write a file's changes to the disk",
    "groups": "show the groups a user is in",
    "head": "show the beginning of files",
    "link": "give a file another name",
    "logname": "show the user's name",
    "mkdir": "make directories",
    "mkfifo": "make named pipes",
    "nice": "run a program with another priority",
    "nl": "number lines",
    "nohup": "run a program that goes on after logging out",
    "paste": "put the lines of files next to each other",
    "printenv": "show environment variables",
    "pwd": "show the current directory",
    "rev": "print each line backwards",
    "rmdir": "remove empty directories",
    "seq": "count",
    "sleep": "wait for some time",
    "sync": "write all changes to the disks",
    "tee": "copy the input to files and to the output",
    "true": "do nothing, and succeed",
    "truncate": "make files shorter or longer",
    "tsort": "put things in an order where each comes after what it needs",
    "tty": "show the terminal's name",
    "uname": "show information about the system",
    "unexpand": "turn spaces into tabs",
    "uniq": "leave out repeated lines",
    "unlink": "remove a file",
    "wc": "count lines, words and characters",
    "whoami": "show the user's name",
    "yes": "say the same again and again",
}

here = os.path.dirname(os.path.abspath(__file__))
source = "".join(open(f, encoding="utf-8", errors="replace").read()
                 for f in sorted(glob.glob(
                     here + "/../../contrib/toybox/toys/*/*.c")))


def escape(line):
    line = line.replace("\\", "\\e").replace("-", "\\-")
    return "\\&" + line if line[:1] in (".", "'") else line


for name, short in SHORT.items():
    text = re.search(rf"^config {name.upper()}\n.*?^  help\n(.*?)"
                     r"^(?:\*/|config )", source, re.S | re.M).group(1)
    # What's between these is for Linux's security modules.
    text = re.sub(r"!\[.*?\]! ?", "", text)
    lines = [x[4:] for x in text.split("\n") if not x.startswith("    !")]
    usage = lines.pop(0).split(name, 1)[1].strip()
    while lines[0].startswith("     "):
        usage += " " + lines.pop(0).strip()
    body = "\n".join(escape(x) for x in lines).strip("\n")
    page = f'''.\\" SPDX-License-Identifier: 0BSD
.\\" Written by make-man.py, from the help in toybox.
.Dd December 30, 2026
.Dt {name.upper()} 1
.Os
.Sh NAME
.Nm {name}
.Nd {short}
.Sh SYNOPSIS
.Nm
{escape(usage)}
.Sh DESCRIPTION
.Bd -literal
{body}
.Ed
.Sh SEE ALSO
.Xr toybox 1
'''
    with open(f"{here}/man/{name}.1", "w") as f:
        f.write(page.replace(".Nm\n\n", ".Nm\n"))
