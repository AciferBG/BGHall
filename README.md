# BGHall

Environmental reverb for Baldur's Gate: Enhanced Edition and Baldur's Gate II: Enhanced Edition. Voices, footsteps, spells and combat echo in dungeons again, with a different acoustic environment for each area.

**Status: experiment (v0.5.2).** I am sharing it early to compare notes with other modders. Expect changes, and please keep a backup of your game folder.

## What it does

- Reverb by area type, with overrides for individual areas
- Reads `SNDRESRF.2DA` and `SNDENVRN.2DA`, so other mods can set the sound of their own areas
- Separate reverb level for each sound channel
- No reverb on music, movies, GUI sounds and the narrator
- Strength, decay time and high frequencies can be adjusted while the game is running
- No EEex required

## Requirements

- Windows
- BGEE (with or without SoD), BG2EE or EET, version 2.6 or newer (64-bit)

| Game version | State |
|---|---|
| BG2EE 2.7.2 | tested in game |
| BG2EE 2.6.6 | tested in game |
| BGEE 2.6 | tested in game |
| EET, other versions | untested |

If BGHall does not recognise your `Baldur.exe`, it leaves the game code alone: no reverb, but the sound still works.

## Installation

1. Close the game.
2. Unpack the archive into the game folder, next to `Baldur.exe`.
3. Run `Setup-BGHall.exe`.

Antivirus note: The custom OpenAL32.dll is currently flagged by 1 out of 70 antivirus engines on VirusTotal (Microsoft Defender). This appears to be a false positive, possibly related to the runtime engine hooks. I am in the process of submitting the DLL to Microsoft for review in the hope of resolving this detection. The complete source code and build instructions are available on GitHub.
If there already is an `OpenAL32.dll` in the game folder, WeiDU saves it in `BGHall/backup/0` and restores it when you uninstall. To uninstall, run the setup again.

## Antivirus note: 
The custom OpenAL32.dll is currently flagged by 1 out of 70 antivirus engines on VirusTotal (Microsoft Defender). This appears to be a false positive, possibly related to the runtime engine hooks. I am in the process of submitting the DLL to Microsoft for review in the hope of resolving this detection. The complete source code and build instructions are available on GitHub.

**Infinity Sounds:** its component "Enhance Positional Audio" probably uses its own `OpenAL32.dll`. The two have not been tested together.

## First test areas (BG2EE and EET)

| Area | Room | Sound |
|---|---|---|
| AR1402, Shadow Dragon | `BHDRAGN` | 5.5 s, strong and bright |
| AR2100, Underdark | `BHUNDER` | 4 s, very muffled, hardly any early reflections |
| AR2101, Beholder lair in the Underdark | `BHORGAN` | organic room |
| AR1301, de'Arnise cellar | `BHCELLR` | 0.8 s, narrow corridors |
| AR0308, Harper Hold, first floor | `BHTEMPL` | 3 s, rich and bright |
| AR0512, Temple of Helm, Bridge District | `BHTEMPL` | 3 s, rich and bright |
| AR0901, Temple of Helm | `BHTEMPL` | 3 s, rich and bright |
| AR0902, Temple of Lathander | `BHTEMPL` | 3 s, rich and bright |
| AR0903, Order of the Radiant Heart | `BHTEMPL` | 3 s, rich and bright |
| AR0904, Temple of Talos | `BHTEMPL` | 3 s, rich and bright |
| AR1010, Temple of Waukeen | `BHTEMPL` | 3 s, rich and bright |
| AR1008, Twisted Rune | `STONE0` | like a regular dungeon; the area has no dungeon flag |
| AR0700, Waukeen's Promenade | `CITY00` | just a hint |

All other dungeons use `STONE0` unless `SNDRESRF.2DA` says otherwise. Other area types stay dry for now.

BGEE has no entries for single areas yet. Every area flagged as a dungeon uses `STONE0`.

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

As far as I can tell, the game itself makes no use of these entries, so they do no harm without BGHall.

| Column | Meaning in BGHall |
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

The game loads `OpenAL32.dll` from its own folder. BGHall takes that place and passes everything on to OpenAL Soft (`soft_oal.dll`), which calculates the reverb in real time. No sound file is changed.

At startup, BGHall redirects three calls in memory. `Baldur.exe` on disk is not modified.

- `CSoundMixer::SetEnvironment` (two calls): the engine still calls it whenever an area is activated, but the function is an empty stub. BGHall reads the area and its type here.
- `CSoundImp::CreateBuffer` (one call): regular sounds get their OpenAL source here. BGHall sets the reverb level according to the channel. Music and movies take a different path and never pass through it.

The places are found by pattern search, not by fixed addresses.

## Known limits

- One environment per area. A narrow corridor and a large hall in the same area sound alike.
- No macOS, Linux, iOS or Android version.

## Reporting problems

Please attach `bghall.log` from the game folder and name your game version. The log shows which room each area uses and the channel of every sound.

## Building

The source is in `BGHall/source`. You need mingw-w64 and the `AL` header folder from OpenAL Soft 1.24.3; `build.sh` contains the command.

## Credits

- Author: Acifer. Developed with the help of Claude (Anthropic).
- [OpenAL Soft](https://openal-soft.org) 1.24.3, unmodified (LGPL)
- [EEex](https://github.com/Bubb13/EEex) by Bubb, whose engine research helped to find the right functions
- [IESDP](https://gibberlings3.github.io/iesdp)
- [WeiDU](https://github.com/WeiDUorg/weidu) (GPL)
- [Infinity Sounds](https://mods.shsforums.net/readmes/infinity-sounds/readme-infinitysounds.html), which restores EAX for the original BG2

BGHall itself is released under the MIT License. The licences of OpenAL Soft are in `BGHall/licences`. No files from Baldur's Gate are included.
