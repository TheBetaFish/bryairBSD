#!/usr/bin/env python3
# SPDX-License-Identifier: 0BSD
"""Tests lib/libbryaircrypto, which OpenSSH uses: keys go to the openssl program and
back in every way they can be written, and both have to accept what the other signs."""
import os, random, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

here = os.path.dirname(os.path.abspath(__file__))
top = os.path.join(here, "../../..")
lib, net = os.path.join(top, "lib/libbryaircrypto"), os.path.join(top,
    "usr.bin/bryair/net")
tmp = tempfile.TemporaryDirectory()
os.chdir(tmp.name)
subprocess.run(["cc", "-std=c11", "-D_GNU_SOURCE", "-g", "-O1", "-Wall", "-Wextra",
    "-fsanitize=address,undefined", "-fno-sanitize-recover", "-I" + lib + "/include",
    "-I" + net, "-o", "evp", os.path.join(here, "evp.c"),
    *(f"{lib}/{f}.c" for f in ("bn", "evp", "keys", "pem")),
    *(f"{net}/{f}.c" for f in ("big", "nist", "rsa", "hash", "cipher", "sign",
    "public", "base"))], check=True)
bad = 0
many = ThreadPoolExecutor(os.cpu_count())	# for the small ones


def check(what, want, got):
    global bad
    if want == got:
        print("ok   ", what)
    else:
        print("WRONG", f"{what}: {got!r:.1500}, not {want!r:.300}")
        bad = 1


def openssl(*args, **more):
    p = subprocess.run(["openssl", *args], capture_output=True, text=True, **more)
    return p.stdout if p.returncode == 0 else f"failed: {p.stderr}"


def own(*args):
    p = subprocess.run(["./evp", *args], capture_output=True, text=True)
    return p.stdout.strip() + p.stderr[:3000]


open("text", "w").write("hello")
kinds = {"rsa": ["-algorithm", "RSA", "-pkeyopt", "rsa_keygen_bits:2048"],
    "rsa-odd": ["-algorithm", "RSA", "-pkeyopt", "rsa_keygen_bits:1031"],
    "P-256": ["-algorithm", "EC", "-pkeyopt", "ec_paramgen_curve:P-256"],
    "P-384": ["-algorithm", "EC", "-pkeyopt", "ec_paramgen_curve:P-384"],
    "P-521": ["-algorithm", "EC", "-pkeyopt", "ec_paramgen_curve:P-521"],
    "ed25519": ["-algorithm", "ED25519"]}
bits = {"rsa": 2048, "rsa-odd": 1031, "P-256": 256, "P-384": 384, "P-521": 521,
    "ed25519": 253}
def test(name, how):
    openssl("genpkey", *how, "-out", name)
    same = openssl("pkey", "-in", name)
    files = [(name, "")]
    for i, cipher in enumerate(("-aes-128-cbc", "-aes-192-cbc", "-aes-256-cbc")):
        openssl("pkcs8", "-topk8", "-in", name, "-v2", cipher[1:], "-v2prf",
            ("hmacWithSHA1", "hmacWithSHA256", "hmacWithSHA512")[i], "-passout",
            "pass:secret", "-out", f"{name}.new{i}")
        files.append((f"{name}.new{i}", "secret"))
        if name != "ed25519":
            openssl("rsa" if "rsa" in name else "ec", "-in", name, cipher, "-passout",
                "pass:secret", *(["-traditional"] if "rsa" in name else []), "-out",
                f"{name}.old{i}")
            files.append((f"{name}.old{i}", "secret"))
    os.mkdir(name + ".d")
    check(f"{name}: {len(files)} ways to write it can be read",
        [f"{bits[name]} bits"] * len(files),
        [own("key", f, word, name + ".d") for f, word in files])
    check(f"{name}: wrong passwords", ["no: wrong password"] * (len(files) - 1),
        [own("key", f, "secreT", name + ".d") for f, _ in files[1:]])
    check(f"{name}: no password", ["no: no password"] * (len(files) - 1),
        [own("key", f, "", name + ".d") for f, _ in files[1:]])
    written = ["new", "new.sealed"] + ([] if name == "ed25519" else ["old",
        "old.sealed"])
    check(f"{name}: others can read what it writes", [same] * len(written),
        [openssl("pkey", "-in", f"{name}.d/{f}", "-passin", "pass:secret") for f in
        written])
    if name == "ed25519":
        openssl("pkey", "-in", name, "-pubout", "-out", name + ".d/open")
        sign = ["-rawin"]
    else:
        check(f"{name}: and the open part", openssl("pkey", "-in", name, "-pubout"),
            open(name + ".d/open").read())
        sign = ["-rawin", "-digest", {"P-384": "sha384", "P-521": "sha512"}.get(name,
            "sha256")]
    check(f"{name}: and its signature", "Signature Verified Successfully\n",
        openssl("pkeyutl", "-verify", "-pubin", "-inkey", name + ".d/open", "-in",
        "text", "-sigfile", name + ".d/sig", *sign))
    openssl("pkeyutl", "-sign", "-inkey", name, "-in", "text", "-out", name + ".sig",
        *sign)
    openssl("req", "-x509", "-key", name, "-subj", "/CN=a test/O=x", "-outform", "DER",
        "-out", name + ".cert")
    check(f"{name}: a certificate, and another's signature", "1", own("cert",
        name + ".cert", name + ".sig"))
    data = open(name + ".new0").read().split("\n")
    broken = []
    for i in range(1, len(data) - 2):
        for change in ("A", "=", "/"):
            lines = list(data)
            lines[i] = lines[i][:5] + change + lines[i][6:]
            if lines != data:
                broken.append("\n".join(lines))
    def harm(i):
        os.mkdir(f"{name}.b{i}")
        open(f"{name}.b{i}/key", "w").write(broken[i])
        got = own("key", f"{name}.b{i}/key", "secret", f"{name}.b{i}")
        return None if got.startswith("no: ") or got == f"{bits[name]} bits" else got
    check(f"{name}: {len(broken)} broken files do no harm", [],
        [x for x in many.map(harm, range(len(broken))) if x])


with ThreadPoolExecutor(len(kinds)) as each:
    for done in [each.submit(test, *kind) for kind in kinds.items()]:
        done.result()
check("agreeing on secrets, HKDF and GCM", "fine", own("others"))
random.seed(1)
for i in range(6):
    a, b = random.getrandbits(600 + i * 900), random.getrandbits(90 + i * 100) | 1
    h = lambda v: ("-" if v < 0 else "") + (lambda s: "0" * (len(s) % 2) + s)(
        f"{abs(v):X}") if v else "0"
    check(f"numbers {i}", "\n".join([f"add {h(a + b)}", f"sub {h(a - b)}",
        f"bus {h(b - a)}", f"div {h(a // b)}", f"mod {h(a % b)}", f"mod {h(a % b)}",
        f"left {h(a << 77)}", f"right {h(a >> 77)}", f"right {h(a >> 64)}",
        f"word {a % 1000003}", "cmp 1 -1 0", f"bits {a.bit_length()}", f"{a:X}"]),
        own("numbers", f"{a:x}", f"{b:X}"))
sys.exit(bad)
