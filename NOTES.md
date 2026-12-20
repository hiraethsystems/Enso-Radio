# Ensō Radio for Android: design notes and known issues

> This repository was split from `hiraethsystems/Enso-Radio-Linux` on
> 2026-11-24. The notes from the Linux app (and the Vita app before it) are
> kept below the Android section, because the shared `core/` and the station
> list rules come from them.

A running log of decisions, in plain terms. Newest milestone at the bottom of
the Android section.

## Decisions before A0 (2026-11-24)

| Question | Decision |
|---|---|
| Repository | New repo `hiraethsystems/Enso-Radio`, split from Enso-Radio-Linux with its history |
| Test hardware | Samsung Galaxy S25 Ultra, wireless adb; as much as possible headless on Saoirse |
| Oldest Android | Android 13 (min SDK 33); target and compile SDK 36 |
| Distribution | GitHub APK and F-Droid only |
| Application ID | `systems.hiraeth.ensoradio` (reverse of hiraeth.systems; if that domain isn't ours, use `io.github.hiraethsystems.ensoradio` instead, as F-Droid rejects IDs that match someone else's domain) |
| Look | Modern Android, Material 3, no 9x look (see "Interface") |
| User files | `Android/data/systems.hiraeth.ensoradio/files/`, edited from a computer over USB |
| Globe imagery | Full detail, no cuts for size (see "Globe imagery") |
| ABIs | `arm64-v8a` for releases, `x86_64` for the emulator in debug builds |
| Mobile data | No warning or setting |

Why min SDK 33: everything the app needs is there (AAudio, OpenGL ES 3.2,
Material You colours, themed icons, the notification permission, predictable
storage rules), it avoids old-device workarounds, and it still covers most
phones in use. Android 12 and older are left out.

Known consequence of the user folder: Android deletes
`Android/data/<app id>/` when the app is uninstalled, favourites and edits
included. The README must say so and suggest copying `stations.txt` and
`favourites.txt` off over USB first. On the phone itself, only the built-in
Files app can see that folder; third-party file managers can't.

## How the Linux code maps to Android

| Linux | Android |
|---|---|
| `core/` | Unchanged; built by the NDK as part of the native library |
| Decoders, curl + Mbed TLS, text libraries | Same libraries, cross-built per ABI by `tools/build_android_deps.sh` |
| OpenGL 3.3 core shaders | OpenGL ES 3.0 (`#version 300 es`, precision qualifiers) |
| `earth-day.pack` read with `fopen` | Stored uncompressed in the APK, opened as a file descriptor plus offset |
| XDG data folder | App external files folder (see above) |
| System CA certificates (`SSL_CERT_FILE`) | curl's Mozilla CA bundle shipped in the APK |
| KDE/GNOME theme reading | System light/dark and Material You colours, from Kotlin |
| 9x toolkit, menus, child windows | Replaced by the Compose interface |
| Mouse and keyboard on the globe | Touch gestures (see "Interface") |
| Plays while the window is open | Foreground playback service (A3) |
| `--script`, `--screenshot` | Kept, passed as intent extras, for headless testing |

SDL notes:
- SDL's Android template still targets SDK 35 and overrides `onBackPressed`;
  we target 36 and handle back with `OnBackInvokedCallback`.
- SDL's activity puts its surface in a `RelativeLayout` (`mLayout`), which is
  where the Compose interface is added on top.
- The GL context can be lost when the app goes to the background and comes
  back. Globe tiles, atlases and shaders need a "rebuild everything" path.
- To keep audio playing in the background: `SDL_HINT_ANDROID_BLOCK_ON_PAUSE`
  off and `SDL_HINT_ANDROID_BLOCK_ON_PAUSE_PAUSEAUDIO` off, plus the
  foreground service so Android doesn't stop the process.

## Interface

The globe fills the screen, edge to edge. Everything else is Material 3
(Jetpack Compose) drawn over it, in Ensō Radio's own colours, with an option
to follow the phone's Material You colours instead.

Why Compose over the globe rather than our own C toolkit: it gets TalkBack
(screen reader) support, the system keyboard, font scaling, proper scrolling
for lists of 50,000 stations, predictive back and Material You for free.
Drawing all that ourselves in OpenGL would be a lot of code and still worse
for accessibility. The price is a JNI bridge between the Kotlin interface and
the C core, and two languages in one app.

### Portrait (phones)

- **Globe:** full screen, with a crosshair ring in the middle. Under it, a
  small label with the place being tuned ("Swansea, Wales").
- **Top:** a floating search bar (stations, places, genres), with a menu for
  Settings, Download Station List and About.
- **Bottom sheet**, dragged between three heights:
  - *Peek:* the tuned place, its country and how many stations it has.
  - *Half:* that place's stations; tap one to play it.
  - *Full:* tabs for Browse (country, then city, or by genre), Favourites and
    Recent.
- **Mini player**, docked above the sheet: station name, artist and title
  when the station sends them, play/stop and favourite. Tapping it opens Now
  Playing (station details, website link, sleep timer).

### Landscape, tablets and foldables

The sheet becomes a side panel on the left and the globe takes the rest.
Same content, no separate screens.

### The globe by touch

- One-finger drag spins it, with momentum when flung.
- Pinch zooms. Double-tap zooms in, two-finger tap zooms out.
- A light haptic tick when the crosshair tunes to a new place.
- Place dots as on Linux: orange for towns, light blue for Country-wide places.

### Outside the app

- Notification and lock screen controls through MediaSession, and headset
  and Bluetooth buttons.
- Pauses for phone calls (audio focus) and stops when headphones are
  unplugged.
- A themed (monochrome) app icon as well as the normal one.

## Globe imagery

The Linux pack goes to level 5 (32768 px around the equator, about 1.2 km a
pixel). NASA's Blue Marble pieces are 21600 px each, 86400 px around the
equator (about 500 m a pixel), so a level 6 (65536 px, about 600 m a pixel)
uses nearly all of the source's detail. Plan for A2:

- Build level 6. Size estimate (a guess until it's built): the extra level
  has four times the tiles of level 5, so roughly 250 to 300 MB for the pack,
  against about 70 MB now.
- Look at a night side with city lights (NASA's Black Marble) and the
  terminator moving with the real time, keeping the current atmosphere glow.
  Check its licence before using it.
- Check whether a free, higher-resolution global source exists that would be
  worth more levels.

**Open question for release (A7): F-Droid and a large APK.** F-Droid builds
the app from source, so the pack would be built on F-Droid's servers from the
NASA downloads, and a 300 MB APK may be more than it accepts. An F-Droid post
from 2017 talks of a 100 MB APK limit and offers OBB expansion files instead;
that needs checking against current practice. Options: the pack inside the
APK if F-Droid accepts it, an OBB file, or a separate download on first run
that the user agrees to. GitHub releases have no such problem, so GitHub
comes first.

## Testing

Everything runs from Saoirse's command line.

- **Unit tests:** `core/` tests on the PC as now, and the same tests
  cross-built with the NDK, pushed with adb and run on the emulator and the
  phone.
- **Emulator:** a headless `x86_64` Android 16 emulator on Saoirse (needs
  KVM, run with `-no-window`, software OpenGL ES). Used for installs,
  screenshots, scripted input, lifecycle tests and logs.
- **Scripted runs:** the Linux `--script` and `--screenshot` options, passed
  as intent extras (`adb shell am start ... -e script "..."`), plus
  `adb shell input` for real touch events and `adb exec-out screencap` for
  screenshots.
- **Checks without ears:** the log records connect, buffer, decode and
  samples written to the audio device, so playback can be confirmed without
  listening. `dumpsys media_session` checks the MediaSession;
  `am start` / home / `input keyevent` test going to the background and back.
- **The phone:** paired for wireless adb, so builds install and run without a
  cable. Left for a person: what it sounds like, how gestures feel, lock
  screen and Bluetooth controls, the notification, and battery drain over a
  long listen.
- **Install with `adb install --user 0`.** The S25 Ultra has a Dual
  Messenger profile (user 95), and a plain `adb install` puts the app there
  too, which gave a second icon (found with build 16).

## Milestones

Run in one go. `BUILD` goes up for every build. **[me]** marks a checkpoint
where work stops until Aisling has tested on the phone; everything else
carries straight on once its headless checks pass.

- **A0. Repository and toolchain.** Split the repo from Enso-Radio-Linux.
  Install the Android SDK command-line tools, NDK and an emulator image on
  Saoirse. `tools/build_android_deps.sh`. Gradle project from SDL's template,
  moved to SDK 36. `core/` tests run on the emulator.
- **A1. One stream.** The app starts, shows a plain screen and plays one
  built-in stream through the existing player and decoders. Logs to a file
  and to logcat. Proves curl, TLS, certificates, decoders and audio.
  **[me]** Does it actually sound right on the phone, every format?
- **A2. The globe.** OpenGL ES shaders, the level 6 imagery from the APK,
  touch gestures, the crosshair tuning to places, the bundled station list
  and place dots, edge-to-edge, and surviving the home screen and rotation.
  **[me]** How the globe looks and feels under a finger.
- **A3. Background playback.** Playback service, notification, MediaSession,
  audio focus, headphones unplugged, Wi-Fi lock, and stopping cleanly.
  **[me]** Lock screen, notification, Bluetooth, a call coming in, a long
  listen with the screen off.
- **A4. The interface.** Compose over the globe: search, bottom sheet, mini
  player, Now Playing, Browse, Favourites, Recent, Settings, the landscape
  and tablet layout, predictive back, TalkBack labels. An About page
  (asked for 2026-11-24): app name, version, build, a short description,
  and the author's name and email. Confirm the exact name and email with
  Aisling before the A4 build. The About page also carries this
  dedication, word for word, in its three paragraphs (asked for
  2026-11-24):

  > This small garden of voices is dedicated to Emma, Max and Phoebe, my
  > family, and to Imi and John, my dearest friends.
  >
  > Like stations drifting across the dial at night, so much in this world
  > arrives and fades away. You are the ones that stay.
  >
  > Wherever I wander on this turning earth, through every distant city
  > and quiet sea of static, my heart returns to you, the way a river
  > returns to the ocean, gently and always.
  **[me]** The whole interface, before it's polished further.
- **A5. Your stations.** First-run copy of the bundled list, `import/`,
  Add Station by URL, Open with Ensō Radio, Download Station List.
- **A6. GitHub release.** Icons, signing, README, licences screen, release
  APK tagged `android-v0.9.0`. **[me]** Final check before the release is
  published.
- **A7. F-Droid.** Reproducible build checks, F-Droid metadata, the imagery
  size question above, submission.

## A0: repository and toolchain (done, 2026-11-24)

**Repository split (2026-11-24).** Made like Enso-Radio-Linux was made from
Enso-Radio-Vita: a fresh clone of Enso-Radio-Linux, then `git filter-repo
--invert-paths` on `linux/`, `cmake/linux.cmake`, `tools/make_appimage.sh`,
`tools/build_linux_deps.sh` and `assets/stations/linux/`, so those are gone
from the history too. The Linux screenshot is removed in the split commit,
as the Vita screenshots were in the Linux split. All 40 commits are kept.
Working copy: `~/Dev/Enso-Radio` on Saoirse.

- `CMakeLists.txt` now builds only `ensoradio_test` and `ensoradio_listtool`,
  reading `android/VERSION` and `android/BUILD`. `-DENSO_APP=OFF` still
  works; `ON` stops with a message pointing at Gradle.
- `cmake/revision.cmake` is kept (the short git commit for the About
  screen); nothing uses it until the native build does.
- Core tests on Saoirse after the split: `ensoradio_test` 4755 checks,
  0 failures, no warnings; `test_rb_to_stations.py` 27 tests OK.
- The GitHub repo had one commit made by GitHub (a LICENSE); Aisling agreed
  the split history is force-pushed over it.

**Toolchain on Saoirse.** `~/Android/Sdk` already existed (cmdline-tools
23.0, platform 37, NDK 30.0.16248370, CMake 4.1.2, an API 37 AVD); kept as
it is, with these added by `sdkmanager`:

| Package | Version | Why |
|---|---|---|
| `platforms;android-36` | r02 | compile SDK 36 |
| `build-tools;36.1.0` | 36.1.0 | |
| `ndk;28.2.13676358` | r28c | the version SDL 3.4.18's `android-project` pins (its README only asks for r15c or later) |
| `cmake;3.31.6` | 3.31.6 | same as Saoirse's own CMake |
| `emulator` | 37.3.10 | |
| `platform-tools` | 37.0.3 | |
| `system-images;android-36;google_apis_ps16k;x86_64` | r07 | Android 16 with **16 KB pages**, so the emulator checks our alignment; Google's 16 KB images only come with Google APIs (emulator only, nothing in the app) |

No new licence had to be accepted. Java is Debian's OpenJDK 21.0.13. KVM:
`/dev/kvm` is readable and writable through a user ACL.

AVD `enso_api36` (Pixel 8 profile): boots with `-no-window -gpu
swiftshader_indirect` in about 20 s; reports Android 16, SDK 36,
`PAGE_SIZE` 16384, GLES "OpenGL ES 3.0 SwiftShader".

**Scripts** (all from the repository root):

- `. tools/android_env.sh`: SDK, pinned NDK and CMake on the `PATH`,
  `JAVA_HOME`, `SOURCE_DATE_EPOCH`, the AVD name and port.
- `tools/emulator.sh start|stop|status|create`: headless emulator
  `emulator-5580` (`-no-window -gpu swiftshader_indirect -no-audio`),
  waits for boot (about 10 s warm) and wakes the screen.
- `tools/build_android_deps.sh [arm64-v8a|x86_64|all] [lib...]`: the native
  libraries, about 2 minutes per ABI on Saoirse, 80 MB per ABI in
  `third_party/android/<abi>/` (git-ignored).
- `tools/android_test.sh [serial]`: cross-builds `ensoradio_test` for the
  device's ABI, pushes it and `testdata/` to `/data/local/tmp/ensoradio/`, runs it.

**Native libraries**: the same versions and SHA-256 sums as the Linux
script: SDL 3.4.18, curl 8.23.0, Mbed TLS 3.6.7, mpg123 1.33.7, FreeType
2.15.0, HarfBuzz 15.0.0, FriBidi 1.0.18, faad2 2.11.4, libogg 1.3.6,
libvorbis 1.3.7, Opus 1.6.1, opusfile 0.12, FLAC 1.5.0, zlib 1.3.1. All
static, min SDK 33, `c++_static`.

- CMake projects use the NDK's toolchain file; HarfBuzz and FriBidi use
  meson with a cross file written per ABI; opusfile (no CMake build in
  0.12) uses its shipped `configure --host`, so no autotools are needed.
- Every library found our own builds, not the NDK sysroot's (checked in
  the configure logs: curl with Mbed TLS 3.6.7, Vorbis and FLAC with our
  Ogg, HarfBuzz with our FreeType, opusfile with our Ogg and Opus).
- SDL is linked statically into `libmain.so`, so `MainActivity` loads only
  `main` (`getLibraries()`).
- Reproducible: `-ffile-prefix-map` for C, C++ **and assembly** (mpg123's
  `.S` decoders leaked build paths until `CMAKE_ASM_FLAGS` got the maps
  too), `--build-id=none`, deterministic archives. Rebuilding curl,
  opusfile and HarfBuzz gave byte-identical `.a` files; no archive contains
  a `/home` or SDK path.

**Gradle project** (`android/`), from SDL 3.4.18's `android-project`:

| | |
|---|---|
| Gradle wrapper | 9.9.2, `distributionSha256Sum` pinned |
| Android Gradle Plugin | 9.5.2 |
| Kotlin | 2.4.21 (AGP 9's built-in Kotlin; the plugin is listed only to pin the version) |
| JDK | 21 (Debian), Java/Kotlin target 17 bytecode |
| SDK | compile 36, target 36, min 33 |
| NDK / CMake | 28.2.13676358 / 3.31.6 |
| ABIs | debug: arm64-v8a and x86_64; release: arm64-v8a |

- Build files are Kotlin script (`*.gradle.kts`), not the template's Groovy.
- versionName from `android/VERSION`, versionCode from `android/BUILD`;
  APK `ensoradio-<version>-b<build>-<type>.apk`
  (`app/build/outputs/apk/debug/ensoradio-0.9.0-b1-debug.apk`).
- SDL's Java (`org.libsdl.app`) is copied unchanged from 3.4.18 and must be
  replaced whenever SDL is updated. Its `onBackPressed` gives the one
  deprecation note in the build; back handling comes in A2/A4.
- `MainActivity` (Kotlin) extends `SDLActivity`; the manifest turns on
  `enableOnBackInvokedCallback` and asks for OpenGL ES 3.0, `INTERNET` and
  `VIBRATE`. The launcher icons are SDL's placeholders until A6.
- `android/jni/` holds the native app: `CMakeLists.txt` and `src/main.c`.
  The A0 `main.c` logs its version and draws a plain blue screen.
- AGP 9 refuses `proguard-android.txt` (it has `-dontoptimize`); the
  release type uses `proguard-android-optimize.txt` (minify is off for now).

**Headless checks, all passed:**

- `ensoradio_test` on the emulator (x86_64, Android 16, 16 KB pages): 4755
  checks, 0 failures, exit 0, no compiler warnings. The arm64-v8a test
  binary cross-builds; it runs on the phone once paired.
- `./gradlew assembleDebug` from the command line. In the APK:
  versionCode 1, versionName 0.9.0, minSdk 33, targetSdk 36; both
  `libmain.so` files stored 16 KB-aligned (`zipalign -c -P 16`) with LOAD
  segments aligned to 0x4000; no build ID and no build paths in them.
- A clean rebuild gives byte-identical `libmain.so` (both ABIs) and dex
  files. (Same folder; a build from a different folder is for A7.)
- Installed and launched with `adb shell am start -W`: starts in about
  0.6 s; logcat `SDL/APP: Ensō Radio 0.9.0 build 1 starting (SDL 3.4.18)`,
  renderer `opengles2`. The screenshot shows the blue filling the screen
  behind the status and gesture bars.

**Surprises:**

- SDL checks whether `SDL_MAIN_USE_CALLBACKS` is *defined*, so
  `#define SDL_MAIN_USE_CALLBACKS 0` turns callbacks on.
- `SDL_WINDOW_FULLSCREEN` on Android means immersive mode (system bars
  hidden, with a "Viewing full screen" prompt). We want edge-to-edge with
  the bars showing, so the window is created without it.
- `tests/test_library.c` made its temporary folder under `/tmp`, which
  Android doesn't have; it now uses `TMPDIR` first. The tests' testdata
  path is a CMake cache variable (`ENSO_TESTDATA_DIR`), and the sanitizers
  are an option (`ENSO_SANITIZE`, on for the PC, off for the NDK build).

**Known issues:** none blocking. The phone isn't paired yet (instructions
come at the A1 checkpoint).

## A1: one stream (build 2, 2026-11-24)

**What it does.** The app starts on a plain screen and plays SomaFM Groove
Salad (MP3 128 kbps, HTTPS) through the Linux app's player and decoders.
The screen's colour shows the state: night blue while connecting or
buffering, green playing, amber reconnecting, red on an error. There's no
other interface yet.

**From the Linux app** (`android/jni/src/`, copied from Enso-Radio-Linux's
`linux/` at the split): `player.c`/`.h` (curl network thread, ICY, HLS,
playlists, reconnects, SDL audio stream), `decode.c`/`.h` (mpg123, faad2,
Vorbis, Opus, FLAC), `log.c`/`.h`. Changes:

- **Certificates:** the Linux search of `/etc/ssl` is gone. curl's Mozilla
  CA bundle (`cacert-2026-11-05.pem`, 118 certificates, MPL 2.0) is in the
  APK as `assets/cacert.pem`, read once with `SDL_LoadFile` and given to
  curl from memory (`CURLOPT_CAINFO_BLOB`, which curl's Mbed TLS backend
  supports). `tools/update_cacert.sh` fetches a given dated bundle and
  checks its SHA-256; the file is committed so builds need no network.
- **Log:** every line goes to logcat (tag `EnsoRadio`) as well as to
  `log-<version>-b<build>.txt` in the external files folder
  (`Android/data/systems.hiraeth.ensoradio/files/`), with the previous run
  kept as `-previous.txt`, as on Linux.
- **Status:** `player_status.frames_out`, the stereo frames handed to the
  audio device. The decoder waits when SDL's queue is full, so this rises
  at the stream's sample rate only while the device is really taking
  audio. That's the "samples written" check without ears.
- User agent `EnsoRadio/0.9.0 (Android)`.
- `cmake/core_sources.cmake` now holds the `core/` file list, used by both
  the PC build and `android/jni/CMakeLists.txt`.

**Test mode.** In debug builds, `MainActivity` turns intent extras into the
Linux options: `-e play URL -e seconds N` plays for N seconds, logs a
status line each second and closes the app with `result: played` in the
log. Release builds ignore extras, so other apps can't drive them.
`tools/android_play_test.sh [-s serial] [-t secs] [URL...]` runs a list of
streams this way and prints the decoder, last status and result for each.

**Headless checks (emulator, x86_64, Android 16, 16 KB pages), all
passed**, 15 s each, no underruns, decode load under 1%:

| Format | Stream | Result |
|---|---|---|
| MP3 128 | SomaFM Groove Salad | played, ICY title and station site |
| AAC LC 320 | Radio Paradise | played, title |
| HE-AAC 32 | SomaFM Groove Salad | played |
| Opus | Deutschlandfunk | played (48 kHz) |
| Opus, chained | Nightwave Plaza | played, title |
| Ogg Vorbis | Energy 90s (Bulgaria) | played, title from Vorbis comments |
| FLAC in Ogg | Radio Paradise Rock FLAC | played, 955 kbps |
| FLAC | Rondo Classic Klasu | played |
| HLS (HE-AAC in TS) | BBC Radio 4 | played (48 kHz) |
| PLS playlist | SomaFM Groove Salad | followed to the MP3 stream, played |

Every run logged `frames out` rising at the stream's rate (about 44,100 or
48,000 a second) through SDL's AAudio driver. TLS: Mbed TLS 3.6.7 with the
bundled certificates, about 0.7 s to the handshake. `ensoradio_test` still
passes on the emulator after the CMake changes.

**Surprises:**

- Nightwave Plaza's `/ogg` stream is Opus, not Vorbis; a Vorbis station
  was found by reading the first Ogg page of Radio Browser's most-clicked
  Ogg stations.
- When `main` returns (end of a test run), the activity closes but Android
  keeps the process. On the next launch SDL sees its native code has
  already run and ends the process, and Android starts a fresh one, so
  the C code always starts clean. (Seen in logcat: "has died ...
  restarted".) Nothing to do, but worth knowing.
- The emulator with `-no-audio` still has a working AAudio output (to
  nowhere), so playback can be tested headless without sound on Saoirse.

**Known issues (for later milestones):**

- Going to the home screen pauses the audio and the main loop (SDL's
  default); it resumes on return. Background playback is A3.
- Nothing is shown on screen but a colour; the interface is A2 and A4.

**Checkpoint [me]:** does it sound right on the phone, in every format?

**On the phone (2026-11-24, build 2):** Galaxy S25 Ultra (SM-S938B),
Android 17 (API 37), arm64-v8a, 4 KB pages, over USB adb. The arm64 core
tests passed (4755 checks, 0 failures). `tools/android_play_test.sh -t 20`
played all 10 streams through AAudio, no underruns, decode under 1% of a
core. Aisling listened: **all formats sound right.** A1 done.

The phone uses 4 KB pages, so 16 KB page support is covered only by the
16 KB emulator image; a 16 KB device would be needed to test it for real.

## A2: the globe (builds 3 to 6, 2026-11-24)

**Imagery (Aisling agreed to both layers, 2026-11-24).** Both are level 6:
65536 x 32768 px for the whole Earth, about 600 m a pixel, which uses
nearly all of NASA's 500 m sources.

| Pack | Source | Tiles | Size |
|---|---|---|---|
| `earth-day.pack` | Blue Marble: Next Generation, July 2004, topography and bathymetry | 10,922 | 241.1 MB |
| `earth-night.pack` | Black Marble 2016, colour, 500 m tiles | 10,922 | 118.4 MB |

- Licence: NASA imagery, not under copyright in the US. NASA's media
  guidelines ask for NASA to be credited and for no implied endorsement.
  Credit for Black Marble 2016: NASA Earth Observatory (Joshua Stevens),
  Suomi NPP VIIRS data from Miguel Román, NASA Goddard Space Flight
  Center. Both are credited in the README. The night layer is bigger than
  guessed because the 2016 colour version shows faint land and sea, not
  plain black.
- `tools/make_earth.py --layer day|night --max-level N` (default 6). Level
  1 to N are now cut one 90-degree source piece at a time, and only level 0
  joins the pieces. That keeps memory to about one source piece (2.5 GB at
  level 6). `--max-level 5` gives the Linux pack (70.8 MB, same tiles).
  Black Marble's eight files are pinned by SHA-256 like Blue Marble's.
  Each pack builds in about 90 s on Saoirse.
- The packs go in `build-earth/`, which isn't in git. Gradle stops with
  the two commands to run if they are missing. The source images are
  cached in `third_party/earth/`.
- APK: the packs are stored uncompressed (`noCompress "pack"`) and read in
  place through SDL's asset streams with seeks. The debug APK is 378 MB
  (two ABIs). A release (arm64 only) should be about 373 MB. Installing
  over USB took 17 s.

**Station list.** `assets/stations/android/stations.txt` comes from the same
22 November Radio Browser snapshot and command as the Linux list
(`--bundle "for Android 0.9.0"`). It has the same 51,378 stations line for
line; only the header differs. The first-run copy to `stations.txt` (an A5
item) is done now because the globe needs a list: if `stations.txt` isn't
in the files folder, the bundled one is written there. An existing file is
never touched. The phone loads it in 195 ms: 5,285 places in 226
countries.

**Renderer** (`android/jni/src/earth.c`, from Linux `linux/earth.c`):
- OpenGL ES 3.0 shaders (`#version 300 es`, highp). Anisotropic filtering
  when the driver has it; the phone's Adreno 830 does.
- Two layers. Each tile is drawn from the day and night tiles (or their
  nearest loaded ancestors) and blended by the Sun's angle. Daylight fades
  over civil twilight (about 6 degrees either side of the terminator), with
  a gentle darkening towards it on the day side. The haze and atmosphere
  glow dim on the night side. A tile wholly in day or night (with an 8
  degree margin) loads only the layer it shows.
- The Sun: `core/sun.c` (new, portable C99) gives the subsolar point from
  the time, using the Astronomical Almanac's low-precision formulas. Its
  tests in `tests/test_sun.c` check the equinox, both solstices and two
  equation-of-time dates: 4,762 checks in all, passing on the PC, the
  emulator and the phone. The terminator follows the real time.
- The field of view (40 degrees) spans the screen's shorter side, so the
  whole Earth fits a portrait phone. Linux used the height.
- The crosshair is drawn in GL: a white ring that fills with an amber arc
  as the dwell timer runs. Place dots are 0.75 dp a unit (Linux: 1 px a
  unit at 100%), so Europe stays readable on a phone.
- Tile cache: 320 tiles for both layers, up to about 490 MB of GPU memory
  when full (measured on the phone after a tour of six places). Going to
  the background frees all but levels 0-2, which took the app from 720 MB
  to 167 MB, ready for background playback in A3.
- A lost GL context (SDL's `SDL_EVENT_RENDER_DEVICE_RESET`) rebuilds
  programs and buffers, and the tiles reload as they are drawn. A script
  step forces this path: after it, the screenshot matches the one before
  pixel for pixel.

**Touch** (`android/jni/src/globe_view.c`): one finger drags the point under
it, with a fling on release. A finger held still before lifting doesn't
fling. Two fingers pinch to zoom about their midpoint and drag together.
Lifting one carries on with the other. Double-tap flies to the point and
zooms in (altitude x 0.4); two-finger tap zooms out. Tapping a dot plays
that place. SDL's pretend mouse events are off. Tuning: the place under the
crosshair plays after 0.8 s (as on Linux), but not while a finger is on
the globe, and not for the place the app opens over. A light haptic tick
(`CLOCK_TICK`) marks tuning.

**Place label:** a plain Android `TextView` added by `MainActivity` over
SDL's layout ("London, England" over "293 stations" or the station
playing). Native code sets it, and triggers the haptic tick, through a
small JNI bridge (`bridge.c`). It uses no library and is a stopgap: the
Compose interface replaces it in A4.

**Lifecycle:** the camera is saved to `config.ini` in the files folder on
going to the background and at exit. SDL 3 doesn't queue the
background/foreground events: they reach only event watchers, called right
then, so `main.c` uses `SDL_AddEventWatch`. Android sends a low-memory
event each time the app goes to the background (`onTrimMemory`); it's
only logged.

**Checked headless:**
- Emulator (SwiftShader): the globe at three heights; drag and fling
  (`input swipe`); double-tap; tuning over Dublin (8Radio played, MP3
  320k, no underruns); rotation to landscape and back; home and back (hot
  start, no crash); the GL rebuild.
- Phone over USB: the same screens; 120 frames a second; the label under
  the crosshair; memory before and after home; the core tests.

**Test options (debug builds):** `-e goto "LAT LON ALT"`, `-e time UNIX` (fix
the Sun), `-e screenshot FILE -e frames N`, and `-e script` with `wait N`,
`sleep MS`, `goto`, `camera`, `shot FILE`, `glreset` and `quit`. A1's
`-e play URL -e seconds N` still works.

**Known issues:**
- Below about 100 km the night lights are blocky. That's in NASA's source
  (500 m cells, sharp-edged), not the filtering. They could be softened
  with a blur when the pack is built, which wouldn't lose detail but would
  change the look. Left as it is for Aisling to judge.
- Not testable headless (`adb shell input` has one finger): pinch,
  two-finger tap, and the haptic tick.
- The crosshair and label are at the screen's centre, not the centre of
  the area left by the status and navigation bars. They'll move when the
  A4 sheet takes part of the screen.
- Audio still pauses in the background (A3).
- A dwell plays a place's first station (alphabetical), as on Linux.
- GPU memory: 320 tiles is fine on the S25 Ultra. Phones with less memory
  are untested; the cache size could follow the device's memory class.

**Checkpoint [me]:** how the globe looks and feels under a finger.

### A2 phone feedback and fixes (builds 7 to 9, 2026-11-24)

Aisling on build 6: audio fine, label readable; but (1) the first couple of
zoom-outs zoomed out, moved the map, then zoomed in sharply somewhere else;
(2) tiles popped in and out around the North Pole; (3) touch a bit too
snappy, and inaccurate near the poles.

To reproduce gestures headless, the test script gained synthetic fingers
(`fdown|fmove|fup ID X Y`), `trace N` (the camera each frame), `probe X Y`
(the point under a pixel) and `stats` (the tile cache).

1. **The zoom jump.** At the end of a pinch the fingers are almost
   touching. The screen can report one lifting and a new one landing right
   next to the other, and a new pinch then started from a gap of about
   90 px, so a few pixels of spread zoomed right in and the midpoint
   dragged the map. Replayed on the emulator: 16,486 km went to 6,466 km
   and moved 5 degrees. Fix: pinch distances have a floor of 60 dp. The
   same replay now stays at 14,877 km.
2. **Pop-in at the poles.** Two causes:
   - **Lost tiles.** Decoded tiles waiting for upload (8 a frame) were
     thrown away once 96 were waiting. Their slots stayed "loading" for
     good and were never asked for again, so the coarser parent showed
     instead. This came from the Linux code (`linux/earth.c` has the same
     bug). Now the loaders wait for room, and anything still loading after
     5 s is asked for again. 21 to 64 stuck tiles went to 0.
   - **Too many tiles.** Near a pole a whole ring of thin tiles is in
     view, more than the cache holds. The detail threshold now rises until
     the view needs at most 120 tiles per layer. At the pole it now draws
     80 to 90.
3. **Dragging near the poles.** Adding to latitude and longitude goes wrong
   at high latitudes. The drag now turns the camera by the 3D rotation that
   carries the point under the finger onto the grabbed one. Then Newton
   steps on the screen position take up the twist from keeping north up.
   Every step is kept only if it brings the point closer, so nothing can
   jump. Measured: a circular drag at 60 N and at the equator keeps the
   grabbed point under the finger to within 0.01 degrees.
   
   North stays up, as on Linux. A north-up camera can't pass over a pole
   without the view spinning round, so the camera now stops at 87 degrees
   (it was 85), and sideways drags still turn the globe about the pole. A
   fling uses the same rotation and stops at the limit instead of flipping.
4. **Less snappy.** Zoom easing 10 to 7 per second; flying to a place 6 to
   4.5; the fling's speed now comes from the last 80 ms of the drag (it
   was a running average of each event) and slows a little sooner (decay 3
   to 2.5 per second, from a calmer start). Aisling to judge whether
   that's the right direction.

**Known issues:**
- A faint seam along the 180-degree meridian close to the North Pole,
  where tiles are thin and meet at the edge of NASA's source pieces.
- The phone was locked during the last test run, so build 9's tile counts
  were checked only on the emulator.

## A3: background playback (builds 10 to 13, 2026-11-24)

**What it does now.** The station keeps playing when you leave the app or
turn the screen off. While something is playing there is a media
notification (station, the title playing, the place) with play/pause,
previous, next and stop. The same controls are on the lock screen, the
quick settings media player, headset buttons and Bluetooth (AVRCP). The
build number ("0.9.0 · build 13") is in the bottom-left corner of the
globe, clear of the navigation bar, until the A4 interface has an About
page.

**How, in plain terms:**
- Only Android's own media APIs (`android.media.session.MediaSession`,
  `Notification.MediaStyle`), so no new library. AndroidX Media3 would
  have meant several new libraries for nothing we need yet.
- `PlaybackService` is a foreground service of type `mediaPlayback`. It
  runs only while a station is connecting, playing, paused or showing an
  error, and goes when you press stop. Media notifications tied to a
  session don't need the notification permission (Android 13+), so the app
  doesn't ask for it.
- `Playback.kt` holds the session, audio focus, the "headphones
  unplugged" receiver and the locks. Native code reports what's playing
  (`bridge_playback`, via `MainActivity.playbackUpdate`, only when
  something changes); the session's buttons go back to native code through
  `Playback.nativeCommand`, into a small locked queue the main loop
  empties every pass. (Build 10 used SDL user events for this, and in deep
  doze one command in eight was lost; the queue fixed it in build 12.)
- SDL is told not to block when the activity pauses
  (`SDL_HINT_ANDROID_BLOCK_ON_PAUSE` "0"), so the loop and audio go on.
  In the background nothing is drawn (the GL context isn't ours then): the
  loop wakes every 100 ms to run commands and the player's reconnects.
  Drawing comes back on return, with the tiles reloaded.
- **Pause stops the stream**, and play reconnects to the same station: a
  live stream can't wait. Next and previous step through the stations of
  the place playing, round in a circle.
- **Audio focus:** a call or another app's short sound pauses, and play
  resumes when it's over. Another app starting to play pauses and stays
  paused. Navigation prompts and similar lower our volume (Android does
  that itself). Pressing play during a call asks for focus again, so it
  doesn't play over the call. Unplugging headphones pauses.
- **Locks:** a partial wake lock and a Wi-Fi lock only while connecting or
  playing. Wi-Fi locks do nothing from Android 14 on but help on 13.
- **Swiping the app away from Recents stops playback** and ends the
  service: the player lives in the activity's native thread. Radio Garden
  and most radio apps keep playing instead. Making it keep going would
  mean moving the player out of SDL's thread. Aisling can ask for it.

**Checked headless:**
- Emulator (API 36):
  - Plays on in the background, with the screen off, and in forced deep
    doze (frames out still rising).
  - Pause, play, next, previous and stop through `cmd media_session
    dispatch`: all eight commands arrived in doze with the screen off.
  - The session (`dumpsys media_session`: active, PLAYING, metadata) and
    the foreground service (`isForeground=true`, type mediaPlayback).
  - A ringing call (`adb emu gsm call`) paused, and cancelling it
    resumed.
  - Returning to the app draws again.
  - Removing the task stops playback, ends the service and the process.
- Phone (build 13):
  - Plays in the background with the screen off.
  - Pause and play from the session; stop ends the service.
  - 119 MB PSS while playing in the background.

**Not checked (needs a person or a device):** how the notification and
lock screen look; Bluetooth and wired headset buttons; unplugging
headphones; a real call; a long listen with the screen off (whether
Samsung's battery management leaves it alone); Android Auto (not
supported yet: it needs a MediaBrowserService, a later question).

**Known issues:**
- The notification has no artwork: station logos aren't shown anywhere
  yet.
- While paused, the globe still marks the paused station's place as
  playing.

**On the phone (build 13, 2026-11-24):** Aisling checked it on the Galaxy
S25 Ultra and all works: lock screen, notification, a call, a long listen
with the screen off. Bluetooth and wired headset buttons weren't
available to test; taken as working for now (they use the same media
session as the lock screen buttons). Worth trying when to hand. A3 done.

## A4: the interface (builds 14 to 16, 2026-11-24)

**What there is now**, in Material 3 (Jetpack Compose) over the globe:
- **Search bar** floating at the top. It opens a search page (places and
  stations, as you type, using `core/search.c`). A menu holds Settings
  and About.
- **The sheet**, dragged between three heights (peek, half, full):
  - At its lowest: the mini player, if something is playing, and the
    tuned place, its country and how many stations it has.
  - Above that: four tabs, **Here** (the tuned place's stations),
    **Browse** (countries, then their places; or genres, then their
    stations), **Favourites** and **Recent**.
  - A place is tuned by holding it under the ring, by tapping it in
    Browse, or by picking it in search; the globe flies there and plays
    it. A station plays when tapped anywhere.
  - Lists scroll inside the sheet and drag it once they reach the top.
- **Mini player:** station, title playing, star and play/pause. Tapping it
  opens **Now Playing**:
  - Station, place, title.
  - Previous, play/pause, next (stations at the same place) and stop.
  - Favourite.
  - Sleep timer: off, 15, 30, 60 or 90 minutes.
  - Stream details: codec, bitrate, rate, buffer.
  - The station's website (the stream's own, or the `web:` link in the
    list) and the stream address, which can be copied.
- **Settings:**
  - Colours: Ensō Radio's, or the phone's (Material You).
  - Light, dark or as the phone.
  - Buffer before playing: short 32 KB, normal 64, long 160 (saved to
    `config.ini` too).
  - The tick when tuned, on or off.
  - Where your files are.
- **About:**
  - Name, version and build.
  - A short description.
  - Author: "Made by Aisling" and aisling@hiraeth.club (tap to email).
    **To confirm with Aisling.** Both are constants at the end of
    `Pages.kt`.
  - The dedication, as given.
  - Credits.
- **Landscape and large screens:** the sheet becomes a panel on the left,
  at most 420 dp or 45% of the width. The globe is drawn beside it rather
  than under it, so the crosshair stays in the middle of the visible globe
  and drags stay exact (native viewport offset, `app_set_globe_left`).
- **Back** (predictive): closes a page (it shrinks with the gesture),
  then an open country or genre, then lowers the sheet. Then Android's
  own back to the home screen. Playback carries on.
- **TalkBack:**
  - Icon buttons have labels.
  - Rows say what tapping does ("Play", "Go there and play").
  - The playing station is announced as such.
  - The place label under the ring is a polite live region.
- The build number stays visible: at the top right of the sheet, and at
  the foot of the landscape panel.
- Favourites and recent are kept in `favourites.txt` and `recent.txt` in
  the files folder, by stream URL, as on Linux (`core/userlist.c`).

**Libraries** (agreed 2026-11-24, all Apache 2.0, built from source by
AOSP):

| Library | Version |
|---|---|
| Compose BOM | 2026.06.01 |
| `compose.ui`, `compose.foundation` | 1.11.4 |
| `compose.material3` | 1.4.0 |
| `activity-compose` | 1.13.0 |

They bring in AndroidX core, lifecycle, savedstate and Kotlin coroutines
with them. I'd proposed BOM 2026.11.01 (Compose 1.13, Material 3 1.5),
but Compose 1.12 and later need compile SDK 37, and the brief fixes it at
36. So this uses the newest release that builds against 36. Moving to
compile SDK 37 (target stays 36) would allow the newer one; Aisling's
call. `lifecycle-runtime-compose` was proposed but not needed, so it isn't
used (its current version also needs SDK 37).

**How it fits together:**
- SDL's activity is a plain `Activity`, so `MainActivity` provides what
  Compose needs itself: lifecycle, saved state, a view model store and
  the back dispatcher (tied to `OnBackInvokedDispatcher`). SDL's Java
  files are unchanged.
- The `ComposeView` lies over SDL's surface. Touches that no part of the
  interface uses fall through to the globe.
- The library is read-only once loaded, so `ui_jni.c` answers the
  interface's questions straight from it on Android's threads: places,
  stations, countries, genres, search, favourites. Search runs off the
  main thread.
- Commands (play this station, show this place, buffer) go through the
  same queue as the media buttons.
- Java strings from native code are now made from UTF-16
  (`bridge_jstring`), not `NewStringUTF`, which mangles emoji and can
  abort in debug builds on unusual UTF-8.
- Icons are a handful of Material Icons paths (Apache 2.0) in `Icons.kt`,
  not the icon library.

**Checked headless:**
- Emulator:
  - Portrait and landscape, light and dark.
  - Dragging the globe through the interface.
  - Dragging the sheet; search ("swansea" finds Swansea, Wales), picking
    the place flew there and played it.
  - The menu, Settings, About (scrolled through), Now Playing with live
    stream details.
  - Back closes the keyboard and then the page.
  - Landscape crosshair centred in the visible globe; dragging there.
  - The accessibility tree has the labels.
- Phone (build 16): starts, library in 130 ms, interface over the globe.

**Known issues:**
- Text is in English in the code, not yet in string resources, so it
  can't be translated yet.
- At half height the sheet covers the label under the ring (the ring
  itself stays in view). The place row in the sheet says the same.
- In the sheet's tabs, A4 has four tabs ("Here" first) rather than NOTES'
  earlier plan of the place's stations at half height and tabs only at
  full. The content would otherwise swap under your finger as the sheet
  is dragged.
- Download Station List (in the menu) and adding stations come in A5.
- Not measured: how smooth the sheet and lists are on slower phones than
  the S25 Ultra.

### Build 17 and 18: icon, author, one install (2026-11-24)

- **The icon** is the Linux app's (`linux/share/systems.hiraeth.ensoradio.png`,
  the Vita LiveArea bubble cropped to a circle: an orthographic globe drawn
  from the app's own Natural Earth map, so no outside artwork). It is the
  adaptive icon's foreground at 74 dp of 108, slightly past the launcher's
  circle, on its own rim colour (#0E1116), so any launcher shape blends in.
  SDL's placeholder icon is gone. Build 17 tried a new vector drawing;
  Aisling asked for the Linux icon instead. That drawing's line version
  stays as the monochrome layer, for Android's themed icons, since the
  picture itself can't be tinted.
- **Known issue:** the picture only exists at 128 px (the script that drew
  it, on an old cloud branch, is gone), so it's upscaled 2.3 times and a
  little soft at large icon sizes. Drawing it again at full size from the
  same map would fix that.
- **About:** the author is "Aisling de Grás (Diệu An)",
  aisling@hiraeth.systems, as Aisling gave them.
- **Two icons on the phone:** the second was a copy installed in Samsung's
  Dual Messenger profile by `adb install`; removed with `pm uninstall
  --user 95`, and installs now use `--user 0` (see Testing).

## Release 0.9.0 (beta), build 19, 2026-11-25

Aisling asked for a release before A5, as a full (not pre-) release on
GitHub, tagged `android-v0.9.0`. Adding stations, playlists and Download
Station List (A5) and F-Droid (A7) come later; the README and release
notes say so.

- **Signing:**
  - Aisling's own key, made with `tools/make_release_key.sh`: PKCS12,
    RSA 4096, alias `ensoradio`, valid 100 years.
  - It lives in `~/.config/ensoradio/`, with `signing.properties` beside
    it, readable only by her. Neither file is ever committed.
  - Gradle reads them, or the file named by `ENSO_SIGNING_PROPERTIES`.
    Without them the release APK is built unsigned.
  - Certificate SHA-256:
    `94:46:1C:2A:ED:7B:01:DE:AB:21:CC:12:DA:35:3A:35:ED:F1:57:08:5D:22:0E:33:3D:5C:E0:C2:F0:D8:9F:B0`.
  - **That key must be kept:** every later release has to be signed with
    it, or Android won't update installed copies.
- **The APK:** `dxgarden-0.9.0-b19-release.apk`, 392,197,944 bytes,
  arm64-v8a only, APK signature scheme v2.
  - SHA-256 `99897714c5efd5d02071e4a860a98d755cb0a9e701360236c5160ed72ab2989f`.
  - `zipalign -c -P 16` passes.
  - Both native libraries have 16 KB LOAD alignment.
  - `libmain.so` has no build ID and no build paths.
  - Compose adds AndroidX's prebuilt `libandroidx.graphics.path.so`.
- **R8 (shrinking) is off:** JNI calls into Kotlin by name
  (`setGlobeLabel`, `playbackUpdate`, `Native`, SDL's classes), and keep
  rules for them couldn't be tested before this release. Turning it on
  would take about 25 MB of Compose code out of the APK; worth doing with
  keep rules in A6.
- **Not run before publishing:** the release build is arm64 only, so it
  can't run on the x86_64 emulator, and the phone was off adb. Builds 16
  to 18 (debug, same code) ran on the phone and emulator. A release build
  differs in its signature and in ignoring the test options.
- **README:**
  - A screenshot (`docs/screenshot-android.png`): the emulator over
    Ireland, Sun fixed with `--time`, 8Radio playing, demo-mode status
    bar.
  - Sections on what the app does, installing, your files and what's not
    there yet.
- **Repo description:** "Ensō Radio for Android: spin a globe and listen to
  live radio from your own station list".
- **Installing over the debug builds:** the debug builds are signed with
  the debug key, so the phone must uninstall them before installing the
  release. That deletes the files folder, favourites included.

---

(The Linux and Vita notes follow, unchanged from Enso-Radio-Linux.)

# Ensō Radio: design notes and known issues

> **This repository is Ensō Radio for Linux (split out 2026-11-24).** It was
> made from `hiraethsystems/Enso-Radio-Vita` with its history, leaving out the
> Vita app (`vita/`, `sce_sys/`, LiveArea art, the flat map and the Vita's
> station list). The notes below are kept whole, Vita milestones included,
> because the Linux app grew out of them; the Vita app itself is frozen in
> the Enso-Radio-Vita repository.

A running log of decisions, in plain terms. Newest milestone at the bottom.

## Building

```sh
# Vita VPK (needs VITASDK set):
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build            # -> build/ensoradio-<version>.vpk

# Linux unit tests for core/:
cmake -S . -B build-test && cmake --build build-test && ./build-test/ensoradio_test
```

The version lives in `VERSION` (format `##.##`, the Vita's `APP_VER`). It is
bumped for every build handed over for testing, and the VPK file name carries
it so builds can be told apart.

## Dev loop

- Builds are installed by hand: copy `build/ensoradio-XX.YY.vpk` to the Vita
  over FTP and install it with VitaShell. Reinstalling over an existing
  install keeps `ux0:data/ensoradio/`.
- **Do not suggest vitacompanion.** It stopped the Vita from booting and has
  been removed. There is no push-and-relaunch step.
- Logging goes to `ux0:data/ensoradio/log-<version>.txt`, one file per
  build (from 00.04; earlier builds wrote `log.txt`). A file is overwritten
  only when the same build is launched again. Each line is flushed so the
  log survives a crash. Copies brought back to the PC go in `logs/`
  (git-ignored) under the same name. No UDP logging for now (not wanted).

## Hardware and system requirements

- PCH-1000, HENkaku/ensō, taiHEN, SD2Vita (the target setup).
- **From M3 on: `ur0:data/libshacccg.suprx`** is required, because vitaGL
  compiles shaders at runtime. It is present on the test Vita. The app must
  check for it at startup and show a clear message instead of crashing when
  it is missing. From 00.05 the app checks `ur0:data/libshacccg.suprx` and
  `ur0:data/external/libshacccg.suprx`; if neither exists it shows the
  message with libvita2d (precompiled shaders, system font) and quits.

## Libraries (VitaSDK 2026.08, vdpm)

Agreed before M1:

| Need | Choice | Notes |
|---|---|---|
| HTTP/HTTPS | libcurl 8.22 built against mbedTLS | Not the OpenSSL 1.0.2 curl. Needs pthread linked. |
| CA certificates | Mozilla bundle from curl.se, shipped as `app0:cacert.pem` | MPL 2.0, redistributable. Dated 2026-09-25, SHA-256 `a41b5d35…0505`. Refresh occasionally. |
| MP3 | mpg123 | |
| Audio out | native SceAudio (BGM port) | speexdsp only if resampling turns out to be needed. |
| AAC/HE-AAC (M4) | faad2 first | Benchmark against the hardware decoder (SceAudiodec); ffmpeg as last resort. |
| Vorbis / Opus (M4) | libvorbis+libogg, opus+opusfile | libtremor in reserve. Opus headers are under `include/opus/`. |
| Globe (M3) | vitaGL | libvita2d as fallback. Needs vitashark, SceShaccCgExt, mathneon, taihen_stub, SceShaccCg_stub, stdc++. |
| Text | freetype with an OFL font | From 00.03: Noto Sans Regular and Bold (OFL 1.1, about 1.2 MB). Covers Latin, Greek and Cyrillic, but not Chinese, Japanese or Korean. Falls back to the system font if the files are missing. Needs bz2 linked. |

`core/` uses no external libraries.

## Map texture (for M3)

**Chosen: our own dark texture drawn from Natural Earth vector data**
(public domain, naturalearthdata.com). A script in `tools/` will download
the shapes once on the build machine and draw land, sea and borders in the
app's colours. This is map geography only; no station data is involved.
NASA Blue Marble was the alternative, turned down as too bright and busy
behind the dots and text.

## M1: plays one stream (build 00.01)

**What's there**

- `core/ring_buffer`: plain byte ring buffer.
- `core/stream_buffer`: adds the prebuffer rule. No reads until `prebuffer`
  bytes have arrived. If it runs dry while the stream is still open, it goes
  back to buffering, waits for the full prebuffer again and counts an
  underrun. After end-of-stream the remainder drains. Unit tested.
- `vita/player`: two threads.
  - **Network thread** (curl): writes into the buffer and blocks when it's full.
  - **Decode thread** (mpg123): reads 4 KB at a time and outputs 1024-sample
    grains to a BGM audio port. It runs at a higher priority than the UI.
  - **Stop never blocks the UI.** The UI only asks for a stop, then reaps the
    finished threads on a later frame. A new stream picked while the old one
    is stopping is queued.
- `vita/ui`: status screen with libvita2d and the system font.
- Three hardcoded test streams in `vita/test_urls.h`.

**Decisions**

- **Buffer size:** 512 KB ring (about 32 s at 128 kbps).
- **Prebuffer:** default 64 KB (about 4 s), adjustable with L/R from 16 to
  256 KB.
- **How the prebuffer works:** a live stream arrives at about real-time speed,
  so the buffer holds roughly the prebuffer plus whatever burst the server
  sends on connect. That is the cushion against Wi-Fi hiccups: a 64 KB
  prebuffer rides out about 4 s with no data. Prebuffer is in bytes because
  the bitrate isn't known until audio is decoded; the screen shows the
  seconds equivalent at 128 kbps.
- **Sample rates:** the decoder always outputs 16-bit stereo; mono is
  duplicated to both channels. The BGM port accepts all MPEG sample rates
  (8 to 48 kHz), so no resampling is needed. When the rate changes, the port
  is reopened.
- **Dead streams:** a stream that sends no data for 20 s counts as dead. The
  connect timeout is 15 s.
- **HTTP version:** forced to HTTP/1.1 so stream servers behave predictably.
- **Redirects:** followed already (up to 5). M4 still owns proper redirect
  and playlist handling.
- **No ICY metadata yet:** the app does not send `Icy-MetaData: 1`, so the
  stream is pure MP3. `icy-name` from the response headers is shown as the
  station name.
- **No auto-suspend:** while a stream is open, the app stops the Vita from
  auto-suspending. Screen-off playback is an M5 question.
- **Clocks:** the CPU clock is left at the system default. The log records
  the clocks, and the screen shows decode CPU time as a percentage of real
  time.

**Build 00.02:** 00.01 would not install (VitaShell error 0x8010113D).
`icon0.png` had been written as a 2-bit palette PNG, because Pillow shrinks
the bit depth for images with few colours. LiveArea PNGs must be 8-bit
palette images. `tools/make_livearea.py` now pads the palette to 256 entries
and checks the bit depth after saving. No code changes.

**Hardware results (build 00.02, log from 2026-10-15)**

- Installs and plays all three test streams.
- Clocks at launch: ARM 500 MHz, bus 222, GPU 222. 500 MHz comes from an
  overclocking plugin on the test Vita (confirmed). Don't take its speed as
  typical: a stock Vita runs slower.
- **MP3 decode costs about 1% CPU** relative to real time. mpg123 is not a
  concern. Even at 333 MHz it would be around 2%.
- **Time from pressing Cross to hearing audio:**

  | Stream | Connect | First data → playing | Total |
  |---|---|---|---|
  | Radio Paradise HTTP | 0.13 s | 0.10 s (burst on connect) | 0.23 s |
  | Radio Paradise HTTPS | 1.6 s | 3.7 s (no burst) | 5.3 s |
  | KEXP HTTPS | 6.1 s | 2.9 s | 9.0 s |

  The KEXP connect time was not repeated in 00.04 (see below): the same
  stream connected in 1.9 s, spread evenly over DNS, TCP, TLS and first
  byte. Most likely network or server variance on the day.
- Steady-state fill:
  - Radio Paradise HTTP: steady at about 150 KB.
  - KEXP: arrives in bursts (50 to 250 kbps over one-second samples) and
    swings between 56 and 204 KB.
- **Radio Paradise HTTPS run:** one second of zero input, then the fill fell
  from 99 KB to 0 over 40 s. That gave one underrun, which recovered in 3.1 s
  as designed. Still to confirm with the tester whether this was the
  airplane-mode test.
- Stops are clean: curl returns 23 or 42 (aborted by us), and no error is
  shown.
- Quitting with Start and closing with the PS button both work (confirmed
  by the tester; this log ended with the PS button).
- The screen did not dim during about 2 minutes of playback. That is
  inconclusive, because the system dim timer may be longer. Screen-off
  playback stays an M5 question.
- **M1 done.**

**Known issues and open questions**

- **Checked on hardware (00.02, 00.04):** MP3 decode at 1-2% CPU, TLS
  handshakes of 0.3-0.5 s, and `app0:cacert.pem` read correctly by mbedTLS.
- **DNS can't be interrupted:** a slow DNS lookup can't be cancelled (curl's
  resolver here is synchronous). Stop still returns at once, but the old
  thread lingers until DNS times out. On quit the app waits up to 3 s.
- **"ICY 200" responses:** Shoutcast v1 servers that answer with `ICY 200`
  instead of `HTTP/1.x` are untested. The M1 test streams are Icecast or
  plain HTTP.
- **48 kHz untested:** all three test streams are 44.1 kHz, so 48 kHz
  playback hasn't been tried.
- **No reconnect yet:** when the connection drops, the buffered audio plays
  out, then the screen shows the error. Auto-reconnect is M4.

## M2: station library (build 00.03, both halves in one build)

**Files** (created on first run if missing, never overwritten):

- `stations.txt`: written with an explanation of the format and two
  commented-out examples. No working stations ship with the app.
- `favourites.txt`, `recent.txt`: one URL per line, with a comment header.
- `config.ini`: `[player] prebuffer_kb`. The app rewrites it when the
  prebuffer is changed in Player details. Comments the user adds are lost
  then, but unknown settings are kept.
- `import/`: M3U, M3U8 and PLS files. Stations added by URL go into
  `import/added-by-url.m3u`.

**stations.txt format:**
`Name | Stream URL | Country | City | Latitude | Longitude | Genre | Notes`

- **Required:** name, URL, latitude and longitude.
- **Country and city:** may be empty.
- **Comma decimals:** "48,85" is accepted, because some locales write
  decimals that way.
- **Bad lines:** skipped with a reason, which shows in the load report and
  the log.
- **Size limit:** files over 8 MB are refused.
- **Text encoding:** files that aren't valid UTF-8 are read as Latin-1, with
  a note in the report.

**Station loading** goes only through `core/station_source.h`. There are two
sources: `stations.txt` and the `import/` folder. stations.txt loads first,
so on a duplicate URL its entry wins. That is how an imported station
disappears from Unplaced once it has been placed.

**Places** (`core/library.c`):

- **Grouping:** stations are grouped by country and city, ignoring case,
  extra spaces and common Latin accents ("Zürich" = "Zurich").
- **Same name, far apart:** stations with the same name more than 100 km
  apart are separate places (two Portlands).
- **No city:** a station with no city joins any place within 25 km;
  otherwise it gets its own place, named by its coordinates.
- **A place's position** is its first station's coordinates.

**Sorting:** sorting uses the same accent-free form, so "Évora" sorts with
E. Scripts outside Latin sort after Latin, by byte order.

**Placing an imported station:**

- **Steps:** choose an existing place (Countries or Cities tab), or type
  city, country, latitude and longitude on the on-screen keyboard.
- **Saving:** the station is appended to `stations.txt` as a full line,
  with "imported from <file>" as its note. The M3U/PLS file is left
  untouched.
- **Duplicates:** after placing, the import entry is hidden because its URL
  is now in stations.txt.

**Favourites and recently played** are stored by URL, so they survive edits
to `stations.txt`. Recent keeps 50 entries.

**Controls (M2):**

| Button | Action |
|---|---|
| Up/Down | Move |
| Left/Right | Page |
| L/R | Change tab |
| Cross | Open, play or choose |
| Circle | Back |
| Triangle | Favourite |
| Square | Stop |
| START | Menu |
| SELECT | Player details (prebuffer is adjusted there with L/R) |

Button remapping comes after M3.

**Logging added:**

- Per connection: DNS, TCP, TLS and first-byte times, redirect count, and
  the final URL after redirects.
- A 10-second average download rate.
- Wi-Fi connect and disconnect.
- "switch requested" when a new stream replaces the playing one.
- On load: station, place and genre counts, and every load-report entry.

**Tests:** `core/` has unit tests for every parser and for grouping, plus
4,000 rounds of random and mangled input through every parser. They run
under AddressSanitizer and UBSan. `testdata/` has files for testing on the
Vita, with the expected results.

**Not verified on hardware yet:**

- `sceIoRename` used to replace files safely. If it fails, the app falls
  back to writing the file directly and logs it.
- Font rendering speed with Noto Sans.
- Library load time with large files.

## Build 00.04: fixes from testing 00.03

- **Keyboard couldn't be closed without confirming.** The dialog now opens
  with `SCE_IME_DIALOG_DIALOG_MODE_WITH_CANCEL`. Circle also aborts it from
  the app side. The log records which way it closed.
- **Small text looked thin, with marks above some letters.**
  - *Cause:* libvita2d caches each glyph once per font object, keyed by
    character only, and scales it for other sizes. The cache has no gaps
    between glyphs, so scaled glyphs pick up their neighbours' edges.
  - *Fix:* each text size gets its own font object, and sizes snap to
    14/17/19/21/26/34 px. Glyphs are now drawn 1:1.
  - *Cost:* about 12 font objects of 256 KB (512x512) each, roughly 3 MB.
  - *Size change:* the smallest UI text moved from 15-16 px to 17 px.
- **Logs** are now named per build.

**Tested on hardware (00.04):**

- **Keyboard:** Circle closes it, as does the dialog's own close button.
  Both arrive as `SCE_IME_DIALOG_BUTTON_CLOSE` (logged as `button 1`): the
  dialog handles Circle itself, so the app-side abort never fires. It stays
  as a harmless backup.
- **Text:** small text no longer looks thin and the marks are gone.
- **HTTPS start times** (Cross to audio), at stock 333 MHz:

  | Stream | DNS | TCP | TLS | First byte | Total to audio |
  |---|---|---|---|---|---|
  | Radio Paradise HTTP | 40 ms | 69 ms | n/a | 131 ms | 0.22 s |
  | Radio Paradise HTTPS | 0 ms (cached) | 30 ms | 336 ms | 566 ms | 0.7 s |
  | KEXP HTTPS | 528 ms | 635 ms | 1164 ms | 1903 ms | 2.6 s |

  Times are cumulative from the request, as curl reports them. Every stream
  sent an initial burst, so the 64 KB prebuffer filled in under 0.3 s. The
  slow fill seen in 00.02 did not recur, so no separate start threshold is
  needed for now.
- **Steady play:** fill 143-163 KB, no underruns, decode 2% CPU.
- **Station switching:** old session torn down in about 0.15 s.
- **M2 done.**

## M3: the globe (plan)

Split into two builds so the renderer change can be tested on its own:

1. **00.05: same app on vitaGL.** vitaGL and libvita2d can't both drive the
   GPU, so every screen moves to vitaGL first. There should be no visible
   change.
2. **00.07: the globe** (00.06 became the fix for 00.05's start-up crash). Textured sphere, place dots, fixed crosshair,
   rotate with left stick, d-pad or touch drag, zoom with L/R or pinch,
   about 0.8 s settle before a place starts playing, bottom panel.

**Globe controls (agreed):** left stick, d-pad or touch drag rotate; L/R or
pinch zoom; right stick left/right or the panel arrows step through
stations in a place; SELECT switches between globe and list; Cross plays
or reopens the place; Triangle favourite; Square stop; START menu. Player
details move to the START menu only.

## Build 00.05: renderer moved to vitaGL

- **Text** is drawn from our own glyph atlas instead of libvita2d's: one
  1024x1024 RGBA texture (4 MB) shared by every size and weight, filled on
  first use, with a 1 px gap between glyphs. Each (weight, size) pair has
  its own FreeType size object, so glyphs are still rendered at exactly the
  size drawn and copied 1:1. Same Noto Sans, same six sizes, same hinting
  as 00.04, so text should look the same.
- **One draw call per frame:** rectangles, circles and icon strokes sample
  a white block in the same texture as the glyphs, and everything is
  batched.
- **If the atlas fills up** (only likely with many different scripts on
  screen), it is cleared at the start of the next frame and refilled. Logged
  as `gfx: glyph atlas full`.
- **Memory:** vitaGL is started with 16 MB of RAM left outside its pools.
  The log prints the pool sizes at start.
- **Frame log:** every 10 s, `frame:` lines give frame count, average and
  worst frame time, CPU time spent drawing, and atlas fill. At 60 fps the
  average should be about 16.7 ms.
- libvita2d stays linked only for the "shader compiler missing" message.
- **Uncertain on hardware:** whether vitaGL's `glTexSubImage2D` into a
  texture the GPU is already drawing from in the same frame shows new
  glyphs correctly. Only new parts of the atlas are written mid-frame, so
  it should be safe, but if new text appears blank or garbled for one frame
  this is the cause. Also untested: first-frame stalls while vitaGL compiles
  its shaders (shows in the `worst` figure of the first `frame:` line).

## Build 00.06: fix for 00.05 crashing at start-up (C2-12828-1)

- **What the log and crash dump showed:** the log ended at
  `gfx: vglInitExtended failed`. In the dump, the main thread hit a data
  abort inside SceGxm, called from `vita2d_pgf_draw_text` in
  `gfx_fallback_message`. vitaGL's own threads (garbage collector, display
  queue, splash screen) were running.
- **Cause 1:** in this vitaGL build, the `vglInit*` return value is not a
  success flag. Disassembling `vglInitWithCustomSizes` in `libvitaGL.a`
  shows it returns GL_FALSE when the requested resolution fits the display
  (the normal case) and GL_TRUE when vitaGL had to shrink it. The header
  doesn't say so. 00.05 treated a good start as a failure. 00.06 ignores
  the value except to log a resize.
- **Cause 2:** the failure path then started libvita2d on a GPU vitaGL was
  already using, which crashes. 00.06 only uses the vita2d message screen
  for problems found *before* vitaGL starts (missing shader compiler,
  missing fonts). A failure after vitaGL starts is logged and the app quits.
- **How the dump was read:** the core is a gzipped ELF. A small script in
  `build/coredebug/` (git-ignored) pulls the thread registers, module
  list and stack out of its notes. The eboot was loaded 0x9000 above its
  link address, so stack words are shifted back by that before
  `arm-vita-eabi-addr2line`.
- **Other findings:**
  - vitaGL start-up took about 3.6 s.
  - vitaGL now shows its own splash screen at start-up. There is no
    documented switch to turn it off. It isn't Radio Garden artwork, so it
    is left as is for now.

## Build 00.06 on hardware

- Starts and looks the same as 00.04. No glitches, according to the tester.
- vitaGL start-up: 3.4 s. Its pools have 58 MB of RAM and 83 MB of video
  memory free.
- `frame:` lines: a steady 60 fps (16.7 ms average), with 0.8-1.5 ms of CPU
  per frame for drawing. The glyph atlas was 3-5% full.
- **The first frame took 1.5 s**: vitaGL compiles its shaders then.
- **Worst frames of 85-96 ms** appear in 10-second windows that contain a
  station switch, the keyboard or a new screen. Station switching does not
  block the main loop, so the likely cause is file writes on the main
  thread (`recent.txt` on every play) and rendering new glyphs. From 00.07,
  `recent.txt` is written 5 s after the last change rather than on every
  play.

## Build 00.07: the globe

- **Map:** `assets/map/world.png`, 4096x2048, drawn by `tools/make_map.py`
  from Natural Earth 1:50m land, lakes and country borders (public domain,
  release v5.1.2). The script uses its own scanline fill, because Pillow's
  polygon fill drew stray horizontal lines across the sea. The PNG is 400 KB
  and is loaded as an RGB565 texture: 16 MB of video memory, about 21 MB
  with mipmaps. The log gives the load time.
- **Drawing:** orthographic globe from a 64x128 mesh, projected on the CPU
  each frame and drawn through the same batch as the 2D UI. Only cells fully
  on the near side are drawn; a dark disc under the globe covers the thin
  rim this leaves at the edge. Shading darkens towards the edge. A soft
  ring outlines the globe.
- **Maths in `core/globe.c`** (unit-tested on Linux): projection, dragging,
  zoom limits, coasting, easing the short way across the date line,
  picking the nearest place within 26 px of the crosshair, and the dwell
  timer.
- **Behaviour:**
  - A place starts after 0.8 s under the crosshair. An amber arc around the
    crosshair shows the countdown.
  - Once the globe stops, it eases the nearest dot onto the crosshair.
  - Passing over places on the way doesn't start them.
  - The app opens on the globe, turned to the last place played, without
    playing anything. Cross plays it.
- **Choosing a station:** in a place, a favourite plays first, otherwise
  the first station by name. The right stick or the panel arrows (touch)
  step through the place's stations.
- **Controls on the globe:**
  - Rotate: left stick, d-pad, or a one-finger drag.
  - Zoom: L/R, or a two-finger pinch.
  - Station: right-stick flick left/right.
  - Cross: plays the place under the crosshair, or opens its stations in
    the list.
  - Triangle: favourites the playing station.
  - Square: stop.
  - START: menu.
  - SELECT: list.
  - In the list, SELECT returns to the globe. Player details are in the
    START menu.
  - Only the front touch panel is enabled.
- **Zoom range:** from the whole globe (radius 185 px) to about 14 degrees
  across the screen (radius 4000 px). At full zoom the map is magnified
  about 6x, so coastlines are soft.
- **Uncertain on hardware:**
  - Frame rate with the globe. The mesh is about 24,000 vertices a frame
    when zoomed out.
  - Whether vitaGL builds mipmaps for a 565 texture. If it can't, the log
    says so and the map may shimmer when zoomed out.
  - How the stick speed and touch-drag feel.
  - How long the map takes to load.

## Build 00.07 on hardware

- **Tester:**
  - No gaps or seams, and no problem at the date line.
  - Too sensitive when fully zoomed out.
  - Would like a middling zoom at start-up.
  - Coastlines blurry at full zoom.
- **Log:**
  - The map loaded in 2.4 s (mipmapped), on top of 3.4 s for vitaGL.
  - Steady 60 fps, but drawing took 9-15 ms of CPU per frame (1 ms in the
    list), because the mesh was projected on the CPU every frame.
  - Spikes of 90-130 ms around station changes.
  - Brussels (one station) restarted six times in ten seconds: stepping
    "to the next station" wrapped round to the same one.

## Build 00.08: globe on the GPU, sharp coastlines, fixes

- **Globe on the GPU:**
  - The sphere is a static vertex/index buffer. Each frame only a 4x4
    matrix changes (orthographic, unit sphere to screen pixels). Its
    output matches `core/globe.c`'s projection to 1e-11 px, checked
    numerically.
  - The far side is hidden with the depth test, not by skipping cells, so
    the edge is exact.
  - The edge darkening is now a 2D radial overlay with the same curve as
    before.
- **Coastlines and borders as lines:**
  - `tools/make_map.py` also writes `assets/map/lines.bin`: Natural Earth
    1:50m coastlines, lake shores and land borders, about 98,000
    segments, 790 KB.
  - Stored in 10-degree tiles. Only tiles near the view are drawn, with
    neighbouring tiles merged into one draw call.
  - Drawn as GL lines, lifted 0.08% above the surface. They fade in
    between radius 650 and 1250, so they stay sharp at full zoom where the
    texture is soft.
- **Start-up:**
  - The map PNG and lines are decoded on a separate thread, started
    before vitaGL, so the 2.4 s overlaps vitaGL's 3.4 s.
  - The log shows decode time, how long the main thread waited, and the
    upload time.
  - The app opens at radius 550 (about a continent across).
- **Stick speed** scales with zoom (35% at full zoom-out). Finger drag
  stays 1:1.
- **Logging** goes through a 32 KB buffer and a writer thread, so the main
  loop no longer waits on the memory card. If the buffer ever fills,
  dropped lines are counted in the log.
- **Bug fix:** stepping through stations in a one-station place shows
  "has only one station" instead of restarting it.
- **Uncertain on hardware:**
  - vitaGL's depth convention. If the far side of the globe shows through
    mirrored, the depth sign is the wrong way round.
  - Line throughput. With about 60,000 lines in view just past the fade-in
    zoom, check the `frame:` lines there.

## Build 00.09: no drift, auto-select

- **Tester on 00.08:** the globe kept moving after the left stick was
  released, which made it hard to stop on a dot. They asked for no drift,
  plus auto-selection of the nearest dot when the crosshair is close to
  one.
- **No glide** after the stick or d-pad is released. Only a finger fling
  on the touchscreen still coasts.
- **Auto-select:** 0.05 s after input stops, the nearest dot within 48 px
  of the crosshair is pulled onto it. This settles in about 0.25 s. The
  dwell timer still counts from when the dot is within 26 px, so it plays
  about 0.8 s after landing.

## Build 00.09 on hardware: M3 done

- **Tester:** the globe stops dead when the stick is released,
  auto-select feels good, and the globe looks right (the depth test hides
  the far side as intended).
- **Log:**
  - The globe was ready 5.0 s after launch (5.9 s in 00.07). The map
    decode overlapped vitaGL completely ("waited 0 ms"). Uploading the
    map, its mipmaps and the line data takes 1.3 s.
  - Drawing CPU 4.4-4.6 ms per frame (9-15 ms in 00.07), steady 60 fps.
  - 12 tunes across 9 places, no repeated restarts, no underruns.
- **Open:**
  - **Occasional 68-77 ms frames.** These are still there with the log
    writer off the main loop, and the worst windows contain HTTPS
    connects. The guess is that mbedTLS handshakes in the network thread
    share a core with the main loop. The next step is to pin the network
    and decoder threads to the other user cores and compare `frame:`
    lines.
  - Map upload time (1.3 s) could be trimmed later.
- **M3 done.**

## Build 00.10: Settings (button remapping) and core pinning

- **Remapping**, from START, then Settings:
  - Remappable buttons: Triangle, Square, L, R, START and SELECT.
  - Fixed: Cross (confirm), Circle (back), and the d-pad and sticks
    (movement and cursor).
  - Actions:
    - Both views: Favourite, Stop, Menu, Globe/list.
    - Globe: Zoom in/out, and Next/Previous station (unassigned by
      default; the right stick does these).
    - List: Next/Previous tab.
  - A button can mean different things in the globe and the list, but only
    one thing within a view.
  - Assigning a taken button swaps the two actions. If a swap would clash
    in the other view, it is refused with a message naming the actions
    using that button.
  - Menu can't be left without a button, so Settings stays reachable.
  - Cross while choosing a button sets None.
  - The logic is in `core/controls.c`, unit-tested on Linux.
- **Globe tuning** on the same screen: stick speed 50-200% and auto-select
  reach 0-96 px. Both apply straight away.
- **Saved** to `config.ini` (`[buttons]`, `[globe]`) when Settings closes.
  If the file has two actions on one button in a view, or Menu set to
  none, all buttons go back to the defaults and a message says so.
- **On-screen hints** (panels, tab bar, details) show the current buttons.
- **Player details:** the prebuffer now changes with d-pad Left/Right
  instead of L/R, so it doesn't depend on the mapping.
- **Core pinning:** the main loop is on core 0, the network thread on
  core 1 and the decoder on core 2. This tests whether the 70 ms frames
  came from TLS handshakes sharing the main loop's core.

## Build 00.11: About

- Settings has a new last row, **About Ensō Radio**. It shows:
  - App name, version and build revision.
  - A one-line description (own streams, no station directory).
  - Author: Aisling de Grás, aisling@hiraeth.club, Threads @hiraeth.clwb.
  - Credits for the map data, font and CA certificates.
- **Build revision:** `cmake/revision.cmake` runs on every build and
  writes `build/generated/revision.h` with the short git commit. It adds
  `-modified` when tracked files have uncommitted changes, so a build made
  from a clean commit shows just the hash.

## Decision: Radio Browser as a desktop snapshot (after 00.11)

- **Decision by the tester:** one directory is allowed, Radio Browser
  (radio-browser.info), used only as a snapshot. Specifically:
  - A desktop script, `tools/rb_to_stations.py`, writes a normal
    `stations.txt`.
  - The Vita app never contacts Radio Browser.
  - Nothing from it ships in the VPK.
  - Radio Garden's API and data stay off-limits.
  - Any other directory, or any live lookup from the Vita, needs asking
    first.
  - CLAUDE.md's "Station data" and "Helper tools" sections now say this.
- **Radio Browser's data licence (checked 2026-10-18):** no official
  source names a licence for the data.
  - The API documentation served by the servers (e.g.
    de1.api.radio-browser.info) says the service "can be used freely but
    without guarantee to work".
  - api.radio-browser.info calls the API "completely free and open
    source" and says you may "install it on your own server and mirror
    all its data".
  - The radiobrowser-api-rust README says "Open source" and "Freely
    licensed" for the code, without naming a data licence.
  - The website (a JavaScript app) contains no licence text.
  - "Public domain" appears only in secondary sources, such as the DOKK
    wiki entry, with no citation.
  - Conclusion: free to use and mirror per the project's own words. Public
    domain is likely but unconfirmed. Low risk here, because the snapshot
    stays on the user's PC and Vita. If it ever matters, ask the
    maintainers (GitLab: radiobrowser).
- **GeoNames licence:** CC BY 4.0, per the official
  download.geonames.org/export/dump/readme.txt ("This work is licensed
  under a Creative Commons Attribution 4.0 License"). Attribution is
  required. It is credited in the generated file header and the README.
  The cities file is downloaded by the user and never shipped.
- **How the script works:**
  - **Server discovery:** DNS lookup of all.api.radio-browser.info, a
    reverse lookup per address, a random order, and the next server on
    failure, as the API docs describe.
  - **User-Agent:** `ensoradio-tools/<VERSION>`.
  - **Search:** `/json/stations/search` with has_geo_info=true,
    hidebroken=true, ordered by click count, in pages of 500 with a 1 s
    pause.
  - **Skipped:** HLS, lastcheckok false, missing or (0,0) coordinates,
    unselected codecs, bitrate under the minimum (unknown bitrate counts
    as under it), unusable or duplicate URLs, and URLs that mention Radio
    Garden (5 of about 9,000 in a test run carried a
    `listening-from-radio-garden` parameter).
  - **Stream URL:** `url_resolved`.
  - **Cities:** from GeoNames cities15000.
    - District entries (PPLX) and historical or abandoned places are
      ignored.
    - Within 20 km the most populous city wins, so suburbs map to their
      city. Beyond that, the nearest city within `--city-km` (default
      30) wins. Otherwise the city is left blank.
    - The station's own country is preferred.
  - **Fields:**
    - Genre is the first one or two tags.
    - Notes are `CODEC BITRATEk rb:<uuid>`, with `?k` when the bitrate
      is unknown.
    - Every field is stripped of `|`, line breaks and control
      characters.
    - Names are cut to 100 characters at a word boundary.
    - A leading `#` is dropped, because the line would otherwise read as
      a comment.
    - Long official country names are shortened ("The United States Of
      America" becomes "United States").
  - `--check N` probes N random URLs (8 at a time, 10 s timeout) and
    lists the dead ones.
- **Tests:**
  - `tools/test_rb_to_stations.py`: offline unit tests.
  - `testdata/rb-sample-stations.txt`: 36 real MP3 stations, parsed and
    grouped in `ensoradio_test` with zero malformed lines.
  - `ensoradio_test FILE...` checks any generated file and prints
    timings.
- **Codec labels seen in a run of about 9,000:** MP3 5,689, AAC+ 1,182,
  AAC 1,032, OGG 97, no OPUS. Radio Browser seems to list Ogg Opus
  streams under OGG, so M4 should handle both inside Ogg.
- **No click reporting.** Radio Browser asks apps to call `/json/url/`
  for each play, to rank stations. The Vita doesn't contact Radio Browser,
  so this isn't done. It is a possible later addition only if live
  lookups are ever allowed.

## How many stations the Vita can handle (estimate, untested)

- **Measured on this PC** (optimised build, real Radio Browser data; the
  globe column is one frame of place maths, pick plus project):

  | Stations | Places | File size | Parse | Group | Globe maths |
  |---|---|---|---|---|---|
  | 500 | 270 | 95 KB | 1 ms | 2 ms | 0.03 ms |
  | 2,000 | 867 | 373 KB | 3 ms | 16 ms | 0.11 ms |
  | 8,000 | 2,829 | 1.5 MB | 14 ms | 146 ms | 0.33 ms |

- **Measured on the Vita:** only up to 17 stations and 14 places, so
  everything below about larger files is a guess.
- **Guessed Vita speed:** 20-40 times slower than this PC for this kind of
  code (333 MHz Cortex-A9).
  - At 2,000 stations: loading in well under a second, and 2-4 ms per
    frame of place maths on the globe. Probably comfortable.
  - At 8,000 stations: grouping 3-6 s at start-up and on Reload, and
    7-13 ms per frame of place maths. On top of drawing about 1,400
    visible dots (two discs each, through the CPU batch), that probably
    drops the globe below 60 fps.
- **The script's default `--max` is 2,000** until a big file has been
  tried on hardware.
- **Grouping grows faster than linearly.** Stations without a city are
  each compared with every place, and Radio Browser data leaves about 5%
  of stations without a city.
- **The 8 MB file limit** allows roughly 40,000 stations.
- **If big files are too slow,** fixes include:
  - Precomputed unit vectors and float dot products for places on the
    globe.
  - Cheaper dots.
  - A grid index for grouping.

## 00.11 on hardware with 2,000 Radio Browser stations

- 2,000 stations and 990 places loaded in 0.6 s (estimated: under 1 s).
- The globe held 60 fps zoomed out with every dot, at about 10 ms draw CPU
  (4.5 ms with 14 places).
- Quiet frames had a worst of 17.7 ms, so the core pinning in 00.10 worked.
  Frames around station changes still reach 78-104 ms.
- 40 stations played. One answered HTTP 401.
- The tester: "incredible". Cyrillic names showed correctly. Arabic, Chinese
  and Japanese were missing from the font.

## Build 00.12: text in more scripts

- **Fonts** (all SIL OFL 1.1, from the Noto project):
  - Noto Sans stays first, in regular and bold.
  - Fallbacks, regular weight only: Noto Sans Arabic, Hebrew, Thai,
    Georgian and Ethiopic, plus a subset of Noto Sans CJK SC.
  - Where bold is wanted in a fallback script, the glyph is thickened in
    software (`FT_GlyphSlot_Embolden`).
- **The CJK subset** (`tools/make_fonts.py`), 6.2 MB:
  - GB 2312 and Big5 level 1 Chinese, JIS X 0208 kanji, all kana, KS X
    1001 Hangul syllables, CJK punctuation and full-width forms. That is
    13,302 characters.
  - Shared characters use the Simplified Chinese style, so a few Japanese
    kanji look Chinese-style.
  - The VPK is now 9.9 MB, up from 3.7 MB.
- **Coverage, checked offline with fontTools:**
  - All 375 characters of the script test file are covered.
  - In 8,000 Radio Browser stations, 10 characters are missing, all
    decorative mathematical Fraktur letters in one name.
- **Shaping:** HarfBuzz 14.5 (MIT) and FriBidi 1.0.17 (LGPL 2.1), from
  vdpm.
  - Text with no right-to-left or shaped characters keeps the old
    per-character path, with a cache from character to font and glyph.
  - Text containing Arabic, Hebrew or Thai (or bidi control characters)
    goes through FriBidi for levels and HarfBuzz for shaping. It is split
    into runs by level and font, and the runs are put in screen order by
    `core/bidi_order.c` (rule L2, unit-tested). The result is cached, 128
    strings.
- **Emoji and invisible format characters** are skipped (no emoji font).
  Characters missing from every font show the regular font's box.
- **Glyph texture** doubled to 2048x1024 (8 MB of video memory), with
  8,192 cache entries.
- **Ellipsis cut points** are cached per string, size and width, so long
  shaped names don't get re-measured every frame.
- **Frame log** now shows shaping counts and cache hits.
- **Testing:**
  - `testdata/stations-scripts-test.txt` has 14 stations named in every
    new script, including right-to-left text mixed with digits and Latin.
    `ensoradio_test` checks it parses.
  - The shaping itself can only be checked on hardware: this PC has no
    HarfBuzz or FriBidi.
- **Big-list test file:** `build/stations-00.12-test.txt` has 7,488 MP3
  stations from Radio Browser (apparently every MP3 station with
  coordinates) plus the 14 script tests. That is 7,502 stations in 2,781
  places, 1.4 MB, 0 malformed. Expected on the Vita, a guess: 3-6 s to
  load, and the globe may drop below 60 fps zoomed out.

## Place names for Radio Browser stations (after 00.12, script only)

- **Tester on the big list:** "a lot of stations that are just coordinates
  for location". These were stations with no city within 30 km in
  cities15000, so the app named their places by coordinates. 437 of 7,488
  stations were affected, mostly in the USA (114) and Canada (63).
- **Fixes in `tools/rb_to_stations.py`:**
  - Use GeoNames cities1000 (161,752 towns over 1,000 people). Blanks
    fall to 102. The "biggest city within 20 km" rule still stops small
    towns taking over from cities.
  - If there's still no town, fall back to Radio Browser's `state`
    (region or province). It is skipped when it just repeats the country
    or contains digits. That fixes 65 of the 102.
  - The summary now gives the count for each source.
- **Result:** 37 of 7,488 stations are still named by coordinates on the
  Vita, and some of those join a named place within 25 km.
- No app change: 00.12 stays as it is.

## 00.12 on hardware with 7,488 stations, and build 00.13

- **Tester:** stutters over dense areas (western Europe, North America).
- **Log** (the tester loaded the 7,488-station MP3 file without the script
  tests, so shaping wasn't exercised):
  - **Fonts:** 4.0 s on the main thread for 8 files (8 MB).
  - **Library:** 7,488 stations and 2,769 places in 4.4 s, within the
    3-6 s estimate.
  - **Globe:** 23-32 ms of draw CPU per frame over dense areas, about
    25 fps.
  - About 12.6 s from launch to the globe.
- **Causes:**
  - Every frame, every place was projected with double-precision
    trigonometry three times: dots, the crosshair pick and auto-select.
  - Each visible dot was two 16-segment discs: about 96 vertices, or
    about 140,000 per frame over ~1,500 dots.
  - `group_for` found genres and countries by linear search, about 28
    million string comparisons for 2,147 genres.
  - `read_file` grew its buffer by doubling, and all fonts were read
    before vitaGL started.
- **00.13:**
  - **Globe:**
    - Place unit vectors are computed once per library. Each frame
      projects every place once with float dot products, and the picks
      reuse that.
    - Dots are one textured quad each (a 64x64 smooth disc with
      mipmaps): 12 vertices for dot and rim.
    - A dot landing in a 3 px cell already used is skipped. The playing
      and crosshair dots are always drawn last, on top.
  - **Library:** genre and country groups are found through a hash map.
    On this PC, grouping 7,488 stations went from 62 ms to 23 ms.
  - **Files:** `read_file` sizes the buffer from the file and reads it
    in one go.
  - **Fonts:** only Noto Sans regular and bold load at start-up. The six
    other fonts are read on a background thread and switched on by the
    frame loop when ready, after which the character and shaping caches
    are cleared.
- **Expected, unconfirmed:** the globe back near 60 fps over dense areas,
  library loading around 1.5-2 s, and fonts no longer delaying start-up.

## Build 00.14: calmer auto-select in crowded areas

- **Tester:** the stutter looks like the crosshair trying to lock onto
  stations in crowded areas.
- **Likely causes:**
  - Auto-select started 0.05 s after input stopped, so the stick briefly
    passing through its dead zone mid-movement could trigger a pull.
  - It re-chose the nearest dot every frame, so with several dots close
    together the target could change during the pull.
  - The pull was fast (rate 12).
- **00.14:**
  - Auto-select waits 0.2 s of no input.
  - It chooses its target once per pause and keeps it until it arrives.
  - Any input cancels it.
  - It pulls more gently (rate 8, about 0.4 s).
  - Focusing a place from elsewhere (list, station step) doesn't also
    trigger auto-select.
  - Includes everything in 00.13.

## M4 (trimmed): titles, playlists, errors, reconnects (build 00.15)

- **Decision by the tester:** no other audio formats. Radio Browser's MP3
  stations (about 71% of them, 7,488 with coordinates) are plenty.
  - AAC, Ogg/Vorbis and Opus decoding are dropped from M4. They are a
    possible later addition (faad2 or the hardware decoder for AAC).
  - Streams in those formats now get a clear message instead of a decoder
    error.
- **Titles (ICY metadata):**
  - Requests send `Icy-MetaData: 1`. When the server replies with
    `icy-metaint`, `core/icy.c` strips the metadata blocks out of the
    audio and reports StreamTitle changes. Titles can contain
    apostrophes, and Latin-1 is converted to UTF-8.
  - The title shows in the top bar's second line and in Player details,
    and is logged as `title:`.
  - Tested on Linux with every chunk split from 1 to 17 bytes.
- **What a response is** (`core/stream_info.c`), judged from the
  Content-Type, the URL and the first bytes:
  - MP3, or unclear: played.
  - A playlist (M3U, PLS or ASX, including plain URL lists served as
    octet-stream): read, and its first http(s) URL fetched, up to 3
    playlists deep.
  - HLS, other audio (AAC/Ogg/Opus/FLAC by type or by sync bytes), or a
    web page: stopped with a message, no retries.
- **Errors:**
  - HTTP codes get plain messages with the code, such as "Not found:
    the stream may have moved (HTTP 404)" or "Refused, possibly blocked
    in your country (HTTP 403)".
  - curl failures get messages too: DNS, couldn't connect, timeouts,
    dropped connections, invalid certificate, missing CA bundle, too many
    redirects, invalid address.
- **Reconnect:**
  - Retried: dropped connections, the server ending the stream,
    timeouts, DNS and connect failures, and HTTP 408, 429 and 5xx.
  - Not retried: other HTTP 4xx, invalid certificates, unsupported
    formats.
  - Back-off of 1, 2, 4 and 8 s, then 15 s, for up to 10 tries (about 2
    minutes), then an error saying why.
  - A connection that delivered 256 KB or more resets the count.
  - The buffer is not ended while reconnecting, so buffered audio plays
    on and the decoder waits for the new connection. The state shows
    "Reconnecting in N s (k of 10)" with the reason.
  - Each attempt goes back to the station's own address, so a playlist
    gets a fresh target.
- **Build fix:**
  - vita-elf-create failed with "segment 1 overlaps", because the code
    had grown to end 1,416 bytes before the 64 KB boundary where the data
    segment starts, and the tool needs about 4.3 KB there.
  - `cmake/vita-gap.ld` (an INSERT linker script) always leaves 8 KB.
- **Test file:** `testdata/stations-m4-test.txt` has seven "Test" stations
  along the equator in the Atlantic: titles, a playlist link, AAC, 404,
  a web page, HLS (France Inter) and a non-existent server.
  `build/stations-00.15-test.txt` is the big list plus the script and M4
  test files.
- **Uncertain on hardware:**
  - Whether mpg123 resyncs cleanly when a reconnect resumes mid-frame.
  - How titles from Shoutcast v1 ("ICY 200") servers come through.

## Build 00.16: fixes from the 00.15 test

The 00.15 log showed the test stations working: titles, the playlist link,
the AAC message, 404, HLS, and DNS retries with back-off. Fixes:

- **Web page at a .pls address:** this was reported as "The playlist has no
  stream address in it", because the `.pls` in the URL was trusted over
  `text/html`. Now an HTML reply (by type, or starting with `<!doctype
  html`/`<html`) is a web page unless its body really is a playlist.
- **Titles:**
  - HTML character references are decoded (`&#1040;` → А, `&#x..;`,
    `&amp;`, `&quot;`, `&apos;`, `&lt;`, `&gt;`, `&nbsp;`). Beu FM sent
    its Kazakh titles this way.
  - A UTF-8 byte order mark in a title is dropped (KGRR sent one).
  - Titles with no letters or digits ("-") are treated as no title.
- **Frame stats:** the first "worst" frame time (3.2 s) was the startup
  load counted as one frame. Timing now starts when the main loop does.
- **Seen, not changed:**
  - "Cahier de Vacance  la communication…" has two spaces where a
    character is missing. The server sent either two spaces or a control
    character; the log can't tell which.
  - TLS error -0x7200 ("invalid SSL record") on aircast.breaking-bass.ru:8443
    is most likely a server that doesn't speak TLS on that port. It is
    retried; the message is mbedTLS's own wording.
  - Some Radio Browser entries have wrong coordinates or countries (a
    Chinese station in the Atlantic, a Turkish one in Burkina Faso). That
    is the source data, not the app.
- **Still untested:** reconnecting after a real drop mid-stream (no stream
  dropped during the test), and mpg123's resync when that happens.

## M5 part 1: search, random place, sleep timer (build 00.17)

- **Plan for M5:** 00.17 is search, random place and the sleep timer;
  00.18 is screen off and standby/resume. HLS stays out unless asked for.
- **Search** (`core/search.c`, START → Search stations and places):
  - The query is folded like sort keys (case and common Latin accents
    ignored), split into words, and a name matches if it contains every
    word. Places match on "name country" ("portland united" narrows it),
    stations on their name only.
  - Ranked: name starts with the query, then a word in it starts with the
    first query word, then anywhere; alphabetical within each. At most 300
    places and 300 stations.
  - Results are one list below the current tab's root: places first, then
    stations (`ROW_MIXED`; places stored as -1 - index). Cross on a place
    turns the globe to it and plays it; Cross on a station plays it.
    Circle goes back to the tab. The last query is offered again.
  - Each search folds every place name again (about 2,900 small
    allocations). The log line `search:` gives the time; if it's slow on
    the Vita, the folded place text can be kept in the library instead.
  - Non-Latin scripts match exactly (no case folding beyond ASCII and
    Latin accents).
- **Random place:** START → Jump to a random place, or the new remappable
  "Random place" action on the globe (no button by default, because every
  remappable button already has a globe action). Never picks the place
  already playing. The globe turns there and it plays straight away.
- **Sleep timer:** START → Sleep timer. Cross steps Off → 15 → 30 → 60 →
  90 min → Off, with the menu kept open. The top bar shows "Sleep in N
  min" under the Wi-Fi state. The last 10 s fade out (volume squared), then
  playback stops. Once the player has stopped, the volume goes back to
  full, and starting a station also restores it. After the stop, the Vita's
  normal auto-standby applies again.
  - Volume is set per audio port with `sceAudioOutSetVolume`, applied by
    the decode thread before each 1024-sample grain (about 23 ms).
- **Layout:** the menu rows are 42 px (was 48) to fit up to 10 entries;
  Settings rows are 29 px (was 30) for the extra button row.

## M5 part 2: screen off, standby and resume (build 00.18)

- **What's possible on the Vita (investigated):**
  - `scePowerRequestDisplayOff()` turns the display off while the app keeps
    running, so audio continues. That is "Turn the screen off" in the
    START menu. Drawing stops while it's off; the loop polls buttons every
    30 ms instead. Any button or front-touch wakes it, and the waking press
    is swallowed.
  - Real standby (power button) and the PS button both suspend the app, so
    audio stops. Playing in the background like the Music app would need
    system privileges that ordinary homebrew doesn't have. Not attempted.
  - The Vita's own idle screen-off still happens while playing (we only
    block auto-standby with `SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND`).
- **Resume:** found two ways, whichever comes first, at most once per 5 s:
  - a power callback (`SCE_POWER_CB_SYSTEM_RESUME` or `APP_RESUME`; both
    flags are marked "to confirm" in the SDK headers), and
  - the wall clock (RTC) running more than 3 s ahead of process time, which
    stops during standby.
  - Then, if a station was on (not stopped, not in error), it is started
    again from its address, because its connection is dead. Wi-Fi may take
    a few seconds to come back; the reconnect back-off covers that.
  - The sleep timer runs on process time, so it pauses during standby.
- **Logging:**
  - `power: event 0x…` for every callback, `power: resumed (found by …,
    clock gap N s)`, `screen: off/on` with the battery level, and the
    battery level and screen state on each 10 s `stats:` line, so battery
    use with the screen off can be compared.
  - `slow frame: N ms (input M ms) in <screen>` for any frame over 250 ms.
  - `ime: open` and `ime: confirmed`.
  - The previous run's log is kept as `log-<build>-previous.txt` (00.17's
    search was tested in an earlier run, and its log line was overwritten).
- **Uncertain on hardware:**
  - Whether buttons are read with the display off (if not, only the power
    button or PS button would bring it back).
  - Whether the system turns the display back on by itself (we'd then
    draw nothing until a button is pressed).
  - Whether Wi-Fi stays connected with the display off.
  - Which power callback flags actually arrive on resume.

## Build 00.19: screen-off fix

- **00.18 bug:** "Turn the screen off" turned straight back on, 30 ms
  later. With the display off the system takes the controls and sets
  `SCE_CTRL_INTERCEPTED` (0x10000) in the button word; the app counted that
  bit as a button press. Input now only looks at the real buttons, so
  status bits (intercepted, headphones, volume, power) can't act as
  presses anywhere.
- Since the system may hold the controls while the display is off, the app
  also wakes when the controls come back (intercepted bit clears), not
  only on a press it sees itself.
- **Seen in the 00.18 log:**
  - Display off sends power event 0x00400080 (APP_SUSPEND plus 0x80);
    display on sends 0x00800080 (APP_RESUMING plus 0x80). 0x80 is set in
    every event, including one at start-up. Neither is treated as a
    resume, which is right: the stream was fine.
  - Open question: does APP_SUSPEND on display off mean the system will
    actually suspend the app after a while? The 10 s `stats:` lines with
    "screen off" will show whether audio data keeps arriving.
  - The first drawn frame takes about 1.2 s (`slow frame: 1228 ms (input
    6 ms) in globe`), in drawing, not input. It is start-up only; most
    likely vitaGL setting up shaders or textures on first use.

## Build 00.20: dark screen instead of display off

- **00.19 on hardware:** with the display off (`scePowerRequestDisplayOff`)
  the audio faded to silence within moments, ordinary buttons did nothing,
  and only PS or power brought it back (with the audio). The system treats
  display-off as suspending the app (power event APP_SUSPEND), fades its
  audio and keeps the controls. Ordinary homebrew can't opt out. The 00.19
  logs didn't reach the PC.
- **So "Dark screen" replaces "Turn the screen off":**
  - Three black frames (one per buffer in the swap chain), then no more
    drawing; the display keeps showing black. The loop polls input every
    30 ms. Any real button or a front touch brings the screen back, and
    that press is swallowed.
  - On the PCH-1000's OLED, black pixels are unlit, so most of the
    display's power is saved. Lowering brightness as well was considered
    and dropped: `sceAVConfigSetDisplayBrightness` exists, but the current
    level can't be read back (the registry API is kernel-only), so it
    couldn't be restored; on an all-black OLED screen it would make
    little difference anyway.
  - Unsure: the battery saved compared with drawing the globe. Compare the
    battery % on the `stats:` lines.
- **System screen-off blocked while playing:** the Vita's own idle
  display-off would silence the app the same way, so while a stream is open
  the loop also ticks `SCE_KERNEL_POWER_TICK_DISABLE_OLED_OFF`. Dimming is
  still allowed. When playback stops (including by the sleep timer), the
  usual screen-off and standby come back.
- **Standby and PS-button resume:** still untested (no 00.19 log).

## Build 00.21: bundled station list, with positions checked

- **Decision by the tester (2026-10-21):** ship a Radio Browser snapshot
  in the VPK as the default list. This changes the earlier rule (no list
  in the VPK); CLAUDE.md, the README and the About screen now say so.
  - Licences: Radio Browser's API docs say it "is completely free and open
    source" and that "You may use it in free and non free software" and
    "mirror all its data"; no formal data licence is named. GeoNames town
    names are CC BY 4.0 (credited in the file header, README and About).
    Natural Earth is public domain.
  - `assets/stations/stations.txt` goes into the VPK as `app0:stations.txt`.
    On first run, if `ux0:data/ensoradio/stations.txt` doesn't exist, it is
    written as the format notes and examples followed by the bundled list.
    An existing file is never touched, so testers keep theirs; delete it to
    get the bundled one.
  - The header says which release it shipped with, the date, and that
    changes are the user's to make.
- **The list:** a fresh snapshot (2026-10-21), MP3 only, 7,538 stations in
  2,806 places, 162 countries. The test stations from the M4/fonts test
  files aren't in it (they were only ever in my combined test file), and
  test broadcasts (the word "test" in the name) are now skipped.
- **Positions** (`rb_to_stations.py --borders`): a station is fine if it is
  inside its country's Natural Earth shape (or a dependency of the same
  state, like the Isle of Man for GB), or within 30 km of one of its towns.
  Otherwise, in order:
  1. swapped or sign-flipped coordinates that land near one of its towns
     (8 stations);
  2. out at sea within 200 km of its coast: the nearest town ashore (18);
  3. within 300 km of its own country: left exactly as given (border
     towns, and disputed areas, where relabelling would take a side);
  4. a town named in the station's name: 50,000+ people in its country,
     200,000+ abroad, so "Forest" and "Roman" aren't read as towns (7);
  5. the pin on a 40,000+ city in another country: kept, and the country
     label corrected to that country, unless the name mentions the stated
     country (14; e.g. DK/DZ/NE for Germany, BQ for the Netherlands);
  6. Radio Browser's region as a town name (8); 7. the capital (33).
  Each change is explained in the station's Notes.
- **Known misses:** "Radio Caprice - Chicago Blues" (a Russian genre
  channel) is placed in Chicago; "057 radio" (Zadar) is labelled Gabon,
  where its pin is; a few Berlin-pinned stations keep Radio Browser's
  "Denmark" label (step 3). Stations pinned at the middle of their country
  (central Australia, Kazakhstan) stay there.
- **Script changes:** retries each server (2, 4, 8 s) before moving on,
  since one dropped connection ended a run; `--save-raw` / `--from-raw`
  rebuild offline from a saved download.
- **Country labels by territory (tester's decision, 2026-10-21):** "I am
  taking a political side." Stations whose position is in Ukraine,
  including Crimea and the occupied east and south, are labelled Ukraine;
  stations in Palestinian territory are labelled Gaza or Occupied West
  Bank. This overrides Radio Browser and the earlier border-area rule.
  - Decided by the nearest GeoNames town within 15 km (GeoNames has
    Crimean towns as UA and East Jerusalem neighbourhoods as PS), else by
    the Natural Earth shape, which puts Crimea in Russia, so there is an
    explicit Crimea box. Gaza and the West Bank are told apart by longitude
    (34.6° E).
  - In this snapshot: 4 relabelled to Ukraine (Simferopol, Melitopol,
    Mariupol, Henichesk) and 2 to Occupied West Bank (Battir, and KAN
    Gimel, an Israeli public station whose pin is at Tulkarm). No stations
    are pinned in Gaza.
  - Left as Israel: Radios 100FM (pinned near Kfar Saba; the coarse 1:50m
    shape puts it just inside the West Bank, GeoNames doesn't) and
    Mizrahit FM (no real position: placed at GeoNames' Jerusalem point
    from Radio Browser's region).
- **UK nations (tester's decision, 2026-10-21):** UK stations are labelled
  England, Scotland, Wales or Northern Ireland, from the nearest GeoNames
  town's admin1 code (ENG/SCT/WLS/NIR) within 15 km, or the nearest UK town
  within 60 km for remote pins. The Crown Dependencies aren't in the UK
  and get their own names: Isle of Man, Jersey, Guernsey. In this
  snapshot: England 277, Scotland 17, Wales 13, Northern Ireland 1, Isle of
  Man 3, Jersey 2, Guernsey 1.
  - Still "United Kingdom": UK Pressure Radio, whose Radio Browser pin is
    in Cherbourg, France (kept as given by the border-area rule).
  - Positions come from Radio Browser, so a wrong pin gives a wrong nation:
    "Hits Hull & East York" is pinned in Bethesda (Wales), "Radio X" in
    Pwllheli (Wales).

## Build 00.22: from the 00.21 test

- **00.21 on hardware:** the bundled list was copied on first run (1,419
  KB), loaded in 1.5 s (7,538 stations, 2,805 places, no errors), and the
  relabelled places played as expected.
- **First real mid-stream drop:** KAN Gimel trickled, then stopped. The
  buffer ran dry at 320 s, the 20 s no-data timeout fired at 342 s, and
  the second attempt was playing at 365 s, with no decoder errors (so
  mpg123 resyncs fine). About 45 s of silence in all, since a trickle
  doesn't trip the timeout; a low-speed limit would cut that (not done,
  proposed).
- **Wrapped URLs:** two stations' addresses were email link-scanner
  wrappers (Proofpoint urldefense, Outlook safelinks), which send every
  connection through the scanner first. `rb_to_stations.py` now unwraps
  them; the 00.22 list is rebuilt from the same 2026-10-21 snapshot.

## Build 00.23: faster reconnect on a stalled stream

- The network thread now treats a stream as dropped when under 1 KB/s
  arrives for 10 s (curl low-speed limit), instead of after 20 s of no
  data at all. A full buffer still reads at the stream's bitrate (16 kbps
  at the slowest in the list, 2 KB/s), so healthy streams don't trip it.
  The 00.21 stall would have reconnected roughly 25 s sooner.
- Uncertain on hardware: a station sending under 8 kbps would now
  reconnect every 10 s. None in the list does, but the Notes bitrate is
  unknown ("?k") for 809 stations.
- The bundled list's header now says 00.23 (same snapshot as 00.22).

## Build 00.24: placeholder LiveArea art

- The old LiveArea art is replaced by labelled placeholders for the tester
  to draw over (`art/livearea/`, made by `tools/make_livearea.py
  placeholders`): icon0 128x128, bg 840x500, startup 280x158, each with its
  size, purpose, a coordinate grid, a 5% margin guide and, for the icon,
  the circle the bubble crops to. They are installed too, so the build
  shows where each image lands.
- `make_livearea.py install [DIR]` checks sizes, flattens transparency onto
  black, reduces to 256 colours (dithered) and writes 8-bit palette PNGs
  into `sce_sys/` (the Vita refuses smaller bit depths: VitaShell error
  0x8010113D).
- Left out: the optional `sce_sys/pic0.png`, since where the system shows
  it isn't confirmed.
- Unsure on hardware: the Vita may keep showing the old bubble and LiveArea
  after an update install (cached); deleting the app first, or VitaShell's
  "Refresh LiveArea", should show the new ones.
- The helper tool for your own lists is planned in
  `docs/station-helper-plan.md` (recommended: a standard-library Python
  desktop app with tkinter).

## Build 00.25: globe LiveArea art

- The placeholders are replaced by the globe art from the cloud session's
  commit b2bc9e7 (kept on the `claude/tender-ramanujan-bfnswa` branch):
  an orthographic globe drawn from the app's own Natural Earth map
  (`assets/map/`, public domain), amber place dots, the crosshair and
  Noto Sans titles (OFL). No outside artwork.
- Only the three finished images were taken, copied into `art/livearea/`
  and installed with `make_livearea.py install`; they were already 8-bit
  palette PNGs, so the conversion doesn't change them. The cloud version of
  the script that drew them (needs numpy) is not merged; ours keeps the
  `placeholders` and `install` commands.
- The placeholders can be made again with `make_livearea.py placeholders`.
- Unsure on hardware: the gate's position over `bg.png` was assumed
  (centred), so the focused place (Istanbul) may sit under the gate; check
  on the Vita. The old bubble may stay cached after an update install
  (delete the app first, or VitaShell's "Refresh LiveArea").

## Build 00.26: no text on the LiveArea background

- **00.25 on hardware:** the bubble is fine, but on the LiveArea the gate
  (`startup.png`) sat over the background's title and tagline. The tagline
  ("Radio from your own station list") was out of date anyway now that a
  list ships with the app.
- The background is now just the globe, stars and the Istanbul ring; the
  gate carries the name.
- The cloud session's renderer is now in the repo as
  `tools/livearea_globe.py` (needs numpy), used by `make_livearea.py
  render`, which writes `art/livearea/` and installs. Its palette
  handling (reserved entries for amber and text) is now in `install` too.
- The gate's exact position is still not measured. If more needs to move,
  a photo of the LiveArea against the placeholder grid
  (`make_livearea.py placeholders`) would pin it down.

## Build 00.27: Swansea, and the gate's name moved up

- **00.26 on hardware:** much better, but the "Ensō Radio" name on the gate
  sat close to the Start button the Vita draws over the bottom of it. The
  name and its underline are now 28 px higher (underline at y 94-96 of
  158).
- **Focus moved to Swansea** (51.62 N, 3.94 W), where the tester lives, in
  all three images: under the crosshair on the bubble and gate, and under
  the rings on the background. The background globe is turned (view
  centre 26.5 S, 27.25 W, solved numerically) so Swansea lands where
  Istanbul was, right of the gate on the horizon; the North Atlantic now
  fills the horizon.

## Build 00.28: Swansea on the left of the gate

- **00.27 on hardware:** it worked, but with Swansea right of the gate,
  everything left of it on the horizon was Atlantic.
- The background is mirrored in layout: the globe's centre is at x 370
  (was 470) and the view (26.5 S, 19.25 E, solved numerically) puts
  Swansea at about (176, 364), left of the gate. The horizon to its right
  is now Europe, the Mediterranean, the Black Sea and the Middle East. The
  rings span about x 85-265, clear of a centred 280 px gate.

## Versions: 0.9.0 (build 29) onwards

- **Decision by the tester (2026-10-22):** a release version plus a build
  number, replacing the single 00.NN that went up every build. The first
  release is **0.9.0, a public beta**.
  - `VERSION` holds MAJOR.MINOR.PATCH and changes only for a new release.
    `BUILD` goes up by one for every build handed over (29 follows 00.28).
  - CMake checks both, derives the Vita's XX.YY (`param.sfo` APP_VER only
    takes that form: 0.9.0 -> 00.90, 1.0.1 -> 01.01, 1.2.3 -> 01.23, so
    minor and patch stay 0-9), and names the VPK
    `ensoradio-<version>-b<build>.vpk`, or `ensoradio-<version>.vpk` with
    `-DENSO_RELEASE=ON`.
  - The app shows "0.9.0 (build 29)" in Player details and About (with the
    git commit), logs it at start, and names the log
    `log-0.9.0-b29.txt`. The network user agent says `EnsoRadio/0.9.0`.
  - Catch: test builds of one version share the Vita's XX.YY, so the
    system's app information can't tell them apart; About can.
  - Releases are tagged `v0.9.0` in git.
- The bundled list's header now says "Correct as of" the date the Radio
  Browser snapshot was taken (the saved file's time with `--from-raw`),
  not the day the file was rebuilt.

## Release 0.9.0 (beta), 2026-10-22

- Build 30 from commit 173fb6e (same code as tested build 29; README
  changes only), built with `-DENSO_RELEASE=ON` in `build-release/`.
  SHA-256 of `dxgarden-0.9.0.vpk`:
  1844dbe86c0b5d695b61cb8ee53799af4a7b7b2a0105131941f86d1c4a955c21.
- Merged to `main` through pull request #1 with a merge commit (so 173fb6e,
  shown in About, stays in history), tagged `v0.9.0`, and published as a
  regular GitHub release marked Latest (a pre-release doesn't show on the
  repository's main page), titled "(beta)", with the VPK attached:
  https://github.com/hiraethsystems/Enso-Radio-Vita/releases/tag/v0.9.0
- Next build numbers continue from 31. `VERSION` stays 0.9.0 until the next
  release is decided (0.9.1 for fixes, 1.0.0 when the beta is done).

## Windows port, W1: foundation and one stream (build 31, 2026-10-30)

Branch `windows-port`. The desktop app lives in `desktop/` beside `vita/`,
sharing `core/` unchanged. It is a Windows 11 app, but the same code builds
on Linux, which is the development build: it can be run and screenshotted
here before a Windows build goes out.

**Toolchain.** Windows builds are cross-compiled on Linux with MinGW-w64
(the `-posix` compilers), via `cmake/mingw-w64.cmake`. The MinGW runtime is
linked statically, so `ensoradio.exe` imports only DLLs that come with
Windows. Wine runs the Windows builds here for checks.

**Libraries** (`tools/build_win_deps.sh`, official source releases, SHA-256
pinned on first download, static, into `third_party/`, which git ignores):

| Library | Version | Notes |
|---|---|---|
| SDL3 | 3.4.18 | Window, input, threads, audio (WASAPI on Windows). Built for Linux too, so both builds use the same SDL. |
| libcurl | 8.23.0 | Schannel TLS: Windows' own certificate store, so no `cacert.pem` to ship or refresh. Revocation checks are off (`CURLSSLOPT_NO_REVOKE`), as they fail behind some proxies. |
| mpg123 | 1.33.7 | |
| FreeType, HarfBuzz, FriBidi | 2.15.0, 15.0.0, 1.0.18 | Built now, used from W2. |

On Linux the development build takes curl and mpg123 from the distribution.

**What changed from the Vita player** (`desktop/player.c`, a port of
`vita/player.c`): Sony threads, mutexes and condition variables became SDL
ones; the decode thread feeds an SDL audio stream on the default device
instead of a SceAudio BGM port. SDL resamples, so a stream changing rate
only changes the input format. The decoder keeps at most 250 ms queued at
the device, so the stream buffer (not the device queue) holds the slack, as
on the Vita. The network side, playlist following, ICY titles, error
messages and reconnects are unchanged.

**Data folder:** `%APPDATA%\` and (Linux) `~/.local/share/`, in a folder named after the display name.
W1 writes only the log there, `log-<version>-b<build>.txt` and
`...-previous.txt`, as on the Vita.

**Checked here** (Linux build, and the Windows build under Wine 10):

- `core/` tests: 4,538 checks, 0 failures, on both.
- MP3 over HTTPS (Radio Camarthenshire), a PLS playlist and plain HTTP
  (SomaFM Groove Salad): connect in 1-2 s, titles shown, decoding under 1%
  of real time.
- An AAC stream gets the Vita's message, "This station streams AAC; DX
  Garden only plays MP3" (AAC arrives in W5).

**Headless check:** `ensoradio --play URL --seconds N` plays without a
window, prints the status each second and exits 0 if it played.

**Known issues**

- `core/search.c:93` gives a `-Walloc-size-larger-than` warning with MinGW
  GCC 14 at -O2. It is a false positive (`n` can't be negative there), and
  `core/` is shared with the Vita, so it is left alone for now.
- The .exe isn't code-signed, so Windows SmartScreen warns the first time
  it is run ("More info", then "Run anyway"). Signing is for W8.

## Decisions for the Windows globe (2026-10-30, for W4 and W5)

Made by Aisling, before any of it is built:

- **Imagery:** NASA Blue Marble (day) and Black Marble (night lights), both
  public domain, ship with the app, so the globe works fully offline.
  Optional online layers, off by default and cached on disk: Sentinel-2
  cloudless (EOX, 10 m per pixel; licence terms to be checked before use)
  and NASA GIBS daily imagery (today's clouds). These are the only live
  lookups for imagery. Google, Bing and Esri imagery are ruled out by their
  terms.
- **Satellites:** orbit data (TLEs) for a short list (ISS, Tiangong,
  Hubble) is fetched from CelesTrak at most once a day and cached. Stale
  data is labelled with its age; with none, satellites are hidden.
- **Download size:** about 300 MB with the imagery at 1 km per pixel, plus
  an optional 500 m detail pack that unpacks into the data folder.
- Sun, Moon, planets, stars and the grey line are computed offline.

**Test builds:** each one goes to GitHub as a pre-release (tag
`win-b<build>`) with the zip attached, for testing on a Windows PC.

## Windows port, W2: the Windows 9x interface (build 32, 2026-10-30)

**How it is drawn.** OpenGL 3.3 (`desktop/gl.c` loads it through SDL).
The interface is drawn at "logical" pixel size into an offscreen buffer
and scaled up by a whole number with no smoothing, so 1-pixel bevels stay
exactly 1 pixel at 100%, 200% or 300% (View, Interface Size; Automatic
picks from Windows' display scale: 125% stays 1x, 175% and up is 2x).
Glyphs, icons and solid fills share one 2048x2048 atlas, so a frame is a
few draw calls. The globe (W4) will draw at full resolution underneath.

**Toolkit** (`desktop/ui.c`, `ui_widgets.c`): windows and menus are kept
between frames; controls are immediate-mode, called from each window's
draw function. It has: the main window's own 9x frame and title bar (no
system frame; hit testing tells Windows where to drag and resize, so snap
still works), a menu bar with access keys (Alt, F10, Alt+letter, arrows),
submenus, check and radio items, a toolbar, child windows inside a
workspace (move, resize, minimise, maximise, cascade, tile, z-order,
modal dialogs), buttons (default, focus, disabled), check boxes, radio
buttons, group boxes, edit boxes (caret, selection, clipboard, IME),
drop-down lists, progress bars, sliders, scroll bars with auto-repeat,
tabs, a status bar with size grip, tooltips, message boxes, a virtual
list view (sortable, resizable columns) and a tree view with dotted lines.
Tab moves the focus between controls.

**Look.** The standard 9x colour scheme (grey 3D faces, navy selection,
navy-to-blue title gradient, grey workspace). The art is our own: every
icon is pixel art made for Ensō Radio in `desktop/icons.c`, from character
grids or drawn in code. No Microsoft artwork, fonts or sounds.

**Font.** Liberation Sans 11 px (8 point at 96 dpi), drawn without
smoothing as 9x drew screen fonts; View, Smooth Screen Fonts turns
smoothing on. Liberation Sans 2.1.5 (OFL 1.1, Arial's metrics) was the
closest match among free fonts in a side-by-side test against Noto Sans;
Noto stays as the fallback for everything else (Greek, Cyrillic and the
other scripts the Vita app supports). Both ship in `fonts/` with their
licences.

**What W2 shows.** "Now Playing" (the W1 player: a test stream list, an
address box, Play, Stop, volume) and a "Control Gallery" with every
control, including a list and tree of the bundled 7,538 stations
(double-click a station to play it). Settings are saved in `config.ini` in
the data folder.

**Checked here** with a new `--script` option that feeds clicks and keys
and takes screenshots: menus, submenus, tabs, list and tree keyboard
navigation, message boxes, minimise and maximise, font smoothing, at 100%
and 200%, on the Linux build and the Windows build under Wine.

**Known issues**

- Dragging, snapping and resizing the main window couldn't be checked
  here (the test display has no window manager). Needs a check on Windows.
- No system menu yet (the title bar icon, Alt+Space).
- The interface redraws every frame at the display's refresh rate. Cheap
  on any GPU, but W7 should let it idle when nothing changes.
- The gallery's station list sorts names with leading punctuation first
  ("'tis Vloms", "(((EBM-Radio)))"); W3 will use core's folded sort keys.

## Build 33: in-between interface sizes (2026-10-30)

From the build 32 test: 100% was too small and 200% too big. View,
Interface Size now has 100, 125, 150, 175, 200, 250 and 300%, plus
Ctrl+Plus, Ctrl+Minus and Ctrl+0 (back to Automatic). Automatic now
follows Windows' display scale to the nearest step (build 32 rounded 150%
down to 100%). Whole-number sizes stay pixel-exact; the others use "sharp
bilinear" scaling (enlarge by the next whole number without filtering,
then shrink to size with filtering), so every line keeps the same width
and edges are only slightly soft. `config.ini` now stores the size in
percent; build 32's 1-3 values are read as 100-300.

## Windows port, W3: the station library (build 34, 2026-10-30)

Same data as the Vita app, in a folder under `%APPDATA%` named after the display name: `stations.txt`
(created from the bundled list on first run, never overwritten),
`import\` for M3U/PLS files, `favourites.txt`, `recent.txt`, `config.ini`.
Loading goes through core's `station_source` interface and
`library_build()`, unchanged; `desktop/data.c` and `desktop/fs.c` are ports
of the Vita ones with paths set at run time.

**Stations window** (Explorer style): a tree on the left (Favourites,
Recently Played, search results, Countries with their towns, Genres,
Unplaced) and a sortable list of stations on the right (Name, Town,
Country, Genre, Notes), with a draggable divider. Double-click or Enter
plays; right-click (or the Menu key) gives Play, Add to/Remove from
Favourites, Copy Stream Address, Place This Station and Properties. Find
(Ctrl+F) uses core's search over station, town and country names. Empty
lists say why they are empty.

**Commands** (menus Station and File, and shortcuts): Favourite (Ctrl+D),
Properties (Alt+Enter), Place This Station, Random Place (Ctrl+R, picks a
place, opens it in the tree and plays one of its stations), Add Station by
Address (writes `import\added-by-url.m3u`, as on the Vita), Reload Station
Files (F5), Open Data Folder, and View, Load Report. Placing an imported
station appends it to `stations.txt` and opens its town in the tree.
Recently played is saved 5 s after a change, as on the Vita.

**Now Playing** shows the station's town (click it to show the town in
Stations), a favourite star, the title, buffer, volume and an address box
for playing any stream.

**UTF-8 file names.** Core uses `fopen()`, which on Windows takes the
ANSI code page, so a data folder under a user name with an accent (Grás)
would fail to open. `desktop/ensoradio.manifest` sets the process code page
to UTF-8 (Windows 10 1903 and later), which fixes every file call at once;
checked under Wine with a folder named `Grás`. The manifest also declares
per-monitor DPI awareness.

**Country names in the bundled list** (also affects the Vita app's list):
Radio Browser strips punctuation from some official names, so
`tools/rb_to_stations.py`'s table missed them. Added: "Coted Ivoire" to
Côte d'Ivoire, "Democratic Peoples Republic Of Korea" to North Korea,
"Dutch Part Sint Maarten" to Sint Maarten, "Falkland Islands Malvinas" to
"Falkland Islands (Malvinas)" (the ISO form, restored), "Reunion" to
Réunion, and "and", "of", "the" in lower case inside names (Trinidad and
Tobago). The same mapping was applied to `assets/stations/stations.txt`
(54 lines; nothing else in the file changed). Existing `stations.txt`
files are the user's and aren't touched.

**Checked here** with scripted sessions on a fresh data folder (Linux, and
the Windows build under Wine): first run, search, favourites, the
right-click menu, Properties, the Load Report with a broken line, an M3U
import placed through Place Station (the line written to `stations.txt`
was checked), Random Place and Add Station.

**Known issues**

- The Control Gallery moved to Help, Control Gallery.
- Dialog labels have no access keys yet (Alt+letter to jump to a field).
- Favourites can't be reordered in the app yet (the file can be edited).
- Sleep timer and dark screen (Vita M5) are planned for W7.

## Windows port, W4: the globe (build 35, 2026-10-30)

**Imagery.** NASA Blue Marble: Next Generation, July 2004, with topography
and bathymetry (Reto Stöckli, NASA Earth Observatory; public domain).
`tools/make_earth.py` downloads the eight 500 m pieces (433 MB, SHA-256
pinned, cached in `third_party/earth/`) and cuts a pyramid of 512 px JPEG
tiles in plate carrée layout, levels 0-5: the whole Earth on two tiles up
to 32768 x 16384 px, about 1.2 km per pixel at the equator. The tiles go
in one file, `earth-day.pack` (2,730 tiles, 71 MB), with an index at the
end, so Windows doesn't have to unzip and scan thousands of small files.
The pack isn't in git; CMake copies it next to the program when it exists.
That's well under the 300 MB planned, so a 500 m "detail pack" (level 6)
can come later without making the download large.

**Renderer** (`desktop/earth.c`): a perspective camera straight above a
point, at an altitude from 8 km to 60,000 km. Each frame a quadtree picks
the tiles that are on screen (inside the horizon and the view's corners)
and whose texels would be at most ~1.2 px; each is drawn as a curved grid
(32 segments for big tiles, 16 for small) whose vertices are placed on the
sphere in the vertex shader, camera-relative so floats stay precise near
the ground. Two loader threads read and decode tiles (stb_image, public
domain, vendored as `desktop/stb_image.h` at nothings/stb 003501f) and up
to 8 are uploaded per frame, with mipmaps and anisotropic filtering; 384
are kept on the GPU, least recently drawn first out, level 0 always kept.
A tile still loading is drawn from its nearest loaded ancestor, so the
view sharpens rather than having holes. The atmosphere is a glow from each
pixel's closest approach to the Earth, plus haze towards the edge of the
disc. Place dots are smooth (drawn at full resolution with a distance
function), slightly bigger for busier places.

**How it fits the interface.** The globe draws at the window's full
resolution, not the interface's logical pixels, so it stays sharp at 150%
or 200%: the interface punches a transparent hole for it (`draw_underlay`)
and is composited over it with premultiplied alpha. Windows, menus, the
crosshair and the text over the globe sit on top as normal.

**Globe window** (`desktop/globe_view.c`): drag to turn (the point under
the mouse stays under it), with coasting; wheel or Page Up/Down to zoom;
double-click to fly to a point; arrow keys pan; Home shows the whole
Earth. The Vita's crosshair rule is kept, using core's dwell timer: a place
under the crosshair for 0.8 s starts playing (an amber ring shows the
wait), Enter plays it at once, and clicking a dot turns to it and plays
it. View, Play Place Under Crosshair turns the automatic part off. The
panel underneath shows the place and its country, "station n of N" with
arrows to step through them, and zoom buttons. Playing a station from the
Stations window or Random Place flies the globe there. The camera is saved
in `config.ini` ([globe]).

**Checked here** (Linux build, and the Windows build under Wine): zoomed
from the whole Earth (with the atmosphere) down to 750 km over Wales;
clicking Manchester's dot flew there and played Bolton FM; dragging and
coasting; Random Place flying to Chiang Mai.

**Known issues**

- No day/night, grey line, stars, Moon or satellites yet: that's W5.
- The 1.2 km imagery gets soft below about 100 km altitude; the 500 m
  detail pack and the optional online layers will help there.
- Software rendering here is slow, so real frame rates are unknown until
  tested on Windows with a real GPU.

## Build 36: flicker fix, globe fills the window (2026-10-30)

From the build 35 test.

**Flicker while moving the globe.** New imagery tiles were uploaded while
the interface was being drawn. Uploading binds the tile's texture, and
interface drawing still waiting in the batch then went to the GPU with the
tile bound instead of the interface's atlas, so whole windows came out
black or tile-coloured for a frame. It showed in any window drawn after
the globe (any window clicked since start). Reproduced here: with build 35
code and the Stations window raised, frames during a zoom showed the
window black and smeared; with the fix, the window's pixels are identical
across those frames. Two changes: uploads happen in the globe's own pass
(`earth_update()` in the underlay), and the interface binds its atlas on
every batch, so nothing else can disturb it. The OS window title is also
only set when it changes.

**Layout.** The globe now fills the workspace with no frame, like a desktop
background (a new `UIW_BACKGROUND` window kind: kept behind the others,
frameless when maximised), with Now Playing and Stations floating over its
right side. View, Globe Fills Window turns it back into an ordinary window
on the left; the choice is saved.

## Linux port, L1: a proper native Linux build (build 37, 2026-11-11)

The Linux port starts from the Windows port (`linux-port` branch, from
`windows-port`). The desktop app was already SDL3 code that built on Linux
as a development build; L1 makes that build a real Linux app. The plan is
for Linux to replace the Windows build eventually; until then both build
from the same code, and Windows behaves as before.

**Title bar.** On Linux the desktop draws the title bar and border
(`ENSO_NATIVE_FRAME` in `desktop/app.h`): the window isn't borderless, there
is no hit testing, and the menu bar starts at the top of the window. The
window title is still "Station - Ensō Radio". The 9x frame stays on Windows.
KDE Plasma draws the title bar itself (server-side decorations, checked in
a Wayland trace: KWin answers mode 2). GNOME on Wayland leaves title bars
to the app, so SDL3 is built with libdecor, which draws one there.

**KDE Plasma.** Checked on Plasma 6.3.6 (Wayland, screens at 160% and
100%, NVIDIA). SDL 3.4 runs the app through XWayland here by default
(SDL picks X11 on compositors without the newer frame-pacing protocols);
`SDL_VIDEO_DRIVER=wayland` runs it natively, and both work:
- The app ID / X11 window class is `systems.hiraeth.ensoradio`, the same as the
  menu entry's file name and `StartupWMClass`, so Plasma's task manager
  groups the window under the menu entry and its icon.
- Under X11 window sizes are in pixels, so on the 160% screen the window
  opened at 1024 x 720 pixels, under two thirds of the intended size, and
  the Stations window came out squashed. The starting size is now scaled
  by the screen's scale (within 90% of the usable area). The interface
  scale itself was already right in both (150%, the nearest step to 160%).
- X11 title bars and Alt+Tab want the icon on the window, so the app sets
  it (`share/systems.hiraeth.ensoradio/icon.png`, loaded with SDL 3.4's PNG loader).
- The first layout gives Stations at least its minimum height; in a short
  window Now Playing shrinks first.

**Folders.** Data moved from a folder named after the app's display name
to `$XDG_DATA_HOME/` under the internal name. On start, the older folder is
renamed to the new name if the new one doesn't exist yet, so settings, favourites and
station files carry over. The app's own files (fonts, bundled
`stations.txt`, `earth-day.pack`) are found next to the program when
`fonts/` is there (the build folder), otherwise in `../share/systems.hiraeth.ensoradio/`
from it: an installed copy, and later the AppImage. The first try used
`share/ensoradio/`, but with `--prefix ~/.local` that is the data folder
itself, so the install put the bundled list where the user's
`stations.txt` goes and a reinstall would have overwritten it. Found on
the first real install, before the app had run; the folder is now named
after the app ID so the two can't meet.

**Install.** `cmake --install build-linux --prefix ~/.local` puts in
`bin/ensoradio`, `share/systems.hiraeth.ensoradio/`, a menu entry and a 128 px icon, both
named after the app ID SDL gives the desktop (`systems.hiraeth.ensoradio`), so
the window and its menu entry match. The installed menu entry runs the
program by its full path (written at install time): Plasma on Debian
doesn't have `~/.local/bin` on its PATH, and the first real install failed
to launch with "Could not find the program 'ensoradio'". The icon is the Vita bubble
(`art/livearea/icon0.png`) cropped to a circle, in `desktop/linux/`.

**Libraries.** SDL3 3.4.18 is still built from source
(`tools/build_win_deps.sh linux`), so Linux and Windows use the same SDL;
Debian 13 only has 3.2.10. curl, mpg123, FreeType, HarfBuzz and FriBidi
come from the distribution's `-dev` packages. The AppImage (L3) will bundle
them.

**Checked here** (Debian 13, KDE Plasma 6.3.6 on Wayland, NVIDIA RTX
4060): the build and the 4538 core checks pass; an install into a test
prefix starts with assets from `share/systems.hiraeth.ensoradio/`; an older data folder
with a favourite in it was moved and the favourite loaded; screenshots
under X11 (the default) and native Wayland show the menu bar at the top, no
9x title bar, and the same layout at 150%; the X11 window has its class and
icon; Deutschlandfunk (HTTPS MP3) played through PipeWire.

**Not checked:** the title bar itself (screenshots only show the window's
contents), the menu entry in Plasma's launcher after a real install, GNOME
(no GNOME machine here), and the Windows build (its libraries aren't built
on this machine yet). The interface still has the 9x look; that's L2.

**Known issues**

- `config.ini` gets a second `[ui]` header when a key is added to a section
  after another section was written (the file reads back correctly). In
  `core/config.c`; harmless, to tidy later.

## Linux port, L2a: a choice of looks (build 38, 2026-11-11)

From the build 37 test: the 9x look stays, and becomes one of three
(View, Look; `config.ini` `[ui] look = classic|system|breeze|adwaita`):

- **Classic**, the default: the Windows 9x look, unchanged. A screenshot of
  the main window is pixel-identical to build 37's.
- **System**: Breeze on KDE Plasma (`XDG_CURRENT_DESKTOP` contains KDE),
  Adwaita elsewhere on Linux.
- **Breeze (KDE)** and **Adwaita (GNOME)**, to pick one directly.

Windows has only Classic, so the Look menu isn't there.

**How.** The toolkit's fixed 9x colours became a palette (`desktop/theme.c`)
that the `UI_*` names now read from, so every window, list and panel
follows the look without changes of its own. The bevel styles, title bars,
menus and each control have a flat path: one-pixel frames (corner pixels
left out, which reads as slightly rounded), solid title bars, tinted hover,
the accent colour for focus, ticks, sliders and progress, round radio
buttons and slider handles, row selection across the whole row, and tree
arrows instead of dotted lines and boxes. Disabled text is plain grey
instead of embossed. The crosshair and captions over the globe stay black
and white in every look.

**Breeze's colours** come from the KDE colour scheme in use, read from
`~/.config/kdeglobals` over Plasma 6's defaults layer
(`~/.config/kdedefaults/kdeglobals`), first file wins, as KConfig does:
window, view, button, selection, tooltip and title bar colours, and the
focus and hover decoration colours (the accent). Keys a scheme leaves out
come from Breeze or Breeze Dark, whichever is nearer. The scheme is
re-read within a second of either file changing, so switching colour
schemes in System Settings changes the app while it runs.

**Adwaita's colours** are libadwaita's, light or dark as the system says
(SDL reads the desktop portal's colour-scheme setting), re-checked every
second. GNOME's accent colour setting isn't read yet: the accent is
Adwaita's blue.

**Checked here** (KDE Plasma 6.3.6, Wayland, Sweet-Ambar-Blue): Classic
main window identical to build 37; Breeze picks up Sweet-Ambar-Blue's
colours and name; a test kdeglobals with Breeze Light colours gives a
light Breeze; Adwaita dark; the Control Gallery's controls and ranges
tabs, the main window, the menus, in each flat look; core checks pass.

**Not checked:** Adwaita light (this desktop's system setting is dark),
GNOME itself, and changing the KDE scheme while the app runs.

**Known issues**

- The colour icons (toolbar, folders, title bar icons) are the 9x art.
  Some have dark outlines that are hard to see on dark schemes (the
  magnifier, the town, the gear). New icons would be a separate piece.
- Flat looks still use the 9x sizes and font (Liberation Sans 11 px,
  16 px rows), and the interface is still drawn small and scaled up, so at
  150% it is slightly soft. That's L2b: drawing at the screen's resolution
  and Breeze-like spacing.

## Linux port, L3: the AppImage (build 39, 2026-11-11)

`tools/make_appimage.sh` builds `dist/ensoradio-<version>-b<build>-x86_64.AppImage`
(`--release`: without the build number), about 81 MB, almost all of it the
globe's imagery. One file: make it executable and run it.

**Static libraries.** Debian's libcurl pulls in about 40 libraries
(Kerberos, LDAP, RTMP, GnuTLS, libidn2 and more) and has Debian's
certificate path built in, so copying it into the image would be heavy and
would break HTTPS on Fedora. Instead `tools/build_win_deps.sh linux-static`
builds, into `third_party/linux-static/`, the same versions the Windows
build uses: curl 8.23.0 (HTTP and HTTPS only), mpg123 1.33.7, FreeType
2.15.0, HarfBuzz 15.0.0 and FriBidi 1.0.18, plus mbedTLS 3.6.7 (the LTS
branch; the Vita build also uses mbedTLS) for curl's TLS. With
`-DENSO_STATIC_DEPS=ON` the program links these and the C++ runtime
statically, and needs only `libc` and `libm`; SDL loads the desktop's
graphics, sound and input libraries itself when it starts. The development
build keeps using the distribution's packages.

**Certificates.** The static curl has no certificate path built in. At
start the player looks for the system's bundle: `$SSL_CERT_FILE`, then
curl's own path if it has one (a distribution's curl), then the usual
places (Debian/Ubuntu/Arch, Fedora/RHEL, openSUSE, Alpine), and as a last
resort `/etc/ssl/certs/`. The log says which.

**glibc.** Built on Debian 13, the program needs glibc 2.38 or later: Ubuntu
24.04+, Fedora 39+, Debian 13+, current Arch and openSUSE Tumbleweed, but
not Ubuntu 22.04, Debian 12 or Mint 21 (my decision, 2026-11-11: build on
this machine rather than in an older container). The newer symbols come
from glibc 2.38's headers (C23 `strtol`/`sscanf`, `strlcpy`, `fmod`), in
our code and the libraries alike, so lowering the floor means building on
an older system.

**Tools.** appimagetool 1.9.1 and the AppImage runtime (type2-runtime
20251108) are downloaded once into `third_party/appimage/`, at those fixed
versions, and checked against the SHA-256 sums GitHub publishes for them.
appimagetool runs extracted, so packing needs no FUSE. The image's menu
entry runs `ensoradio` from inside the image; its files are in
`usr/share/systems.hiraeth.ensoradio/`, found the same way as an installed
copy's.

**Checked here** (Debian 13, KDE Plasma 6.3.6): the static program links
only `libc` and `libm`; the AppImage plays Deutschlandfunk over HTTPS with
its own curl and mbedTLS (certificates from Debian's bundle); with an empty
`SSL_CERT_FILE` HTTPS is refused ("Can't check secure servers: no
certificate store"), so verification is on; run with a bare environment, as
a launcher starts it, it found its files inside the image, opened the
window with OpenGL on the NVIDIA driver, and loaded the globe imagery.

**Not checked:** other distributions (no containers or VMs here), so the
certificate paths for Fedora and openSUSE are untested; a machine without
FUSE (the image needs `fusermount3` to mount itself; otherwise run it with
`--appimage-extract-and-run`).

## Release 0.9.1 (beta), 2026-11-22

- **Decision by the tester (2026-11-22):** release the Linux desktop app as
  0.9.1 (minor is already 9, so a patch number is the only step before
  1.0.0), AppImage only. The Vita app is unchanged since 0.9.0 (`core/` and
  `vita/` are identical), so no new VPK; the README points Vita users at
  `dxgarden-0.9.0.vpk`. The Windows build stays in the code but isn't
  shipped (its libraries aren't built on this machine).
- Build 40: build 39 plus the version bump and README changes (an
  "Installing on Linux" section with menu-entry steps for the AppImage).
  Built with `tools/make_appimage.sh --release`.
- `linux-port` (which includes the Windows port commits, builds 31 to 36)
  goes to `main` through a pull request, then `v0.9.1` is tagged on `main`
  and published as Latest with the AppImage attached.
- The bundled station list is the same 2026-10-21 Radio Browser snapshot
  as 0.9.0, with 54 country labels spelled properly (for example Bosnia
  and Herzegovina, Côte d'Ivoire, North Korea, Réunion, Trinidad and
  Tobago); no stations added or removed.
- **Published 2026-11-22.** Pull request #4 merged into `main` with a merge
  commit (7c24817), tagged `v0.9.1` there, and the AppImage rebuilt from
  that commit with `--release`. Published as a regular release marked
  Latest, with the AppImage attached:
  https://github.com/hiraethsystems/Enso-Radio-Vita/releases/tag/v0.9.1
  SHA-256 of `dxgarden-0.9.1-x86_64.AppImage`:
  64bb144621e81b379eef83dc13cba36de46acdaff28b43263eda7a65dd87637f
  (checked against the downloaded file).
- Next build numbers continue from 41. `VERSION` stays 0.9.1 until the
  next release is decided.

## Linux formats, F1: AAC, Ogg Vorbis, Opus, FLAC (build 41, 2026-11-22)

- **Decision by the tester (2026-11-22):** add every format we can to the
  **Linux version only**, so the station list and globe can cover all of
  Radio Browser; the Vita stays at 0.9.0 (MP3 only) for now. Then
  artist/title and station website links, a fuller list, and later an
  in-app list download (see "Plan" below). HLS was asked for explicitly.
- **Libraries** (static in the AppImage, built by `tools/build_win_deps.sh
  linux-decoders`, SHA-256 checked; Xiph's sums are the ones Xiph
  publishes, faad2's is of GitHub's tag archive): faad2 2.11.4 (GPL 2 or
  later, compatible with our GPL 3; AAC-LC, HE-AAC, HE-AAC v2, ADTS and
  LOAS/LATM), libogg 1.3.6, libvorbis 1.3.7, opus 1.6.1, opusfile 0.12
  (built without its own HTTP, which would need OpenSSL), libFLAC 1.5.0
  (native and Ogg FLAC). Not used: fdk-aac (licence not GPL-compatible),
  FFmpeg (far more than needed). The development build uses Debian's
  `libfaad-dev libvorbis-dev libopusfile-dev libflac-dev`.
- **`desktop/decode.c`:** one runner per format on the decode thread,
  pulling bytes through a blocking read from the ring buffer and handing
  out 16-bit stereo (mono doubled, more channels mixed to the front pair;
  faad2 mixes 5.1 itself). MP3 moved there unchanged.
- **Choosing the decoder:** the decode thread reads the first 16 KB (the
  prebuffer is bigger) and `audio_sniff()` (`core/stream_info.c`, unit
  tested) names the format from the bytes: Ogg, FLAC, or MPEG audio, ADTS
  or LOAS frames, counted only when two frames in a row line up, after any
  ID3 tag, anywhere in the first 8 KB (streams can join mid-frame). Only
  when the bytes aren't clear does the Content-Type decide. So AAC served
  as `audio/mpeg` plays. Inside Ogg, the first page says Vorbis, Opus or
  FLAC (`ogg_sniff()`). WebM and WAV are still refused with a message.
- **Track titles from the stream:** Ogg and FLAC streams carry
  ARTIST/TITLE comments (Icecast starts a new chained link per song);
  these become the Now Playing title, as ICY titles do.
- **Prebuffer scaled to the bitrate:** the setting is in bytes, sized for
  128 kbps (64 KB, 4 s). With faster streams it was under a second (FLAC
  at 1,000 kbps: 0.5 s), and a FLAC test had an underrun at 8 s. Once the
  decoder knows the bitrate, the prebuffer grows in proportion (up to half
  the ring), ignoring changes under 10%. FLAC's bitrate is measured from
  the bytes read.
- **Now Playing** shows the format: "HE-AAC, 64 kbps", or "Opus, 48000 Hz"
  until a bitrate is known.

**Checked here** (`--play`, 12-20 s each, no underruns after the prebuffer
change): Radio Paradise AAC 320, France Info AAC 48 kHz, Süper FM and Fox
News Radio HE-AAC, SomaFM Groove Salad HE-AAC 32 kbps, Deutschlandfunk Opus
mono (with ICY metadata inside the Ogg stream), WALM Opus, Nightwave Plaza
(chained Opus, titles change per song), Energy 90s Ogg Vorbis (titles from
comments), Pure Lounge Ogg FLAC 24 bit, Rondo Classic FLAC. Decode load
0-2%. NRJ refused (HTTP 403, probably geo-blocking).

**Not checked:** an HE-AAC v2 stream that says so (SomaFM's 32 kbps
stream reports v1), AAC actually served as `audio/mpeg` (none found yet;
the sniffer tests cover it), switching between formats in the window.

**Plan (Linux):** F2 HLS; F3 artist and title on separate lines, station
websites (`web:` in Notes, `icy-url`); F4 a fuller bundled list for the
desktop app only (the Vita keeps its MP3 list); F5 downloading a new list
from Radio Browser inside the app, with a dialog for formats and filters
(needs decisions first: it changes the "never fetches a directory"
promise for Linux, needs GeoNames data, and the script's rules in C).

**Known issue:** the Windows build no longer links, because
`build_win_deps.sh win64` doesn't build the new decoders. Fixing it means
adding them to the win64 target; left until we decide what happens to
the Windows port. *(Resolved in build 44: the Windows port was removed.)*

## Linux formats, F2: HLS (build 42, 2026-11-22)

- **Survey first** (the 60 most-clicked HLS stations in Radio Browser):
  most segments are MPEG-TS with AAC (BBC, Radio France, RTL, RNE, CCTV),
  then "packed" AAC or MP3 segments that start with one or two ID3 tags
  (Turkish, Korean and Taiwanese stations), one fragmented MP4 (NHK World
  in Japanese), one encrypted-key line with METHOD=NONE, and a handful of
  dead or geo-blocked ones.
- **`core/hls.c`:** playlist parsing (master and media playlists,
  EXT-X-MEDIA audio renditions, EXT-X-MAP, EXT-X-KEY, ENDLIST) and URL
  resolution (RFC 3986 references, "." and ".."). **`core/media_demux.c`:**
  audio out of segments: TS (PAT, PMT, the first ADTS/LOAS/MPEG audio
  stream, PES headers removed; AC-3 refused with a message), packed audio
  (ID3 tags skipped), fMP4 (the moov's AudioSpecificConfig, then each
  fragment's samples with an ADTS header added; for HE-AAC the core AAC-LC
  config goes in the header and faad2 finds SBR/PS in the stream). 66 new
  unit tests, including synthetic TS and MP4.
- **The network thread** recognises an HLS playlist (by `#EXT-X-` in it)
  and runs `hls_play()`: from a master playlist it takes the best
  audio-only version up to 320 kbps (or the separate audio rendition of a
  video stream, or the lowest version if all are video); then it reloads
  the media playlist and feeds each new segment's audio into the same
  buffer the decoders read, so everything after that (format sniffing,
  decoders, titles, reconnecting) is shared with ordinary streams. A live
  stream starts at least three segments and 20 s behind the live edge, for
  a cushion. Missing segments (404/410) are skipped; three failed playlist
  reloads in a row count as a drop and the usual reconnect takes over.
  Encrypted streams (EXT-X-KEY other than NONE) are refused with a message.
- Now Playing shows "(HLS)" after the format, e.g. "HE-AAC v2 (HLS)".

**Checked here:** 19 of 20 popular HLS stations played for 25 s without
underruns: BBC Radio 1, 4 and 6 Music, FIP, RTL (HE-AAC v2), RTL 102.5
(two ID3 tags per segment), RNE, CCTV-13, NHK World (fMP4) and NHK World
Radio, Air Vividh Bharti, Aaj Tak (a video stream: its audio only), KRAL
FM, Power POP, powerturk, Radyo Turkuvaz, TRT Türkü, Sinar FM, and an MP3
HLS stream (天籁之音). KBS refused (HTTP 403, geo-blocked). RTL, NHK World
and Radyo Turkuvaz ran for 2 minutes with steady playlist reloads. The
AppImage plays HLS too.

**Not done:** titles carried in HLS ID3 tags (F3), AES-128 encrypted
streams, AC-3 audio, Opus or FLAC inside fMP4, choosing a lower version
when the network is slow (it always takes the best up to 320 kbps).

## Linux now playing, F3: artist, song and website (build 43, 2026-11-22)

- **`core/track_info.c`:** `title_split()` splits a stream title at the
  first " - " (or a spaced en or em dash) when there is text on both
  sides; otherwise the whole thing is the song. `id3_track()` reads TIT2
  and TPE1 from ID3v2.2/2.3/2.4 tags (Latin-1, UTF-16 with or without a
  byte order mark, UTF-8). `notes_web()` and `notes_display()` handle the
  new `web:<url>` word in a station's Notes. Unit tests for all of them.
- **HLS titles:** the TS demuxer now also collects timed ID3 metadata
  (stream type 0x15) and packed-audio segments hand over their leading ID3
  tag; both go through `id3_track()`.
- **Now Playing:** the song (bold) on one line, the artist (grey) below it,
  and a "Website" link on the right of the artist line. The link opens in
  the desktop's browser (SDL_OpenURL). It comes from `web:` in the
  station's Notes, otherwise from the stream's `icy-url` header (http and
  https only). Station, Open Website does the same for the selected
  station. Station Properties shows a Website line; the Notes column and
  the Properties notes hide the `web:` and `rb:` words.
- **`tools/rb_to_stations.py`** adds `web:<homepage>` to the Notes when
  Radio Browser has a usable http(s) homepage (no "|", control characters
  or over 200 characters; spaces become %20). A homepage pointing at Radio
  Garden skips the station, as a stream URL does. The Vita ignores Notes,
  so its lists are unaffected; the bundled Vita list was not rebuilt.
- The headless player (`--play`) prints the artist, song and station site
  at the end.

**Checked here:** artist/song split and icy-url on SomaFM Groove Salad
(MP3), Nightwave Plaza (Opus tags), Radio Paradise (AAC); unit tests and
script tests pass. The build 43 AppImage plays and shows titles.

**HLS titles in practice:** of 19 popular HLS stations, only RTL (France)
sends standard TIT2/TPE1 frames, and they show up (presenter and show,
e.g. "Isabelle Langé" / "On refait le sport"). Most others carry only the
Apple timestamp (PRIV); RTL 102.5 puts JSON song data in a TEXT
(lyricist) frame, which is station-specific and not read. The other 17
still played; 天籁之音's server was not answering at all (curl timed out
too).

**Not checked:** the Now Playing layout and the Website link in the GUI
(clicking opens the browser), long titles at large interface sizes.

## Build 44: two apps, Windows removed, the Linux station list (F4), 2026-11-22

**Decisions (owner, 2026-11-22):**
- The Vita and Linux apps are separate products in one repo, sharing
  `core/`. Each has its own `VERSION` and `BUILD` (`vita/`, `linux/`), its
  own releases (tags `vita-vX.Y.Z`, `linux-vX.Y.Z`; the earlier `v0.9.0` is
  the Vita's and `v0.9.1` Linux's) and its own bundled list. A full split
  into two repos was rejected because `core/` would be copied and drift.
- The Windows port is removed (the owner doesn't use it).
- The Linux app may download Radio Browser, GeoNames and Natural Earth data
  when the user asks (for F5); the Vita never goes online for directory
  data. Recorded in CLAUDE.md and the README.
- No limits on the Linux list (no cap, no minimum bitrate, every format,
  HLS included). A map filter may come later if the globe gets cluttered.

**The split:**
- `desktop/` is now `linux/`, `desktop/linux/` is `linux/share/`,
  `cmake/desktop.cmake` is `cmake/linux.cmake` (option `ENSO_LINUX`, target
  `ensoradio_linux`), `tools/build_win_deps.sh` is `tools/build_linux_deps.sh`.
- `VERSION`/`BUILD` moved: Linux 0.9.1, build 44; Vita 0.9.0, build 43
  (unchanged; the next Vita build is 44).
- README: status, installing, controls, versions and building are now per
  app. CLAUDE.md has a "Two apps, one repo" section.

**Windows removed:** `cmake/mingw-w64.cmake`, `ensoradio.rc`,
`ensoradio.manifest`, the win64 target of the deps script, every `_WIN32`
branch, the hand-drawn 9x title bar and its hit testing (Linux always used
the desktop's own frame), and the Windows-only Look menu removal. The
About box said "for Windows" on Linux too; it now says "for Linux". The
Classic look (Windows 9x style) stays.

**About box:** "By Aisling de Grás" and aisling@hiraeth.systems, which opens
the mail program (mailto:).

**F4, the Linux station list** (`assets/stations/linux/stations.txt`):
- Radio Browser snapshot taken 2026-11-22: 11,105 stations with
  coordinates (the API's `has_geo_info`); 11,063 written (2.4 MB): MP3
  7,221, AAC 1,312, AAC+ 1,562, Ogg 109, FLAC 3, HLS 856. Towns from
  GeoNames cities1000, positions checked against Natural Earth 1:50m
  countries (v5.1.2). 10,920 stations have a website (`web:`).
- Rebuild offline (the raw snapshot, GeoNames and Natural Earth files are
  in `third_party/rb/` and `third_party/geodata/`, not in git):
  `python3 tools/rb_to_stations.py --from-raw third_party/rb/rb_raw_2026-11-22.json
  --geonames third_party/geodata/cities1000.zip --borders
  third_party/geodata/ne_50m_admin_0_countries.geojson --codecs all --hls
  --max 100000 --max-mb 32 --bundle "for Linux X.Y.Z" -o assets/stations/linux/stations.txt`
- Script: `flac` codec, `--codecs all`, `--hls` (any codec; noted as e.g.
  "AAC/HLS", or "HLS" when Radio Browser doesn't know), `--max-mb`, and no
  `web:` when the "homepage" is just the stream URL.
- The Linux build reads stations files up to 32 MB (`STATION_FILE_MAX`,
  overridable; the Vita keeps 8 MB).
- Loads in 28 ms here: 3,757 places, 183 countries, no errors.
- Country labels: 356 England, 21 Scotland, 14 Wales, 1 Northern Ireland,
  3 Isle of Man, 2 Jersey, 1 Guernsey, 44 Ukraine, 2 Occupied West Bank,
  1 Gaza. **Known miss:** "UK Pressure Radio" is labelled United Kingdom:
  its pin is in the sea off Cherbourg, so no nation can be told from it.
- An existing `~/.local/share/ensoradio/stations.txt` is never replaced:
  rename or delete it to get the new list.

**Checked here:** unit tests (4,650) and script tests (24) pass; a fresh
data folder gets the new list; 4 of 5 random HLS/AAC+ stations from it
played (the fifth needs a login, HTTP 401); the build 44 AppImage plays
and contains the new list.

**Tested by the owner (desktop, build 44 AppImage):** looks good: the new
list loaded (11,063 stations, 3,757 places), the globe with the full list,
and Now Playing with song, artist and the Website link (РадиоКанск, Kansk).

**Not checked:** the About box layout.
The Vita build could not be compiled on this machine: the VitaSDK at
/usr/local/vitasdk has no vdpm packages (curl, libpng, vita2d, FreeType
are missing), so this is unrelated to the split; the Vita's own
VERSION/BUILD are picked up correctly and its core files compile.

## Linux station list download, F5 (build 45, 2026-11-22)

**Decision (owner, 2026-11-22):** the Linux app downloads GeoNames and
Natural Earth itself (not only Radio Browser), so a list it makes is as
good as the bundled one. Libraries approved: zlib (to unzip
`cities1000.zip`) and our own JSON reader. Nothing runs unless the user
asks; the Vita is unchanged.

**F5a, the list builder in C** (`core/`, Linux and tests only; not in
the Vita build):
- `rb_build.c` is a port of `tools/rb_to_stations.py`'s conversion:
  filters, places, position checks and fixes, country labels (nations of
  the UK, Crown Dependencies, Ukraine, Gaza, Occupied West Bank), notes,
  the header and the summary. `json.c` reads JSON, `zip_read.c` takes one
  file out of a zip with zlib, `ustr.c` gives the Python string behaviour
  the port needs (lower case, accent folding, stripping), with tables from
  the Unicode 15.1 database made by `tools/make_unicode_tables.py`
  (`unitab.c`, about 300 KB of source).
- The C output is byte-for-byte the script's: `tests/compare_listtool.sh`
  runs both on the same raw snapshot in 5 configurations (all formats,
  the Vita's MP3 list, no borders, no towns, 300 stations), and they
  match. `ensoradio_listtool` is the C side of that comparison. The full
  list takes 1.1 s in C.
- One deliberate difference: `rb_query()` leaves out the codec filter
  when HLS is included, since HLS stations can be any codec (the script
  asks Radio Browser per codec in that case). The conversion is the same.

**F5b, the download** (`linux/list_download.c`, `linux/list_dialog.c`):
- File, Download Station List: formats (all ticked, HLS too), countries,
  tag, lowest bitrate, most stations (100,000 by default, so no real cap),
  town distance; the cache's date and "Download the town names and
  borders again".
- A worker thread: Radio Browser's servers from a DNS lookup of
  `all.api.radio-browser.info` and each address's name (the documented
  way), in random order; pages of 500, one a second; each server tried 4
  times (waiting 2, 4, 8 s) before the next. GeoNames' `cities1000.zip`
  and Natural Earth 5.1.2's `ne_50m_admin_0_countries.geojson` are kept in
  `~/.local/share/ensoradio/cache/`. The result goes to
  `stations-new.txt`; a summary shows; **Replace My Station List** renames
  `stations.txt` to `stations-backup-<date>.txt` (`-2`, `-3`... if taken),
  moves the new one in and reloads. Cancel works at any point; closing
  the window cancels too.
- `player_tls_setup()` (player.c) gives the download the same
  certificate search the player uses, which the AppImage's static curl
  needs.
- `ensoradio --download-list [--codecs ...] [--hls] [--countries ...]
  [--max N] [--refresh]` does the same without a window.

**Bug found and fixed (script and C):** when a station's position wins
over its country ("country corrected to match the position"), the new
country's name came only from the stations in the snapshot. A download for
some countries only has no stations from most others, so the label stayed
wrong: EWTN Great Britain & Ireland, pinned in Birmingham, Alabama, stayed
"United Kingdom" in a GB/DE/FR download. Now the name falls back to the
borders file's ADMIN name (tidied the same way, so "United States of
America" becomes "United States"). Tests added on both sides. Rebuilding
the bundled Linux list from the same snapshot changed one line: "057
radio" (a station in Zadar, Croatia whose Radio Browser pin is in
Libreville) was labelled Ghana and is now Gabon. Its pin is still wrong;
that's Radio Browser's data. The bundled list's header now says build 45.

**Checked here:** unit tests (4,723) and script tests (24) pass; the
script and C match on 6 configurations (the 5 above and a GB/DE/FR-only
snapshot). A real download of everything (all formats, HLS) took 37 s:
11,110 stations, 11,068 written, in line with the bundled 11,063. A
download for Ireland and Iceland, then one for GB/DE/FR, through the
dialog by script: progress, summary, Replace (backups
`stations-backup-2026-11-22.txt` and `-2.txt`), reload (2,102 stations,
482 places), Cancel and Back. The build 45 AppImage downloads over HTTPS
with its own curl.

**Notes:**
- Only one Radio Browser server answered the name lookup here
  (de1.api.radio-browser.info), so moving on to the next server after
  failures isn't tested against a real second server.
- The progress bar is a rough guide while pages come in (Radio Browser
  doesn't say how many stations there will be).
- Replacing the list drops stations added to `stations.txt` by hand or by
  Place Station (they're in the backup); `import/` is untouched. The
  dialog says the old list is kept, but not this.
- "UK Pressure Radio" stays United Kingdom (the known miss from build 44).

**Not checked:** a download on a slow or failing connection; the Vita
build (still can't compile here; `core/` changes are Linux-only files).

## Linux stations without coordinates, F6 (build 46, 2026-11-22)

Radio Browser has about 53,000 working stations; only 11,000 have
coordinates. The rest were dropped. Owner's decisions: keep what can be
placed sensibly, put the rest in **one Country-wide place per country**,
in its own colour. UK stations with no town or nation are "United
Kingdom, Country-wide"; Palestinian ones with no town are "Palestine,
Country-wide" (Nablus and Bethlehem are placed and labelled Occupied
West Bank as usual).

**Placement**, first that works (`place_without_coords` in the script,
the same in `core/rb_build.c`):
1. **Another stream** of the same station (same country, same name, and
   a website or stream host in common) that has checked coordinates.
   Without the host check, generic names ("Radio 1") joined the wrong
   station.
2. **Region field names a town** of any size in that country ("Augsburg",
   "Sydney NSW", "Athens Greece"), unless it is also a region and the
   town is under 1M ("New York" the city wins, "Bavaria" the region).
3. **A town of 20,000+ in the name**, only in the region if one was
   given ("Joliet Rocks", region Illinois → Joliet, not Springfield).
4. **Region field names a region** (GeoNames admin1, its names, letter
   codes like TX, and a short list of aliases): placed at its capital.
5. **A region or UK county named in the name or tags** ("Bayern
   Klassik").
6. **Country-wide**: Natural Earth's label point for the country
   (`LABEL_X`/`LABEL_Y`), city "Country-wide". The territory relabelling
   is skipped there (the label point says nothing about where the
   station is).
A region equal to the country's name ("Mexico", a state of Mexico) is
ignored. UK counties map to a county town (`GB_AREAS`).

**Data:** GeoNames `admin1CodesASCII.txt` (CC BY 4.0, 150 KB), cached
with the other two files. Queries leave out `has_geo_info` when stations
without coordinates are wanted, so one download gets everything.

**App:** the dialog's "Stations without coordinates" (on by default),
`--download-list --without-coords`. `place.country_wide` in
`core/library.c` (the city folds to "country-wide"); the globe draws
those dots light blue, a little bigger and on top; the station tree
lists Country-wide first in each country, with a globe icon.

**Bundled list:** rebuilt from both raw snapshots:
`python3 tools/rb_to_stations.py --from-raw third_party/rb/rb_raw_2026-11-22.json
--from-raw third_party/rb/rb_raw_nogeo_2026-11-22.json --geonames
third_party/geodata/cities1000.zip --borders
third_party/geodata/ne_50m_admin_0_countries.geojson --admin1
third_party/geodata/admin1CodesASCII.txt --without-coords --codecs all
--hls --max 100000 --max-mb 32 --bundle "for Linux X.Y.Z" -o
assets/stations/linux/stations.txt`.
51,378 stations (13.6 MB, was 11,063 and 2.5 MB): 21,421 Country-wide,
7,355 by region's town, 6,310 by region, 4,341 by a town in the name,
567 by another stream, 321 by a region in the name or tags. 1,195 with no
country at all are still skipped. 5,285 places (226 countries); the app
loads it in 116 ms here.

**Checked here:** unit tests (4,755) and script tests (27) pass; the
script and C match byte for byte on 8 configurations (the 5 before, plus
without coordinates with borders and regions, without borders, and
without the regions file). A download for Ireland and Malta with
`--without-coords`: 207 stations, 95 Country-wide. Screenshots of the
globe and the dialog.

**Notes:**
- Placed-by-region stations sit at the region's capital, so a capital
  can collect stations from all over its region. The Notes say so.
- Country-wide places are big for some countries (the US, Germany,
  Brazil have hundreds of stations each in theirs).
- Town and region matching is by name, so a few will be wrong (a town
  that shares a name with something else in the station's name). The
  20,000 population floor and the stopword list keep this down.

A full headless download with the option on (all formats, HLS): 3
minutes, 51,386 stations written, in line with the bundled 51,378.

**Not checked:** the full download through the dialog (same code as the
headless run); globe frame rate on slower GPUs with 5,300 dots (fine
here).

## Release Linux 0.9.2 (beta), 2026-11-24

- **Decision by the tester (2026-11-24):** release the Linux app as 0.9.2,
  tagged `linux-v0.9.2` (the first tag under the per-app scheme). It holds
  builds 41 to 46: AAC, Ogg Vorbis, Opus, FLAC and HLS; artist, song and
  station websites in Now Playing; the larger bundled list (F4); Download
  Station List (F5); stations without coordinates and Country-wide places
  (F6). No Vita release: the Vita stays 0.9.0.
- Build 47: build 46 plus the version bump and README changes. The bundled
  list is the same snapshot as build 46 (51,378 stations), its header now
  "shipped with Ensō Radio for Linux 0.9.2".
- `linux-port` goes to `main` through a pull request (merge commit), then
  `linux-v0.9.2` is tagged there and the AppImage is built from that commit
  with `tools/make_appimage.sh --release`.

## The split into its own repository, 2026-11-24

- **Owner's decision (2026-11-24):** keeping the Vita and Linux apps in one
  repository was confusing, so the Linux app moves to
  `hiraethsystems/Enso-Radio-Linux` (public). Its history is kept: a copy of
  the Vita repository's `main` at the 0.9.2 merge (`4b5ea62`) rewritten with
  `git filter-branch` to leave out `vita/`, `sce_sys/`, `art/`,
  `cmake/vita-gap.ld`, `assets/map/`, `assets/cacert.pem`, the Vita's
  `assets/stations/stations.txt` and the LiveArea and map tools. Old tags
  (`v0.9.0`, `v0.9.1`, `win-b*`) aren't carried over.
- `core/` is this app's own copy from now on (no longer built for the
  Vita). `CMakeLists.txt` is Linux only: `cmake -S . -B build-linux -G
  Ninja` builds the app (`-DENSO_APP=OFF` for the core tests alone, without
  SDL). README and CLAUDE.md are Linux only; the Vita screenshots are
  replaced by a Linux one.
- Linux 0.9.2 (build 47) is this repository's first release, tagged
  `linux-v0.9.2`. Linux 0.9.1 stays a release of the Vita repository.

## The name Ensō Radio, 2026-11-25

- **Owner's decision (2026-11-25):** the app is **Ensō Radio** on every
  platform, chosen to stay clearly apart from Radio Garden, which holds
  registered trade marks for "Radio Garden" (EU, classes 9, 38 and 41;
  Benelux, class 9). Repository: `hiraethsystems/Enso-Radio`.
- **Names:** application ID and namespace `systems.hiraeth.ensoradio`,
  JNI functions `Java_systems_hiraeth_ensoradio_…`, APKs
  `ensoradio-<version>-b<build>-<type>.apk`, Gradle project and CMake
  targets `ensoradio…`, macros `ENSO_…`, logcat, wake/Wi-Fi lock and
  MediaSession tags `EnsoRadio`, user agents `EnsoRadio/<version> (…)` and
  `ensoradio-tools/<version>`, globe packs tagged `ENSO`, release key in
  `~/.config/ensoradio/` with alias `ensoradio` (the same certificate as
  0.9.0). "Ensō Radio" wherever a user reads it; "Enso Radio" only where
  ō can't be shown.
- **0.9.0 had an earlier name and app ID** (`systems.hiraeth.dxgarden`).
  Android treats a new application ID as a new app and doesn't let it read
  `Android/data/systems.hiraeth.dxgarden/`, so there is no automatic
  migration: 0.9.0 users who changed their files copy them over USB
  (README says how). That ID and folder are the only places the earlier
  name still appears, because users need them to find their files. The
  0.9.0 release keeps its file name and checksum so downloads and
  verification still work.
- Builds 20 and 21.

## New icon, build 22 (2026-11-25)

- **Owner's decision (2026-11-25):** a new icon for every platform: a
  brush-drawn ensō around a radio mast, white on black. The artwork is the
  owner's (made with Gemini), kept as `art/icon-source.jpg` (1024 px JPEG).
- `tools/icon_extract.py` cuts the white brush art out of the black square
  (alpha from brightness, so the brush's soft edges stay; JPEG noise in
  the black is dropped), and `tools/make_icons.py` makes every platform's
  files from it, so the Linux and Vita icons are the same art.
- **Android:** adaptive icon with the art alone as the foreground (60 dp of
  108, inside the 66 dp circle every launcher mask keeps) on the artwork's
  black (`#0D0D0D`); the same art is the monochrome layer for themed icons
  and the notification's small icon (`drawable-nodpi`, 96 px). The old
  globe picture and vector drawings are gone.
- Checked on the emulator: the round launcher icon and the media
  notification's small icon. Not yet checked: themed icons and Samsung's
  squircle mask on the phone.

## A smaller APK: full detail as a download, R8, build 23 (2026-11-25)

- **Owner's decision (2026-11-25):** the APK shouldn't be 390 MB. The
  closest zoom level of the globe (level 6, 254 MB of the 359 MB of
  imagery) is now an optional download; the APK keeps levels 0-5. With R8
  the release APK is **117 MB** (was 392 MB).
- **Measured first** (24 tiles a layer from NASA's originals, equal SSIM):
  WebP would save only 10-15 % (day) and less for night once PSNR is
  matched, for a new library; not done. Progressive JPEG is 3-5 % smaller
  with identical pixels, but stb_image decodes it 2.7 times slower (3.2 ms
  against 1.2 ms a tile on Saoirse); not done. AVIF wasn't tested (new
  tools and two libraries).
- **Imagery:** `tools/make_earth.py --detail-from 6` writes levels 0-5 to
  `build-earth/` (in the APK: day 72 MB, night 33 MB) and level 6 to
  `build-earth-detail/` (day 169 MB, night 85 MB). Rebuilt from the NASA
  sources, all four files are byte-for-byte the same as the earlier packs
  split, so F-Droid can rebuild them and get the files the app checks for.
- **Native:** a layer reads up to two packs (`earth_set_detail`): the
  APK's, and the detail pack once it's in `globe/` in the files folder.
  Adding or dropping it pauses the loader threads, rereads the indexes and
  restarts them, so a finished download shows at once (CMD_GLOBE_DETAIL),
  and at start-up when it's there.
- **Download** (`GlobeDetail.kt`, Settings > Globe > Full detail): only
  when the user asks; from the GitHub release `globe-1` of this repository
  (`earth-day-detail.pack`, `earth-night-detail.pack`). Each file goes to a
  `.part` file and carries on with an HTTP Range request after a stop or a
  dropped connection; it's checked against the size and SHA-256 in
  `GlobeDetail.kt` before it's renamed into place. Checks free space first;
  holds a partial wake lock while it runs. Stop, Carry on, Delete and
  Remove. Gradle refuses to build if `build-earth-detail/` doesn't match
  the numbers in `GlobeDetail.kt`. New detail files mean a new release tag
  (`globe-2`) and new numbers.
- Debug builds take `--es globe_url http://10.0.2.2:PORT/` to download
  from a test server on the PC, and allow plain HTTP to 10.0.2.2 only
  (`src/debug/`).
- **R8** is on for release (`isMinifyEnabled`, `isShrinkResources`); the dex
  goes from 21.3 MB to 2.1 MB. `proguard-rules.pro` keeps SDL's Java classes
  and ours whole, since libmain calls them by name. The `r8test` build type
  is the release build for the emulator, signed with the debug key.
- **Checked on the emulator:** the download from a local server that cut
  each file off at 60 MB: an error with Carry on, then a Range resume from
  60 MB, both files checked and saved, the globe at levels 0-6 at once;
  sharper at 25 km over the Alps than without; detail loaded again after a
  restart; Remove deletes the files and the globe goes back to levels 0-5.
  The `r8test` build starts, plays, takes media keys, opens About and
  Settings. Release APK signed with the 0.9.0 certificate, 16 KB aligned.
- **Not yet:** the real download from GitHub (the `globe-1` release isn't
  published yet); a download on mobile data or with the app in the
  background for long (a long download may stop if Android stops the app;
  Carry on resumes it); the release build on the phone.

## Release 0.9.1 (beta), build 24 (2026-11-25)

- The first release under the name Ensō Radio and the app ID
  `systems.hiraeth.ensoradio`, with the new icon and the smaller APK (full
  detail as the `globe-1` download). Same features as 0.9.0.
- **The APK:** `ensoradio-0.9.1-b24-release.apk`, 117,296,541 bytes,
  arm64-v8a only, versionCode 24, signed with the 0.9.0 certificate.
  - SHA-256 `50c5c4474938c235789c5816b8feb7ae67712d2426cda7510a391ad59b61c0be`.
  - `zipalign -c -P 16` passes; both native libraries have 16 KB LOAD
    alignment; `libmain.so` has no build ID and no build paths.
- **Checked:** the real `globe-1` download from GitHub on the emulator
  (35 s, both files checked, levels 0-6 at once); build 23 with the download
  tested on the phone by Aisling.
- 0.9.0 has a different app ID, so 0.9.1 installs beside it, not over it.
  The release notes and README say how to copy files across.

## Catching up with Linux 0.9.3: comparison and plan (agreed, 2026-12-18)

Android 0.9.1 (build 24) against Linux 0.9.3 (build 55). Linux has had
builds 48 to 55 since the split; Android hasn't had A5 yet.

**Where they stand**

| Feature | Linux 0.9.3 | Android 0.9.1 |
|---|---|---|
| Globe, place dots, tuning by crosshair | Yes | Yes (touch, haptic tick) |
| Imagery to level 6 (~600 m) | Bundled | Optional download (`globe-1`) |
| Night side, city lights, real-time terminator | No | Yes (`core/sun.c`) |
| Sharper imagery, levels 7-12 (EOxCloudless 2016, ~10 m, online, cached) | Yes, off by default | **No** |
| Map lines: coasts, borders, lakes, rivers (`earth-lines.pack`, 16.5 MB) | Yes | **No** |
| Place names: countries and 162,000 towns (`earth-names.txt`, 5.9 MB) | Yes | **No** |
| Formats: MP3, AAC/HE-AAC, Vorbis, Opus, FLAC, HLS; now playing | Yes | Yes |
| Browse by country/town/genre, favourites, recent, search | Yes | Yes |
| Stations Here: every station at a place, filtered by name, genre, format | Yes | The Here tab, **no filter** |
| Hold: browsing the globe doesn't change the station | Yes | **No** |
| Back to the playing station | Yes | **No** |
| Random Place | Yes | **No** |
| Website for the station playing | Yes | Yes (Now Playing) |
| Auto-play when the crosshair rests, as a setting | Yes | Always on, **no setting** |
| `import/` folder (M3U/M3U8/PLS), Unplaced | Yes | **No**: only `stations.txt` is read |
| Place This Station (give an unplaced one a town) | Yes | **No** |
| Add Station by Address | Yes | **No** |
| Open with Ensō Radio (M3U/PLS files and links) | n/a | **No** (A5) |
| Download Station List (Radio Browser, `core/rb_build.c`) | Yes | **No** (A5) |
| Station properties | Properties window | Mostly in Now Playing |
| Background playback, lock screen, Bluetooth, audio focus | n/a | Yes |
| Looks, interface size, sticking windows, open maximised | Yes | Not needed (Material 3) |

**`core/` drift:** Linux has `placenames.c`, `webtile.c` and `stick.c`
(desktop only, not wanted), and newer `search.c` (`stations_filter`) and
`track_info.c` (`notes_format`), about 80 lines apart. Android has
`sun.c`, which Linux doesn't. The tests come with them
(`test_placenames.c`, `test_webtile.c`).

**Plan: four milestones, P1 to P4.** Each ends with headless checks, a
NOTES section and a commit; **[me]** marks a phone checkpoint. What users
can't do at all comes first, then the globe.

- **P1. Your stations** (this is A5). Bring in `core/` from Linux
  (`search.c`, `track_info.c`, `placenames.c`, `webtile.c` and their
  tests) so later steps share one core. Load `import/` as on Linux, with
  Unplaced in Browse. Add Station by Address (search bar menu). Place
  This Station (town picked by search). Open with Ensō Radio: intent
  filters for `.m3u`, `.m3u8` and `.pls` files and `http(s)` links to
  them. Download Station List: the Linux options on one page, run on its
  own thread with a partial wake lock as the globe download is, writing
  `stations-new.txt` and a summary, then Replace My Station List with a
  backup. **[me]** adding, placing, opening a playlist from another app,
  a full download on the phone.
- **P2. Browsing without losing the station.** Hold (pin on the mini
  player and in Now Playing; while held, tuning a place lists its
  stations instead of playing), Back to Playing Station, Random Place, a
  filter in the Here tab (`stations_filter`), an Auto-play setting, and a
  station details sheet (long-press a row): Favourite, Website, Copy
  address, Place This Station. **[me]** how Hold and Random feel.
- **P3. Map lines and place names.** Port `maplines.c` and `maplabels.c`
  to OpenGL ES 3 (lines as screen-width triangles; names drawn natively
  with the existing text libraries, measured on the phone). Settings: Map
  lines, Place names. The country rules from CLAUDE.md are already in the
  data (`tools/make_map.py` from Linux). **[me]** the look, and how
  smoothly it spins on the phone.
- **P4. Sharper imagery.** `core/webtile.c` and a libcurl downloader as
  `tilenet.c`, cache in the app's cache folder (1 GB, oldest first;
  Android may clear it), the same pacing towards EOX, the credit on the
  globe and in About, off until turned on in Settings. Levels 7-12 work
  with or without Full detail. **[me]** the close-up look and speed on
  mobile data.

Then a release (0.9.2) once P1-P4 are tested, and A7 (F-Droid) as before.

**Decided by Aisling (2026-12-18):** the plan as written, and both
proposals below: the map files go in the APK, and the sharper imagery
works as on Linux, off by default.
- P3 adds `earth-lines.pack` (16.5 MB) and `earth-names.txt` (5.9 MB):
  Natural Earth (public domain) and GeoNames (CC BY 4.0, credited in
  About). Proposed: in the APK, about 22 MB more (117 to about 139 MB).
- P4 uses an outside server (tiles.maps.eox.at), which sees the phone's
  IP address and the areas viewed; imagery CC BY 4.0 (2016 only).
  Proposed: as on Linux, off by default, said plainly in Settings and the
  README.
- No new libraries are expected for P1-P4.

## P1: your stations (build 25, 2026-12-19)

The first milestone of the plan above (and the old A5).

**`core/` from Linux 0.9.3:** `placenames.c`, `webtile.c`, the station
filter (`stations_filter`) and `notes_format`, with their tests. `stick.c`
is left out (desktop windows). 4,871 checks pass on the PC and on the
emulator.

**The list can change while the app runs.** Until now the library was
read-only once loaded, and the interface read it from any thread without a
lock. Now:
- The main loop owns it and rebuilds it (`reload_library`, `CMD_RELOAD`)
  from `stations.txt` and `import/` (`playlist_dir_source`, as on Linux).
  The new library is built first, then swapped in under a write lock
  (`SDL_RWLock`), so the interface waits only for the swap. The build
  itself runs on the loop, though: 0.8 s for 67,000 stations on the
  emulator, during which the globe stands still. Building on another
  thread would hide that; not done yet.
- The interface's JNI calls (`ui_jni.c`) read it between `app_lib_read()`
  and `app_lib_done()`. Writes to the station files go through a files
  lock.
- Station and place numbers change with each rebuild. The playing station
  is found again by its address (it stops if it has gone);
  `MainActivity.libraryReady` tells the interface, which clears its cached
  rows and raises `UiState.libVersion`, which every list's `remember` keys
  on. The Station and Place pages hold a station by its address, and an
  open country or genre in Browse is found again by name.
- After a rebuild the place under the ring counts as already tuned, so
  reloading never starts it playing (`globeview_library_changed`).

**What's new for the user:**
- **Browse, Unplaced:** stations from `import/` without a town, with the
  file each came from. Touch and hold any station for its **Station**
  page: Play, Favourite, Copy address, website, notes, the file and line it
  came from, and **Give it a town** if it has none.
- **Give it a town** (Place This Station): find a town already in the list
  (fills in the town, country and position) or type them. It appends a
  line to `stations.txt` (`imported from <file>` in its notes), which hides
  the `import/` entry, as on Linux. The globe flies there; whatever is
  playing carries on.
- **Add station by address** (menu): name and address, into
  `import/added-by-url.m3u`; it plays straight away and Browse opens at
  Unplaced. An address already in the list just plays.
- **Open with Ensō Radio** (`Opener.kt`): intent filters for M3U, M3U8 and
  PLS by MIME type (files and links) and for links ending in `.m3u`,
  `.m3u8` or `.pls`.
  - A link is added by its address, as above; the player already follows
    playlist links and plays HLS links as streams.
  - A file is copied into `import/` under a free name and its first station
    plays. An HLS stream's own playlist (`#EXT-X-` lines) is refused with a
    message, as it only plays from its address.
  - An intent that starts the app waits until the list has loaded.
- **Download station list** (menu): the Linux code (`list_download.c`,
  unchanged but for the folders in `fs.c`) on its own thread, with the
  Linux options and defaults on one page, progress, Stop, the summary, then
  **Replace my station list** (old list kept as
  `stations-backup-<date>.txt`) or **Keep my list**. A partial wake lock is
  held while it runs. Credits: Natural Earth added to About.
- The sheet rises to half height when the app sends you to a list
  (Unplaced).

**Checked on the emulator:**
- Opening a PLS link (running and from a cold start): added, list
  rebuilt, playing in 2 s.
- Opening a PLS file: copied to `import/soma.pls`, two stations under
  Unplaced, the first playing.
- Giving one a town (found "Swansea" in the list): line appended, the globe
  flew to Swansea, the other station kept playing, Here listed it.
- Download station list for Ireland (233 stations, GeoNames and borders
  downloaded and cached) and Replace; then the whole directory (67,549
  stations, 139 pages, about 5 minutes) and Replace (backup `-2`, list
  rebuilt in 0.8 s, favourites and imports kept).
- Landscape. The app compiles with no Kotlin or C warnings, and the
  `r8test` build (release with R8) builds.

**Known issues:**
- **Memory while building a downloaded list:** native memory peaked at
  about 670 MB for the whole directory (Radio Browser's JSON in memory),
  back to 75 MB afterwards. Fine on the S25 Ultra; a phone with 4 GB or
  less might have the app stopped by Android part-way. Untested; a smaller
  download (a few countries, or Most stations) needs far less.
- **Leaving the app during a download:** it carries on in the background
  while Android keeps the app (the wake lock keeps the phone awake), but
  Android may stop a background app it needs memory for. Untested on the
  phone; Samsung's battery management may differ.
- **Web links open in the browser by default:** a link tapped in Chrome or
  another browser stays there unless you pick Ensō Radio with "Open with"
  (only verified app links skip the browser, and these are other people's
  sites). Links from other apps offer a choice as usual.
- **Phones in landscape:** the side panel has little room left under the
  Browse chips, so the lists there are cramped (true of every tab before
  P1 too). To fix in P2.
- The globe stands still for the rebuild after a change (0.8 s with the
  whole directory on the emulator).

### After the P1 checkpoint (build 26, 2026-12-19)

Aisling tried build 25 on the phone: the download, Replace and the rest
worked. Three things to change, all done in build 26:

- **A hole at the top of the globe.** Seen from about 50°N, wedges round
  the North Pole were missing and the atmosphere showed through. The test
  that picks which tiles are in view measured the distance to a lat/lon
  box from the nearest point at the camera's own latitude. For a box on
  the far side of a pole, the nearest point is round the pole, much
  closer, so those tiles were judged out of view and not drawn. Now the
  test checks each edge properly (`box_angle_from` in `earth.c`). Checked
  against brute force over 20,000 random boxes and points: it never says
  a box is further than it is. Screenshots over both the Atlantic and the
  Arctic show the polar caps whole. The same test chooses which tiles
  need night imagery, so that is right near the poles now too.
- **Settings › Globe › Daylight everywhere** (off by default): the whole
  Earth lit, no night side or city lights. Night tiles aren't loaded
  while it's on. Kept by both the interface (SharedPreferences) and the
  native side (config `[globe] all_day`), so the first frame is already
  right.
- **Station dots lost over city lights.** The dots' dark rim is wider and
  darker (16% of the dot's colour instead of 35%, from 62% of the radius
  instead of 66%), so the amber dots keep an edge over bright cities.
  Whether that is enough is for the phone [me].

Also:
- The download summary wraps instead of scrolling sideways (on the phone
  the long lines looked cut off).
- "codec UNKNOWN not selected" and "codec unknown not selected" were two
  lines for the same thing (Radio Browser writes "UNKNOWN" or nothing);
  now one, in both `core/rb_build.c` and `tools/rb_to_stations.py`. Both
  tools still give the same output (checked on a small made-up snapshot;
  the full `tests/compare_listtool.sh` needs a saved snapshot, not on
  this PC). The Linux app's copy needs the same change.

## P2: browsing without losing the station (build 27, 2026-12-19)

As on Linux, fitted to touch:

- **Hold.** A pin on the mini player and in Now Playing. While held, the
  ring resting on a place doesn't change the station, and tapping a dot
  only turns the globe there (its stations show in the Here tab). Picking
  a station from a list still plays it, and it stays held. Stop lets go,
  and so does the station leaving the list on a reload. The native side
  owns the state (`hold` in `main.c`); the interface clears its pin when
  it sees the station stop.
- **Back to the playing station:** a small round button on the globe,
  under the search bar, shown only while the ring is somewhere else.
  Also "Show on globe" in Now Playing.
- **Random place:** the other round button (always there). A random place
  with stations, and a random one of its stations plays, unless one is
  held, when it only shows the place.
- **Settings › Globe › Play the place under the ring** (on by default,
  Linux's "Play the place under the crosshair"; config `[globe]
  auto_tune`, as on Linux). Off, a place plays when its dot is tapped or
  a station is picked from a list. The ring's progress arc only shows
  when resting would play.
- **A filter in the Here tab** for places with 8 or more stations
  (London has 527): name, genre or format, with `stations_filter` from
  `core/search.c`. It's the list's first row, so it scrolls away with it.
- The **station details** page from a long press was already done in P1.
- **Landscape on phones.** When the panel is under 560 dp tall, the search
  bar and place row slide away as a list scrolls up and come back as it
  scrolls down; the player and tabs stay. Taller panels (tablets) are as
  before. The build number isn't in the short panel; it's in About.

Checked on the emulator: Hold kept a London station through Random
place (to Mexico) and the ring resting there; Back to the playing
station flew back; Random with Hold off played a station in Ecuador;
the landscape header slid away and back; portrait buttons sit under the
search bar. Not checked: Auto-play off (a small change in the dwell
check; for the phone), and how all this feels to use **[me]**.

## P3: map lines and place names (build 28, 2026-12-19)

**Data.** `tools/make_map.py` comes over from Linux unchanged except that
it writes to `build-earth/` (next to the imagery, not in git). The files
are the ones Linux 0.9.3 ships: `earth-lines.pack` (16.5 MB, Natural
Earth 1:10m, public domain) and `earth-names.txt` (5.9 MB, Natural Earth
country positions and GeoNames towns, CC BY 4.0). The build stops with
the command to make them if they're missing. The APK grows by about 21 MB.
Credits are in About and the README.

**Map lines** (`maplines.c`): Linux's code with the shaders in GLSL ES
3.00 (instanced quads widened in the vertex shader work the same in ES 3)
and the file read through SDL, so it comes straight from the APK. Lines
are 1 dp wide (Linux: 1 px at 100%), dashes 8-16 dp. On a lost GL context
the buffer is built again from the file. Crimea, Gaza and the Occupied
West Bank, the UK's nations: as in the data (CLAUDE.md's rules).

**Place names** (`maplabels.c`): Linux's choice of names (by zoom, most
important first, a name already shown keeps its spot, nothing overlaps)
with Android drawing the text. Each name is drawn once by Android's text
engine (`MainActivity.renderLabel`: the phone's fonts, so every script and
right-to-left text work, following the phone's font size up to 130%) into
a texture; up to 384 are kept (about 14 MB of GPU memory), the oldest
reused, and 10 new ones are drawn a frame so a big zoom doesn't stall a
frame (the rest follow over the next few frames; names wait in order
rather than let a lesser one take a spot for a frame). This needs no font
files in the APK and no text libraries linked: the plan said "the
existing text libraries", but Android's own engine does the job better
here. Countries 13 dp bold in warm yellow, towns 12.5 dp white, both with
a dark outline; towns without stations get a small mark. The place under
the ring isn't named on the globe (the interface names it below the
ring), and that area is kept clear.

**Settings › Globe:** Map lines, Place names (both on by default; config
`[globe] lines` and `names`, as on Linux).

Checked on the emulator: screenshots over the British Isles, London at
120 km and Ukraine look right (names in place, no overlaps, Crimea's
lines as they should be). The emulator draws in software, and there the
lines cost about 0.8 s a frame (names nearly nothing), so spinning there
is slow; a phone's GPU is far faster at this, and Linux draws the same
way smoothly on modest hardware, but how it spins on the phone is
**[me]**. If it isn't smooth, the fix is fewer points at the whole-globe
view (a coarser level of detail in `make_map.py`).

Found while porting: the Linux app has the same tile visibility bug that
left holes round the poles here (fixed in build 26); its `box_angle` in
`linux/earth.c` needs the same change.

## P4: sharper close-up imagery (build 29, 2026-12-19)

As on Linux (Linux 0.9.3 notes, "Sharper imagery and Settings"), with the
same source, server, pacing and licence: **EOxCloudless 2016** from EOX's
public tile server (tiles.maps.eox.at, layer `s2cloudless`), about 10 m a
pixel, CC BY 4.0. Don't switch to a newer year without checking the licence
again (2018 and later are non-commercial only). Nothing bundled, so the APK
doesn't grow.

- **Off until turned on** in Settings › Globe › Sharper close-up images,
  which says plainly that EOX's server sees the phone's IP address and which
  areas are looked at. Until Settings has been opened once, the globe shows a
  one-line hint when it would be used ("see ⋮ › Settings").
- **Credit:** EOX's own wording, on the globe whenever their imagery is drawn
  (just above the sheet in portrait, at the bottom of the globe in
  landscape), and in About and the README.
- **Downloader:** `tilenet.c` is Linux's, unchanged but for its comment.
  libcurl with the APK's certificate bundle, one thread, 4 tiles at a time,
  120 in a burst then 6 a second, coarse tiles first and from the middle of
  the view out, backing off 5 s doubling to 5 min after a failure.
- **Kept tiles:** in the app's cache folder (`cache/imagery/`, internal
  storage, not reachable over USB), 1 GB by default (250 MB to 5 GB in
  Settings), the longest unseen deleted first; Delete images empties it.
  Android may also empty it when storage runs low, which only means
  downloading again.
- **Levels:** everything past the packs' deepest level, up to level 12:
  7-12 with Full detail installed, 6-12 without it.
- **Renderer** (`earth.c`): the day layer goes past the packs' levels when it
  is on. Tile keys were re-laid to fit level 12 (x up to 8191). Downloaded
  tiles are drawn in the same pass as the rest, with the pack's tile in a
  third texture: where the server has no picture (open sea, Antarctica) the
  tile is transparent and the pack shows, the colours are matched to the
  pack's as on Linux (brightness and some of the hue averaged over about
  10 km, the pack's sea in wide views), and a tile fades in over the pack's
  imagery in 0.35 s (over sharper imagery already shown it simply replaces
  it). Tiles from level 7 are placed from their own corner in the vertex
  shader, as on Linux, since single precision over the whole Earth is metres
  out. The night side and city lights are unchanged.

Checked on the emulator: London at 20 km and Land's End at 45 km draw sharp
(Regent's Park, the Thames bridges, Cornish fields), with the credit above
the sheet; open sea shows the pack's; tiles are kept (54 files, 3-4 MB for a
city view) and used again after a restart; turned off, the globe shows the
pack's imagery and the hint; Settings shows the kept size, and Delete images
emptied it (100 files). No compiler warnings; core tests 4871 checks, 0
failures.

**Known:**
- A faint brightness step along some tile edges (seen at 5.625° W near
  Penzance): fixed in build 30, below. Linux still has it.
- Patches of haze and cloud, and muddy coastal water, are in the source.
- Not tried on the emulator: without Full detail (downloads then start at
  level 6), landscape placement of the credit, and a lost GL context with
  downloaded tiles shown.

## Build 30 (2026-12-20): seam fix, About, How to use

Owner's tests of builds 27-29 passed. Then:

- **Seam along tile edges fixed.** The colour matching took its 10 km
  averages from each tile's own mipmaps, so at a tile edge each side averaged
  only its own pixels and the two sides could get different gains: a visible
  step in brightness. Now every day tile keeps a 32 x 32 grid of block
  averages on the CPU (made when it is decoded, opaque pixels only, 3 KB a
  tile), and `field()` reads the average at any point by interpolating
  between the four nearest blocks, from whichever tiles they are in. Each
  downloaded tile gets a 5 x 5 lattice of these (pack's and EOX's), which the
  vertex shader interpolates; neighbours compute the same values along their
  shared edge, so the matching is continuous. A neighbour not loaded yet is
  asked for and left out meanwhile. Checked at the Penzance view: the step on
  the land is gone. What can still show is a faint edge in the sea where EOX
  has a picture for one part of a tile and none for the next (the pack's sea
  shows through the gap); that's in the source's coverage. **Linux:** the
  same fix applies to `linux/earth.c`.
- **About** now lists what the app does, and points to How to use.
- **How to use** (⋮ › How to use, `Help.kt`): short plain instructions for
  the globe, finding stations, playing (pin, background controls), your own
  stations and Settings. Keep it in step when features change.
- Removed an unused variable warning in `maplabels.c`.

## Build 31 (2026-12-20): occupied territory, Tibet, Chinese names

**Found by the owner on the phone:** "Радио Комета Донецк 98.6 FM" was in
Donetsk, Rostov Oblast, Russia (a real mining town on the border), not
Donetsk, Ukraine; Lhasa had no stations at all. The owner's decisions that
followed (2026-12-20), on top of the rules in CLAUDE.md:

- **Same country as before occupation:** occupied Ukraine; Abkhazia and
  South Ossetia (Georgia); Transnistria (Moldova); Northern Cyprus
  (Cyprus); the Golan Heights (Syria).
- **Named in their own right**, like Gaza and the Occupied West Bank:
  Tibet (the Tibet Autonomous Region, GeoNames CN.14), East Turkestan
  (Xinjiang, CN.13), West Papua (Indonesia's six Papua provinces), Western
  Sahara, and East Jerusalem (labelled Occupied West Bank, its place
  named East Jerusalem).
- **No occupied territory or town in it goes by its occupier's name.**
  Gaza and the West Bank are never attributed to Israel.

**What changed, in `tools/rb_to_stations.py` and `core/rb_build.c` alike**
(checked line for line by `tests/compare_listtool.sh` on the 22 November
snapshot, all 8 configurations):

- *Stations without coordinates listed under the occupier*
  (`OCCUPIED_FROM`): Russia → Ukraine, Georgia, Moldova; Türkiye →
  Cyprus; Israel → Palestine, Syria; Morocco → Western Sahara. A town in
  the name is looked for in the occupied country too and wins over a
  smaller namesake; then a town or region given as the region; then words
  (`OCCUPIED_WORDS`: krym, dnr, южная осетия, kktc, palestine, golan...),
  each placed at a town. Only in the occupied regions, so "Baltiyskiy
  Bereg" (Kaliningrad) doesn't go to Berehove.
- *Labels by position* (`territory()`): Tibet, East Turkestan and West
  Papua by GeoNames region (the nearest town within 15 km, or 60 km if it
  is on the same side of a border); Western Sahara by GeoNames country;
  East Jerusalem (a hand-drawn outline: Jerusalem east of the 1949 line,
  approximate to a few hundred metres, since Natural Earth puts it in
  Israel) and the Golan (between Natural Earth's 1967 line and the
  ceasefire line) by outline. Palestine's Country-wide place is in the
  West Bank, so it is labelled Occupied West Bank.
- *Town names* (`TOWN_NAMES`, `shown_name()`): Tibetan names for China's
  spellings in Tibet (Shigatse, Chamdo, Nagchu, Gyantse, Chushur...),
  Uyghur names in East Turkestan (Ürümchi, Qumul, Yarkand, Sanji,
  Chöchek...), Port Numbay for Jayapura, El Aaiún for Laayoune, Akhali
  Atoni for Novyy Afon, Grigoriopol, Frontove. Places China founded or
  named with no local name (Bayi, Chengguan, Chinese district names) and
  Israeli settlements (GeoNames' STLMT, plus 19 it codes as ordinary
  towns, `SETTLEMENTS`) never name a place. In Palestine the nearest town
  names a place, not the biggest nearby (which was Ma'ale Adumim, or
  "Battir": GeoNames' name for Beitar Illit, for Bethlehem). GeoNames
  already uses Ukrainian names in occupied Ukraine, Greek ones in
  Northern Cyprus, Georgian ones in Abkhazia and South Ossetia, Romanian
  ones in Transnistria.
- *Chinese and Japanese names* (`han_scan()`): they have no spaces, so
  town names were never found in them, and two-character names (拉萨
  Lhasa, 北京) weren't stored at all. Now runs of Han characters are read
  longest match first, a province's characters not read again (黑龙江都市
  is Heilongjiang, not the town 江都市); Chinese province names and
  "xizang" are region aliases; everyday words that are also town names
  (中心 "centre", 青年 "youth", 东方 "Oriental"...) are stopwords. This
  placed most of China's, Taiwan's and Hong Kong's Country-wide stations.

**Map** (`tools/make_map.py`): no line across Cyprus; the Golan's 1967
line and Western Sahara's border at 27°40'N are borders (Natural Earth's
disputed-areas file), the ceasefire line and the Moroccan wall dashed;
Tibet and East Turkestan have borders where they meet the rest of China
(Natural Earth 1:10m provinces, a new build-time input: public domain,
41 MB, not shipped); Tibet, East Turkestan, West Papua and East Jerusalem
are named; town names as above. earth-lines.pack is 16.5 MB (about
30 KB more), earth-names.txt 5.9 MB.

**Bundled list** rebuilt from the same 22 November snapshot (today's builder
first reproduced the shipped list line for line); header now "for Android
0.9.1". 759 stations changed, none added or removed: 613 within China
(town found), 56 to East Turkestan, 40 within Taiwan, 17 Russia →
Ukraine, 10 to Tibet, 9 within Hong Kong, 6 Palestine → Occupied West
Bank, 4 West Bank towns renamed (Bethlehem, East Jerusalem), and one each
to West Papua, Georgia (South Ossetia), and within India and Macao.
Nothing in the snapshot placed the five Turkish Cypriot stations (no
region, a shared website), so they stay in Cyprus's Country-wide place.

**The phone's own `stations.txt` is never overwritten**: Download station
list (which uses `core/rb_build.c`), or deleting the file, gets the fix.

**Linux:** the same changes apply to its copy of both tools, its map files
and its bundled list.

## Build 32 (2026-12-20): placeholder positions

Download station list on the phone (build 31) gave 2,448 stations no place
name. Radio Browser now gives many stations their country's middle as a
position, rather than none: 872 in Brazil at exactly −14.2350, −51.9253,
and hundreds more in Venezuela, Argentina, Canada and Indonesia, plus US
state middles. They sat in empty country as a pile of dots you couldn't
tell apart. The 22 November snapshot behind the bundled list has almost
none, so the bundled list is unchanged.

**The rule (Aisling's decision):** a position that 5 or more stations share
exactly, with no town within the city distance (30 km), is a placeholder
and counts as no position. Those stations are placed like any station
without coordinates: another stream of the same station, their region, a
town or region in their name, or the country's Country-wide place. Their
notes say "(Radio Browser's position is a placeholder many stations
share)". In lists built without `--without-coords` (the Vita's) they are
left out, as stations without coordinates are.

**Checked:** on a fresh snapshot (20 December, 69,000 stations) stations
with no place name went from 2,446 to 67; 2,644 stations moved, about 600
of them into a town named in the station's name (Rádio Curitiba, CBN
Caruaru, Jeay FM Larkana), the rest into Country-wide places or their
state's capital. No station was added or lost. The C and Python builders
give the same lists on both snapshots. New tests in both.

## Build 33 (2026-12-20): Edit station, English names

Aisling asked to translate station names and show them beside the
original, or instead of it.

- **Edit** on the Station page (touch and hold a station): name, English
  name, genre, website. **Change town** (was Give it a town, for unplaced
  stations only) now works for any station. **Undo my changes** puts a
  station back as the list has it.
- **edits.txt** (`core/edits.c`, unit-tested): one line per station,
  matched by stream address, `URL | Name | English name | Genre | Website |
  Town | Country | Latitude | Longitude`; empty fields keep the station's
  own value. Applied to the loaded stations before the library is built, so
  everything (lists, search, the player, the notification) shows the
  result. It's apart from stations.txt so Download station list keeps it.
  A field the user didn't change isn't saved, so a new list's value shows
  through.
- **Give it a town now writes edits.txt**, not a line at the end of
  stations.txt, so towns also survive a new list. Lines already added to
  stations.txt by earlier builds keep working.
- **Settings › Station names you've translated:** Both ("Радио МИР ·
  Radio World", the default), English only, Original only. In English only
  the Station page shows the original under the name. Search finds either
  name in every setting (the sort key carries both).
- **Checked on the emulator:** a hand-written edits.txt (2 stations
  changed, in the log); search shows "РадиоКанск · Radio Kansk" moved to
  Krasnoyarsk; the Edit page saved a genre and left the other fields
  empty in the file; English only showed "Radio Kansk" with the original
  beneath; Undo removed the line and put the station back in Kansk. Core
  tests: 4,912 checks pass.
- **Not done:** no translation service (none is allowed without asking);
  build 34's Latin spelling can fill the English name as a start.

## Build 34 (2026-12-20): Latin spelling

- **Settings › Latin spelling** (off by default): names in another script
  get a Latin spelling after them, "РадиоКанск (RadioKansk)", "拉萨综合广播
  (la sa zong he guang bo)", in the lists, under the ring, in the player
  bar and the notification. A station with an English name of its own
  (build 33) shows that instead.
- **Edit page:** when the name is in another script and the English name
  is empty, "Start from the Latin spelling" fills it in, to correct by
  hand.
- **How:** Android's own ICU transliterator (`android.icu.text`,
  "Any-Latin; Latin-ASCII"), part of the platform since Android 7: offline,
  no new library. It spells, it doesn't translate; Chinese comes out as
  toneless pinyin syllables, lower case.
- **Not done:** search doesn't find stations by their Latin spelling (the
  search is in the native code, which has no ICU). Typing the English name
  you gave a station does find it.
- **Checked on the emulator:** Kansk's station under the ring and in the
  player bar; Lhasa's six Chinese-named stations in the Here list.

## Build 35 (2026-12-20): sleep timer fades out

The sleep timer was already on Now Playing (15, 30, 60, 90 minutes; I
suggested it overnight without spotting that). This build improves it:

- **Fades out** over the last 30 seconds (the player's output gain, which
  had a `player_set_volume` waiting since the Linux port: `CMD_VOLUME`),
  then stops and puts the volume back.
- **Time left** in the player bar ("Sleep in 23 min · …") and as a
  countdown in the notification's header (Android's chronometer).
- **Checked on the emulator** with a debug-only test option
  (`-e sleep_seconds N`): volume 99 → 3 % a second apart over 30 s, stop,
  volume back to 100; the notification carried the countdown; the player
  bar showed "Sleep in 5 min".
- **Not checked:** how the fade sounds, and the countdown on the lock
  screen of a real phone.

## Build 36 (2026-12-20): Songs heard

- **⋮ › Songs heard:** each new title a station sends while playing, newest
  first, with the station and time. Tap to copy the title; touch and hold
  to share it (Android's share sheet, so the user picks where it goes:
  nothing is looked up online). Clear asks first.
- **history.txt** in the user's folder, `2026-12-20 02:44 | РадиоКанск |
  Foghat - Take It Or Leave It`, the newest 1,000; appended on a background
  thread. A title that's blank, "-", the station's own name, or the same as
  the last one isn't kept.
- **Checked on the emulator:** playing Kansk's station wrote its title to
  history.txt and the page showed it.
- **Uncertain:** some stations send adverts or programme names as titles;
  those go in the list too.

## Build 37 (2026-12-20): Quick Settings tile

- **The Ensō Radio tile** (Android's `TileService`, no library): shows the
  station, lit while playing; tap to pause or play again. With nothing to
  play (the app closed, or nothing played yet) it opens the app. Added from
  the Quick Settings editor (pull down twice, the pencil).
- Playback asks Android to refresh the tile whenever its state changes.
- **Checked on the emulator** (`cmd statusbar add-tile` / `click-tile`):
  with the app closed the tile opened it; with a station playing it paused,
  and played again; the tile showed "РадиоКанск (RadioKansk)" and the lit
  state. The emulator's `click-tile` only delivers taps while the panel is
  open, so taps sent with it closed arrived late.
- **Not checked:** how it looks in One UI's Quick Settings on the S25.

## Build 38 (2026-12-20): Even volume

- **Settings › Sound › Even volume** (off by default): brings quiet
  stations up and loud ones down towards the same loudness.
- **How** (`core/leveller.c`, unit-tested, applied in the player just
  before SDL): measures the average level over about 3 s, ignoring silence
  (below −50 dBFS, so pauses aren't boosted); moves the gain towards
  −18 dBFS RMS, rising slowly (6 s) and falling faster (1.5 s), within
  ±12 dB; and caps the gain so no peak goes past −0.2 dBFS, so it never
  clips. Each station starts at 0 dB and is measured afresh. The log shows
  the gain every half minute or so ("player: even volume +0.9 dB").
- **Checked:** tests with test tones (−29 dB and −6 dB RMS both end within
  1.5 dB of the target; the +12 dB limit; silence; no clipping). On the
  emulator a music station ran between −0.5 and +2.6 dB.
- **Needs ears:** whether it pumps on speech or quiet classical music, and
  whether −18 dB suits your stations. Not a true loudness measure
  (no K-weighting), which keeps it cheap.

## Build 39 (2026-12-20): more local town names

- Five more towns go by their own names: Qaghiliq (was Kageleke, Yecheng's
  Uyghur name, also spelt Kargilik), Lopnur (Yuli), Baghrash (Bohu),
  Koktokay (Fuyun, its Kazakh and Uyghur name) and Dzongka (Zongga,
  Kyirong's seat). Both builders and the map's names.
- **Why so few:** most of the towns still listed in Tibet and East Turkestan
  are Tibetan or Uyghur names already, written in China's official spelling
  of them (Xoixar, Zhowagoin, Kambaxoi), and a few hundred small Uyghur
  townships carry only a Chinese transliteration (Bageqi, Kuiya) whose
  Uyghur spelling I can't be sure of. I only changed names I'm sure of;
  Aisling, or someone who knows the region, can add more to TOWN_NAMES.
- No station is in these towns, so the bundled list is unchanged; the
  map's names file changed in those five lines.

## Build 40 (2026-12-20): release candidate for 0.9.2

Release prep, overnight. `android/VERSION` stays 0.9.1 until Aisling
decides the release; the release commit bumps it (and BUILD) as for 0.9.1.

- **F-Droid metadata** in `fastlane/metadata/android/en-US/`: title, short
  and full description (with what the app connects to and when), a
  changelog (`changelogs/40.txt`, 500 characters, F-Droid's limit; rename it
  to the release's versionCode), the 512-pixel icon from
  `art/icon-source.jpg`, and four screenshots from the emulator (Ireland,
  Dublin's stations, Lhasa with Latin spelling, the Edit page). 5.4 MB.
- **Draft release notes:** `docs/release-notes-0.9.2.md`, for Aisling to
  check.
- **README:** the features of builds 33-38 and `edits.txt` and
  `history.txt`.
- **Reproducible:** two release builds from `gradlew clean` give APKs whose
  contents, central directory and every byte outside the signing block are
  identical; only the v2 signature differs, as each signing differs. So
  F-Droid can rebuild the app and attach Aisling's signature.
- **Release APK** `ensoradio-0.9.1-b40-release.apk`: 137,193,254 bytes,
  `zipalign -c -P 16` passes, both native libraries have 16 KB LOAD
  alignment, `libmain.so` has no build ID and no build paths
  (`libandroidx.graphics.path.so` is AndroidX's prebuilt, as before).
- **Tests:** core 4,919 checks on the PC and, cross-built with the NDK, on
  the emulator; the list tool's 32 tests; C and Python builders the same in
  all 8 configurations.

### For the phone (Aisling), builds 33-40

Already checked on the emulator: each feature below works there. What needs
the phone:

1. **Edit station:** touch and hold a station › Edit: give it an English
   name, save; then Settings › Station names: Both, English only, Original
   only. Change town on a placed station. Undo my changes.
2. **edits.txt over USB:** look at it on a computer; it should read sensibly.
   Then Download station list and Replace: your edits should still be there.
3. **Latin spelling:** turn it on and look at a Russian, Greek, Arabic or
   Chinese place (Lhasa has six).
4. **Sleep timer:** 15 minutes, and listen to the last half minute fade.
   Check the countdown in the notification and on the lock screen.
5. **Songs heard:** listen for a while, then ⋮ › Songs heard; copy and
   share one.
6. **Quick Settings tile:** add it (pull down twice, pencil) and pause and
   play from it, with the app open and closed.
7. **Even volume:** turn it on and go between a quiet and a loud station;
   listen for pumping on speech and quiet music.
8. **The towns:** Qaghiliq, Lopnur, Baghrash, Koktokay and Dzongka on the
   map with names on.
9. **How to use and About** read well, and the new Settings rows fit.

## Release 0.9.2 (beta), build 41 (2026-12-20)

- Android catches up with Linux 0.9.3 (P1-P4) and adds editing, Latin
  spelling, songs heard, the Quick Settings tile, Even volume and the
  sleep timer's fade (builds 25-40), and places stations by where they
  actually are (builds 31-32).
- **The APK:** `ensoradio-0.9.2-b41-release.apk`, 137,193,258 bytes,
  arm64-v8a only, versionCode 41, signed with the 0.9.0 certificate.
  - SHA-256 `5850fb0a8cf96572eba45e123c51d195b6f1811f5f76626bb3f12709e9e2163b`.
  - `zipalign -c -P 16` passes; `libmain.so` has 16 KB LOAD alignment, no
    build ID and no build paths.
- **Checked:** build 40 tested on the phone by Aisling; tests as for
  build 40.
- README: four screenshots from the F-Droid metadata in place of the one
  in `docs/`, and brought up to date for 0.9.2.
- The F-Droid changelog is `changelogs/41.txt`.

## Build 42 (2026-12-20): the bundled list from today's Radio Browser

**Decision (Aisling, 2026-12-20):** a new release ships a list from the day
it's made, not an old snapshot. 0.9.2 went out with the 22 November list.

- Snapshot taken from Radio Browser at 02:17 UTC on 2026-12-20 (69,697
  stations, all of them, with and without coordinates), kept as
  `third_party/rb/rb_raw_2026-12-20.json` beside the November files.
- `python3 -I tools/rb_to_stations.py --from-raw third_party/rb/rb_raw_2026-12-20.json
  --geonames third_party/geodata/cities1000.zip --borders
  third_party/geodata/ne_50m_admin_0_countries.geojson --admin1
  third_party/geodata/admin1CodesASCII.txt --without-coords --codecs all
  --hls --max 100000 --max-mb 32 --bundle "for Android 0.9.3"`: 67,820
  stations, 17.3 MB (51,378 and 13.2 MB before). The header says 0.9.3,
  the next release, assuming that's what Aisling decides.
- Against November: 48,187 streams the same, 3,191 gone, 19,633 new.
  37 % are in a Country-wide place (41 % before); 67 have no place name.
  Donetsk, Simferopol, Lhasa, the Occupied West Bank, Gaza, East
  Turkestan and Tskhinvali checked by hand.
- The C and Python builders were last compared on this snapshot at build
  32 (all 8 the same); since then only build 39's five town names changed,
  compared on the November data.
- README and F-Droid text: about 68,000 stations, 20 December 2026.
- Emulator: a fresh install copies the new list and loads 67,820 stations,
  5,607 places, 0 errors, in 0.5 s.
- An existing `stations.txt` is never overwritten, so people updating keep
  their list; Download station list or deleting the file gets the new one.

## Release 0.9.3 (beta), build 43 (2026-12-20)

- 0.9.2 with the bundled list from 20 December 2026 (build 42): 67,820
  stations. Released the same night, as a new release should ship a list
  from the day it's made.
- **The APK:** `ensoradio-0.9.3-b43-release.apk`, 138,439,614 bytes,
  arm64-v8a only, versionCode 43, signed with the 0.9.0 certificate.
  - SHA-256 `b2e54cc43043ba2795f444866f4a106cace6584754d60288db9ba6466685c4c3`.
  - `zipalign -c -P 16` passes; `libmain.so` has 16 KB LOAD alignment, no
    build ID and no build paths.
- The F-Droid changelog is `changelogs/43.txt`.
