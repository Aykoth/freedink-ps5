# Your own game files

Use a copy of Dink Smallwood you are allowed to use. Dink Smallwood HD is recommended; the classic 1.08 files also work, without the HD menus. The [original publisher](https://www.rtsoft.com/wiki/doku.php?id=dink) links an authorised download.

Setup reads the game folder and never changes it. It packs the campaign and, when found, up to 22 named files of the HD menus. It leaves out saves, the PC game's "Continue" state, D-Mods, installers and advertising. `asset-manifest.json` lists what was packed, with sizes and SHA-256.

A console that already holds one edition refuses another, because mixed files break the game. To change the edition, copy your saves to a safe place, then remove the old game files yourself. Setup deletes nothing.

Music: from Dink Smallwood HD's own instrument file the game makes its instrument bank on the first start. With the classic files it uses the free FreePats instruments that Setup adds.

D-Mods can be installed in the game, from the online list or from an archive in `<drive>/freedink/incoming`.
