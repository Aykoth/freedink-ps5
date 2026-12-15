"""Stage and verify FreeDink FTP transfers without replacing campaign files."""
import argparse
from ftplib import FTP, error_perm, error_reply
from pathlib import Path
import hashlib
import io
from elf_verify import verify
import posixpath
import uuid
from assets import protected

APP = "homebrew/PPSA89215"
APP_FILES = {"eboot.bin", "sce_module/libc.prx", "sce_sys/param.json",
             "sce_sys/icon0.png", "sce_sys/pic0.dds", "sce_sys/pic1.dds"}

def plan(output):
    root = Path(output).resolve(strict=True)
    result = []
    for p in sorted(root.rglob("*")):
        if p.relative_to(root).parts[0] == ".verification":
            continue
        if p.is_symlink():
            raise ValueError("Symlink in output: " + str(p))
        if not p.is_file():
            continue
        rel = p.relative_to(root).as_posix()
        if any(protected(x) or any(ord(c)<32 or c in "\\\\:" for c in x) for x in rel.split("/")):
            raise ValueError("Protected or invalid path: " + rel)
        if rel.startswith(APP+"/") and rel[len(APP)+1:] in APP_FILES:
            result.append((p,rel,False))
        elif rel.startswith("freedink/"):
            name = rel[len("freedink/"):]
            if name in {"freedink-assets.zip","LiberationSans-Regular.ttf"} or name.startswith(("timidity/","licenses/","dink/")):
                result.append((p,rel,name.startswith("dink/")))
            else:
                raise ValueError("Unexpected resource: "+rel)
        else:
            raise ValueError("Unexpected output file: "+rel)
    if not {APP+"/"+x for x in APP_FILES}.issubset({r for _,r,_ in result}):
        raise ValueError("Incomplete application")
    return sorted(result,key=lambda x: (x[1].startswith(APP+"/"), x[1] == APP+"/eboot.bin", x[1]))

def ensure_dir(ftp,path):
    current=""
    for part in path.strip("/").split("/"):
        current+="/"+part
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

def delete_file(ftp,path):
    try:
        ftp.delete(path)
    except error_reply as exc:
        if str(exc).strip() != "226 File deleted":
            raise

def publish(ftp, staged, token):
    """Keep remote originals until all replacements have succeeded."""
    attempted=[]
    try:
        for tmp,dest,preserve in staged:
            present=existing(ftp,dest)
            if preserve and present:
                delete_file(ftp,tmp)
                continue
            backup=dest+".rollback-"+token
            if existing(ftp,backup):
                raise ValueError("Rollback destination already exists: "+backup)
            attempted.append((tmp,dest,backup,present))
            if present:
                ftp.rename(dest,backup)
            ftp.rename(tmp,dest)
            print("Published "+dest,flush=True)
    except Exception:
        for tmp,dest,backup,present in reversed(attempted):
            try:
                if existing(ftp,backup):
                    ftp.rename(backup,dest)
                elif not present and not existing(ftp,tmp) and existing(ftp,dest):
                    delete_file(ftp,dest)
            except Exception as exc:
                print("ROLLBACK INCOMPLETE: "+dest+"; original backup if present: "+backup+"; "+str(exc),flush=True)
        raise
    for _,dest,backup,present in attempted:
        if present:
            try:
                delete_file(ftp,backup)
            except Exception as exc:
                print("Backup cleanup required: "+backup+"; "+str(exc),flush=True)

def deploy(output,host,port=2121,storage="/data"):
    if storage!="/data":
        raise ValueError("External storage deployment is not validated yet")
    files=plan(output)
    for local,rel,_ in files:
        if rel in (APP+"/eboot.bin", APP+"/sce_module/libc.prx"):
            reference=Path(output)/".verification"/("eboot.elf" if rel.endswith("eboot.bin") else "libc.elf")
            if not reference.is_file() or reference.is_symlink():
                raise ValueError("Missing or invalid verification reference: "+str(reference))
    token=uuid.uuid4().hex
    staged=[]
    with FTP() as ftp:
        ftp.connect(host,port,timeout=30)
        ftp.login()
        ftp.cwd(storage)
        try:
            for local,rel,preserve in files:
                dest=storage+"/"+rel
                ensure_dir(ftp,posixpath.dirname(dest))
                if preserve and existing(ftp,dest):
                    print("Preserved "+rel,flush=True)
                    continue
                if not preserve:
                    existing(ftp,dest)
                tmp=dest+".upload-"+token
                staged.append((tmp,dest,preserve))
                with local.open("rb") as f:
                    ftp.storbinary("STOR "+tmp,f)
                if rel in (APP+"/eboot.bin", APP+"/sce_module/libc.prx"):
                    reference = Path(output)/".verification"/("eboot.elf" if rel.endswith("eboot.bin") else "libc.elf")
                    received=io.BytesIO()
                    ftp.retrbinary("RETR "+tmp,received.write)
                    verify(received.getvalue(),reference.read_bytes())
                else:
                    h=hashlib.sha256()
                    ftp.retrbinary("RETR "+tmp,h.update)
                    with local.open("rb") as f:
                        expected=hashlib.file_digest(f,"sha256").hexdigest()
                    if h.hexdigest()!=expected:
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
    p.add_argument("--storage",default="/data")
    deploy(**vars(p.parse_args()))
