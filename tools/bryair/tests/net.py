#!/usr/bin/env python3
# SPDX-License-Identifier: 0BSD
"""Tests usr.bin/bryair/net: signatures, and getting files from a web server that
does everything wrong that can be. The openssl program makes the certificates and
checks some of the signatures. With Wycheproof's ed25519_test.json (from
github.com/C2SP/wycheproof) as an argument, it tries all of those, too."""
import json, os, random, socket, ssl, subprocess, sys, tempfile, threading

here = os.path.dirname(os.path.abspath(__file__))
net = os.path.join(here, "../../../usr.bin/bryair/net")
tmp = tempfile.TemporaryDirectory()
os.chdir(tmp.name)
sources = [os.path.join(net, f) for f in os.listdir(net) if f.endswith(".c")]
subprocess.run(["cc", "-std=c11", "-D_GNU_SOURCE", "-g", "-O1", "-Wall", "-Wextra",
    "-fsanitize=address,undefined", "-fno-sanitize-recover", "-I" + net, "-o", "net",
    os.path.join(here, "net.c"), *sources], check=True)
bad = 0


def check(what, want, got):
    global bad
    if want == got:
        print("ok   ", what)
    else:
        print("WRONG", f"{what}: {got!r:.200}, not {want!r:.200}")
        bad = 1


# ---- Signatures ----

def signs(lines):
    p = subprocess.run(["./net", "sign"], input="\n".join(lines) + "\n", text=True,
        capture_output=True)
    return p.stdout.split("\n")[:-1] if p.returncode == 0 else p.stderr


# RFC 8032, 7.1: secret, public, text, signature
examples = [l.split() for l in """
9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60 \
d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a - \
e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc\
61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b
4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb \
3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c 72 \
92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e4\
58f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00
c5aa8df43f9f837bedb7442f31dcb7b166d38535076f094b85ce3a2e0b4458f7 \
fc51cd8e6218a1a38da47ed00230f0580816ed13ba3303ac5deb911548908025 af82 \
6291d657deec24024827e69c3abe01a30ce548a284743a445e3680d7db5ac3ac18ff9b538d16f290a\
e67f760984dc6594a7c15e9716ed28dc027beceea1ec40a
""".replace("\\\n", "").strip().split("\n")]
check("signatures are as the standard has them", [f"{p} {s}" for _, p, _, s in
    examples], signs([f"S {k} {t} -" for k, _, t, _ in examples]))
check("they fit", ["1"] * 3, signs([f"V {p} {t} {s}" for _, p, t, s in examples]))
_, p, t, s = examples[2]
lines = []
for i in range(0, 512, 3):
    other = bytearray.fromhex(s)
    other[i // 8] ^= 1 << i % 8
    lines.append(f"V {p} {t} {other.hex()}")
for i in range(0, 256, 3):
    other = bytearray.fromhex(p)
    other[i // 8] ^= 1 << i % 8
    lines.append(f"V {other.hex()} {t} {s}")
lines += [f"V {p} af83 {s}", f"V {p} - {s}", f"V {p} {t} {s[:-2]}",
    f"V {'01' + 31 * '00'} {t} {'01' + 63 * '00'}"]
# The same signature, with what its second half is counted by added to that
count = 2**252 + 27742317777372353535851937790883648493
more = int.from_bytes(bytes.fromhex(s)[32:], "little") + count
lines.append(f"V {p} {t} {s[:64]}{more.to_bytes(32, 'little').hex()}")
check("nothing else does", ["0"] * len(lines), signs(lines))

key = os.path.join(here, "../key.c")
subprocess.run(["cc", "-D_GNU_SOURCE", "-I" + net, "-o", "key", key, *[os.path.join(
    net, f) for f in ("sign.c", "hash.c", "base.c")]], check=True)
good = 0
for i in range(8):
    text = os.urandom(random.randrange(1, 90000))
    open("text", "wb").write(text)
    if os.path.exists("k"):
        os.remove("k")
    if i % 2:
        subprocess.run(["./key", "new", "k"], check=True)
    else:
        subprocess.run("openssl genpkey -algorithm ed25519 -out k", shell=True,
            check=True, stderr=subprocess.DEVNULL)
    with open("text", "rb") as f:
        sign = subprocess.run(["./key", "sign", "k"], stdin=f,
            capture_output=True).stdout
    theirs = subprocess.run("openssl pkeyutl -sign -rawin -inkey k -in text",
        shell=True, capture_output=True).stdout
    ours = subprocess.run(["./key", "public", "k"], capture_output=True).stdout
    other = subprocess.run("openssl pkey -in k -pubout", shell=True,
        capture_output=True).stdout
    good += sign == theirs and len(sign) == 64 and ours == other
check("openssl makes the same signatures and keys", 8, good)
check("only its owner can read a key", "600", oct(os.stat("k").st_mode)[-3:])
before = open("k").read()
check("a key isn't overwritten", (1, before), (subprocess.run(["./key", "new", "k"],
    stderr=subprocess.DEVNULL).returncode, open("k").read()))
if len(sys.argv) > 1:
    cases = [(g["publicKey"]["pk"], c) for g in json.load(open(os.path.join(here,
        sys.argv[1])))["testGroups"] for c in g["tests"]]
    got = signs([f"V {k} {c['msg'] or '-'} {c['sig'] or '-'}" for k, c in cases])
    check(f"Wycheproof, all {len(cases)}", ["1" if c["result"] == "valid" else "0"
        for _, c in cases], got)

# ---- Certificates ----

def openssl(line):
    subprocess.run("openssl " + line, shell=True, check=True,
        stderr=subprocess.DEVNULL)


def certificate(name, ext, signer="ca", days=30, kind="ec -pkeyopt "
        "ec_paramgen_curve:P-256"):
    openssl(f"req -new -newkey {kind} -nodes -keyout {name}.key -out {name}.csr "
        f"-subj /CN={name}")
    open("ext", "w").write(ext)
    openssl(f"x509 -req -in {name}.csr -CA {signer}.pem -CAkey {signer}.key "
        f"-days {days} -extfile ext -out {name}.pem")


for ca in ("ca", "stranger"):
    openssl(f"req -x509 -newkey rsa:2048 -nodes -keyout {ca}.key -out {ca}.pem "
        f"-subj /CN={ca} -days 30 -addext basicConstraints=critical,CA:TRUE")
certificate("good", "subjectAltName=DNS:localhost")
certificate("rsa", "subjectAltName=DNS:localhost", kind="rsa:2048")
certificate("other", "subjectAltName=DNS:example.org")
certificate("unknown", "subjectAltName=DNS:localhost", "stranger")
open("list", "w").close()
open("serial", "w").write("77")
open("conf", "w").write("""[ca]
default_ca=a
[a]
database=list
serial=serial
new_certs_dir=.
default_md=sha256
policy=p
[p]
commonName=supplied
""")
openssl("ca -batch -notext -config conf -in good.csr -cert ca.pem -keyfile ca.key "
    "-extfile ext -startdate 20200101000000Z -enddate 20210101000000Z -out dated.pem")

# ---- The server ----

DATA = random.Random(1).randbytes(300_000)
answers = {}
ports = {}


def serve(name, context=None):
    s = socket.create_server(("localhost", 0))
    ports[name] = s.getsockname()[1]

    def one(c):
        try:
            c.settimeout(20)
            if context:
                c = context.wrap_socket(c, server_side=True)
            ask = b""
            while b"\r\n\r\n" not in ask:
                part = c.recv(4096)
                if not part:
                    return
                ask += part
            path = ask.split(b" ")[1].decode()
            start = 0
            for l in ask.split(b"\r\n"):
                if l.lower().startswith(b"range: bytes="):
                    start = int(l[13:].split(b"-")[0])
            answer = answers.get(path, b"")
            c.sendall(answer(start) if callable(answer) else answer)
            if context:
                c = c.unwrap()
            c.shutdown(socket.SHUT_WR)
            while c.recv(4096):
                pass
        except (OSError, ssl.SSLError):
            pass
        finally:
            c.close()

    def all_of_them():
        while True:
            threading.Thread(target=one, args=(s.accept()[0],), daemon=True).start()

    threading.Thread(target=all_of_them, daemon=True).start()


def context(cert, key=None, **how):
    c = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    c.load_cert_chain(cert + ".pem", (key or cert) + ".key")
    for k, v in how.items():
        setattr(c, k, v)
    return c


serve("plain")
serve("good", context("good"))
serve("rsa", context("rsa"))
serve("old tls", context("good", maximum_version=ssl.TLSVersion.TLSv1_2))
serve("other", context("other"))
serve("unknown", context("unknown"))
serve("dated", context("dated", "good"))

env = {k: v for k, v in os.environ.items() if k.lower() not in ("https_proxy",
    "http_proxy", "no_proxy")}
env["SSL_CERT_FILE"] = os.path.abspath("ca.pem")


def get(path, start=None, server="plain"):
    scheme = "http" if server == "plain" else "https"
    p = subprocess.run(["./net", "get", f"{scheme}://localhost:{ports[server]}{path}",
        *([str(start)] if start else [])], capture_output=True, env=env, timeout=60)
    if p.returncode == 0:
        return p.stdout
    if p.returncode == 1:
        return p.stdout.decode()
    return "broke" if p.returncode == 2 else p.stderr.decode()[:3000]


def head(status, *lines):
    return "\r\n".join([f"HTTP/1.1 {status}", *lines, "", ""]).encode()


def chunks(data, size, end=b"0\r\n\r\n"):
    return b"".join(b"%x;a=b\r\n%s\r\n" % (len(data[i:i + size]), data[i:i + size])
        for i in range(0, len(data), size)) + end


whole = head("200 OK", f"Content-Length: {len(DATA)}") + DATA
answers["/whole"] = whole
answers["/to-the-end"] = head("200 OK") + DATA
answers["/chunks"] = head("200 OK", "transfer-encoding:chunked") + chunks(DATA, 7777)
answers["/trailer"] = head("200 OK", "Transfer-Encoding: chunked") + chunks(DATA, 99,
    b"0\r\nA: b\r\n\r\n")
answers["/part"] = lambda n: head("206 Partial Content", "Content-Range: bytes "
    f"{n}-{len(DATA) - 1}/{len(DATA)}", f"Content-Length: {len(DATA) - n}") + DATA[n:]
answers["/hints"] = head("103 Early Hints", "Link: </a>") + whole
for path in ("/whole", "/to-the-end", "/chunks", "/trailer", "/hints"):
    check(f"GET {path}", True, get(path) == DATA)
    check("  from its middle", True, get(path, 123_456) == DATA[123_456:])
check("GET /part", True, get("/part", 123_456) == DATA[123_456:])
broke = "The connection broke."
answers["/wrong-part"] = lambda n: head("206 Partial Content", "Content-Range: bytes "
    "5-9/10", "Content-Length: 5") + b"56789"
check("another part than what was wanted", "206 " + broke, get("/wrong-part", 6))
answers["/404"] = head("404 Not Found", "Content-Length: 4") + b"gone"
check("something that isn't there", "404 The server doesn't have it.", get("/404"))
answers["/short"] = whole[:-1]
check("it ends too early", "broke", get("/short"))
answers["/short-chunks"] = answers["/chunks"][:-3]
check("without the last chunk, too", "broke", get("/short-chunks"))
for what, lines in {"two lengths": ["Content-Length: 5", "Content-Length: 6"],
        "no number": ["Content-Length: -5"], "a huge one": ["Content-Length: " + "9" *
        40], "packed": ["Content-Encoding: gzip"], "a strange way": [
        "Transfer-Encoding: gzip, chunked"]}.items():
    answers["/odd"] = head("200 OK", *lines) + b"12345"
    check(f"an odd answer: {what}", "200 " + broke, get("/odd"))
answers["/long"] = head("200 OK", "A: " + "b" * 20000) + b"1"
check("an endless line", "200 " + broke, get("/long"))
answers["/many"] = head("200 OK", *["A: b"] * 300) + b"1"
check("endless lines", "200 " + broke, get("/many"))
answers["/wait"] = head("100 Continue") * 50
check("endless waiting", "100 " + broke, get("/wait"))
for what, text in {"no number": b"zz\r\n", "a huge one": b"f" * 17 + b"\r\n",
        "a negative one": b"-5\r\n12345\r\n0\r\n\r\n", "one that's longer": b"5\r\n"
        b"123456\r\n0\r\n\r\n"}.items():
    answers["/odd"] = head("200 OK", "Transfer-Encoding: chunked") + text
    check(f"an odd chunk: {what}", "broke", get("/odd"))

answers["/a/moved"] = head("302 Found", "Location: ../whole?", "Content-Length: 0")
answers["/whole?"] = whole
answers["/to-plain"] = head("301 Moved", "Location: http://localhost:"
    f"{ports['plain']}/whole")
answers["/to-safe"] = head("307 Temporary", "Location: https://localhost:"
    f"{ports['good']}/part")
answers["/loop"] = head("302 Found", "Location: /loop")
answers["/file"] = head("302 Found", "Location: file:///etc/passwd")
answers["/inject"] = head("302 Found", "Location: /whole HTTP/1.1\tX: y")
nonsense = "That address makes no sense."
check("it has moved", True, get("/a/moved") == DATA)
check("to an encrypted one", True, get("/to-safe", 9) == DATA[9:])
check("but not the other way round", "301 " + nonsense, get("/to-plain", None, "good"))
check("not in circles", "302 " + nonsense, get("/loop"))
answers["/whole%20HTTP/1.1X:%20y"] = head("200 OK") + b"one line"
check("and it's one request", b"one line", get("/inject"))
check("and not to files here", "302 " + nonsense, get("/file"))

for server in ("good", "rsa", "old tls"):
    check(f"encrypted: {server}", True, get("/whole", None, server) == DATA)
who = "0 The server can't prove who it is."
for server in ("other", "unknown", "dated"):
    check(f"a certificate that's no good: {server}", who, get("/whole", None, server))

# Broken bytes: whatever comes of it, it ends by itself and touches no memory it
# shouldn't.
dice = random.Random(2)
odd = []
samples = [answers[p][:3000] for p in ("/whole", "/chunks", "/trailer", "/hints",
    "/a/moved", "/404")]
for i in range(300):
    b = bytearray(dice.choice(samples))
    for _ in range(dice.randrange(1, 6)):
        at = dice.randrange(min(len(b), 200))
        how = dice.randrange(3)
        if how == 0:
            b[at] = dice.randrange(256)
        elif how == 1:
            del b[at:at + dice.randrange(9)]
        else:
            b[at:at] = dice.choice((b"\r\n", b"9" * 30, b"\0", b":", b"ffffffff", b"-"))
    answers["/broken"] = bytes(b)
    got = get("/broken", dice.choice((None, 7)))
    if isinstance(got, str) and "Sanitizer" in got or "runtime error" in str(got):
        odd.append((bytes(b), got))
check("300 broken answers", [], odd[:1])
sys.exit(bad)
