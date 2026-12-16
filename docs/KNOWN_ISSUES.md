# Known issues and troubleshooting

- RC3: Quit requests exit status 0 but the console reports SIGSYS (12), with RIP in libkernel.sprx at module offset 0x3ac. Exact syscall and runtime cause remain unconfirmed. Deferred to the final RC3 pre-release task; verify clean termination without a crash dialog or save regression.
- DinkC script-null warnings remain; no crash observed in RC1 regression.
- Repeated large memory mappings remain an optimization opportunity.
- Extended gameplay, D-Mods, keyboard and additional firmware are unverified.
- If startup fails, check app folder, runtime checksum, asset directory layout and font.
- If audio is absent, check original WAV/MIDI files and TiMidity config/patch paths.
- If saves fail, check writable saves directory and free storage; preserve backups.
- Fresh-host dependency reproduction remains to be tested. Folder packaging with existing locally supplied artwork passed on the prepared host.
