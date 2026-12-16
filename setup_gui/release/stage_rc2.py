"""Export the frozen engine and replace local example values in two text files."""
import argparse
from pathlib import Path
import gzip
import hashlib
import io
import re
import subprocess
import tarfile

ENGINE = "e4cb88b686429dc2df976eaaf1efe2043ce15dac"
LAUNCHER = "12ceb67c2bae4d3952e53fd313cb30bea7656133"
SPEC = "FreeDink-PS5-Setup-RC2-HD.spec"


def check(ok, message):
    if not ok:
        raise ValueError(message)


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def git(repo, *args):
    return subprocess.check_output(["git", "-C", str(repo), "-c", "core.autocrlf=false", *args])


def source_archive(repo, dest):
    data = git(repo, "archive", "--format=tar", ENGINE)
    changes = {}
    with tarfile.open(fileobj=io.BytesIO(data), mode="r:") as src, \
            dest.open("xb") as output, \
            gzip.GzipFile(filename="", fileobj=output, mode="wb", mtime=0, compresslevel=6) as gz, \
            tarfile.open(fileobj=gz, mode="w|", format=tarfile.GNU_FORMAT) as out:
        for member in src:
            if member.name in ("docs/TESTING.md", "setup_gui/gui.py"):
                body = src.extractfile(member).read()
                if member.name.endswith(".md"):
                    body, count = re.subn(rb"(?m)^On \S+ with the provisioned PacBrew ", b"On Linux with the provisioned PacBrew ", body)
                else:
                    body, count = re.subn(rb'self\.ftp_host\.setPlaceholderText\("[0-9.]+"\)', b'self.ftp_host.setPlaceholderText("192.0.2.10")', body)
                check(count == 1, member.name)
                changes[member.name] = count
                member.size = len(body)
                out.addfile(member, io.BytesIO(body))
            else:
                out.addfile(member, src.extractfile(member) if member.isfile() else None)
    check(len(changes) == 2, "Expected both privacy edits")
    print("Worker source", digest(dest), flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repo", type=Path)
    parser.add_argument("stage", type=Path)
    args = parser.parse_args()
    args.stage.mkdir()
    source_archive(args.repo, args.stage / "rc2-e4cb88b.tar.gz")
