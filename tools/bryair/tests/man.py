#!/usr/bin/env python3
# SPDX-License-Identifier: 0BSD
"""Tests usr.bin/bryair/man on Linux, with sanitizers on: small pages with what they have to
look like, searches, and then damaged pages.

man.py [SEED [SECONDS [PAGES]]]: the damage is another one for each seed. PAGES is a directory with
pages to damage and to search, such as contrib/mandoc."""
import gzip, os, pty, random, re, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
from html.parser import HTMLParser

here = os.path.dirname(os.path.abspath(__file__))
src = os.path.join(here, "../../../usr.bin/bryair")
seed = int(sys.argv[1]) if len(sys.argv) > 1 else 1
seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 20
pages = sys.argv[3] if len(sys.argv) > 3 else os.path.join(here, "../../../contrib/mandoc")
tmp = tempfile.TemporaryDirectory()
W = tmp.name
files = [f"{src}/man/{f}" for f in os.listdir(src + "/man") if f.endswith(".c")]
subprocess.run(["cc", "-g", "-O1", "-w", "-D_GNU_SOURCE", "-include", "errno.h",
    "-Dgetprogname()=program_invocation_short_name", "-fsanitize=address,undefined",
    "-fno-sanitize-recover=undefined", f"-I{src}/net", "-o", W + "/man", *files,
    src + "/net/base.c", src + "/net/inflate.c"], check=True)
for name in ("mandoc", "manpath", "apropos", "whatis", "makewhatis"):
    os.symlink("man", f"{W}/{name}")
env = dict(os.environ, LC_ALL="C.UTF-8", MANPATH=W + "/pages", POSIXLY_CORRECT="1",
    ASAN_OPTIONS="detect_leaks=0:max_allocation_size_mb=300")
for name in ("PAGER", "MANPAGER", "MANWIDTH", "MANSECT", "MANCOLOR"):
    env.pop(name, None)
bad = count = 0


def run(command, stdin="", **more):
    r = subprocess.run(command, shell=True, cwd=W, input=stdin.encode(), env=dict(env, PATH=W +
        ":" + os.environ["PATH"], **more), capture_output=True, timeout=30)
    return r.returncode, r.stdout.decode(errors="replace"), r.stderr.decode(errors="replace")


def check(what, got, wanted):
    global bad, count
    count += 1
    if got != wanted:
        bad += 1
        print(f"FAIL {what}\n  got    {got!r}\n  wanted {wanted!r}")


def body(source, options="-T utf8"):
    """What's between the first and the last line of a page"""
    code, out, err = run("mandoc -I os=X " + options, source)
    out = re.sub("_\b(.)", r"_\1", re.sub("(.)\b\\1", r"\1", out))
    return out.split("\n", 2)[2].rsplit("\n", 3)[0].strip("\n") + "\n" + err


def doc(text, options="-T utf8"):
    return body(".Dd January 1, 2027\n.Dt T 1\n.Os\n.Sh S\n" + text, options)


def old(text, options="-T utf8"):
    return body(".TH T 1\n.SH S\n" + text, options)


# Both languages
check("macros", doc(".Nm ls\nshows\n.Ar file ,\n.Fl a\nand\n.Xr cp 1 .\n"),
    "S\n     ls shows _f_i_l_e, -a and cp(1).\n")
check("sentences", doc("One.\nTwo\n.Pq three .\nFour\n"), "S\n     One.  Two (three).  Four\n")
check("list", doc(".Bl -tag -width 4n\n.It Fl a\nall\n.It Fl long\nmore\n.El\n"),
    "S\n     -a    all\n\n     -long\n           more\n")
check("bullets", doc(".Bl -bullet -compact\n.It\nx\n.It\ny\n.El\n"), "S\n     •   x\n     •   y\n")
check("columns", doc(".Bl -column aaaa bb\n.It a Ta b\n.It c Ta d\n.El\n"),
    "S\n     a       b\n     c       d\n")
check("literal", doc(".Bd -literal -offset indent\na   b\n  c\n.Ed\n"), "S\n           a   b\n             c\n")
check("function", doc(".Fn open \"const char *path\" \"int how\"\n"),
    "S\n     open(_c_o_n_s_t _c_h_a_r _*_p_a_t_h, _i_n_t _h_o_w)\n")
check("fonts", old(".B bold\n.IR a b\n\\fIx\\fP\n"), "S\n     bold _ab _x\n")
check("tag", old(".TP 4\n.B \\-a\nall\n.PP\nend\n"), "S\n     -a  all\n\n     end\n")
check("conditions", old(".ie n a\n.el b\n.if t c\n.nr x 2+3\n\\nx\n"), "S\n     a 5\n")
check("macro", old(".de X\n<\\\\$2 \\\\$1>\n..\n.X one two\n"), "S\n     <two one>\n")
check("characters", old("\\(co \\[u20AC] \\(->\n"), "S\n     © € →\n")
check("only ASCII", old("\\(co \\[u20AC] \\(->\n", "-T ascii"), "S\n     (C) EUR ->\n")
check("table", old(".TS\nbox;\nl|r.\na\t10\nbb\t5\n.TE\n", "-T ascii"),
    "S\n     +----+----+\n     | a  | 10 |\n     | bb |  5 |\n     +----+----+\n")
check("equation", old(".EQ\na over b + sqrt x sup 2\n.EN\n"), "S\n     _a/_b + √(_x)^2\n")
check("width", old("aaa bbb ccc ddd eee fff ggg\n", "-T ascii -O width=24"),
    "S\n     aaa bbb ccc ddd eee\n     fff ggg\n")
check("Latin-1", subprocess.run([W + "/mandoc", "-T", "utf8"], input=b".TH T 1\n.SH S\n\xe9t\xe9\n",
    capture_output=True, env=env).stdout.decode().split("\n")[3].strip(), "été")

# Pages in directories
os.makedirs(W + "/pages/man1")
os.makedirs(W + "/pages/man3")
os.makedirs(W + "/pages/man4/arm64")
os.makedirs(W + "/pages/de/man1")


def page(path, name, about, more="", section=1):
    with (gzip.open if path.endswith(".gz") else open)(f"{W}/pages/{path}", "wb") as f:
        f.write(f".Dd January 1, 2027\n.Dt {name.upper()} {section}\n.Os\n.Sh NAME\n.Nm {name}\n"
            f".Nd {about}\n.Sh DESCRIPTION\n{more}\n".encode())


page("man1/copy.1.gz", "copy ,\n.Nm dup", "copy files", ".Ev EDITOR\n.Fl x")
page("man1/open.1", "open", "open an app")
page("man3/open.3", "open", "open a file", ".Er EMFILE\n.Ev HOME", 3)
page("man4/arm64/led.4", "led", "a light", "", 4)
page("de/man1/open.1", "open", "ein Programm starten")
with open(W + "/pages/man1/also.1", "w") as f:
    f.write(".so man1/copy.1\n")
check("list", run("makewhatis pages"), (0, "", ""))
for name, command, wanted in (
    ("whatis", "whatis open", (0, "open(1) - open an app\nopen(3) - open a file\n", "")),
    ("nothing", "whatis ope", (1, "", "ope: nothing appropriate\n")),
    ("apropos", "apropos ^dup", (0, "copy, dup, also(1) - copy files\ncopy, dup(1) - copy files\n", "")),
    ("section", "apropos -s 3 open", (0, "open(3) - open a file\n", "")),
    ("text", "apropos =FILE", None),
    ("capitals", "apropos '~FILE'", (1, "", "~FILE: nothing appropriate\n")),
    ("key", "apropos Ev=home", (0, "open(3) - open a file\n", "")),
    ("and", "apropos Ev=E -a sec=3", (0, "open(3) - open a file\n", "")),
    ("or", r"apropos \( Fl=x -o Er~^EM \) -a open", (0, "open(3) - open a file\n", "")),
    ("arch", "apropos -S amd64 light", (1, "", "light: nothing appropriate\n")),
    ("its arch", "apropos light", (0, "led(4/arm64) - a light\n", "")),
    ("show a key", "apropos -O Er EMFILE Er=EMFILE", (0, "open(3) - EMFILE\n", "")),
    ("where", "man -w open", (0, W + "/pages/man1/open.1\n", "")),
    ("where 3", "man -w 3 open", (0, W + "/pages/man3/open.3\n", "")),
    ("with its section", "man -w 'open(3)' open.3", (0, W + "/pages/man3/open.3\n", "")),
    ("all", "man -aw open", (0, f"{W}/pages/man1/open.1\n{W}/pages/man3/open.3\n", "")),
    ("another name", "man -w dup", (0, W + "/pages/man1/also.1\n", "")),
    ("arm", "man -m arm64 -w led", (0, W + "/pages/man4/arm64/led.4\n", "")),
    ("not arm", "man -m amd64 -w led", (1, "", "No manual entry for led\n")),
    ("text of pages", "man -w -K 'Er EM'", (0, W + "/pages/man3/open.3\n", "")),
    ("none", "man nosuch", (1, "", "No manual entry for nosuch\n")),
    ("path", "manpath -q", (0, W + "/pages\n", "")),
    ("no PostScript", "mandoc -T ps pages/man1/open.1", None),
    ("lint", "mandoc -T lint bad.1", (3, "mandoc: bad.1:5:2: ERROR: no such macro: Xx\n"
        "mandoc: bad.1:6:2: ERROR: the end of this block is missing: Bd\n", "")),
):
    with open(W + "/bad.1", "w") as f:
        f.write(".Dd January 1, 2027\n.Dt T 1\n.Os\n.Sh S\n.Xx\n.Bd -literal\nx\n")
    got = run(command)
    if wanted:
        check(name, got, wanted)
    elif name == "text":
        check(name, got[1].count("copy files"), 2)
    else:
        check(name, got[0], 5)
check("German", "Programm" in run("man open", LC_ALL="de_DE.UTF-8")[1], True)
check("English", "Programm" in run("man -o open", LC_ALL="de_DE.UTF-8")[1], False)
check("so", "copy files" in run("man also")[1], True)
run("rm pages/man1/open.1; makewhatis -u pages pages/man1/open.1")
check("taken out", run("whatis open")[1], "open(3) - open a file\n")
page("man1/new.1", "new", "another")
run("makewhatis -d pages man1/new.1")
check("added", run("whatis new")[1], "new(1) - another\n")
os.remove(W + "/pages/mandoc.db")
check("without a list", run("whatis open new")[1], "new(1) - another\nopen(3) - open a file\n")


# With a terminal, the pager gets the page.
def in_terminal(command, **more):
    m, s = pty.openpty()
    p = subprocess.Popen(command, shell=True, cwd=W, stdin=s, stdout=s, stderr=s,
        env=dict(env, PATH=W + ":" + os.environ["PATH"], **more))
    os.close(s)
    out = b""
    try:
        while part := os.read(m, 9999):
            out += part
    except OSError:
        pass
    p.wait()
    os.close(m)
    return out.decode()


check("pager", "XXX" in in_terminal("man new", MANPAGER="sed s/another/XXX/"), True)
check("PAGER", "XXX" in in_terminal("man new", PAGER="sed s/another/XXX/"), True)
check("-P", "XXX" in run("man -P 'sed s/another/XXX/' new")[1], True)
check("no pager", "another" in run("man new", PAGER="false")[1], True)


# Web pages have everything inside something else where that may be.
class Tags(HTMLParser):
    def __init__(self, page):
        super().__init__()
        self.open, self.wrong = [], []
        self.feed(page)
        self.close()
        self.wrong += self.open

    def handle_starttag(self, tag, _):
        up = self.open[-1] if self.open else ""
        may = {"dt": ["dl"], "dd": ["dl"], "li": ["ul", "ol"], "tr": ["table"], "td": ["tr"]}
        if up not in may.get(tag, [up]) or up in ("p", "pre", "dt", "h1", "h2") and tag in (
                "p", "pre", "dl", "ul", "ol", "table", "h1", "h2"):
            self.wrong.append((self.getpos(), tag, up))
        if tag not in ("meta", "br", "link"):
            self.open.append(tag)

    def handle_endtag(self, tag):
        if not self.open or self.open.pop() != tag:
            self.wrong.append((self.getpos(), "/" + tag))


code, out, err = run("mandoc -T html -O man=%N.%S.html", ".Dd January 1, 2027\n.Dt T 1\n.Os\n"
    ".Sh S \"<&\"\n.Xr cp 1\n.Lk https://example.org x\n.Bd -literal\n<a>\n.Ed\n")
check("escapes", "<h1 id=\"S_&lt;&amp;\">" in out and "&lt;a&gt;" in out, True)
check("links", '<a href="cp.1.html">' in out and '<a href="https://example.org">' in out, True)

# Damaged pages
every = [os.path.join(pages, f) for f in sorted(os.listdir(pages)) if re.search(r"\.[1-9]$", f)]
lines = rb""".El|.Bl -column a b c|.Bl -tag -width|.Bd -literal -offset 99|.Ed|.Xo|.Xc|.Oo|.Oc|.TS
l|l n
.
a;b	c
.TE|.EQ
a over {b sub
.EN|.TP|.RS|.RE|.Sh|.Ss|.SH|.It|.It a Ta b|.nf|.fi|.ce 9|.ti +999|.in 99999999n|.ll 3|.de X
\$1 \$*
.X a
..
.X b|.Fo|.Fc|.Nm|\h'99999999n'|\w'|\l'999999999n'|\*(|\N'|\[u110000]|.Eo|.Ec|.Ao Bo|.Bf|.Ef|.Sm off|.ds a \*a\*a|.Rs|.Re|.%A|.ie n \{|.\}|.el|.Bk|\z\z|.tr ab|.UR|.UE|.Dt|.TH|.Dd|.ta""".split(b"|")
lines = [l for l in lines if l]
until = time.time() + seconds


def damaged(n):
    r = random.Random(seed * 1000000 + n)
    names = []
    for k in range(20):
        text = open(r.choice(every), "rb").read()[:30000].split(b"\n")
        for _ in range(r.randint(1, 30)):
            i, how = r.randrange(len(text) + 1), r.randrange(6)
            if how < 3 or i == len(text):
                text.insert(i, r.choice(lines))
            elif how == 3:
                del text[i:i + r.randint(1, 5)]
            elif how == 4 and text[i]:
                j = r.randrange(len(text[i]))
                text[i] = text[i][:j] + bytes([r.randrange(1, 256)]) + text[i][j + r.randrange(2):]
            else:
                text.insert(r.randrange(len(text)), text[i])
        names.append(f"{W}/d{n}.{k}")
        open(names[-1], "wb").write(b"\n".join(text))
    for how in ("-T utf8", "-T html -O toc", "-T ascii -O width=30", "-T lint"):
        code, out, err = run(f"mandoc {how} d{n}.*")
        if code not in (0, 3) or err:
            return f"mandoc {how} d{n}.*: {code} {err[:900]}"
    for name in names:
        page = run(f"mandoc -T html {name}")[1]
        if page and Tags(page).wrong:
            return f"{name}: {Tags(page).wrong[:3]} {open(name, 'rb').read()!r}"
        os.remove(name)


n = 0
with ThreadPoolExecutor(os.cpu_count()) as pool:
    while time.time() < until and not bad:
        for wrong in pool.map(damaged, range(n, n + 2 * os.cpu_count())):
            if wrong:
                bad += 1
                print("FAIL", wrong)
        n += 2 * os.cpu_count()
print(f"{count} checks and {n * 20} damaged pages, {bad} failed")
sys.exit(bad > 0)
