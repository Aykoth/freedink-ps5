"""PS5 storage targets. The order is the one in which the game looks for its files (data_root.cpp)."""

STORAGES = ("/data", "/mnt/ext1", *(f"/mnt/usb{i}" for i in range(8)))
DEFAULT = STORAGES[0]

def validate(storage):
    if storage not in STORAGES:
        raise ValueError("Unsupported PS5 storage target: " + str(storage))
    return storage

def data_root(storage):
    return validate(storage) + "/freedink"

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
