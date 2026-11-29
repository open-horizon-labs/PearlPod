# PearlPod

**PearlPod plays music, podcasts and audiobooks offline from microSD.** It runs on the CS43131 FakePod Nano and plays through the 3.5 mm headphone jack. Books and podcasts remember where you stopped and support pitch-preserving playback from **0.75× to 2×**. Browse music by album, artist or playlist, follow timed lyrics, and customize the player with your own themes.

PearlPod is part of [HiPhi.audio](https://hiphi.audio/pearlpod.html). Copy music directly to the card or use Wi-Fi to sync selected music, books and podcasts from your home library.

[See the player and its features](https://hiphi.audio/pearlpod.html) · [Install over USB](https://hiphi.audio/flash/pearlpod/) · [Download firmware](https://github.com/open-horizon-labs/pearlpod-releases/releases) · [Buy the hardware](https://www.tindie.com/products/johnson/fakepod-nano-cnc-aluminum-amoled-audio-player/)

**Alpha, tested on one physical CS43131 unit.** The PCM5102 variant is unverified. Confirm the DAC with the seller before ordering. Firmware is free for noncommercial use.

## See what it does

These firmware renders show Pearl’s Hero Academy and Music Classroom themes alongside Jude’s Skyfarm theme. Media titles, lyrics and sync progress use sample data.

### Music

| Music browser | Music playback |
| --- | --- |
| <img src="docs/ui/jude-example/music-browse.png" width="230" alt="Music library with albums and track counts in Jude’s Skyfarm theme"> | <img src="docs/ui/personal-example/personal-playing.png" width="230" alt="Music playing with Hero Academy artwork and a Lyrics button in Pearl’s theme"> |
| **Lyrics** | **Playlist sync** |
| <img src="docs/ui/personal-example/personal-lyrics.png" width="230" alt="Timed lyrics with the current line highlighted and a Follow button in Pearl’s theme"> | <img src="docs/ui/jude-example/music-sync.png" width="230" alt="Playlist sync with the current song, progress and estimated time in Jude’s theme"> |

### Audiobooks and podcasts

| Audiobooks | Podcasts |
| --- | --- |
| <img src="docs/ui/jude-example/audiobooks.png" width="230" alt="Audiobooks list showing A journey home"> | <img src="docs/ui/jude-example/podcasts.png" width="230" alt="Podcasts list showing Stories on the road"> |
| **Audiobook playback** | **Playback speed** |
| <img src="docs/ui/jude-example/audiobook-playing.png" width="230" alt="Paused audiobook with its listening position, chapter controls and 1.50x speed"> | <img src="docs/ui/jude-example/speed.png" width="230" alt="Playback speed controls with 1.50x selected"> |

### Personal themes

| Welcome | Farewell |
| --- | --- |
| <img src="docs/ui/jude-example/welcome.png" width="230" alt="Skyfarm welcome with Welcome, Jude! and Ponder and deliberate"> | <img src="docs/ui/personal-example/personal-farewell.png" width="230" alt="Music Classroom farewell with Rest well, Pearl! and Class dismissed. Dreams begin."> |
| <img src="docs/ui/personal-example/personal-classroom.png" width="230" alt="Music Classroom welcome with Welcome, Pearl! and Today’s lesson: your favorite music."> | <img src="docs/ui/jude-example/farewell.png" width="230" alt="Skyfarm farewell with See you, Jude! and Disciplined and calm"> |

## Player features

- **Music on microSD:** MP3, FLAC and WAV in ordinary folders. Browse by album, artist, folder or playlist; album and artist tags organize the library, and disc/track tags set album order.
- **Podcasts and audiobooks:** browse podcasts by show, pick chapters, jump ±30 seconds and resume each book or episode independently. Change spoken playback speed without changing pitch. The household service prepares compatible MP3 files. [Controls and sync details](docs/MEDIA-LIBRARY.md).
- **Album artwork:** embedded MP3/FLAC covers or neighboring cover files appear in Browse and Now Playing. A theme illustration fills in during playback when art is missing.
- **Touch and buttons:** swipe to browse, tap to play, use large playback controls, and adjust volume with the two physical buttons. Volume and the selected track survive restart.
- **Playlists:** M3U, M3U8 and XSPF with local paths, preserving the chosen order and repeated songs.
- **Lyrics:** timed LRC highlights and follows the current line; scroll ahead and tap Follow to return. Untimed lyrics can be read manually. Timed appearance still needs a physical-device visual check.
- **Personal theme packs:** your name, colors, welcome/farewell pictures and greetings live on the card. Rotate favorite packs and scene variants between starts without changing playback controls or reflashing.
- **Optional Plex sync:** export `PP:` playlists from a selected Plex profile through a home runner. Convert existing music with FFmpeg, embed covers, carry over lyrics, reuse shared songs and unchanged files, and resume after an interruption. The player shows the current playlist/song, progress and ETA.
- **Fast ordinary starts:** load the saved library index instead of rescanning. Rescan only after manual changes or a changed sync.
- **Power controls:** darken the screen while listening, sleep and wake with a hold, and turn WiFi off when its session ends. Active USB serial sessions block automatic screen sleep and deep sleep.
- **Home WiFi and diagnostics:** captive setup portal, optional microSD credential import, up to four saved networks, and a read-only status endpoint while connected for diagnostics.

## Start listening

1. Install with desktop Chrome or Edge and a USB data cable using the flash page above.
2. For music, copy MP3, FLAC or WAV files to `music/` on microSD. Ordinary folders such as `music/Artist/Album/01 - Title.mp3` work. For books and podcasts, configure [your Audiobookshelf account and the household media service](docs/MEDIA-LIBRARY.md#sync-contract), then use **Library → Sync now**. The service prepares MP3 for the player.
3. PearlPod opens directly to **Music**, **Audiobooks** or **Podcasts** when only that type is on the card. With multiple types, **Library** shows the available categories. Tap the list icon at the upper left of a category to get to Library. For music, open an album and tap a song. After copying files manually, choose **Rescan card**.

Boot loads a saved library index. A missing or invalid index triggers a scan; a changed sync rebuilds it. See [index behavior](docs/LIBRARY-INDEX.md).

## Controls

In Music, browse by album, artist, folder or playlist. Swipe vertically to scroll. On longer lists, use the page buttons or swipe left for the next page. Swipe right from a track list to return to its collection browser. Music’s previous and next buttons follow the selected collection’s order.

On a book or episode’s **Now Playing** screen, tap the value under **Speed**. Use **Slower** and **Faster** to adjust from **0.75× to 2×**, or tap **Normal speed** to return to **1×**. The player remembers your spoken speed across restarts. Bookmarks, chapters and jump controls follow the original recording’s timeline. Music plays at **1×**.

| Gesture | Action |
| --- | --- |
| Tap **−** or **+** | Change volume one step |
| Hold **−** while on | Lower volume in repeated steps |
| Hold **+** briefly while on | Raise volume in repeated steps. Release when prompted |
| Hold **−** and **+** together for two seconds | Turn off |
| Hold **−** from firmware standby | Wake the player |
| Hold **+** with the device fully powered off | Turn on. Release as soon as the display lights |

The vertical volume meter highlights the button you pressed. After a single-button hold, a short prompt explains how to turn off. Holding both buttons shows a progress bar. Release either button early to cancel. In standby, tap **−** to see the wake prompt, then hold **−** until the bar fills. The board has a separate hardware switch that cuts power after about three seconds on **+**. Start the two-button gesture with both buttons together so the firmware can save your place before that switch fires.

The player starts paused. It returns to the saved listening position for a book or podcast episode and to the beginning of the selected track for music.

The screen sleeps after 45 seconds without interaction; tap to wake without selecting a song. Paused playback sleeps after five idle minutes. An active USB serial host or a detected wall-power transition blocks both automatic sleep paths. WiFi and library work also block player sleep. Holding both buttons still turns the player off. See [wall-power detection](docs/BATTERY-REMINDERS.md) for when the voltage estimate can miss a charger. Deep sleep does not disconnect the battery, and standby draw has not been measured.

## Artwork, playlists and lyrics

Use embedded MP3/FLAC artwork or a neighboring `cover.jpg`, `cover.png`, `folder.jpg` or `folder.png`. Supported images are at most 400 KiB and 1,024 pixels per dimension. When artwork is missing, the selected theme’s illustration is used when available; otherwise the player uses the neutral fallback.

Put M3U, M3U8 or XSPF playlists inside `music/`. Relative paths resolve beside the playlist; order and intentional duplicates are preserved. Network URLs and paths outside the music root are skipped. For lyrics, put a timed `.lrc` or untimed `.txt` file beside its song with the same filename stem. Open **Lyrics** from Now Playing when lyrics are present. Timed lyric appearance still needs a physical visual check.

Album and artist tags organize the library; disc and track tags set album order, followed by natural filename sorting. UTF-8 paths are supported up to 511 bytes, but the UI font does not cover every CJK character. Library capacity depends on available memory. A failed rescan retains the previous index and reports skipped entries.

Audio is decoded to **16-bit stereo at 48 kHz**, including FLAC and WAV; higher-resolution sources are resampled. Optional [card preparation](tools/prepare_card.py) makes smaller covers and title sidecars without changing audio files.

## Wi-Fi and library sync

Wi-Fi stays off at startup. Open **Library → WiFi → Set up WiFi**, then join the open setup network shown on the player. The captive page should open automatically; otherwise visit `http://192.168.4.1`. Select your home network, enter its password and save. PearlPod remembers up to four 2.4 GHz networks.

You can also import credentials from a root-level `wifi.toml` using [the example](examples/wifi.toml.example). A successful import replaces the saved network list and removes the file; a failed import preserves both. See [file format and limits](docs/CARD-WIFI.md).

Pause playback, then open **Library → Sync now → Start sync**. Each player can sync audiobooks and episodes selected for its own Audiobookshelf listener. [Listener setup and sync behavior](docs/MEDIA-LIBRARY.md#sync-contract).

For music sync, the household service exports the selected Plex profile’s `PP:` playlists. The prefix is stripped on the card. The service prepares music with FFmpeg, carries over artwork and supplied lyrics, and copies shared songs once. The player shows the current song, progress and estimated time. Interrupted syncs can reuse completed downloads. [Household media service](https://github.com/open-horizon-labs/media-prep-service).

Setup, diagnostics and sync have no PearlPod login. Use them on your trusted home network. **Connect for diagnostics** exposes a read-only `/status` endpoint at the player’s LAN address. Setup expires after five inactive minutes and diagnostics after fifteen minutes; the radio turns off when the session ends. See [WiFi verification](docs/WIFI-EXECUTION.md) and [sync evidence](docs/SYNC-IMPLEMENTATION.md).

## Make it yours

Theme packs set the player’s colors, artwork, and welcome and farewell phrases. Set the listener’s name separately on the card.

Start with [Midnight, Sakura or Sunburst](https://github.com/open-horizon-labs/pearlpod-releases/tree/main/theme-packs) for colors and greetings, or create a pack with your own pictures and phrases. Copy the pack’s `Themes/` directory and `Person.toml` into `music/`. For example:

```toml
name = "Your name"
themes = ["midnight", "sakura"]
rotate = true
```

Restart to apply changes. With rotation enabled, each boot chooses the next favorite pack; welcome and farewell scene variants advance when that pack returns. The palette stays fixed during the session. A picture and its phrase are selected together, and album artwork takes priority during playback.

See [theme-pack installation and format](docs/THEME-PACKS.md) to supply colors, 240×240 pictures and personalized phrases. This repository’s `theme-packs/Default` is a synthetic test fixture. The public starter packs contain palettes and greetings with neutral fallback art; Pearl’s personal pack is separate from those downloads.

## Update and recover

From a clone of this repository, run:

```sh
tools/update.sh /dev/cu.usbmodemDEVICE
```

The updater downloads released firmware when needed, verifies checksums and preserves preferences. It installs a pinned esptool in a local virtual environment if necessary. `tools/update.sh --check` checks the package without flashing. Wireless firmware updates are not implemented.

For a boot loop, use `tools/recover.sh`. It retries up to twenty times to catch the USB connection and restores the last device-verified application while preserving preferences. It refuses ambiguous USB targets unless you specify a port. See [recovery instructions](docs/RECOVERY.md). Keep a local factory-flash backup before replacing the original firmware.

## Build locally

Install ESP-IDF **v6.1.1** and source its `export.sh`. Host checks also need a C compiler, Node.js and a `.venv` Python environment with Pillow; codec checks need FFmpeg.

```sh
python3 -m venv .venv
.venv/bin/pip install Pillow
tools/build.sh
tools/check.sh
tools/check_codecs.sh
tools/flash.sh /dev/cu.usbmodemDEVICE
```

Binaries belong in [GitHub releases](https://github.com/open-horizon-labs/pearlpod-releases/releases). `tools/fetch-firmware.sh` downloads them with GitHub CLI. The merged image flashes at offset zero; packaged checksums identify each artifact. Button GPIOs are configurable through menuconfig. Volume runs from mute at 0 to full digital level at 100; see [DAC output modes](docs/VOLUME.md).

See [hardware evidence](docs/HARDWARE.md), [verification](docs/VERIFICATION.md) and [design](DESIGN.md). `tools/render_ui.sh /tmp/pearl-ui-check` renders the production LVGL interface with fixture music after IDF has fetched managed components. To capture your own card pack, set `PEARL_PREVIEW_PACK=/path/to/pack` and `PEARL_PUBLIC_FIXTURES=1` when running it; the pack directory must contain `Person.toml` and `Themes/`. The optional captures include welcome, farewell, music browsing and playback, lyrics, sync, audiobook and podcast browsing, and spoken playback and speed controls.

## License

Firmware source is available under [PolyForm Noncommercial 1.0.0](LICENSE), free for noncommercial use. [Contact Open Horizon Labs](https://hiphi.audio/bespoke.html) about commercial use. Dependencies retain their own terms; see [third-party licenses](THIRD_PARTY.md).
