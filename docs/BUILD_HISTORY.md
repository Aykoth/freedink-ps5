# Build history (0.8.0 to 1.0.1)

Results are from one PS5 with firmware 13.60. Builds 2, 3, 11, 14, 19 and 21 of the HD series were only steps on the way to the next one.

## Before 0.9.0
RC1 (2026-12-15), RC2 (2026-12-16) and 0.8.0 Beta (2026-12-17) are on the [releases page](https://github.com/Aykoth/freedink-ps5/releases). Their tests are in [TESTING.md](TESTING.md).

## 0.9.0
| Build | What changed | Made | Result on the PS5 |
| --- | --- | --- | --- |
| candidate 1 | Picture through the GPU | 2026-12-26 | Works; a 52-minute session passed |
| candidate 2 | Original MIDI instruments; the CPU picture output is gone | 2026-12-26 | Music passed |
| candidate 3 | Original music on Duck Island | 2026-12-26 | Passed |
| candidate 4 | Instruments are made by the game itself | 2026-12-26 | Passed, 3.2 seconds on the first start |
| candidate 5 | Cheats | 2026-12-26 | Passed |
| candidate 6 | First-time setup waits for Cross; new About page; licences | 2026-12-26 | Passed |
| candidate 7 | Older add-ons install; true color | 2026-12-26 | True color passed |
| candidate 8 | One app for internal storage, M.2 and USB | 2026-12-26 | Passed on internal storage and M.2; USB not tried |
| candidate 9 | Instruments also right after files were found late | 2026-12-26 | Passed |
| candidate 10 | Newer OpenSSL, curl and libarchive. **Published as 0.9.0** | 2026-12-26 | Passed; published 2026-12-27 |

## 1.0.0
| Build | What changed | Result on the PS5 |
| --- | --- | --- |
| HD 1 | Enhanced graphics | Darklands played; faults found in boxes, load list and sand |
| HD 4 | Those faults fixed | Sand and load list right |
| HD 5 | Ground of nearby screens prepared ahead | Passed |
| HD 6 | Log of what slow moments are spent on | Showed the cause of the pauses |
| HD 7 | Memory is used again | Changes of screen fast |
| HD 8 | Mystery Island in enhanced graphics | Passed |
| HD 9 | Cheats go off in another quest | Passed with the next build |
| HD 10 | Quick save and quick load | Passed |
| HD 12 | Buttons for add-ons | Passed |
| HD 13 | Pause menu rows in add-ons with their own menu | Installed, no result recorded |
| HD 15 | Widescreen | Changes of screen quick |
| HD 16 | Forest at the screen edge | Installed |
| HD 17 | 4K output | Not installed |
| HD 18 | Enhanced menus and title, larger map | Stone beside the church found |
| HD 20 | Woods and cliffs go on at the sides; straw beside the map | Not installed |
| HD 22 | Tree tops also on a second visit | Passed in 1080p |
| HD 23 | Map closes without magic; shadows at edges | Passed in 1080p |
| HD 24 | Output chosen automatically; stone beside full-screen pictures | 4K passed |
| HD 25 | Loading picture fills the screen | Whole campaign played in 4K, 61 minutes, no graphics errors |
| 1.0.0 | Enhanced graphics by default when their files are there; About page | **Published 2026-12-29.** Starts in 4K with the saves in the list |

## 1.0.1
| Build | What changed | Result on the PS5 |
| --- | --- | --- |
| candidate 1 | Problem reports | Report written and complete; controller did nothing while two users were signed in |
| candidate 2 | The game follows the controller in use. **Published as 1.0.1** | Passed with two users signed in |

## Program files
SHA-256 of `eboot.bin`. Older test files are no longer kept; the published ones are on the releases page.

| Build | SHA-256 |
| --- | --- |
| candidate 1 | `993ef1cad3ca9a0986d9dbf2f3a92af55c6845f0cec2cd9898af34fbd60093ed` |
| candidate 2 | `87e8fe407f528afebb2db76f782a98b265837bb7d0c0a1e4d4e1f74bf1855c2d` |
| candidate 3 | `a15ef3ec943a4f5364de7a5c3ccbb05f948be589b410e94f6ae26ec3b5a1f431` |
| candidate 4 | `cd12b3a81703786312ee57b93d8b66a03cc59a8ead1c96b1a523dbcad59bf1a1` |
| candidate 5 | `840784956be5a217b1f930ecd249d7be1cc7466a6130e671acc61f50ae46f0da` |
| candidate 6 | `35e437e37d2f3e8b7bed0b586f97140f31954042cdeaaa96392ff59a5a7a0fa9` |
| candidate 7 | `01ddd2b940f1361ccefb915a68a231479cc19f7e25316ae391658f9d265c54e5` |
| candidate 8 | `58d7ed7d7be5b0b4db27e90482806bc6a33d2ada8b7cf15037bf37c3d0226620` |
| candidate 9 | `7ea2152a5ae9527e11baf0bf8fb72e7f11890c818f9d24fe4ac8d0e3ff25b920` |
| candidate 10 | `b342395427305f4ff1b2a344de702b04b56775922b111cc2e5be5e3456ee4b26` |
| HD 5 | `96e5a00cfab6669c231621bf9fb0ff8400ca3cdac6001a98496d6f62b40db0b5` |
| HD 7 | `f1ec7f92514221f3506697f4318ec97f641058c98297ed0a5366be0bef6650ce` |
| HD 8 | `54aa0ecd7875c24e431c51c8b4b51b5d4b46aa95ec3ca4c0dfee808511bdcd1b` |
| HD 9 | `c82cac3ceaaf9f7d5cb42b6670c592edb1b18ade566029ea5a162e633d7b8116` |
| HD 12 | `caf9107017938c553ee4f0110497f20c9e99c60d6c80106f6eb9c18ff4bfa7c0` |
| HD 13 | `499cd8a7cdf64ad7d6ec9ad1948bd73e6d289dfa1fdd6ac9f4bf50f31b29a891` |
| HD 15 | `210a2ae738c4ef833744d864bbae2d6ee8afc4ab4cb85769707bb9ccb8252b7e` |
| HD 16 | `cdcfccc243d61eb640525078c706065b726d9abb5a87b1f9924d955818c2b2cf` |
| HD 17 | `11960fb0c447775bf19a4a673a0d215c44a84835f1a20944397843c0684e5feb` |
| HD 18 | `71f62b40f7466cac58bddfb8f84e371530e1dea54a09f82e95cf5b38f3785e91` |
| HD 22 | `184c7882d868dd5a34a62adbafc344470ca7ed4bd1028de43149d3b665a7a6ee` |
| HD 23 | `8e030e980b4bcb3edd714d5565ff4da136e6e23d1b41549df047c1fdf982d9a8` |
| HD 24 | `5788fa70a06708690f5e2686630c87ac97a607236b4641c1c46cd120d52c1f4a` |
| HD 25 | `e3f4556695fd955d047d4f99cabfc5f9abc92c631843895dee4b548d53055e64` |
| 1.0.1 candidate 1 | `ef7f15d3fcb0e60b93c1db9e2c011ce5f33f0513551ac2602540b9fc4de5afb7` |
| 1.0.1 candidate 2 | `7c9e07027dea99ce41a159728b0b9dd328b553be7057f8f88f2bc59176ff1339` |
| 1.0.0 | `01feff1b2a58798db964b4e63359949e3a6ef4b7f5f10775495f80a864fb6557` |
