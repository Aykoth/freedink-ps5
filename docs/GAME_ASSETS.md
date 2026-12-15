# Bring your own assets

Supply a lawful copy of compatible Dink Smallwood data (original 1.08 data was used in testing). The engine repository does not include the original campaign. Obtain data from an authorized source such as the original publisher's distribution at https://www.rtsoft.com/wiki/doku.php?id=dink . No automatic download or redistribution is provided.

Copy the contents of the original game's dink directory directly to /data/freedink/dink on the console. Preserve filenames, directories and original formats. Do not create dink/dink. Include graphics, tiles, story, sound, map and hardness data, and dink.ini. Keep saves in /data/freedink/dink/saves, writable by the application. Back up existing saves before installation. Do not overwrite existing user data blindly.

The engine also needs its LiberationSans-Regular.ttf resource at /data/freedink/LiberationSans-Regular.ttf (upstream share/freedink contains the font; see share/README.fonts). MIDI synthesis uses a compatible TiMidity patch set such as FreePats and /data/freedink/timidity/timidity.cfg. The tested configuration uses absolute console paths to patch files under Tone_000 and Drum_000. Obtain the patch set separately and retain its license notices. A ready-to-use config generator and complete asset manifest are pending.

Original WAV and MIDI files are required for faithful audio. Missing 3.mid may fall back to 1003.mid; do not invent replacement game files. D-Mod installation is not yet supported by the port UI.
