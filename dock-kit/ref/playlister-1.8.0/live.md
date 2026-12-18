**Fixes for sound, pausing and network drives.** Playlister moves to 1.8.0, in step with Midi Fadester 1.8.0.

Close OBS first. Needs OBS Studio 33.0.0 or newer.

- **Mute:** a muted Playlister can no longer be heard while OBS shows it twice, as in a fade between two scenes that both hold it, a nested scene or a second canvas.
- **Paused and stopped stay that way:** changing **Speed** or hardware decoding no longer starts a paused or stopped clip, and a stopped web address no longer comes back on air by itself.
- **Next with Shuffle:** Properties and controllers such as a Stream Deck now name the item that comes next with Shuffle on too.
- **Network drives and web addresses:** a file on a mapped network drive gets 15 seconds to start, as a `\\server\share` path does. An item that took too long to start, or a web address or network file that failed, is tried again after 5, 10, 20 and 40 minutes, then every hour, instead of being skipped until OBS restarts.
- **HDR:** HDR videos keep their HDR range.
- **Smaller fixes:** **Previous** into a folder row plays its last item. With **When not in Program** set to stop and Loop off, coming back after the last item starts the list again from item 1. An audio file after a video drops the video's last picture at once.

### Downloads
- **Windows x64:** `obs-playlister-1.8.0-windows-x64-Installer.exe`. If you see "Windows protected your PC", click **More info**, then **Run anyway** (the file is unsigned).
- **macOS 13.0 or later:** `obs-playlister-1.8.0-macos-universal.pkg`. It is unsigned and not notarized; the [README](https://github.com/jbrick2070/obs-playlister#install) says how to open it.
- **Ubuntu 24.04:** `obs-playlister-1.8.0-x86_64-linux-gnu.deb`.
- **Arch Linux:** build from `packaging/arch` on `main`. Its package file names 1.8.0 shortly after this release is published.

Found a bug? Report it on [GitHub Issues](https://github.com/jbrick2070/obs-playlister/issues).

### Checksums
    obs-playlister-1.8.0-macos-universal.pkg: 521197458f2fe9803f0c8c40afa3f19bdb2b985e90313efb0af73f89a5efda7c
    obs-playlister-1.8.0-macos-universal.tar.xz: 05a66230f807ac010f345a81e9395f8f8451999e791be8d8f9dfc07698bf65e0
    obs-playlister-1.8.0-source.tar.xz: 9f8e5ab0f09a8e648363b17d025cf60f63e052c97a4112300adde3c389a134f5
    obs-playlister-1.8.0-windows-x64-Installer.exe: 2980ee1c647f1321dae744b98870177471fbee03d0bb91d2c38be476b84c6b8a
    obs-playlister-1.8.0-windows-x64-Portable.zip: 628063e5642f2751855b0377984fa85b0e6342a1f0b72426c7913ffef217d508
    obs-playlister-1.8.0-windows-x64.zip: 717ed6fb827df1a441a8105df1b2e23cab15b0430d16faf72a1a47c0ce1014d7
    obs-playlister-1.8.0-x86_64-linux-gnu-dbgsym.ddeb: bd7172f87b8dfb6a288399877be72e5c1b7e2df40a076f1623105a4fff61ee64
    obs-playlister-1.8.0-x86_64-linux-gnu.deb: 07c5c25731054eb369e745e55cb6d11c5531c3a92fd48aae979782146d3a634f


