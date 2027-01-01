#!/usr/bin/env python3
# SPDX-License-Identifier: 0BSD
"""Tests the hashes, AES, numbers, curves and RSA of usr.bin/bryair/net, against Python's own
numbers, the examples of RFC 6979, and the "cryptography" module of Python, which
makes and checks keys and signatures for it."""
import hashlib, hmac, os, random, re, subprocess, tempfile
from math import lcm

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ec, padding, rsa, utils
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

here = os.path.dirname(os.path.abspath(__file__))
net = os.path.join(here, "../../../usr.bin/bryair/net")
tmp = tempfile.TemporaryDirectory()
program, plain = (os.path.join(tmp.name, n) for n in ("keys", "plain"))
for name, more in (program, []), (plain, ["-DPLAIN_AES"]):
    subprocess.run(["cc", "-std=c11", "-D_GNU_SOURCE", "-g", "-O2", "-Wall", "-Wextra",
        "-fsanitize=address,undefined", "-fno-sanitize-recover", "-I" + net, "-o", name,
        *more, os.path.join(here, "keys.c"), *(os.path.join(net, f) for f in ("big.c",
        "nist.c", "rsa.c", "hash.c", "base.c", "cipher.c"))], check=True)
bad = 0
seed = random.randrange(1 << 32)
random.seed(seed)
print("seed", seed)


def check(what, want, got):
    global bad
    if want == got:
        print("ok   ", what)
    else:
        bad = 1
        at = next((i for i, (a, b) in enumerate(zip(want, got)) if a != b), -1)
        print("WRONG", what, at, f"{got[at] if got else got!r:.300}", "not",
            f"{want[at]!r:.300}")


def run(lines, program=program):
    p = subprocess.run([program], input="\n".join(lines) + "\n", text=True,
        capture_output=True)
    if p.returncode:
        print(p.stderr[:3000])
    return p.stdout.split("\n")[:-1]


def h(v, size=None):
    if isinstance(v, int):
        v = v.to_bytes(size or max(1, (v.bit_length() + 7) // 8), "big")
    return v.hex() or "-"


# ---- Hashes and AES ----

names = {16: "md5", 20: "sha1", 32: "sha256", 48: "sha384", 64: "sha512"}
lines, want = [], []
for size, name in names.items():
    for n in [0, 1, 3, 54, 55, 56, 57, 63, 64, 65, 111, 112, 113, 127, 128, 129, 1000]:
        text, key = random.randbytes(n), random.randbytes(n // 3)
        lines.append(f"hash {size} 0 {text.hex() or '-'}")
        want.append(hashlib.new(name, text).hexdigest())
        lines.append(f"hmac {size} 0 {key.hex() or '-'} {text.hex() or '-'}")
        want.append(hmac.digest(key, text, name).hex())
    for rounds in (1, 2, 1000):
        word, salt = random.randbytes(70 * rounds % 139), random.randbytes(16)
        lines.append(f"word {size} {rounds} {word.hex()} {salt.hex()}")
        want.append(hashlib.pbkdf2_hmac(name, word, salt, rounds, 77).hex())
check("hashes, HMAC and PBKDF2", want, run(lines))
lines, want = [], []
for size in (16, 24, 32):
    for n in (16, 48, 64, 128, 144, 1600):
        key, at, text = (random.randbytes(v) for v in (size, 16, n))
        if n == 64:
            at = b"\xff" * 15 + b"\xfd"
        for kind in range(5):
            if kind == 4:
                text += b"abc"
            mode = (modes.ECB(), modes.ECB(), modes.CBC(at), modes.CBC(at),
                modes.CTR(at))[kind]
            c = Cipher(algorithms.AES(key), mode)
            c = c.decryptor() if kind in (1, 3) else c.encryptor()
            lines.append(f"aes {kind} 0 {key.hex()} {at.hex()} {text.hex()}")
            want.append((c.update(text) + c.finalize()).hex())
check("AES", want, run(lines))
check("AES without the processor's help", want, run(lines, plain))

# ---- Numbers ----

lines, want = [], []
for bits in (64, 65, 127, 128, 521, 1024, 1536, 2047, 2048):
    for kind in range(4):
        m = random.getrandbits(bits) | 1 << bits - 1 | 1
        if kind == 1:
            m = (1 << bits) - 1
        size = (bits + 7) // 8
        a = random.getrandbits(bits + 40) if kind < 3 else m - 1
        e = random.choice((0, 1, 2, m - 1, random.getrandbits(bits)))
        lines.append(f"power 0 0 {h(m)} {h(a)} {h(e)}")
        want.append(h(pow(a, e, m), size))
lines.append(f"power 0 0 {h(1000)} {h(5)} {h(3)}")
want.append("no")
check("powers", want, run(lines))
small = [i for i in range(2, 3000)]
known = {i for i in small if all(i % j for j in range(2, int(i ** .5) + 1))}
big = [(2 ** 521 - 1, 1), (2 ** 127 - 1, 1), (2 ** 523 - 1, 0), (561, 0), (41041, 0),
    (3825123056546413051, 0), (318665857834031151167461, 0), (8191 * 8191, 0),
    ((2 ** 127 - 1) * (2 ** 89 - 1), 0), (2 ** 255 - 19, 1), (8209 * 8219, 0)]
check("primes", [str(int(i in known)) for i in small] + [str(w) for _, w in big],
    run([f"prime 0 0 {h(i)}" for i in small + [b for b, _ in big]]))

# ---- Curves ----

curves = {256: ec.SECP256R1(), 384: ec.SECP384R1(), 521: ec.SECP521R1()}
order = {256: 0xffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551}
sizes = {256: 32, 384: 48, 521: 66}
hash_of = {32: (hashlib.sha256, hashes.SHA256()), 48: (hashlib.sha384, hashes.SHA384()),
    64: (hashlib.sha512, hashes.SHA512())}
# RFC 6979, A.2.5 ... A.2.7: secret, hash, text, r, s
examples = """
256 32 C9AFA9D845BA75166B5C215767B1D6934E50C3DB36E89B127B8A622B120F6721 sample \
EFD48B2AACB6A8FD1140DD9CD45E81D69D2C877B56AAF991C34D0EA84EAF3716 \
F7CB1C942D657C41D436C7A1B6E29F65F3E900DBB9AFF4064DC4AB2F843ACDA8
256 64 C9AFA9D845BA75166B5C215767B1D6934E50C3DB36E89B127B8A622B120F6721 test \
461D93F31B6540894788FD206C07CFA0CC35F46FA3C91816FFF1040AD1581A04 \
39AF9F15DE0DB8D97E72719C74820D304CE5226E32DEDAE67519E840D1194E55
384 48 6B9D3DAD2E1B8C1C05B19875B6659F4DE23C3B667BF297BA9AA47740787137D8\
96D5724E4C70A825F872C9EA60D2EDF5 sample \
94EDBB92A5ECB8AAD4736E56C691916B3F88140666CE9FA73D64C4EA95AD133C\
81A648152E44ACF96E36DD1E80FABE46 \
99EF4AEB15F178CEA1FE40DB2603138F130E740A19624526203B6351D0A3A94F\
A329C145786E679E7B82C71A38628AC8
521 64 00FAD06DAA62BA3B25D2FB40133DA757205DE67F5BB0018FEE8C86E1B68C7E75\
CAA896EB32F1F47C70855836A6D16FCC1466F6D8FBEC67DB89EC0C08B0E996B8\
3538 sample \
00C328FAFCBD79DD77850370C46325D987CB525569FB63C5D3BC53950E6D4C5F\
174E25A1EE9017B5D450606ADD152B534931D7D4E8455CC91F9B15BF05EC36E3\
77FA \
00617CCE7CF5064806C467F678D3B4080D6F1CC50AF26CA209417308281B68AF\
282623EAA63E5B5C0723D8B8C37FF0777B1A20F8CCB1DCCC43997F1EE0E44DA4\
A67A"""
lines, want = [], []
for line in examples.strip().split("\n"):
    bits, size, secret, text, r, s = line.split()
    digest = hash_of[int(size)][0](text.encode()).hexdigest()
    lines.append(f"sign {bits} {size} {secret} {digest}")
    want.append(f"{r} {s}".lower())
check("signatures of RFC 6979", want, run(lines))
for bits, curve in curves.items():
    size = sizes[bits]
    keys = [ec.generate_private_key(curve) for _ in range(12)]
    keys += [ec.derive_private_key(i, curve) for i in (1, 2, 3, 15, 16, 17)]
    numbers = [(k.private_numbers().private_value, k.public_key().public_numbers())
        for k in keys]
    check(f"P-{bits}: public keys", [f"{h(p.x, size)} {h(p.y, size)}" for _, p in
        numbers], run([f"public {bits} 0 {h(d, size)}" for d, _ in numbers]))
    lines, want = [], []
    for i, (d, p) in enumerate(numbers):
        other = numbers[(i + 5) % len(numbers)][1]
        lines.append(f"shared {bits} 0 {h(d, size)} {h(other.x, size)} "
            f"{h(other.y, size)}")
        want.append(h(keys[i].exchange(ec.ECDH(), keys[(i + 5) % len(keys)]
            .public_key())))
    p = numbers[0][1]
    lines += [f"shared {bits} 0 {h(5, size)} {h(p.x, size)} {h(p.y ^ 1, size)}",
        f"shared {bits} 0 {h(5, size)} {h(0, size)} {h(0, size)}",
        f"shared {bits} 0 {h(0, size)} {h(p.x, size)} {h(p.y, size)}"]
    check(f"P-{bits}: agreeing on a secret", want + ["no"] * 3, run(lines))
    lines, more, want = [], [], []
    for i, (d, p) in enumerate(numbers):
        n, (make, kind) = list(hash_of.items())[i % 3]
        digest = make(b"text %d" % i).digest()
        lines.append(f"sign {bits} {n} {h(d, size)} {digest.hex()}")
        r, s = utils.decode_dss_signature(keys[i].sign(digest,
            ec.ECDSA(utils.Prehashed(kind))))
        start = f"fits {bits} 0 {h(p.x, size)} {h(p.y, size)}"
        for a, b, c, w in ((digest, r, s, 1), (digest, r ^ 4, s, 0),
                (digest, r, s ^ 1, 0), (digest, s, r, 0), (digest, 0, s, 0),
                (digest, r, 0, 0), (make(b"x").digest(), r, s, 0)):
            more.append(f"{start} {a.hex()} {h(b, size)} {h(c, size)}")
            want.append(str(w))
    got = []
    for i, line in enumerate(run(lines)):
        r, s = (int(v, 16) for v in line.split())
        n, (make, kind) = list(hash_of.items())[i % 3]
        try:
            keys[i].public_key().verify(utils.encode_dss_signature(r, s),
                make(b"text %d" % i).digest(), ec.ECDSA(utils.Prehashed(kind)))
            got.append("fits")
        except InvalidSignature:
            got.append("doesn't fit")
    check(f"P-{bits}: others accept what it signs", ["fits"] * len(keys), got)
    check(f"P-{bits}: and it what others sign, and nothing else", want, run(more))
    fresh = [int(v, 16) for v in run([f"secret {bits} 0"] * 50)]
    check(f"P-{bits}: new secrets are different and not too big", [50, True],
        [len(set(fresh)), max(fresh).bit_length() <= bits and min(fresh) > 0])

# ---- RSA ----

made = [[int(v, 16) for v in line.split()] for line in run(["rsamake 1024 0"] * 4 +
    ["rsamake 2048 0", "rsamake 3072 0"])]
good = []
for bits, (n, e, d, p, q, part) in zip([1024] * 4 + [2048, 3072], made):
    good.append(n.bit_length() == bits and p * q == n and e == 65537 and
        e * d % lcm(p - 1, q - 1) == 1 and d < n // 2 and
        q * part % p == 1 and run([f"prime 0 0 {h(p)}", f"prime 0 0 {h(q)}"]) ==
        ["1", "1"] and pow(3, p - 1, p) == pow(7, q - 1, q) == 1 and p != q)
check("RSA keys are right", [True] * 6, good)
lines, want, more, more_want, more2 = [], [], [], [], []
kinds = {20: (hashlib.sha1, hashes.SHA1()), **hash_of}
keys = [rsa.RSAPrivateNumbers(p, q, d, d % (p - 1), d % (q - 1), part,
    rsa.RSAPublicNumbers(e, n)).private_key() for n, e, d, p, q, part in made]
keys += [rsa.generate_private_key(65537, b) for b in (1024, 1536, 2048, 2049, 4096)]
for k in keys:
    v = k.private_numbers()
    pub = v.public_numbers
    for size, (make, kind) in kinds.items():
        digest = make(b"hello").digest()
        sig = k.sign(digest, padding.PKCS1v15(), utils.Prehashed(kind))
        lines.append(f"rsasign 0 {size} {h(pub.n)} {h(pub.e)} {h(v.d)} {h(v.p)} "
            f"{h(v.q)} {digest.hex()}")
        want.append(sig.hex())
        start = f"rsafits 0 {size} {h(pub.n)} {h(pub.e)}"
        other = bytearray(sig)
        other[random.randrange(len(sig))] ^= 1 << random.randrange(7)
        for d, s, w in ((digest, sig, 1), (digest, other, 0), (digest, sig[1:], 0),
                (make(b"x").digest(), sig, 0)):
            more.append(f"{start} {d.hex()} {bytes(s).hex()}")
            more_want.append(str(w))
check("RSA signatures are the same as others'", want, run(lines))
check("only the right ones fit", more_want, run(more))
v = keys[4].private_numbers()
check("a broken key isn't used", ["no", "no"], run([
    f"rsasign 0 32 {h(v.public_numbers.n)} 010001 {h(v.d)} {h(v.p)} {h(v.q + 2)} "
    + "00" * 32, f"rsasign 0 32 {h(v.public_numbers.n)} 010001 {h(v.d ^ 8)} {h(v.p)} "
    f"{h(v.q)} " + "00" * 32]))
raise SystemExit(bad)
