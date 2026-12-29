# Enhanced graphics (FreeDink HD Art 1.0.0)

FreeDink HD Art makes larger, cleaner versions of the game's pictures from your own Dink Smallwood HD files. Your game files are only read, and nothing of the game is included in the program.

You need a PC with a graphics card that has Vulkan and a current driver. The main game needs about 4 GB of free space while it works.

1. Unzip and open `FreeDink-HD-Art.exe` (Windows), or open the AppImage (Linux).
2. Choose the folder of Dink Smallwood HD, or the folder made by FreeDink PS5 Setup.
3. Choose what to enhance and press **Start**. **Stop** is possible at any time; **Start** goes on from there.
4. Close FreeDink on the PS5, start ftpsrv there, and press **Send finished files**. Or copy the files into `<drive>/freedink/hd` yourself.
5. Start the game. **Options > Graphics** changes between Enhanced and Original.

| File | Holds |
| --- | --- |
| `hdart.pak` | sprites and ground of the main game |
| `pictures.pak` | map, title and menus |
| `<add-on>.pak` | what only that add-on has; same name as its folder in `dmods` |

The pictures are enlarged by [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN); then the original colours are put back. The same input gives the same file on the same kind of graphics card. Please do not share the files: they are made from the game's own art.
