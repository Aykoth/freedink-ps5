# What was fixed (0.8.0 to 1.0.1)

"PS5" means seen working on a PS5; "PC" means checked in the Linux version only.

| What players saw | Cause | Fix | Checked on |
| --- | --- | --- | --- |
| The controller did nothing (1.0.1) | With two users signed in to the PS5, the game listened to the second user's controller only | It listens to all signed-in users and follows the controller in use, also one that signs in later | PS5 |
| Many older add-ons would not install ("Truncated or corrupted") | Old packing tools leave out the empty end of the archive | The missing end is added when all real data is present. 298 of 305 tested add-ons install; before it was 247 | PS5 |
| Wrong colours in some add-ons | They need more than 256 colours | Options > Colors > True color | PS5 |
| MIDI music with the wrong instruments on the first start from M.2 | The path was set before the drive was known | It is set afterwards | PS5 |
| Duck Island played different music | The HD recording replaced the original tune | The original MIDI plays there | PS5 |
| The pause menu stayed visible behind the load list | The scene was not redrawn. Also in the original graphics | The scene without the menu is kept | PS5 |
| Black boxes around choices with enhanced graphics | The art tool ignored one picture's own transparency | It is used now | PS5 |
| Beach sand too smooth | The enlargement removed the grain | Grain put back on 168 ground pictures | PS5 |
| A pause of about 0.4 seconds at each change of screen with enhanced graphics | Large memory blocks were given back each time | They are kept and used again | PS5 |
| Closing the map with Circle cast magic | Magic is cast while its button is held | A button that closed something does nothing until it is released | PS5 |
| Stone beside the church although the land goes on | The neighbouring screen belongs to another place | Outdoors the land goes on | PS5 |
| Shadows twice as dark beyond a screen edge | Things on the edge are stored on both screens and were drawn twice | They are drawn once | PS5 |
| Some keys of add-ons could not be used | A controller has no keyboard | L1, R1, L2 and R2, and a page in the pause menu | PS5 |
| Setup stopped with the Flatpak edition of Dink HD | Its files are dated 1970, which ZIP cannot store | Setup accepts them | PC |
| Setup refused files that it had accepted before | It packed the PC game's own "Continue" state, which changes with every session | That file is left out | PC |
| Outdated network and archive libraries | Later versions had security fixes | OpenSSL 3.5.10, curl 8.24.0, libarchive 3.8.12 | PS5 |

## Known and not fixed
- On a 1080p TV the game also draws in 4K, and the console scales it down. **Options > Output > 1080p** avoids the extra work.
- Seven of the 305 tested add-ons do not install: six archives are damaged and one holds no complete add-on.

More limits are in [known issues](KNOWN_ISSUES.md).
