"""Stage and verify FreeDink FTP transfers without replacing campaign files."""
import argparse
from ftplib import FTP, error_perm, error_reply
from pathlib import Path
import hashlib
import posixpath
import uuid
import tempfile
import zipfile
import hd_resources
from assets import MAX_TOTAL, protected
from asset_identity import NAME, encode, from_payload, from_zip, same_campaign
from storage import DEFAULT, STORAGES, check_mount
import app_bundle

APP = "homebrew/PPSA89215"
APP_FILES = app_bundle.REQUIRED

def plan(output):
    root = Path(output).resolve(strict=True)
    result = []
    for p in sorted(root.rglob("*")):
        if p.relative_to(root).parts[0] == ".verification":
            continue
        if p.is_symlink() or p.is_junction():
            raise ValueError("Symlink in output: " + str(p))
        if not p.is_file():
            continue
        rel = p.relative_to(root).as_posix()
        policy_path = rel[len("freedink/dink/"):] if rel.startswith("freedink/dink/") else rel
        if protected(policy_path) or any(ord(c)<32 or c in "\\:" for c in rel):
            raise ValueError("Protected or invalid path: " + rel)
        if rel.startswith(APP+"/") and (rel[len(APP)+1:] in APP_FILES or rel.startswith(APP+"/assets/")):
            result.append((p,rel,False))
        elif rel == "PPSA89215.ffpkg":
            result.append((p,rel,False))
        elif rel.startswith("freedink/"):
            name = rel[len("freedink/"):]
            if name in {"freedink-assets.zip","LiberationSans-Regular.ttf","ca-certificates.crt",NAME} or name.startswith(("timidity/","licenses/","dink/")):
                result.append((p,rel,name.startswith("dink/")))
            elif name.startswith("hd/"):
                hd_resources.validate(p, name[3:])
                result.append((p, rel, False))
            else:
                raise ValueError("Unexpected resource: "+rel)
        else:
            raise ValueError("Unexpected output file: "+rel)
    app = {r for _,r,_ in result if r.startswith(APP+"/")}
    if app and not {APP+"/"+x for x in APP_FILES} <= app:
        raise ValueError("Incomplete application")
    # Publish the identity before campaign files, so interrupted publishing is
    # bound to the same asset set. eboot.bin remains last.
    if any(r == "PPSA89215.ffpkg" for _,r,_ in result):
        result = [(p,r,k) for p,r,k in result if not r.startswith(APP+"/")]
        return sorted(result, key=lambda x: (x[1] != "freedink/"+NAME, x[1] == "PPSA89215.ffpkg", x[1]))
    return sorted(result,key=lambda x: (x[1] != "freedink/"+NAME,
                                        x[1].startswith(APP+"/"), x[1] == APP+"/eboot.bin", x[1]))

def ensure_dir(ftp,path,storage=DEFAULT):
    if path == storage:
        ftp.cwd(storage)
        return
    if not path.startswith(storage + "/"):
        raise ValueError("Directory outside selected storage: " + path)
    ftp.cwd(storage)
    current=storage
    for part in path[len(storage)+1:].split("/"):
        parent=current
        current+="/"+part
        if storage != DEFAULT:
            # Do not follow an alias from removable storage into /data or
            # any other device. Check the exact spelling and file type.
            entries=directory_entries(ftp,parent)
            entry=entries.get(part.casefold())
            if entry is None:
                ftp.mkd(current)
            elif entry != (part,"d"):
                raise ValueError("Invalid external deployment directory: "+current)
            ftp.cwd(current)
        else:
            try:
                ftp.cwd(current)
            except error_perm:
                ftp.mkd(current)
                ftp.cwd(current)

def existing(ftp,path):
    # LIST parent rather than treating arbitrary SIZE failures as absence.
    lines=[]
    ftp.retrlines("LIST "+posixpath.dirname(path),lines.append)
    name=posixpath.basename(path).casefold()
    matches=[]
    for line in lines:
        fields=line.split(None,8)
        if len(fields)!=9 or fields[0][0] not in "-dl":
            raise ValueError("Unrecognized FTP directory listing: "+line)
        if fields[8].casefold()==name:
            matches.append(fields)
    if len(matches)>1:
        raise ValueError("Ambiguous case-insensitive destination: "+path)
    for fields in matches:
        if fields[8].casefold()==name:
            if not fields[0].startswith("-"):
                raise ValueError("Destination is not a regular file: "+path)
            return True
    return False

def directory_entries(ftp, path):
    """Read-only listing with exact names and no ambiguous case aliases."""
    lines = []
    ftp.retrlines("LIST " + path, lines.append)
    entries = {}
    for line in lines:
        fields = line.split(None, 8)
        if len(fields) != 9 or fields[0][0] not in "-dl":
            raise ValueError("Unrecognized FTP directory listing: " + line)
        name = fields[8]
        # Conventional LIST format appends the target for symbolic links.
        # Keep the entry name, but never follow a campaign symlink.
        if fields[0][0] == "l":
            name = name.partition(" -> ")[0]
        if name in (".", ".."):
            continue
        if not name or "/" in name or any(ord(c) < 32 for c in name):
            raise ValueError("Invalid remote entry: " + name)
        key = name.casefold()
        if key in entries:
            raise ValueError("Ambiguous case-insensitive destination: " + path)
        entries[key] = (name, fields[0][0])
    return entries

def conflict(detail):
    raise ValueError("Campaign asset conflict: " + detail +
                     ". No files have been uploaded. Back up saves and arrange a clean asset installation before switching asset sets.")

def guard_campaign(ftp, output, files, storage):
    """Bind a destination to one exact asset inventory before any writes.

    Establish the identity of a legacy install by reading its existing
    campaign files and archives. Managed installs use the verified identity
    marker; do not delete or modify user data here.
    """
    manifest_rel = "freedink/" + NAME
    campaign = [(p, r) for p,r,_ in files
                if r.startswith("freedink/dink/") or r == "freedink/freedink-assets.zip"]
    marker = next((p for p,r,_ in files if r == manifest_rel), None)
    has_hd = any(r.startswith("freedink/hd/") for _, r, _ in files)
    if not campaign and marker is None and not has_hd:
        return
    if marker is None or not campaign:
        raise ValueError("Build has no campaign identity; rebuild it with the updated Setup")
    identity = from_payload(Path(output) / "freedink")
    if has_hd:
        hd_resources.require_hd(identity)
    payload = encode(identity)
    if marker.read_bytes() != payload:
        raise ValueError("Local campaign identity does not match the packaged assets; rebuild")
    print("Campaign: " + identity["edition"], flush=True)
    parent = storage + "/freedink"
    root = directory_entries(ftp, storage)
    if "freedink" not in root:
        return
    if root["freedink"] != ("freedink", "d"):
        conflict("invalid campaign root")
    listing = directory_entries(ftp, parent)
    if NAME in listing:
        if listing[NAME] != (NAME, "-"):
            conflict("invalid identity marker")
        received = bytearray()
        def receive(chunk):
            if len(received)+len(chunk) > len(payload) + 1024:
                conflict("different campaign identity")
            received.extend(chunk)
        ftp.retrbinary("RETR " + parent + "/" + NAME, receive)
        if not same_campaign(bytes(received), payload):
            conflict("different campaign identity")
        print("Existing managed campaign identity matches", flush=True)
        return
    # Legacy or interrupted installation without an identity marker.
    print("Checking existing legacy campaign; this one-time check may take a while", flush=True)
    for name in ("freedink-assets.zip", "freedink-assets.installed.zip"):
        if name not in listing:
            continue
        if listing[name] != (name, "-"):
            conflict("invalid archive " + name)
        with tempfile.TemporaryFile() as tmp:
            count = 0
            def receive(chunk):
                nonlocal count
                count += len(chunk)
                if count > MAX_TOTAL + 64*1024**2:
                    conflict("oversized archive " + name)
                tmp.write(chunk)
            ftp.retrbinary("RETR " + parent + "/" + name, receive)
            tmp.seek(0)
            try:
                remote = from_zip(tmp)
            except (OSError, ValueError, zipfile.BadZipFile) as exc:
                conflict("cannot validate " + name + ": " + str(exc))
            if encode(remote) != payload:
                conflict("different asset archive " + name)
    if "dink" not in listing:
        return
    if listing["dink"] != ("dink", "d"):
        conflict("invalid extracted campaign directory")
    expected = identity["files"]
    expected_dirs = {"/".join(n.split("/")[:i]).casefold():
                     "/".join(n.split("/")[:i])
                     for n in expected for i in range(1,len(n.split("/")))}
    checked = 0
    def walk(path, prefix=""):
        nonlocal checked
        for name,kind in directory_entries(ftp,path).values():
            rel = prefix + name
            if protected(rel):
                continue
            remote = path + "/" + name
            if kind == "d":
                if expected_dirs.get(rel.casefold(), rel) != rel:
                    conflict("directory spelling differs: " + rel)
                walk(remote, rel + "/")
                continue
            if kind != "-" or rel not in expected:
                conflict("unrecognized campaign entry " + rel)
            record = expected[rel]
            h = hashlib.sha256()
            count = 0
            def receive(chunk):
                nonlocal count
                count += len(chunk)
                if count > record["size"]:
                    conflict("different campaign file " + rel)
                h.update(chunk)
            ftp.retrbinary("RETR " + remote, receive)
            if count != record["size"] or h.hexdigest() != record["sha256"]:
                conflict("different campaign file " + rel)
            checked += 1
            if checked % 100 == 0:
                print(f"Checked {checked} existing campaign files", flush=True)
    walk(parent + "/dink")
    print(f"Confirmed {checked} existing campaign files; saves excluded", flush=True)

def delete_file(ftp,path):
    try:
        ftp.delete(path)
    except error_reply as exc:
        if str(exc).strip() != "226 File deleted":
            raise

def raw_transfer(ftp):
    """ftpsrv decrypts programs when they are read back. Ask for the stored bytes, so that uploads can be compared.

    SELF switches between the two modes and answers with the new one; other servers do not know it."""
    try:
        if "enabled" in ftp.sendcmd("SELF"):
            ftp.sendcmd("SELF")
    except error_perm:
        pass

def earlier_campaign(ftp, storage):
    """The game uses the first drive that has game files. Returns such a drive before the chosen one."""
    for other in STORAGES[:STORAGES.index(storage)]:
        try:
            if "freedink" not in directory_entries(ftp, other):
                continue
            entries = directory_entries(ftp, other + "/freedink")
            if "freedink-assets.zip" in entries:
                return other
            if "dink" in entries and {"map.dat", "dink.dat"} & directory_entries(ftp, other + "/freedink/dink").keys():
                return other
        except (error_perm, ValueError):
            continue
    return None

def matches(ftp, remote, local):
    h=hashlib.sha256()
    ftp.retrbinary("RETR "+remote,h.update)
    with local.open("rb") as f:
        return h.hexdigest()==hashlib.file_digest(f,"sha256").hexdigest()

def publish(ftp, staged, token):
    for tmp,dest,preserve in staged:
        if preserve and existing(ftp,dest):
            delete_file(ftp,tmp)
        else:
            ftp.rename(tmp,dest)
        print("Published "+dest,flush=True)

def deploy(output,host,port=2121,storage=DEFAULT):
    files=plan(output)
    token=uuid.uuid4().hex
    staged=[]
    with FTP() as ftp:
        ftp.connect(host,port,timeout=30)
        ftp.login()
        check_mount(ftp, storage)
        raw_transfer(ftp)
        other = earlier_campaign(ftp, storage)
        if other:
            raise ValueError(f"Game files already exist on {other}, and the game looks there before {storage}. "
                             f"No files have been uploaded. Choose {other}, or rename its freedink folder first (your saves are inside it).")
        total = sum(local.stat().st_size for local, _, _ in files)
        print(f"Storage capacity cannot be verified via FTP; ensure {total / (1024**2):.1f} MiB of free space for staged files on {storage}, plus extraction space.", flush=True)
        guard_campaign(ftp, output, files, storage)
        try:
            for local,rel,preserve in files:
                dest=storage+"/"+rel
                ensure_dir(ftp,posixpath.dirname(dest),storage)
                if preserve and existing(ftp,dest):
                    print("Preserved "+rel,flush=True)
                    continue
                present=existing(ftp,dest)
                if rel=="freedink/freedink-assets.zip" and not present:
                    installed=storage+"/freedink/freedink-assets.installed.zip"
                    if existing(ftp,installed) and matches(ftp,installed,local):
                        # Require the extracted essential files as well as the archive.
                        essentials=("dink.dat","dink.ini","hard.dat","map.dat")
                        if all(existing(ftp,storage+"/freedink/dink/"+name) for name in essentials):
                            print("Already extracted; skipped "+rel,flush=True)
                            continue
                if not preserve and present and matches(ftp,dest,local):
                    print("Already verified; skipped "+rel,flush=True)
                    continue
                tmp=dest+".upload-"+token
                staged.append((tmp,dest,preserve))
                with local.open("rb") as f:
                    ftp.storbinary("STOR "+tmp,f)
                if not matches(ftp,tmp,local):
                    raise IOError("Staged verification failed: "+rel)
                print("Verified "+rel,flush=True)
            publish(ftp, staged, token)
        finally:
            for tmp,_,_ in staged:
                try:
                    delete_file(ftp,tmp)
                except Exception:
                    pass
    print("Deployment completed",flush=True)

if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("--output",required=True)
    p.add_argument("--host",required=True)
    p.add_argument("--port",type=int,default=2121)
    p.add_argument("--storage",choices=STORAGES,default=DEFAULT)
    deploy(**vars(p.parse_args()))
