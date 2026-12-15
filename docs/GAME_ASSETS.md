# Bring your own assets

Supply a lawful copy of compatible Dink Smallwood data (original 1.08 data was used in testing). The engine repository does not include the original campaign. Obtain data from an authorized source such as the original publisher's distribution at https://www.rtsoft.com/wiki/doku.php?id=dink . No automatic download or redistribution is provided.

Copy the contents of the original game's dink directory directly to /data/freedink/dink on the console. Preserve filenames, directories and original formats. Do not create dink/dink. Include graphics, tiles, story, sound, map and hardness data, and dink.ini. Keep saves in /data/freedink/dink/saves, writable by the application. Back up existing saves before installation. Do not overwrite existing user data blindly.

The engine also needs its LiberationSans-Regular.ttf resource at /data/freedink/LiberationSans-Regular.ttf (upstream share/freedink contains the font; see share/README.fonts). MIDI synthesis uses a compatible TiMidity patch set such as FreePats and /data/freedink/timidity/timidity.cfg. The tested configuration uses absolute console paths to patch files under Tone_000 and Drum_000. Obtain the patch set separately and retain its license notices. A ready-to-use config generator and complete asset manifest are pending.

Original WAV and MIDI files are required for faithful audio. Missing 3.mid may fall back to 1003.mid; do not invent replacement game files. D-Mod installation is not yet supported by the port UI.

## RC2: HD-first Setup

The primary target is a user-supplied Dink Smallwood HD installation;
original 1.08 and FreeDink-compatible data remain supported asset sources.
Select the actual campaign directory containing Dink.ini, Dink.dat, Hard.dat,
Map.dat, graphics, tiles and story. Setup recognizes the tested HD dialogue
archive fingerprint; other HD-like inventories and classic-compatible
inventories are identified conservatively. This is not a full gameplay
compatibility or authenticity check.

New builds generate `freedink/asset-manifest.json` containing exact
relative paths, byte lengths and SHA-256 hashes of the packaged campaign.
The identity is independent of ZIP compression and timestamps. Save files,
save directories, D-Mods and protected runtime logs are excluded.

Before FTP uploads, Setup checks the local manifest against its payload.
For a console without a manifest, it checks any existing campaign archive
and hashes existing campaign files (including directory spelling); missing
files are acceptable, differing or unexpected files are not. This one-time
legacy check may take a while. After a clean match, the manifest is
published before campaign files. An interrupted deployment can be retried
with the same asset set, and a different set is blocked before uploads.
Managed retries compare the established identity marker rather than
re-hashing the entire extracted tree; do not manually edit or mix campaign
files behind Setup's back. Close the game and avoid concurrent deployment.

Changing editions, even between two variants of the same edition, is not
yet an automatic operation. A different inventory or changed directory
spelling requires a clean asset installation after backing up saves.
Setup will not delete old campaign data or saves to accomplish an edition
switch. Builds made before the manifest feature must be rebuilt locally.
