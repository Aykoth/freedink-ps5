"""Read-only FTP connection check."""
from ftplib import FTP
import sys

if __name__ == "__main__":
    try:
        with FTP() as ftp:
            ftp.connect(sys.argv[1], int(sys.argv[2]), timeout=8)
            ftp.login()
            target = sys.argv[3] if len(sys.argv) > 3 else "/data"
            if target not in ("/data", "/mnt/ext1", "/mnt/usb0"):
                raise ValueError("Unsupported storage target")
            ftp.cwd(target)
            print(f"Connected successfully; {target} is accessible.")
    except Exception as exc:
        print("FTP connection failed:", exc)
        sys.exit(1)
