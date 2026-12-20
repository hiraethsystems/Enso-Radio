# Ensō Radio for Android

Ensō Radio is a radio explorer: spin the globe, hold the ring over a place,
and hear what's on air there. It's a player for internet radio streams, with
a station list that is yours to keep and edit.

<p align="center">
<img src="fastlane/metadata/android/en-US/images/phoneScreenshots/1.png" width="200" alt="The globe over Ireland and Britain,
dotted with stations, with the names of nations and towns; the ring is over
Dublin, which has 66 stations">
<img src="fastlane/metadata/android/en-US/images/phoneScreenshots/2.png" width="200" alt="Dublin's stations listed under the
globe, with Here, Browse, Favourites and Recent tabs and a filter box">
<img src="fastlane/metadata/android/en-US/images/phoneScreenshots/3.png" width="200" alt="Lhasa, Tibet, playing Lam Rim; its
Chinese-named stations are listed with their Latin spelling">
<img src="fastlane/metadata/android/en-US/images/phoneScreenshots/4.png" width="200" alt="The Edit station page for РадиоКанск,
with fields for its name, an English name, genre and website, and a button
to start the English name from the Latin spelling">
</p>

**0.9.2 is a beta.** So far it has been tested on a Samsung Galaxy S25 Ultra
(Android 17) and the Android emulator. Please report problems as GitHub
issues, with the log from `Android/data/systems.hiraeth.ensoradio/files/`.

Ensō Radio started on the PS Vita
([hiraethsystems/Enso-Radio-Vita](https://github.com/hiraethsystems/Enso-Radio-Vita),
frozen) and then came to the Linux desktop
([hiraethsystems/Enso-Radio-Linux](https://github.com/hiraethsystems/Enso-Radio-Linux)).
This repository was split from the Linux one with its history, and keeps the
shared portable C code in `core/`. The apps share a station-file format but
are developed and released separately.

## What it does

- A globe from NASA's satellite imagery, with a moving day and night side and
  city lights at night, or daylight everywhere if you'd rather (Settings).
  Drag to spin it, pinch or double-tap to zoom. Coasts, borders, lakes and
  rivers, and the names of countries and towns, more as you zoom in.
- Hold a place under the ring and it plays (or turn that off and tap to
  play). Search for stations and places, browse by country or genre, keep
  favourites, and go back to recent stations. Big places get a filter.
- Pin the station playing to keep it while you browse the globe, jump to a
  random place, and fly back to the station playing.
- Plays MP3, AAC and HE-AAC, Ogg Vorbis, Opus and FLAC, and HLS streams.
  Shows the song playing when the station sends it, and keeps a list of the
  songs you've heard (menu > Songs heard) to copy or share.
- Keeps playing in the background and with the screen off, with controls in
  the notification, on the lock screen, and on headphones and Bluetooth.
  Pauses for phone calls. A Quick Settings tile pauses and plays from
  anywhere. The sleep timer in Now Playing fades the radio out.
- Even volume (Settings, off at first) brings quiet stations up and loud
  ones down.
- About 51,000 stations included: a snapshot of
  [Radio Browser](https://www.radio-browser.info), a community station
  directory, from 22 November 2026. Stations change address and close, so
  keeping your list up to date is up to you. The app never downloads
  anything you didn't ask for.
- Stations are placed where they actually are. Occupied territory is
  labelled by the country it belongs to, with its towns by their own names
  (see Credits for the details), and stations in China, Taiwan and Japan
  are placed in the towns their names give.
- Your own stations: add one by its address (menu > Add station by
  address), open M3U, M3U8 and PLS playlists and links with Ensō Radio, or
  drop playlists into the `import` folder. They show under Browse, Unplaced;
  touch and hold one to give it a town and put it on the globe.
- Edit any station (touch and hold it): its name, genre, website and town,
  and an English name shown beside the original or instead of it. Edits are
  kept in `edits.txt`, so a new station list doesn't lose them. Settings can
  also spell names in other scripts in Latin letters too.
- Download station list (menu): a fresh list from today's Radio Browser,
  made the same way as the included one, with your choice of formats,
  countries, tag, bitrate and size. Nothing changes until you choose
  Replace my station list, which keeps your old list as a backup.
- No Google Play Services, no analytics, no ads, no account.

## Installing

Download the APK from [Releases](https://github.com/hiraethsystems/Enso-Radio/releases)
and open it on your phone (Android asks you to allow your browser or file
manager to install apps). It needs **Android 13 or later** on a 64-bit ARM
phone or tablet, which is nearly all of them since 2019. It installs over
0.9.1 and keeps your files.

The APK is about 137 MB, most of it the globe's imagery and map. For the sharpest
view when you zoom in close, Settings > Globe > Full detail downloads the
closest zoom level (254 MB) from this repository's releases. It's only
downloaded when you ask, checked before it's used, and can be removed again
in the same place.

Closer still, Settings > Globe > Sharper close-up images (off until you turn
it on) downloads satellite images of about 10 m a pixel for the area you're
looking at, from EOX's public map server (maps.eox.at). That server sees
your phone's IP address and which areas you look at. The images are kept in
the app's cache, up to 1 GB by default (Settings changes it, and Delete
images empties it), so places you've seen stay sharp offline while it's on.

Menu > How to use in the app explains each part of it in a few lines.

## Your files

Your station list (`stations.txt`), favourites, recent stations and settings are in
`Android/data/systems.hiraeth.ensoradio/files/` on the phone's storage, where
a computer can reach them over USB. The app copies its included list there
the first time it starts and never overwrites it afterwards, so your edits
are kept. Android deletes that folder when the app is uninstalled, so copy
your files off first.

Also there:

- `import/`: M3U, M3U8 and PLS playlists. Stations added by address go in
  `import/added-by-url.m3u`, and playlists opened with Ensō Radio are copied
  here.
- `edits.txt`: your changes to stations (names, English names, genres,
  websites, towns), matched by stream address. Touch and hold a station and
  choose Edit or Change town; or edit the file itself, which explains its
  fields at the top. A new station list keeps these.
- `history.txt`: songs heard (date and time, station, title), the newest
  thousand, as shown in Menu > Songs heard.
- `cache/`: GeoNames' town list and Natural Earth's borders, downloaded the
  first time you use Download station list (about 14 MB) and kept for next
  time.
- `stations-new.txt` and `stations-backup-<date>.txt`: a downloaded list
  waiting to be used, and your old lists after replacing them.

**Updating from 0.9.0:** 0.9.0 had a different app ID
(`systems.hiraeth.dxgarden`), so this version installs as a new app beside
it rather than over it, and Android doesn't let one app read another's
folder. If you changed `stations.txt` or have favourites, copy
`Android/data/systems.hiraeth.dxgarden/files/` over USB into
`Android/data/systems.hiraeth.ensoradio/files/` (start the new version once
first so the folder exists), then uninstall 0.9.0.

## Downloading a fresh station list

Menu > Download station list builds a new list from Radio Browser. By
default it takes every station in every format the app plays, HLS included,
and places the stations Radio Browser has no position for by their region
or name, or in their country's Country-wide place (a light blue dot); so
are stations whose only position is a placeholder that many share, such as
the middle of their country. The
whole directory takes about five minutes: Radio Browser is asked for one
page of 500 stations a second, to go easy on its volunteer-run servers.
Stations you added to `stations.txt` by hand are only in the backup after
replacing it; those in `import/` stay, and so do your edits and towns in
`edits.txt`. Favourites and recent stations stay too, as they go by stream
address.

## Not yet

- F-Droid. The metadata is ready in `fastlane/`, and release builds are
  reproducible; releases are here on GitHub until it's accepted.

Progress and design decisions are in `NOTES.md`.

## Building

Everything builds from the command line on Linux, without Android Studio:
the Android SDK command-line tools, NDK 28.2.13676358, the Gradle wrapper and
JDK 21. `NOTES.md` (A0) has the exact versions, and the "Building" section of
the Android notes has the steps. The globe imagery is made by
`tools/make_earth.py --detail-from 6` (the APK's packs in `build-earth/`,
the full-detail download in `build-earth-detail/`) and the native libraries by
`tools/build_android_deps.sh`.

## Tests

`core/` (station files, playlists, streams, the station-list builder) has
unit tests that need only a C compiler and zlib:

```sh
cmake -S . -B build-test -DENSO_APP=OFF && cmake --build build-test && ./build-test/ensoradio_test
python3 -I tools/test_rb_to_stations.py
```

`tools/android_test.sh` cross-builds the same tests with the NDK and runs
them on the emulator or a phone over adb. `tests/compare_listtool.sh`
checks that the app's list builder (`core/rb_build.c`) writes the same list
as `tools/rb_to_stations.py`.

## Credits and licences

- Ensō Radio is licensed under the GNU GPL v3 (see `LICENSE`).
- Linked into the app: SDL3 (zlib licence), libcurl (curl licence),
  Mbed TLS (Apache 2.0), mpg123 (LGPL 2.1), faad2 (GPL 2 or later),
  libogg, libvorbis, Opus, opusfile and libFLAC (BSD), FreeType (FreeType
  licence), HarfBuzz (MIT), FriBidi (LGPL 2.1), zlib (zlib licence) and
  stb_image (public domain or MIT).
- The interface uses Jetpack Compose and Material 3 (AndroidX, Apache 2.0),
  and a few of Google's Material Icons (Apache 2.0). Latin spelling uses
  the ICU transliterator built into Android.
- Unicode tables made from the Unicode Character Database (Unicode
  licence).
- Fonts: Liberation Sans, and Noto Sans, Noto Sans Arabic, Hebrew, Thai,
  Georgian and Ethiopic, and a subset of Noto Sans CJK SC made by
  `tools/make_fonts.py`; all SIL Open Font License 1.1
  (`assets/fonts/OFL.txt`, `assets/fonts/OFL-Liberation.txt`).
- Globe imagery from NASA: Blue Marble: Next Generation (Reto Stöckli,
  NASA Earth Observatory) for the day side, and Black Marble 2016 (NASA
  Earth Observatory images by Joshua Stevens, using Suomi NPP VIIRS data
  from Miguel Román, NASA Goddard Space Flight Center) for the night side.
  NASA imagery is not under copyright in the US; its use here implies no
  endorsement by NASA. `tools/make_earth.py` downloads the source images
  and builds the app's tile packs.
- Sharper close-up imagery, only when turned on: EOxCloudless 2016
  (https://cloudless.eox.at) by EOX IT Services GmbH (contains modified
  Copernicus Sentinel data 2016 & 2017), CC BY 4.0, from EOX::Maps
  (maps.eox.at). Not bundled: downloaded from EOX's server for the area in
  view, and credited on the globe whenever it's shown.
- Map lines (coasts, borders, lakes, rivers) and where country names go:
  Natural Earth 1:10m and 1:50m vectors, v5.1.2 (public domain). Town
  names on the globe: GeoNames `cities1000` (geonames.org, CC BY 4.0).
  `tools/make_map.py` builds `earth-lines.pack` and `earth-names.txt`
  from them (Natural Earth 1:10m provinces for Tibet's and East
  Turkestan's borders), following where places actually are: Crimea and
  the rest of Ukraine's territory as Ukraine; Gaza, the Occupied West Bank
  and East Jerusalem named; the Golan Heights as Syria's, Northern Cyprus
  as Cyprus's, Abkhazia and South Ossetia as Georgia's, Transnistria as
  Moldova's; Tibet, East Turkestan, West Papua and Western Sahara named;
  the UK's nations and the Crown Dependencies by their own names. No town
  in occupied territory goes by its occupier's name (Shigatse, not
  Xigazê; Ürümchi, not Ürümqi), and Israeli settlements aren't named.
  Station lists label their stations the same way.
- Station lists made with `tools/rb_to_stations.py`, and lists the app
  downloads, come from Radio Browser (radio-browser.info), whose API
  documentation says it may be used in free and non-free software and its
  data mirrored. Town and region names come from GeoNames (geonames.org),
  licensed CC BY 4.0. Positions are checked against Natural Earth country
  shapes (public domain). GeoNames' `cities1000.zip` and
  `admin1CodesASCII.txt` (from download.geonames.org) and Natural Earth's
  `ne_50m_admin_0_countries.geojson` (v5.1.2, from the natural-earth-vector
  repository on GitHub) are downloaded only when you ask for a list.
