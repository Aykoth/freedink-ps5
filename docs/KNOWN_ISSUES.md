# Known issues (1.0.0)

- **1.0.0 was not tested extensively, and testers are welcome.** The published build had not been started on a PS5 when it was released; its test builds were played on one PS5. Not tried: updating from 0.9.0, a first installation, automatic 1080p on a 1080p TV, long 4K sessions, the art tool with other graphics cards. Keep a copy of your saves.

- Tested on one PS5 with firmware 13.60. The campaign was played to the end with 0.9.0, not again with 1.0.0.
- The FFPKG form and USB drives have not been tried on a PS5 with this version. The folder form on internal storage and M.2 has.
- 7 of 305 tested D-Mods do not install: 6 archives are damaged and 1 holds no complete D-Mod. D-Mods above 3 MB were not tested as a group.
- D-Mods made for true color need Options > Colors > True color. Those with palette effects need Original.
- Three small quest rewards ignore the experience cheat. Deaths that belong to the story happen even with invincibility.
- Cheats in add-ons: Infinite Gold shows at least 99999, so add-ons that count gold for something else behave differently. Examples: One Screen DMOD, Dinkanoid, A Tale Of Four Sorrows, The Castle of Lore (they wait for an exact amount), Quest for Dorinthia II and Historical Hero (they react to being rich). Invincibility disturbs add-ons that use life as a counter, for example Lost Forest Romp and One Screen DMOD. Switch the cheat off there.
- Enhanced graphics: pictures without an enhanced version show the original. Colors is always True color with them, so add-ons with palette effects need Graphics > Original.
- Widescreen shows neighbouring screens without people and animals. Screens that do not belong together have stone at the side.
- After a start in 4K that failed, the next start uses 1080p once.
- No keyboard or text entry.
- Dink Smallwood HD for Windows and for Linux differ; do not mix their files on one drive.
- The Windows Setup is not signed, so Windows may warn about it. The Linux Setup needs Python 3.14.

## When something goes wrong
Report it on [GitHub](https://github.com/Aykoth/freedink-ps5/issues) with the version, firmware, game edition, D-Mod and steps. Useful files in `<drive>/freedink`: `startup.log`, `graphics.log`, `audio.log`, `debug.log`. Remove private details and do not attach game files.
