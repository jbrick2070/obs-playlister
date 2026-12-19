**Playlister tells you when a newer version is out.** Once a day, Playlister 1.10.0 asks GitHub for the number of its newest version, and says so when there is a newer one.

Close OBS first. Needs OBS Studio 33.0.0 or newer.

- **What you see:** when a newer version is out, one line near the end of a Playlister's Properties and under the buttons of the Playlist panel, with a **Download** link to the release page. Nothing otherwise.
- **What it sends:** one request to GitHub at most once a day, for the newest version's number, and nothing else. GitHub sees your IP address, as with any web page.
- **Turn it off:** in OBS, click **Tools** in the menu bar at the top, then **Playlister: check for updates once a day**.
- **Languages:** the line and the menu item in all 13 of Playlister's languages.

### Downloads
- **Windows x64:** `obs-playlister-1.10.0-windows-x64-Installer.exe`. If you see "Windows protected your PC", click **More info**, then **Run anyway** (the file is unsigned).
- **macOS 13.0 or later:** `obs-playlister-1.10.0-macos-universal.pkg`. It is unsigned and not notarized; the [README](https://github.com/jbrick2070/obs-playlister#install) says how to open it.
- **Ubuntu 24.04:** `obs-playlister-1.10.0-x86_64-linux-gnu.deb`.
- **Arch Linux:** build from `packaging/arch` on `main`. Its package file names 1.10.0 shortly after this release is published.

Found a bug? Report it on [GitHub Issues](https://github.com/jbrick2070/obs-playlister/issues).
