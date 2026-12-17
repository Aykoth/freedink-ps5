"""Explicit PS5 storage selection shared by Setup, build and FTP workers."""
from pathlib import Path

STORAGES = ("/data", "/mnt/ext1", *(f"/mnt/usb{i}" for i in range(8)))
DEFAULT = STORAGES[0]

def validate(storage):
    if storage not in STORAGES:
        raise ValueError("Unsupported PS5 storage target: " + str(storage))
    return storage

def data_root(storage):
    return validate(storage) + "/freedink"

def verify_build(output, storage):
    """Legacy unmarked internal builds remain usable; external builds do not."""
    validate(storage)
    verification = Path(output) / ".verification"
    marker = verification / "storage.txt"
    reference = verification / "eboot.elf"
    if marker.is_symlink() or verification.is_symlink():
        raise ValueError("Invalid build storage marker")
    if not marker.exists():
        if storage != DEFAULT:
            raise ValueError("External storage requires a matching build; rebuild for " + storage)
        if reference.is_file() and b"FreeDink data root: " in reference.read_bytes():
            raise ValueError("Build storage marker missing; rebuild")
        return
    if not marker.is_file() or marker.read_text() != storage + "\n":
        raise ValueError("Build storage does not match selected target; rebuild for " + storage)
    if not reference.is_file() or reference.is_symlink():
        raise ValueError("Missing executable storage verification reference")
    expected = ("FreeDink data root: " + data_root(storage) + "\n").encode()
    image = reference.read_bytes()
    if expected not in image or any(
        ("FreeDink data root: " + data_root(other) + "\n").encode() in image
        for other in STORAGES if other != storage
    ):
        raise ValueError("Executable storage does not match selected target")

def check_mount(ftp, storage):
    """Read-only checks. Never create /mnt or a missing device mountpoint."""
    validate(storage)
    ftp.cwd(storage)
    if storage != DEFAULT:
        entries = []
        ftp.retrlines("LIST /mnt", entries.append)
        name = storage.rsplit("/", 1)[-1]
        matches = []
        for line in entries:
            fields = line.split(None, 8)
            if len(fields) == 9 and fields[8].casefold() == name.casefold():
                matches.append(fields)
        if len(matches) != 1 or matches[0][8] != name or not matches[0][0].startswith("d"):
            raise ValueError("Storage mount unavailable: " + storage)
        # ftpsrv presents unmounted PS5 USB placeholders as read-only
        # directory entries. Do not attempt writes to those placeholders.
        if "w" not in matches[0][0]:
            raise ValueError("Storage mount is read-only or not mounted: " + storage)
