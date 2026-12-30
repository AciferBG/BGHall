# EEAmbience

**Environmental Audio for the Enhanced Editions**

Every place gets its own acoustics: environmental audio for Baldur's Gate, Baldur's Gate II and Icewind Dale: Enhanced Edition. Voices, footsteps, spells and combat echo in dungeons again, with a different acoustic environment for each area. EEAmbience adds no new background sounds, it changes how the existing sounds of the game are heard in a room.

**Status: experiment (v0.8.1).** I am sharing it early to compare notes with other modders. Expect changes, and please keep a backup of your game folder.

EEAmbience was first published as BGHall. The DLL still reports that name, and its files are still called `bghall.ini` and `bghall.log`.

## What it does

- Reverb by area type, with overrides for individual areas
- Reads `SNDRESRF.2DA` and `SNDENVRN.2DA`, so other mods can set the sound of their own areas
- Separate reverb level for each sound channel
- No reverb on music, movies, GUI sounds and the narrator
- Strength, decay time and high frequencies can be adjusted while the game is running
- No EEex required

## Requirements

- Windows
- BGEE (with or without SoD), BG2EE, EET or IWDEE, version 2.6 or newer (64-bit)

| Game version | State |
|---|---|
| BG2EE 2.7.2 | tested in game |
| BG2EE 2.6.6 | tested in game |
| BGEE 2.6 | tested in game |
| IWDEE 2.6.6 | tested in game |
| EET, other versions | untested |

If EEAmbience does not recognise your `Baldur.exe` or `Icewind.exe`, it leaves the game code alone: no reverb, but the sound still works.

## Installation

1. Close the game.
2. Unpack the archive into the game folder, next to `Baldur.exe` or `Icewind.exe`.
3. Run `Setup-EEAmbience.exe`.

If there already is an `OpenAL32.dll` in the game folder, WeiDU saves it in `EEAmbience/backup/0` and restores it when you uninstall. To uninstall, run the setup again.

Install EEAmbience after your other mods if you can. Otherwise WeiDU has to reinstall all later mods whenever you update it. You can add it to a game in progress: it only changes the DLL and two tables, not your saved games.

**EET:** install EEAmbience after EET is finished, not in BGEE before the conversion. EET keeps the list of areas from BGEE, but not the rooms, so the areas of BG1 would have no reverb.

**Updating from BGHall:** uninstall BGHall with `Setup-BGHall.exe` first, then install EEAmbience. If you changed `bghall.ini` or the two tables by hand, keep a copy.

**Infinity Sounds:** its component "Enhance Positional Audio" probably uses its own `OpenAL32.dll`. If you want both, install EEAmbience after Infinity Sounds, otherwise there is no reverb. EEAmbience asks for plain stereo by default; to use the crossfeed or HRTF settings of Infinity Sounds, try `StereoOutput=0` in `bghall.ini`. The two have not been tested together yet.

## Antivirus note

The custom `OpenAL32.dll` is currently flagged by 1 out of 69 antivirus engines on VirusTotal (Microsoft Defender). This appears to be a false positive, possibly related to the runtime engine hooks. I am in the process of submitting the DLL to Microsoft for review in the hope of resolving this detection. The complete source code and build instructions are available on GitHub. For details, see [Is it safe?](#is-it-safe)

## Areas

Every area flagged as a dungeon uses `STONE0`, a general stone room, unless `SNDRESRF.2DA` says otherwise. Other area types stay dry. On top of that, these areas have their own sound:

| Game | Areas |
|---|---|
| BG1 | temples of Helm, Lathander, Gond, Umberlee and the Temple of Wisdom, Hall of Wonders, Candlekeep Citadel, Undercity, Thieves Guild maze, High Hedge, Ulcaster School (outside), Dark Moon temple |
| BG2 | Shadow Dragon, Underdark, beholder caves, de'Arnise cellar, Twisted Rune, Waukeen's Promenade, the temples, Harper Hold, Radiant Heart, some areas of Rasaad, Dorn and Hexxat |
| ToB | temple of Waukeen and both prisons in Saradush; other areas as in the original table |
| SoD | no individual entries yet |
| IWDEE | no individual entries, all dungeons use `STONE0` |

EEAmbience also brings the sound for my own mods. You do not need to reinstall them, the entries are always there and do nothing if a mod is not installed:

- Call of the Lost Goddess
- Loretakers
- Poisoned Pathways
- Silverrealms
- Throne of the Mad God
- Tomb of Traitors

All rooms are in `EEAmbience/lib/rooms.tpa`, all areas in `EEAmbience/lib/areas.tpa`.

## For modders

Add your area to `SNDRESRF.2DA`:

```
APPEND ~SNDRESRF.2DA~ ~MYAREA  STONE0~ UNLESS ~^MYAREA~
```

Or define your own room in `SNDENVRN.2DA` first:

```
//                      Room    ENVIRONMENT  VOLUME  DECAY  DAMPING  REVERB_LEVEL
APPEND ~SNDENVRN.2DA~ ~MYROOM  9            1.0     3.0    0.4      0.6~ UNLESS ~^MYROOM~
APPEND ~SNDRESRF.2DA~ ~MYAREA  MYROOM~ UNLESS ~^MYAREA~
```

If you would like to have the areas of your mod included in EEAmbience, just send me the lines.

Please use your own prefix for room names. The `AC#EA_` rooms belong to EEAmbience and their values may change.

As far as I can tell, the game itself makes no use of these entries, so they do no harm without EEAmbience.

| Column | Meaning in EEAmbience |
|---|---|
| `ENVIRONMENT` | base room, see below |
| `VOLUME` × `REVERB_LEVEL` | strength, 0 to 1 each |
| `DECAY` | decay time in seconds, 0 = no reverb |
| `DAMPING` | 1 = bright, 0 = muffled |

An entry for an area comes first. Without one, the row of its area type counts: `DUNGEON`, `FOREST`, `CITY`, `OUTDOOR` or `INDOOR`.

**Base rooms.** The numbers are one higher than in EAX, as in the original table: 1 Generic, 2 PaddedCell, 3 Room, 4 Bathroom, 5 LivingRoom, 6 StoneRoom, 7 Auditorium, 8 ConcertHall, 9 Cave, 10 Arena, 11 Hangar, 12 CarpetedHallway, 13 Hallway, 14 StoneCorridor, 15 Alley, 16 Forest, 17 City, 18 Mountains, 19 Quarry, 20 Plain, 21 ParkingLot, 22 SewerPipe, 23 Underwater, 24 Drugged, 25 Dizzy, 26 Psychotic.

**Tuning.** Edit the two tables in `override` while the game is running. The next sound uses the new values. Copy the final values into your `.tp2`.

## Settings

`bghall.ini` in the game folder applies to all areas and is also read while the game is running.

| Setting | Effect |
|---|---|
| `Enabled` | 1 = on, 0 = off |
| `Strength` | overall strength in percent |
| `Decay` | decay time in percent |
| `Treble` | high frequencies of the reverb in percent |
| `TrebleFrom` | frequency in Hz from which the highs are reduced |
| `Distance` | how much the reverb fades with distance |
| `StereoOutput` | 1 = plain stereo, for speakers and headphones; 0 = let OpenAL Soft choose, for real 5.1 or 7.1 speakers (restart needed) |
| `DirectStereo` | 1 = leave stereo music untouched, also with headphones |
| `LogSounds` | 1 = write the first 1000 sounds to the log |
| `[Channels]` | reverb per channel in percent, named as in `SNDCHANN.2DA` |

Reinstalling replaces this file.

## How it works

![How EEAmbience works](EEAmbience/docs/EEAmbience-Diagram.png)

OpenAL is the programming interface that the Enhanced Editions use for their sound. The game looks for `OpenAL32.dll` in its own folder first. EEAmbience takes that place and passes everything on to OpenAL Soft (`soft_oal.dll`), which calculates the reverb in real time. No sound file is changed.

At startup, EEAmbience redirects three calls in memory. `Baldur.exe` or `Icewind.exe` on disk is not modified.

- `CSoundMixer::SetEnvironment` (two calls): the engine still calls it whenever an area is activated, but the function is an empty stub. EEAmbience reads the area and its type here.
- `CSoundImp::CreateBuffer` (one call): regular sounds get their OpenAL source here. EEAmbience sets the reverb level according to the channel. Music and movies take a different path and never pass through it.

The places are found by pattern search, not by fixed addresses.

## Is it safe?

EEAmbience installs a DLL, so it is fair to ask. This is what `OpenAL32.dll` does:

- It reads `bghall.ini` and the two tables, and writes a single file, `bghall.log`.
- It changes three calls in the memory of the running game, nothing else.
- It has no network code, changes no Windows settings and starts no other programs.
- The `OpenAL32.dll` in your Windows folder is never touched, so other games are not affected.

**Virus scanners.** VirusTotal results from 30 December 2026 (`OpenAL32.dll`) and 28 December 2026 (the other two):

| File | Reported by | Note |
|---|---|---|
| `OpenAL32.dll` | 1 of 69 (Microsoft, `Wacatac.B!ml`) | the DLL of EEAmbience |
| `soft_oal.dll` | 0 of 68 | OpenAL Soft, unmodified |
| `Setup-EEAmbience.exe` | 3 of 70 (Google, Ikarus, SecureAge) | WeiDU 249, unmodified |

I believe these are false positives. The DLL is not digitally signed and redirects calls in memory, which looks suspicious to automatic detection. If your scanner removes `OpenAL32.dll`, there is no reverb; please let me know. The full source code is included, so you can check it and build the DLL yourself. Please download EEAmbience only from this repository.

## Known limits

- One environment per area. A narrow corridor and a large hall in the same area sound alike.
- No macOS, Linux, iOS or Android version.

## Reporting problems

Please attach `bghall.log` from the game folder and name your game version. The log shows which room each area uses and the channel of every sound.

## Building

The source is in `EEAmbience/source`. You need mingw-w64 and the `AL` header folder from OpenAL Soft 1.24.3; `build.sh` contains the command.

## Credits

- Author: Acifer. Developed with the help of Claude (Anthropic).
- [OpenAL Soft](https://openal-soft.org) 1.24.3, unmodified (LGPL)
- [EEex](https://github.com/Bubb13/EEex) by Bubb, whose engine research helped to find the right functions
- [IESDP](https://gibberlings3.github.io/iesdp)
- [WeiDU](https://github.com/WeiDUorg/weidu) (GPL)
- [Infinity Sounds](https://mods.shsforums.net/readmes/infinity-sounds/readme-infinitysounds.html), which restores EAX for the original BG2
- Skellytz' [research notes on EAX in BG2](https://www.shsforums.net/topic/62307-eax-sound-processing-in-bg2/)

EEAmbience itself is released under the MIT License. The licences of OpenAL Soft are in `EEAmbience/licences`. No files from the games are included.
