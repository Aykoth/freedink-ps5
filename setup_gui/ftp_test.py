"""Read-only FTP connection check."""
from ftplib import FTP
import sys

if __name__ == "__main__":
    try:
        with FTP() as ftp:
            ftp.connect(sys.argv[1], int(sys.argv[2]), timeout=8)
            ftp.login()
            ftp.cwd("/data")
            print("Connected successfully; /data is accessible.")
    except Exception as exc:
        print("FTP connection failed:", exc)
        sys.exit(1)
