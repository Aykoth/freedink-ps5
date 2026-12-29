# SPDX-License-Identifier: GPL-3.0-or-later
"""Sends finished graphics files to the PS5, to the drive where FreeDink's game files are. Only touches freedink/hd/*.pak there."""
import ftplib, hashlib, os
ROOTS = ("/data", "/mnt/ext1", *(f"/mnt/usb{i}" for i in range(8)))            # the game looks in this order
TITLES = ("PPSA89215", "PPSA89221")
def names(f, d):
    lines = []
    try: f.retrlines("LIST " + d, lines.append)
    except ftplib.error_perm: return set()
    return {l.split(None, 8)[8] for l in lines if len(l.split(None, 8)) == 9} - {".", ".."}
def find(f):
    for r in ROOTS:
        if "freedink" in names(f, r) and names(f, r + "/freedink") & {"dink", "freedink-assets.zip"}: return r + "/freedink"
    raise ValueError("FreeDink's game files were not found on the PS5. Send them first with FreeDink PS5 Setup and start the game once.")
def send(host, port, files, say=print):
    for p in files:
        if not os.path.basename(p).endswith(".pak") or os.path.basename(p) != os.path.basename(p).strip(" /\\"): raise ValueError("Not a graphics file: " + p)
    f = ftplib.FTP(); f.connect(host, port, timeout=60)
    with f:
        f.login(); f.voidcmd("TYPE I")
        if any(n.startswith(TITLES) for n in names(f, "/mnt/sandbox")): raise ValueError("FreeDink is running on the PS5. Close it and send again.")
        base = find(f); d = base + "/hd"
        if "hd" not in names(f, base): f.mkd(d)
        for p in files:
            n = os.path.basename(p); size = os.path.getsize(p); sha = hashlib.sha256(); done = [0, -1]
            def count(b, what):
                done[0] += len(b); q = done[0] * 100 // max(size, 1)
                if q // 5 != done[1]: done[1] = q // 5; say(f"  {what} {n}: {q}%")
            def out(b): sha.update(b); count(b, "sending")
            say(f"{n} to {d} ({size / 1e6:.0f} MB)")
            with open(p, "rb") as h: f.storbinary(f"STOR {d}/{n}.new", h, 1 << 20, out)
            back = hashlib.sha256(); done[:] = [0, -1]
            def read(b): back.update(b); count(b, "checking")
            f.retrbinary(f"RETR {d}/{n}.new", read, 1 << 20)
            if back.digest() != sha.digest():
                f.delete(f"{d}/{n}.new"); raise ValueError(f"{n} arrived damaged. The old file on the PS5 was kept. Send it again.")
            if n in names(f, d): f.delete(f"{d}/{n}")
            f.rename(f"{d}/{n}.new", f"{d}/{n}")
        say("Sent. Start the game; Options > Graphics changes between Enhanced and Original.")
