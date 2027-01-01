#!/usr/bin/env python3
# SPDX-License-Identifier: 0BSD
"""The list of everything in a version of bryairBSD, which update(8) goes by, and
the files themselves, each packed by itself. make-image.sh and release.sh use this.

usage: release.py [-f FILES] [-t SECONDS] [-n NAME] ROOT INDEX

ROOT is a folder with the system in it, and METALOG in that says who owns what. Its
format is in usr.bin/bryair/update/index.h. INDEX gets 64 bytes of nothing in place
of a signature."""
import getopt
import gzip
import hashlib
import os
import re
import sys
import time
import zlib
from concurrent.futures import ThreadPoolExecutor

# What belongs to each computer alone: it's never replaced.
LEFT_OUT = re.compile(r"""^/(
    etc/(master\.passwd|passwd|pwd\.db|spwd\.db|group|fstab|rc\.conf|login\.conf\.db
        |hostid|localtime|wpa_supplicant\.conf|machine-id|update\.conf)
    |firstboot|METALOG|METALOG\..*
    |var/(db|log|run|tmp|mail|cache)/.*
    |(tmp|dev|proc|mnt|media|home)/.*
    |boot/(entropy|kernel\.old.*|efi/.*)
)$""", re.X)
FLAGS = {"schg": 0x20000, "sunlnk": 0x100000, "uarch": 0, "none": 0}


def unvis(s):
    return re.sub(r"\\([0-7]{3})", lambda m: chr(int(m.group(1), 8)), s)


def table(path, name, number):
    with open(path) as f:
        rows = [line.rstrip("\n").split(":") for line in f if line[0] not in
                "#\n"]
    return rows, {r[name]: int(r[number]) for r in rows}


def order(path):
    """Libraries first, and the kernel last: whenever the power goes, what's
    there still starts."""
    if path.startswith(("/lib/", "/libexec/ld-elf")):
        return 1
    if path.startswith("/usr/lib/"):
        return 2
    if path == "/boot/kernel/kernel":
        return 9
    if path.startswith("/boot/"):
        return 8
    return 3


def main():
    options, args = getopt.getopt(sys.argv[1:], "f:t:n:")
    options = dict(options)
    if len(args) != 2:
        sys.exit(__doc__)
    root, index = args
    built = int(options.get("-t", time.time()))
    users, uids = table(root + "/etc/master.passwd", 0, 2)
    groups, gids = table(root + "/etc/group", 0, 2)

    entries = {}
    with open(root + "/METALOG") as f:
        for line in f:
            if line[0] == "#" or not line.strip():
                continue
            words = line.split()
            path = os.path.normpath("/" + unvis(words[0]))
            if path.startswith("//"):
                path = path[1:]
            entries[path] = dict(w.split("=", 1) for w in words[1:])

    lines, first, packing = [], {}, []
    for path in sorted(entries, key=lambda p: (entries[p]["type"] != "dir" and
                                               order(p), p)):
        e = entries[path]
        if path == "/" or LEFT_OUT.match(path):
            continue
        if re.search(r"[\x00-\x1f]", path):
            sys.exit(f"release.py: a name that can't be used: {path!r}")
        flags = 0
        for flag in filter(None, e.get("flags", "").split(",")):
            flags |= FLAGS[flag]
        owner = [int(e["mode"], 8), uids[e["uname"]], gids[e["gname"]], flags]
        here = root + path
        if e["type"] == "dir":
            lines.append(["d", *owner, 0, "-", 0, 0, path])
        elif e["type"] == "link":
            lines.append(["l", *owner, 0, "-", 0, 0, path, unvis(e["link"])])
        elif e["type"] == "file":
            st = os.stat(here)
            key = (st.st_dev, st.st_ino)
            if key in first and first[key][1:5] == owner:
                one = first[key]
                lines.append(["h", *owner, *one[5:7], 0, 0, path, one[9]])
                continue
            row = ["f", *owner, st.st_size, None, 0, 0, path]
            lines.append(row)
            first.setdefault(key, row)
            packing.append(row)
        else:
            sys.exit(f"release.py: what is {path}? ({e['type']})")

    want = "-f" in options

    def work(row):
        with open(root + row[9], "rb") as f:
            data = f.read()
        row[6] = hashlib.sha256(data).hexdigest()
        return zlib.compress(data, 9) if want else b""

    out = open(options["-f"], "wb") if want else None
    at = 0
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        # A few at a time, so that they don't all wait in memory
        for i in range(0, len(packing), 256):
            some = packing[i:i + 256]
            for row, packed in zip(some, pool.map(work, some)):
                row[7:9] = at, len(packed)
                at += len(packed)
                if out:
                    out.write(packed)
    if out:
        out.close()
    sums = {row[9]: row[6] for row in packing}

    text = [f"bryairBSD 1 {built} {options.get('-n', '')}"]
    for u in users:
        if int(u[2]) < 1000 or u[0] == "nobody":
            text.append("\t".join(["u", u[0], u[2], u[3], u[8], u[9], u[7]]))
    for g in groups:
        if int(g[2]) < 1000 or g[0] in ("nogroup", "nobody"):
            text.append("\t".join(["g", g[0], g[2]]))
    for row in lines:
        if row[0] == "h":
            row[6] = sums[row[10]]
        row[1], row[4] = f"{row[1]:04o}", f"{row[4]:x}"
        text.append("\t".join(map(str, row)))
    data = ("\n".join(text) + "\n").encode()
    with open(index + ".new", "wb") as f:
        f.write(bytes(64) + gzip.compress(data, 9, mtime=0))
    os.rename(index + ".new", index)
    print(f"{len(lines)} files, folders and links, {at / 1e6:.0f} MB packed")


if __name__ == "__main__":
    main()
