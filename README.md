# Open Leonida Modified

A complete in-game menu for **Miami Simulator 6** story mode on a jailbroken PS5, based on
[OpenLeonidaMenu](https://github.com/jamesst20/OpenLeonidaMenu). It loads into the running game and
draws its menu with the game's own fonts and icons.

| Main Menu | Fitness & Relationship | VI Emotes |
| :---: | :---: | :---: |
| ![Main Menu](menu/docs/main-menu.jpg) | ![Fitness and relationship](menu/docs/fitness-relationship.jpg) | ![VI Emotes](menu/docs/vi-emotes.jpg) |

- **Menu Version:** `v1.0.0`
- **Supported PS5 Firmware:** `14.xx`
- **Supported Title IDs:** `PPSA01547` and `PPSA38500`
- **Supported Game Versions:** `01.002.001`, `01.003.001`, and `01.003.002`
  - **VI Emotes** pose hooks are supported on `01.003.001` and `01.003.002`.
- **License:** MIT, see `LICENSE`.

> For your own console and game, in single player only. Back up your story save first: some options, such as cash and
> stats, change things that the game saves.

## What is in it

| Menu | What it does |
|---|---|
| Self | God mode, health, consumables, movement, flying, abilities, forcefield, body and face shape, outfits and other characters |
| VI Emotes | 157 emotes, paged wheel (`R3 + D-pad Down`), music, Party Mode, Conga Line and Group emotes |
| Stats | Cash, bank, relationship, and the profile and fitness of Jason and Lucia |
| Wanted Level | Set, clear or freeze the wanted level, and what the police do |
| Vehicle | Spawn vehicles, also with the game's ready-made looks; customize them like in a garage, with the parts that fit, and save them; paint, handling, driving, protection, towing |
| Teleport | The waypoint, many places, hidden maps, and your own saved locations |
| Weapon | Give weapons, ammo, aimbot, special bullets and fun guns |
| World | Weather, time, gravity, traffic, chaos and zombies |
| Object Spooner | Place objects, people and animals |
| Bodyguard | Guards with formations and weapons, attackers and pets |
| Animations, Particles | Play animations and effects |
| Misc | HUD, camera and screen effects |
| Settings | Themes, own colours and fonts, size and position of the menu, what it shows, hotkeys, the quick wheel, and the buttons that open it |

Long lists such as vehicles and weapons show a picture of what you are about to choose.

## Controls

| Button | What it does |
|---|---|
| R3 + D-pad Right | Open or close the menu |
| R3 + D-pad Left | The quick wheel, while D-pad Left is held: point with the right stick, then let go of D-pad Left (Circle: use nothing) |
| R3 + D-pad Down | Open the VI-Emotes radial wheel — L1/R1 changes pages, Triangle toggles Party Mode, Square stops |
| D-pad Up / Down | Move |
| D-pad Left / Right | Change a value |
| Cross | Choose |
| Circle | Go back |
| Triangle | Put the row on the quick wheel, or take it off |
| L1 / R1 | The next or previous entry of the main menu, with *Settings > Layout > Menu style > Categories* |
| R3 | Search: type a word, and see the rows with it from the shown page and those below it |

The game keeps the sticks and all other buttons, so you can walk and drive while the menu is open.

## VI-Emotes Setup (Required)

The **VI Emotes** menu is a PS5 port of [VI-Emotes](https://github.com/skicarver522/VI-Emotes) (157 emotes, radial wheel with PNG icons, intro + loop music, Party Mode, Conga Line, and all 15 Group/Squad emotes with 3D hand contact IK).

![VI Emotes Wheel](menu/docs/emote-wheel.jpg)

**Assets are not bundled in this repository.** Before using VI Emotes, you must copy the assets onto your PS5:

1. Download the `v2.0.1` release assets directly from the [VI-Emotes v2.0.1 Release](https://github.com/skicarver522/VI-Emotes/releases/tag/v2.0.1).
2. Extract the archive and copy the `poses/` and `rdr/` folders onto your PS5 via FTP into `/data/openleonida/vi_emotes/`:
   ```text
   /data/openleonida/vi_emotes/
   ├── poses/    # .vian animation clips
   └── rdr/      # one subfolder per emote (icon.png and audio files)
   ```
   *(The `UI/` folder from the PC release is not needed on PS5.)*

   ![FTP folder layout for /data/openleonida/vi_emotes](menu/docs/vi-emotes-ftp.png)
3. Load into story mode and open **VI Emotes → Status → Assets** to confirm it says `Ready (157 emotes)`.

> If `/data/openleonida/vi_emotes/` is missing, the menu will **not** install the pose hooks or crash — opening the emote wheel, browsing, or picking an emote will simply show a message telling you to copy the assets first.

### Notes
- **Music:** On your first emote on foot, the menu briefly spawns an invisible temporary `Primo` sedan to initialize the game's hidden radio stream (`0x3844b720`), then despawns it automatically and starts the music.
- **Party Mode & Conga Line:** Enable them under **VI Emotes → Party, Group & Conga**. Both toggles stay on across emote switches until you turn them off.
  - **Party Mode** syncs the closest nearby NPCs (evicting out-of-range NPCs automatically as you move around).
  - **Conga Line** lines up to 50 nearby NPCs behind you; switching emotes keeps them in place while starting the next emote.
- **Group / Squad Emotes:** Emotes like *Go Go Power Rangers*, *Bear Hug*, *High Five*, and *Fist Bump* recruit nearby NPCs into formation with synchronized roles and hand contact IK.

## Build

You need `clang`, `ld.lld`, `llvm-objcopy` and `llvm-nm` (LLVM), Python 3.9 or newer, and for the
payload the PS5 payload SDK in `/opt/ps5-payload-sdk` or wherever `PS5_PAYLOAD_SDK` points.

```sh
make                              # build/openleonida.elf, with debug information
make release                      # a build to give away, in build/release/
make deploy PS5_HOST=<address>    # build it and send it to the console, port 9021
make test                         # run the tests on your computer
make check                        # everything that must pass before a commit
make help                         # the other commands
```

On macOS, put Homebrew's LLVM on the path first: `export PATH="$PATH:/opt/homebrew/opt/llvm/bin"`.
`make check` also needs `clang-format`, `clang-tidy` and `ruff`.

You can send the payload before starting the game or while playing. A notification shows that it is
running. It waits for story mode, then the game shows which buttons open the menu: **R3 + D-pad Right**
unless changed in the settings. The log and settings are in `/data/openleonida/` on the console.

## Credits

- **Modified by:** ThePirateStoner
- **[OpenLeonidaMenu](https://github.com/jamesst20/OpenLeonidaMenu)** by James St-Pierre — base menu framework (MIT License)
- **[VI-Emotes](https://github.com/skicarver522/VI-Emotes)** by VI Emotes Contributors — emote catalog, pose engine concepts, and external assets (MIT License)
- **[LeonidaPro](https://github.com/xEsurient/LeonidaPro)** by xEsurient — ported features and extras
