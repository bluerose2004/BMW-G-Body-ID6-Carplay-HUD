# CarPlay HUD for BMW G-body cars with iDrive 6 (CPA_own v4.5)

[한국어](README.md) · **English**

A personal project that draws iPhone CarPlay directions (TMAP and others) as pictures on BMW's factory windscreen head-up display.

![Mini map mode with a speed camera ahead](docs/images/minimap-highway.png)

*The road in the background is an illustration. The HUD screens in this document are examples drawn by the program itself; the map and place names are made up.*

**[Try the simulator](https://claude.ai/artifact/N3orWunukXBsxB4qgvRgpy)** (in Korean) · [Features](#features) · [First install](#first-install) · [Go back a version](#go-back-to-the-version-before) · [Remove](#remove) · [Detailed install guide](docs/install/INSTALL.md#english) · [Changes](CHANGELOG.md) (in Korean) · [Credits and licence](NOTICE)

> **If you are outside Korea**
>
> - **The road data covers South Korea only.** The mini map, and the overpasses, underpasses and tunnels taken from the map, do not work elsewhere.
> - **Words on the HUD are in Korean**, such as "다음" (next), "잔여" (time left) and "평균" (average). The settings menu also has English text.
> - The program was made and tested with TMAP in Korea. Other CarPlay navigation apps may send less information.

> **If you use v4.4, please update to v4.5.** In v4.4, one start that ended within 30 seconds switched off everything drawn from the car's own data (gear, reversing view, speed) until the next install. v4.5 switches it back on by itself.

## Features

### Three kinds of guidance

Choose the usual, AR or mini map mode, separately for directions and for driving without a route. Lanes, street names, the song title, and the time and distance left can be shown too.

<img src="docs/images/en/feature-modes.png" width="720" alt="Usual, AR and mini map modes, and the screen without a route">

### Mini map

Keep the map on all the time, or stay in the usual or AR mode and switch to the map only from 150 m before a turn or 300 m before the destination.

<img src="docs/images/en/feature-minimap.png" width="720" alt="The mini map at a turn, a speed camera, a motorway exit and the destination">

### The road as it is

<img src="docs/images/en/feature-roads.png" width="720" alt="Overpass, underpass, tunnel, interchange exit, toll gate, and the road beside an overpass">

### Speed cameras and limits

<img src="docs/images/en/feature-cameras.png" width="720" alt="Speed camera, slow down and average speed zone screens">

### Sport gauges and parking

<img src="docs/images/en/feature-drive.png" width="720" alt="Sport, Sport Plus, reverse and forward parking screens">

### Managed from the menu

After the first install, you can update from USB, go back a version, save logs, restart and remove the program from the car's menu.

<img src="docs/images/en/feature-manage.png" width="720" alt="The update and removal menus">

## Supported cars

**It can be installed on any G-body car with iDrive 6 (NBT EVO)**, such as a G30, G31, G32, G11, G12, G01 or G02 that came with iDrive 6.

| You need | Note |
|---|---|
| iDrive 6 | iDrive 7 and later do not work |
| Factory windscreen HUD | This is where the directions appear |
| CarPlay | It must already work in the car |
| iPhone | Directions from Android Auto are not shown |

F-body cars and MINI are not supported.

> It was developed and tested on one car, a G30 530i. Other G-body cars work the same way, but none has been confirmed yet, so always run the **check** in the install steps first. If you try it, please report your model and the result in Issues.

## First install

Only the first install needs a cable. After that, a USB stick is enough for updates.

### 1. What you need

- The car parked with the ignition on (do not switch it off until the install is finished)
- An ENET cable (from the car's OBD port to the computer)
- A computer, or a phone with an SSH app
- A USB stick formatted as FAT32 (when installing from Windows or a phone)
- **SSH must be open on the head unit.** On most cars it is closed. How to open it is not covered here; ask a BMW coding shop or community first.

### 2. Download

Get the zip of the newest release from [Releases](https://github.com/bluerose2004/BMW-G-Body-ID6-Carplay-HUD/releases) and unzip it. You get a folder with the version in its name, such as `CPA_own_v4.5`. Use the name of the version you downloaded in the steps below.

### 3. Install

**Mac or Linux:** connect the cable and run this in the folder where you unzipped it.

```bash
cd CPA_own_v4.5
sh carplay-advanced.sh install --hud --dry-run    # only checks, changes nothing
sh carplay-advanced.sh install --hud              # install if the check found no problem
sh carplay-advanced.sh restart                    # restart the head unit
```

**Windows or a phone:** copy the `CPA_own_v4.5` folder to the top of the USB stick, plug it into the car, and install over SSH. Follow [way 2 in the install guide](docs/install/INSTALL.md#way-2-usb-stick-and-ssh-an-ssh-app-on-a-phone-or-windows) step by step.

If the check reports an error, do not install. Post the message in Issues.

### 4. Check that it works

1. When the head unit is back on, connect CarPlay on the iPhone.
2. Set a destination in your navigation app and start the directions.
3. If the directions appear on the windscreen HUD, you are done.

The settings are in iDrive under **Media/Radio → CarPlay Advanced Settings**. The mini map is off at first: choose **Mini map mode** in `Setup → Guidance modes → Directions`.

<img src="docs/images/en/menu.png" width="480" alt="Choosing the guidance mode">

## Update

Put the `CPA_own_v…` folder at the top of a USB stick and press **Install update from USB** in the menu. Delete any older folder from the stick first.

Coming from another program, name the folder like this:

| You use now | Folder name |
|---|---|
| CPA_own, or [PirouetteFlip's version](https://github.com/PirouetteFlip/bmw-evo-id6-carplay-advanced-6wb) (HUD-only install) | Leave it as `CPA_own_v4.5` |
| [NEXTHUD](https://github.com/G30-ID6/NEXTHUD) (for iPhone) | Rename it to `nbtevo-carplay-advanced` |
| [NEXTHUD-AA](https://github.com/sunyruru/nexthud-aa) (for Android Auto) | Cannot be updated from USB |

Updating from another program was tested on a PC, not yet in a real car.

## Go back to the version before

From v4.4. If an update causes trouble, you can return to the version you used just before it, without a USB stick.

1. With the car standing and the ignition on, open `Setup → Common settings → Go back to the version before`.
2. Press **Go back and restart**. The head unit restarts by itself after 1 to 2 minutes. Do not switch the ignition off until then.

- Your settings are kept. If it fails, the current version stays.
- If you came from NEXTHUD by USB, NEXTHUD and its settings come back.
- If there is no earlier version, as after a first install, nothing changes.
- This was tested on a PC, not yet in a real car.

## Remove

### From the menu (recommended)

No laptop needed. Do this parked, with the ignition on.

1. In iDrive, open **Media/Radio → CarPlay Advanced Settings**.
2. Go to `Setup → Common settings → Remove the program`.
3. Choose one of the two. Do not switch the ignition off until the head unit has restarted by itself.

| Menu | Result | To use it again |
|---|---|---|
| **Only switch the features off and restart** | Back to factory CarPlay. The menu and your settings stay | Install update from USB |
| **Remove it all and restart** | Deletes the program, settings, map, logs and backups. The menu goes too | Start again from [First install](#first-install) |

4. When it is back on, connect CarPlay and check that the factory screen appears.

### By cable (if the menu does not open)

**Mac or Linux:** connect the cable and run this in the folder you installed from.

```bash
cd CPA_own_v4.5
sh carplay-advanced.sh uninstall
sh carplay-advanced.sh restart
```

**Windows or a phone:** remove it over SSH, as described under [Uninstall in the install guide](docs/install/INSTALL.md#uninstall-back-to-stock). Removing by cable leaves a backup folder behind. It runs nothing, so you can leave it; the same guide explains how to delete it.

Factory system files are never overwritten, so after removal and a restart the car is as it was before the install.

## Please note

- This is unofficial software installed on your car's head unit. **There is no warranty, and you install and use it at your own risk.**
- Install and change settings only while parked. Real road signs and signals always come first.
- Debug logs can contain positions recorded by the factory navigation. Do not post logs in public places such as Issues.
- Some roads may be missing from the road data.

## Folders

| Folder | Contents |
|---|---|
| `src/` | Source code. The HUD pictures are in `pipdraw.h`, the mini map in `minimap.h` and `streets.h` |
| `plugin/` | The built files that go into the car, and the road data for South Korea (`roadkind.bin`) |
| `tools/` | Tools that make the road data, pictures and menus |
| `tests/` | Automatic tests: `python3 -m pytest tests` (as a user other than root; needs clang and ksh) |
| `docs/upstream/` | Original documents of the projects this is based on |

Build with `bash build.sh`; it needs clang and ld.lld. No BMW firmware or software is included.

## Credits and licence

This project is based on the work below. [NOTICE](NOTICE) lists the origin of each file.

- **nbtevo-carplay-advanced** (st1ng and contributors): the original base
- **[bmw-evo-id6-carplay-advanced-6wb](https://github.com/PirouetteFlip/bmw-evo-id6-carplay-advanced-6wb)** (PirouetteFlip): the version this project was modified from. Its G30 part is by 대구ll오사방
- **[NEXTHUD](https://github.com/G30-ID6/NEXTHUD)** (CopyLeftS) / NBT-AAD (nanaisu): the part that puts pictures on the HUD, and the signal used for HUD auto-recovery
- **[nexthud-aa](https://github.com/sunyruru/nexthud-aa)** (sunyruru): documents and ideas
- The AR, usual and mini map screens and the changes for the G30: 상허니

The program is licensed under **[PolyForm Noncommercial 1.0.0](LICENSE)**. Personal, noncommercial use only: **selling it or installing it for a fee is not allowed.** Keep LICENSE and NOTICE with any copy you share.

The road network in `plugin/roadkind.bin` was made from data © OpenStreetMap contributors, under the [ODbL 1.0](https://www.openstreetmap.org/copyright). In the car, the credit is shown on the HUD for 5 seconds after the start, and the licence is in `Setup → Common settings → Map data information`. The road types come from Korea's Standard Node-Link data (National Transport Information Center).

This is a personal project, not an official product, and is not affiliated with BMW, Apple or TMAP. Trademarks belong to their owners.
