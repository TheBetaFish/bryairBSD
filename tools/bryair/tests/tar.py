#!/usr/bin/env python3
# SPDX-License-Identifier: 0BSD
"""Tests usr.bin/bryair/tar and lib/libbz2 on Linux, as root in a container, or without
owners and devices. Archives go to other programs and back, then damaged ones and bad ones
are opened with sanitizers on. It needs bsdtar, GNU tar and cpio, zip, unzip, 7z, and
liblzma. What's missing of the programs is left out.

tar.py [SEED [SECONDS]]: the damage is another one for each seed."""
import bz2, io, os, random, shutil, stat, subprocess, sys, tarfile, tempfile, time
from concurrent.futures import ThreadPoolExecutor

here = os.path.dirname(os.path.abspath(__file__))
top = os.path.join(here, "../../..")
seed = int(sys.argv[1]) if len(sys.argv) > 1 else 1
seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 20
rand = random.Random(seed)
root = os.geteuid() == 0
tmp = tempfile.TemporaryDirectory()
W = tmp.name
env = dict(os.environ, LC_ALL="C.UTF-8", ASAN_OPTIONS="detect_leaks=0:"
    "allocator_may_return_null=1:max_allocation_size_mb=2000")
bad = 0

# ---- Building it ----
src = os.path.join(top, "usr.bin/bryair")
files = [f"{src}/tar/{f}" for f in sorted(os.listdir(src + "/tar"))
    if f.endswith(".c") and f != "marks.c"]
files += [here + "/tar.c"] + [f"{src}/net/{f}.c" for f in ("hash", "cipher", "base")]
files += [f"{top}/lib/libbz2/{f}.c" for f in ("common", "compress", "decompress",
    "file", "sort")]
subprocess.run(["cc", "-g", "-O1", "-D_GNU_SOURCE", "-include", "sys/sysmacros.h",
    "-Dnitems(x)=(sizeof(x)/sizeof((x)[0]))", "-fsanitize=address,undefined",
    "-fno-sanitize-recover=undefined", "-w", f"-I{top}/lib/libbz2", f"-I{src}/tar",
    f"-I{src}/net", "-o", W + "/tar", *files, "-llzma"], check=True)
for name in ("cpio", "unzip", "bsdcat"):
    os.symlink("tar", f"{W}/{name}")
me = W + "/tar"


def say(ok, what, more=""):
    global bad
    if not ok:
        bad = 1
        print("WRONG", what, str(more)[:800])


def sh(command, cwd=W):
    p = subprocess.run(command, shell=True, cwd=cwd, capture_output=True, env=env,
        stdin=subprocess.DEVNULL)
    return p.returncode, (p.stdout + p.stderr).decode("utf8", "replace")


# ---- To other programs and back ----
def put(name, data, mode=0o644, when=1600000000):
    path = f"{W}/all/{name}"
    with open(path, "wb") as f:
        f.write(data)
    os.chmod(path, mode)
    os.utime(path, (when, when))


os.makedirs(W + "/all/d/sub")
put("empty", b"")
put("small", b"hi\n", 0o600)
put("d/program", open("/bin/sh", "rb").read(), 0o755, 1000000000)
put("d/big", rand.randbytes(200000) + b"abc" * 900000)
put("d/sub/with space & '", b"x" * 511)
put("d/sub/b512", b"y" * 512)
put("d/sub/ünï", b"z" * 513)
put("d/" + "L" * 150, b"1")
with open(W + "/all/hole", "wb") as f:
    f.truncate(5000000)
    f.seek(3000000)
    f.write(b"q" * 70000)
os.utime(W + "/all/hole", (1.5e9, 1.5e9))
os.symlink("small", W + "/all/link")
shutil.copytree(W + "/all", W + "/plain", symlinks=True)	# For zip and 7-zip
os.link(W + "/all/small", W + "/all/d/hard")
os.mkfifo(W + "/all/pipe")
if root:
    os.chown(W + "/all/small", 1000, 100)
    os.mknod(W + "/all/dev", 0o600 | stat.S_IFCHR, os.makedev(5, 30))
for top_of in ("all", "plain"):
    for d in ("d/sub", "d", "."):
        os.utime(f"{W}/{top_of}/{d}", (1.5e9, 1.5e9))


def tree(where, owners):
    found = {}
    for base, folders, names in os.walk(where):
        for name in folders + names:
            path = os.path.join(base, name)
            st = os.lstat(path)
            what = [stat.S_IFMT(st.st_mode)]
            if owners:
                what += [st.st_uid, st.st_gid, st.st_rdev]
                if not stat.S_ISDIR(st.st_mode):
                    what += [st.st_nlink]
            if stat.S_ISLNK(st.st_mode):
                what += [os.readlink(path)]
            else:
                what += [stat.S_IMODE(st.st_mode)]
                if not stat.S_ISDIR(st.st_mode) or owners:
                    what += [int(st.st_mtime)]
            if stat.S_ISREG(st.st_mode):
                what += [open(path, "rb").read()]
            found[os.path.relpath(path, where)] = what
    return found


def have(command):
    return shutil.which(command.split()[0]) is not None


def there(name, make, take, which, left=()):
    if not have(make) or not have(take):
        return f"-     {name}: no program for it"
    archive, out = f"{W}/{name}.archive", f"{W}/{name}.out"
    os.mkdir(out)
    a = sh(make.format(f=archive), f"{W}/{which}")
    b = sh(take.format(f=archive), out)
    want, got = tree(f"{W}/{which}", which == "all"), tree(out, which == "all")
    wrong = [n for n in sorted(set(want) | set(got)) if n not in left and
        want.get(n) != got.get(n)]
    ok = not a[0] and not b[0] and not wrong
    say(ok, name, (a, b, wrong))
    shutil.rmtree(out)
    return f"ok    {name}" if ok else f"WRONG {name}"


cases = []
for kind in ("pax", "gnutar", "newc"):
    cases += [(f"{kind}-both", f"{me} --format {kind} -cf {{f}} .",
        f"{me} -xpf {{f}}", "all"),
        (f"{kind}-to-bsdtar", f"{me} --format {kind} -cf {{f}} .",
        "bsdtar -xpf {f}", "all"),
        (f"{kind}-from-bsdtar", f"bsdtar --format {kind} -cf {{f}} .",
        f"{me} -xpf {{f}}", "all")]
for kind in ("gnu", "pax", "oldgnu"):
    cases += [(f"{kind}-from-tar", f"tar --format={kind} -S -cf {{f}} .",
        f"{me} -xpf {{f}}", "all")]
cases += [("cpio", f"find . -depth | {W}/cpio -oH newc --quiet > {{f}}",
    "cpio -idmu --quiet < {f}", "all", ("d", "d/sub")),
    ("from-cpio", "find . -depth | cpio -oH crc --quiet > {f}",
    f"{W}/cpio -idmu --quiet < {{f}}", "all")]
for kind in ("zip", "7zip"):
    cases += [(f"{kind}-both", f"{me} --format {kind} -cf {{f}} .", f"{me} -xpf {{f}}",
        "plain"), (f"{kind}-to-bsdtar", f"{me} --format {kind} -cf {{f}} .",
        "bsdtar -xpf {f}", "plain"), (f"{kind}-from-bsdtar",
        f"bsdtar --format {kind} -cf {{f}} .", f"{me} -xpf {{f}}", "plain")]
cases += [("zip-to-unzip", f"{me} --format zip -cf {{f}} .", "unzip -qq {f}", "plain"),
    ("zip-from-zip", "zip -qry - . > {f}", f"{W}/unzip -q {{f}}", "plain")]
for way in ("LZMA", "LZMA2", "BZip2", "Deflate", "Deflate64", "Copy", "LZMA -m1=BCJ"):
    cases += [("7z-from-" + way.replace(" ", ""), f"7z a -t7z -m0={way} -snl {{f}}.7z "
        ". > /dev/null; mv {f}.7z {f}", f"{me} -xpf {{f}}", "plain")]
for way in ("z", "j", "J", "Z", "-lzma", "-lzip", "-lz4", "-zstd", "-uuencode"):
    cases += [(f"packed{way}", f"{me} --format pax -{way} -cf {{f}} .",
        "bsdtar -xpf {f}", "all"), (f"unpacked{way}",
        f"bsdtar --format pax -{way} -cf {{f}} .", f"cat {{f}} | {me} -xpf -", "all")]
with ThreadPoolExecutor(os.cpu_count()) as many:
    for line in many.map(lambda c: there(*c), cases):
        print(line)

# ---- bzip2 ----
for data in (b"", b"a", b"a" * 1000000, rand.randbytes(300000), b"ab" * 400000,
    bytes(rand.choice(b"etaoin ") for _ in range(950000))):
    with open(W + "/raw", "wb") as f:
        f.write(data)
    sh(f"cd {W}; cp raw one; {me} -cjf raw.tbz one")
    say(tarfile.open(W + "/raw.tbz").extractfile("one").read() == data, "bzip2")
    with open(W + "/raw.bz2", "wb") as f:
        f.write(bz2.compress(data) * 2)
    got = subprocess.run([W + "/bsdcat", W + "/raw.bz2"], capture_output=True, env=env)
    say(got.stdout == data * 2, "bunzip2", got.stderr)


# ---- Bad archives must not write anywhere else ----
def member(name, kind=tarfile.REGTYPE, to="", data=b""):
    m = tarfile.TarInfo(name)
    m.type, m.linkname, m.size = kind, to, len(data)
    return m, io.BytesIO(data)


SYM, HARD, DIR = tarfile.SYMTYPE, tarfile.LNKTYPE, tarfile.DIRTYPE
tricks = {
    "up": [member("../out/new", data=b"x")],
    "up-inside": [member("a/", DIR), member("a/../../out/new", data=b"x")],
    "absolute": [member(W + "/out/new", data=b"x")],
    "link": [member("l", SYM, "../out"), member("l/new", data=b"x")],
    "link-absolute": [member("l", SYM, W + "/out"), member("l/new", data=b"x")],
    "link-to-file": [member("l", SYM, "../out/old"), member("l", data=b"x")],
    "two-links": [member("a", SYM, "."), member("a/b", SYM, "../out"),
        member("a/b/new", data=b"x")],
    "folder-then-link": [member("d/", DIR), member("d", SYM, "../out"),
        member("d/new", data=b"x")],
    "hard-link-up": [member("h", HARD, "../out/old"), member("h", data=b"x")],
    "hard-link-of-link": [member("l", SYM, "../out/old"), member("h", HARD, "l"),
        member("h", data=b"x")],
}
for name, members in tricks.items():
    for command in (f"{me} -xf ../bad.tar", f"{me} -xpUf ../bad.tar",
        f"{W}/cpio -idmu < ../bad.tar"):
        for d in ("out", "in"):
            shutil.rmtree(f"{W}/{d}", ignore_errors=True)
            os.mkdir(f"{W}/{d}")
        with open(W + "/out/old", "w") as f:
            f.write("old")
        with tarfile.open(W + "/bad.tar", "w") as t:
            for m, data in members:
                data.seek(0)
                t.addfile(m, data)
        sh(command, W + "/in")
        say(os.listdir(W + "/out") == ["old"] and open(W + "/out/old").read() == "old",
            f"{name} got out of the folder with {command}")
print("ok    archives that want out of the folder")

# ---- Damaged ones ----
os.makedirs(W + "/few/d")
with open(W + "/few/a", "w") as f:
    f.write("hello" * 50)
with open(W + "/few/d/" + "n" * 120, "wb") as f:
    f.write(open("/bin/sh", "rb").read()[:9000])
os.symlink("a", W + "/few/s")
os.link(W + "/few/a", W + "/few/d/h")
seeds = {}
for kind in "pax ustar gnutar v7 odc newc bin zip 7zip ar".split():
    sh(f"{me} --format {kind} -cf ../seed.{kind} *", W + "/few")
for way in ("-z", "-j", "-Z", "--lz4", "--lzip", "--zstd"):
    sh(f"{me} {way} -cf ../seed{way} *", W + "/few")
for way in ("LZMA", "BZip2", "Deflate64", "LZMA -m1=BCJ"):
    sh(f"7z a -t7z -mhc=off -m0={way} ../seed.{way[:5]}.7z .", W + "/few")
sh("zip -qr -P pw ../seed.zc.zip .; genisoimage -quiet -R -J -o ../seed.iso .",
    W + "/few")
for name in sorted(os.listdir(W)):
    if name.startswith("seed"):
        seeds[name] = open(f"{W}/{name}", "rb").read()


def damaged(number):
    r = random.Random(seed * 1000003 + number)
    name = r.choice(list(seeds))
    data = bytearray(seeds[name])
    way = r.randrange(4)
    if way == 0:
        del data[r.randrange(1, len(data)):]
    elif way == 1:
        for _ in range(r.choice((1, 1, 2, 8))):
            data[r.randrange(len(data))] = r.choice((0, 255, 1, 128, 48, 55))
    elif way == 2:
        at = r.randrange(len(data))
        data[at:at + 8] = r.choice((b"\xff" * 8, b"\0" * 8, b"7" * 8, r.randbytes(8)))
    else:
        at = r.randrange(len(data))
        data[at:at] = data[r.randrange(len(data)):][:r.choice((1, 10, 512))]
    path, out = f"{W}/hurt{number}", f"{W}/out{number}"
    with open(path, "wb") as f:
        f.write(data)
    os.mkdir(out)
    command = r.choice((["tar", "--passphrase", "pw", "-xf"], ["tar", "-tvf"],
        ["cpio", "-idmu", "-F"], ["tar", "--ignore-zeros", "-xOf"]))
    try:
        p = subprocess.run([f"{W}/{command[0]}"] + command[1:] + [path], cwd=out,
            env=env, capture_output=True, stdin=subprocess.DEVNULL, timeout=60)
        wrong = p.returncode < 0 or b"Sanitizer" in p.stderr or \
            b"runtime error" in p.stderr
        more = p.stderr.decode("utf8", "replace")
    except subprocess.TimeoutExpired:
        wrong, more = True, "it doesn't end"
    subprocess.run(["chmod", "-R", "u+rwX", out], capture_output=True)
    shutil.rmtree(out, ignore_errors=True)
    os.remove(path)
    say(not wrong, f"{name} damaged, number {number}, seed {seed}, {command}", more)


end, number = time.time() + seconds, 0
with ThreadPoolExecutor(os.cpu_count()) as many:
    while time.time() < end and not bad:
        list(many.map(damaged, range(number, number + 60)))
        number += 60
print(f"ok    {number} damaged archives" if not bad else "Something was WRONG")
sys.exit(bad)
