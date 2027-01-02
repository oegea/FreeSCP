#!/usr/bin/env python3
"""The console of scripting (scriptrunner.cpp) at a terminal: scriptpty.py <case> <url> <work dir> <where the server keeps /config> <program> [arguments]
Prints what was seen and "OK <case>", or "NO <what was waited for in vain>" and the end of the output."""
import os, pty, re, select, shutil, signal, sys, time

case, url, work, remote, program = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5:]
out = b""


def start(*arguments):
    global out, pid, fd
    out = b""
    pid, fd = pty.fork()
    if pid == 0:
        os.execvp(program[0], program + list(arguments))


def read():
    global out
    while select.select([fd], [], [], 0)[0]:
        try:
            data = os.read(fd, 65536)
        except OSError:
            return
        if not data:
            return
        out += data


def until(what, seconds=40):
    end = time.time() + seconds
    while time.time() < end:
        read()
        if what() if callable(what) else what.encode() in out:
            return True
        time.sleep(0.02)
    print(out.decode("utf-8", "replace")[-1500:])
    print("NO", what if isinstance(what, str) else what.__name__)
    try:
        os.kill(pid, signal.SIGKILL)
    except OSError:
        pass
    sys.exit(1)


def clear():
    global out
    read()
    out = b""


def send(text):
    os.write(fd, text.encode())


def ended(*codes):
    status = []

    def the_end():
        p, s = os.waitpid(pid, os.WNOHANG)
        if p:
            status.append(os.waitstatus_to_exitcode(s))
        return p != 0
    until(the_end)
    if status[0] not in codes:
        print(out.decode("utf-8", "replace")[-1500:]); print("NO code", codes, "but", status); sys.exit(1)


def file(name, content=None):
    def there():
        try:
            return content is None or open(os.path.join(remote, name)).read() == content
        except OSError:
            return False
    there.__name__ = "file " + name
    return there


def gone(name):
    def not_there():
        return not os.path.exists(os.path.join(remote, name))
    not_there.__name__ = "no " + name
    return not_there


def write(name, content):
    with open(os.path.join(work, name), "w") as f:
        f.write(content)


if case == "typed":          # commands typed, a mistake, an empty line, a host key that is asked about, a password that is not shown
    start("-console")
    until("winscp> "); clear(); send("open " + re.sub(r":[^:@/]*@", "@", url) + "\n")
    until("(A)ccept"); clear(); send("a")
    until("assword"); clear(); send("winscp123\n")
    until("Session started."); until("winscp> ")
    if b"winscp123" in out:
        print(out.decode("utf-8", "replace")); print("NO the password is shown"); sys.exit(1)
    clear(); send("\n"); until("winscp> "); clear(); send("bogus\n"); until("bogus'"); until("winscp> ")
    clear(); send("pwd\n"); until("/config"); until("winscp> "); clear(); send("exit\n"); ended(1)          # (a command has failed)
elif case == "interrupt":    # Ctrl+C in a long transfer: it stops, and what was there before is whole
    write("big", "x" * 30000000); start("-command", "open " + url, "put -speed=200 %s/big /config/sct-int/" % work, "exit")
    until("big "); until("KB/s"); time.sleep(0.3); t = time.time(); send("\x03"); until("erminated by user"); ended(1)
    if time.time() - t > 10:
        print("NO it took too long"); sys.exit(1)
elif case == "overwrite":    # the question when a file exists, answered by hand
    write("ow", "new"); start("-command", "open " + url, "option confirm on", "option batch off", "put %s/ow /config/sct-int/ow" % work, "exit")
    until("(N)o"); clear(); send("n"); ended(0)
    if open(os.path.join(remote, "sct-int/ow")).read() != "old":
        print("NO it was overwritten"); sys.exit(1)
elif case == "keep":         # keepuptodate
    os.makedirs(os.path.join(work, "k/sub")); write("k/a", "a")
    start("-command", "open " + url, "keepuptodate -delete %s/k /config/sct-keep" % work, "exit")
    until("Watching for changes in 2 directories")
    write("k/b", "b"); until(file("sct-keep/b", "b"))
    os.mkdir(os.path.join(work, "k/new")); write("k/new/c", "c"); until(file("sct-keep/new/c", "c"))
    until("in 3 directories"); write("k/new/d", "d"); until(file("sct-keep/new/d", "d"))
    shutil.rmtree(os.path.join(work, "k/new")); time.sleep(2.5); os.mkdir(os.path.join(work, "k/new")); write("k/new/c", "again"); write("k/new/f", "f")
    until(file("sct-keep/new/c", "again")); until(file("sct-keep/new/f", "f"))          # (deleted and made again, as by a build)
    write("k/b", "changed"); until(file("sct-keep/b", "changed"))
    os.remove(os.path.join(work, "k/b")); until(gone("sct-keep/b"))
    # (0 while it only watches, 1 if something was still being done - the deletion may not have been over - as with WinSCP)
    send("\x03"); until("erminated by user"); ended(0, 1)
elif case == "master":       # the master password, typed
    start("-command", "open " + url, "pwd", "exit")
    until("aster password:"); clear(); send("wrong\n"); until("not the master password"); clear(); send("m1\n"); until("/config")
    if b"m1" in out:
        print(out.decode("utf-8", "replace")); print("NO the password is shown"); sys.exit(1)
    ended(0)
elif case == "passphrase":   # of a key
    start("-command", "open " + url, "pwd", "exit"); until("assphrase"); clear()
    send("keypass\n"); until("/config"); ended(0) if b"keypass" not in out else sys.exit("NO the passphrase is shown")
print("OK", case)
