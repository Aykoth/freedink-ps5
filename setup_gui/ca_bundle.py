"""Install the pinned public trust bundle without relying on the host trust store."""
import argparse
import hashlib
import os
from pathlib import Path
import ssl
import tempfile

SHA256 = "b918b8b1a591680e401da3b0d4226d6fad4dada17e1e0186520da2b4b9e88355"
COUNT = 112
NAME = "ca-certificates.crt"
RESOURCE = Path(__file__).resolve().with_name("resources") / NAME

def verify(path):
    path = Path(path)
    if path.is_symlink() or not path.is_file():
        raise ValueError("Missing or unsafe CA bundle: " + str(path))
    raw = path.read_bytes()
    if hashlib.sha256(raw).hexdigest() != SHA256:
        raise ValueError("CA bundle does not match this release's pinned trust bundle")
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    context.load_verify_locations(cadata=raw.decode("ascii"))
    if context.cert_store_stats()["x509_ca"] != COUNT:
        raise ValueError("Invalid CA root count")
    return raw

def prepare(directory, refresh=False):
    directory = Path(directory)
    if directory.is_symlink() or not directory.is_dir():
        raise ValueError("CA destination must be an existing data directory")
    data = verify(RESOURCE)
    target = directory / NAME
    if target.is_symlink():
        raise ValueError("Refusing a linked CA destination")
    if target.exists():
        try:
            verify(target)
            return target
        except ValueError:
            if not refresh or not target.is_file():
                raise
    temp = None
    try:
        with tempfile.NamedTemporaryFile(dir=directory, prefix=".ca-", delete=False) as out:
            temp = Path(out.name)
            out.write(data)
            out.flush()
            os.fsync(out.fileno())
        verify(temp)
        if target.is_symlink():
            raise ValueError("Refusing a linked CA destination")
        if not refresh:
            # Exclusive publishing; a concurrent file creation is not overwritten.
            os.link(temp, target)
        else:
            os.replace(temp, target)
        return target
    finally:
        if temp is not None:
            temp.unlink(missing_ok=True)

def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    group = p.add_mutually_exclusive_group(required=True)
    for action in ("prepare", "refresh", "verify"):
        group.add_argument("--" + action + "-ca", metavar="DATA_DIRECTORY", type=Path)
    args = p.parse_args(argv)
    if args.verify_ca:
        result = args.verify_ca / NAME
        verify(result)
    else:
        result = prepare(args.prepare_ca or args.refresh_ca, refresh=bool(args.refresh_ca))
    if __import__("sys").stdout is not None:
        print("Verified pinned CA bundle:", result, SHA256)

if __name__ == "__main__":
    main()
