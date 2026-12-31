#!/usr/bin/env python3
"""rclone as FreeSCP ships and tests it: the version of native/rclone/rclonerelease.h, compared with the checksum there.

  get-rclone.py <target file> [system ...]     system: osx-arm64 osx-amd64 linux-amd64 linux-arm64 (default: this one)

Two systems (a universal application) are put together with lipo. Kept in a cache, so it is downloaded once.
"""
import hashlib, io, os, platform, re, shutil, subprocess, sys, tempfile, urllib.request, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))


def this_system():
    return ("osx" if sys.platform == "darwin" else "linux") + ("-arm64" if platform.machine() in ("arm64", "aarch64") else "-amd64")


def get(system=None):
    system = system or this_system()
    text = open(os.path.join(HERE, "..", "rclone", "rclonerelease.h")).read()
    version = re.search(r'kVersion\[\] = "([^"]+)"', text).group(1)
    want = re.search(r'"%s", "([0-9a-f]{64})"' % system, text).group(1)
    to = os.path.join(os.environ.get("RCLONE_CACHE") or os.path.join(os.path.expanduser("~"), ".cache", "freescp-build"), "rclone-" + want[:16])
    name = "rclone-v%s-%s" % (version, system); archive = os.path.join(to, name + ".zip"); program = os.path.join(to, "rclone")
    os.makedirs(to, exist_ok=True)
    def good(d): return hashlib.sha256(d).hexdigest() == want
    data = open(archive, "rb").read() if os.path.exists(archive) else b""
    if not good(data):
        url = "https://downloads.rclone.org/v%s/%s.zip" % (version, name)
        data = urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "FreeSCP"}), timeout=120).read()
        if not good(data): sys.exit("rclone: wrong checksum of " + url)
        with open(archive + ".new", "wb") as f: f.write(data)
        os.replace(archive + ".new", archive)
    with tempfile.NamedTemporaryFile(dir=to, delete=False) as f: f.write(zipfile.ZipFile(io.BytesIO(data)).read(name + "/rclone"))
    os.chmod(f.name, 0o755); os.replace(f.name, program)
    return program


if __name__ == "__main__":
    if len(sys.argv) < 2: sys.exit(__doc__)
    programs = [get(s) for s in sys.argv[2:] or [this_system()]]
    if len(programs) == 1: shutil.copy(programs[0], sys.argv[1])
    else:
        # The official programs are marked "macOS 26 or later", only because they are built there: Go supports older ones, and the system
        # functions they need are all old. (The mark and the signature go together: a new one, which release-macos.sh replaces with ours.)
        with tempfile.TemporaryDirectory() as d:
            thin = []
            for i, p in enumerate(programs):
                thin.append(os.path.join(d, str(i)))
                subprocess.run(["vtool", "-set-build-version", "macos", "13.0", "26.0", "-replace", "-output", thin[-1], p], check=True, stderr=subprocess.DEVNULL)
            subprocess.run(["lipo", "-create", "-output", sys.argv[1], *thin], check=True)
        subprocess.run(["codesign", "--force", "-s", "-", sys.argv[1]], check=True, stderr=subprocess.DEVNULL)
    os.chmod(sys.argv[1], 0o755)
