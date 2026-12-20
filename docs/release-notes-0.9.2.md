# Ensō Radio 0.9.2 (beta): draft release notes

*Draft for Aisling to check before the release. Written for the GitHub
release page.*

Ensō Radio for Android catches up with the Linux app and adds a few things
of its own. Install it over 0.9.1: your station list, favourites and files
stay.

## New

- **Edit any station.** Touch and hold a station, then Edit: change its
  name, genre or website, or give it an English name, shown beside the
  original ("Радио МИР · Radio World") or instead of it (Settings). Change
  town moves a station that's in the wrong place. Your edits are kept in
  `edits.txt`, so a new station list doesn't lose them.
- **Latin spelling** (Settings): names in other scripts are also spelt in
  Latin letters.
- **Songs heard** (menu): the songs you've listened to, when stations send
  their titles, to copy or share.
- **Quick Settings tile** to pause and play from anywhere.
- **Even volume** (Settings): quiet stations up, loud ones down.
- **Sleep timer** fades out over the last half minute; the time left shows
  in the player bar and the notification.
- **Map lines and place names:** coasts, borders, lakes and rivers, and the
  names of countries and towns, more as you zoom in.
- **Sharper close-up images** (Settings, off until you turn it on):
  satellite images of about 10 m a pixel from EOX, which sees your IP
  address and the areas you look at.
- **Browsing without losing the station:** pin the station playing, jump to
  a random place, fly back to the station playing; Auto-play can be turned
  off; a filter for big places.
- **Your own stations:** Browse › Unplaced, Add station by address, Open
  with Ensō Radio for M3U, M3U8 and PLS files and links, and Download
  station list from Radio Browser, only when you ask.
- **Daylight everywhere** (Settings), and brighter station dots on the
  night side.
- **How to use** in the menu.

## Station list

- Places follow where stations actually are: occupied territory is labelled
  by the country it belongs to (Crimea and occupied eastern Ukraine as
  Ukraine; the Occupied West Bank and Gaza; the Golan as Syria; Abkhazia
  and South Ossetia as Georgia; Transnistria as Moldova; Northern Cyprus as
  Cyprus), Tibet, East Turkestan, West Papua and Western Sahara by name,
  and towns there by their own names, not their occupier's.
- Chinese, Japanese and Taiwanese stations are placed in their towns.
- Download station list no longer piles stations at a country's middle when
  Radio Browser gives them a placeholder position.
- The included list is the same 22 November 2026 Radio Browser snapshot,
  placed again with these rules. Your own `stations.txt` is never
  overwritten: use Download station list, or delete the file, to get the
  new placing.

## Install

`ensoradio-0.9.2-bNN-release.apk`, Android 13 or later, 64-bit ARM.
SHA-256: (filled in at release)
