# FreeDink PS5 Setup 1.0.1

Adds your own Dink Smallwood files to FreeDink for PS5. The app is ready-made and inside Setup; nothing is compiled or downloaded.

- **Windows** 64-bit: run the EXE. It is not signed, so Windows may ask before running it. WSL is no longer needed.
- **Linux** 64-bit: `chmod +x` the AppImage and run it. It needs Python 3.14. Without FUSE, add `--appimage-extract-and-run`.

## Steps
1. Choose the folder where Dink Smallwood HD is installed, or the `dink` folder of the classic game.
2. Choose an output folder.
3. Choose a form:

| Form | For |
| --- | --- |
| FreeDink app and game files | a new installation |
| Game files only (app installed from a store) | you already have the app |
| FreeDink app as FFPKG, and game files | the app as one file |

4. To send the result: close FreeDink on the PS5, start ftpsrv, enter the PS5's address, press **Connect to PS5**, choose the drive and tick **Send to the PS5 when ready**.
5. Press **Prepare FreeDink for PS5**. The result is in `FreeDink-PS5-output`.

Saves on the console are kept. Setup refuses a different edition of the game on a drive that already holds one, and a drive that the game would skip because an earlier one has game files.

## Without the window
From the source: `python3 setup_gui/workflow.py --help`, `python3 setup_gui/ftp_deploy.py --help`. Tests: `python3 -B -m unittest discover -s setup_gui/tests`.
