#!/usr/bin/env python3
# SPDX-License-Identifier: 0BSD
"""Tests usr.bin/bryair/bpager on Linux, with sanitizers on: keys go to it in a terminal,
and what it draws after the last of them has to have the right text in it."""
import fcntl, gzip, os, pty, re, select, struct, subprocess, sys, tempfile, termios, time

here = os.path.dirname(os.path.abspath(__file__))
src = os.path.join(here, "../../../usr.bin/bryair")
tmp = tempfile.TemporaryDirectory()
W = tmp.name
files = [f"{src}/bpager/{f}" for f in os.listdir(src + "/bpager") if f.endswith(".c")]
subprocess.run(["cc", "-g", "-O1", "-w", "-D_GNU_SOURCE", "-include", "errno.h",
    "-include", "string.h", "-Dgetprogname()=program_invocation_short_name",
    "-DREG_STARTEND=4", "-fsanitize=address,undefined",
    "-fno-sanitize-recover=undefined", f"-I{src}/common", "-o", W + "/less", *files,
    src + "/common/term.c"], check=True)
for name in ("more", "bpager"):
    os.symlink("less", f"{W}/{name}")
with open(W + "/lines", "w") as f:
    f.writelines(f"line {i} of it{' BAR' if i % 50 == 0 else ''}\n"
        for i in range(1, 501))
with open(W + "/second", "w") as f:
    f.write("another file\n" * 50)
with open(W + "/long", "w") as f:
    f.write("x" * 200 + "END\nsecond\n")
with open(W + "/man", "w") as f:
    f.write("N\bNA\bAM\bME\bE _\bx \x1b[31mred\x1b[m \x07\n")
with open(W + "/packed", "wb") as f:
    f.write(gzip.compress(b"what was packed\n" * 50))
bad = 0
ESCAPE = re.compile(r"\x1b(\[[0-9;?]*[A-Za-z]|[=>])")


def run(command, keys, env):
    m, s = pty.openpty()
    fcntl.ioctl(s, termios.TIOCSWINSZ, struct.pack("HHHH", 24, 80, 0, 0))
    every = dict(os.environ, TERM="xterm", LC_ALL="C.UTF-8", PATH=W + ":" +
        os.environ["PATH"], ASAN_OPTIONS="detect_leaks=0")
    for name in ("LESS", "MORE", "LESSOPEN", "LESSCLOSE"):
        every.pop(name, None)
    p = subprocess.Popen(command, shell=True, cwd=W, stdin=s, stdout=s, stderr=s,
        env=dict(every, **env), start_new_session=True, preexec_fn=lambda:
        fcntl.ioctl(0, termios.TIOCSCTTY, 0))
    os.close(s)
    shown, all_of_it = b"", b""
    for key in [None] + list(keys):
        if key:
            try:
                os.write(m, key.encode())
            except OSError:
                break
            shown = b""
        wait = 2.0
        while select.select([m], [], [], wait)[0]:
            try:
                part = os.read(m, 65536)
            except OSError:
                break
            if not part:
                break
            shown += part
            all_of_it += part
            wait = 0.15
    try:
        code = p.wait(0.3)
    except subprocess.TimeoutExpired:
        code = None
        p.kill()
        p.wait()
    os.close(m)
    return shown.decode("utf8", "replace"), all_of_it.decode("utf8", "replace"), code


def check(command, keys, want, code=None, env={}, raw=False):
    """want is text that's there, or isn't if it starts with "no: "."""
    global bad
    shown, everything, was = run(command, keys, env)
    text = shown if raw else ESCAPE.sub("", shown)
    wrong = [w for w in ([want] if isinstance(want, str) else want)
        if (w[4:] in text if w.startswith("no: ") else w not in text)]
    if "Sanitizer" in everything or "runtime error" in everything:
        wrong.append(everything[-2000:])
    if was != code:
        wrong.append(f"exit {was} and not {code}")
    print("WRONG" if wrong else "ok   ", command, keys, env or "", wrong or "")
    bad |= bool(wrong)


check("less lines", [], ["line 1 of it", "line 23 of it", "no: line 24 of it"])
check("less lines", [" "], "line 46 of it")
check("less lines", ["G"], ["line 500 of it", "(end)"])
check("less lines", ["100g"], ["line 100 of it", "line 122 of it"])
check("less lines", ["50%"], "line 25")
check("less lines", ["/BAR\r"], "line 50 of it")
check("less lines", ["/BAR\r", "n"], "line 100 of it")
check("less lines", ["200g", "?BAR\r", "N"], "line 250 of it")
check("less lines", ["/bar\r"], "not found")
check("less -i lines", ["/bar\r"], "line 50 of it")
check("bpager lines", ["/bar\r"], "line 50 of it")
check("less lines", ["/nothing like it\r"], "not found")
check("less lines", ["&BAR\r"], ["line 50 of it", "line 500 of it", "no: line 51 "])
check("less lines", ["100g", "ma", "G", "'a"], "line 100 of it")
check("less lines second", [":n"], "another file")
check("less lines second", [":n", ":p"], "line 1 of it")
check("less lines", [":e second\r"], "another file")
check("less -N lines", [], " 23 line 23 of it")
check("less lines", ["-N\r"], "line 1 of it")
check("less +100 lines", [], "line 100 of it")
check("less +/BAR lines", [], "line 50 of it")
check("less -S long", [], ["second", "no: END"])
check("less long", [], ["END", "second"])
check("less -P '%f at %lt' lines", [], "lines at 1")
check("less lines", [], "lines at 1", env={"LESS": "-P%f at %lt"})
check("less man", [], ["NAME x red ^G"])
check("less man", [], ["\x1b[0;31mred"], raw=True)
check("less lines", ["q"], "", 0)
check("less lines", ["!echo from the sh''ell\r"], "from the shell")
check("less lines", ["!echo no\r"], "no: \nno", env={"LESSSECURE": "1"})
check("less lines", [], "another file", env={"LESSOPEN": "echo second; : %s"})
check("less packed", [], "what was packed", env={"LESSOPEN": "|gzip -dc %s"})
check("seq 1000 | less", ["G"], "1000")
check("seq 1000 | less", ["G", "s all\r"], "no: rror")
check("less -F man", [], "NAME x", 0)
check("more man", [" "], "", 0)
check("more lines", ["q"], "", 0)
check("less missing", [], "missing", 1)
check("less /dev/null", [], "file", 1)
for command in ("less lines", "less < lines", "cat lines | more"):
    got = subprocess.run(command + " | cmp - lines", shell=True, cwd=W,
        env=dict(os.environ, PATH=W + ":" + os.environ["PATH"]))
    print("ok   " if not got.returncode else "WRONG", command, "| cmp")
    bad |= got.returncode != 0
print("Something was WRONG" if bad else "All of it is right")
sys.exit(bad)
