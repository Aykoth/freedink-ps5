# Reporting a problem (from 1.0.1)

> Version 1.0.1 is not released yet. With 1.0.0, see [known issues](KNOWN_ISSUES.md) for what to send.

## Something looks or works wrong
1. Right after it happens, open the pause menu and choose **Report a Problem**.
2. The game saves a file in `<drive>/freedink/reports`, named `report-DATE.txt`.
3. Open an [issue](https://github.com/Aykoth/freedink-ps5/issues), describe what you saw, and attach the file. A photo helps.

## The game closed or froze
Start FreeDink once more. It then saves `crash-DATE.txt` in the same folder. Attach that file.

## What is in a report
- the last minute: place, life, buttons pressed, menus, slow moments
- the screen: sprites, scripts, game variables, items, cheats
- the end of the game's own logs: graphics, music, messages
- for a crash: where in the program it happened

It is a text file. You can read it before sending it. It has no account name, network address, game files or saves. Names of add-ons and file paths on the PS5 can appear.

## For developers
`scripts/read-report.py REPORT PROGRAM-symbols.elf` shows a report in a readable form and turns addresses into function names. It is in the source package. Recording costs less than a thousandth of a millisecond per frame.
