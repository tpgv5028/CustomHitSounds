# Custom Hit Sounds (Beat Saber 1.45.3, Quest 3S)

## Status: source release, not yet compiled or tested on a headset

There is **no `.qmod` in this package yet**. The Quest binary needs Android NDK 29 and the qpm
dependencies, which were not available where this was written. The build recipe below makes the
`.qmod`. The Quest-side code (`src/quest/`) has never been compiled, so the first build may report
errors. Send the full build log back to get them fixed.

## Build the qmod

### Option A: GitHub (nothing to install)
1. Create a repository on github.com and upload everything in this folder, **including the hidden `.github` folder**.
   (Git or GitHub Desktop keeps it; dragging files into the web page may skip it.)
2. Open the **Actions** tab, choose **Build qmod**, press **Run workflow** (it also runs on every push).
3. When it is green, download the **CustomHitSounds-qmod** artifact and unzip it. Inside is `CustomHitSounds.qmod`.
4. If it is red, open the failed step and copy the log.

### Option B: Windows PC
Install Git, CMake, Ninja, PowerShell 7 and [QPM](https://github.com/QuestPackageManager/QPM.CLI), then in this folder:

    qpm restore
    qpm ndk resolve -d
    qpm qmod zip
    python scripts/check_qmod.py CustomHitSounds.qmod

## Install on Quest 3S
1. Turn on developer mode for the headset (Meta Horizon phone app) and allow USB debugging.
2. Connect it to the PC with USB-C and open https://mbf.bsquest.xyz in Chrome or Edge.
3. Let ModsBeforeFriday patch Beat Saber to **1.45.3** and install the core mods.
4. Drag `CustomHitSounds.qmod` into the page (or use **Upload Files**) and check that it and BSML are enabled.
5. Start the game, then open the game's **Settings**, find the mod settings section that BSML adds, and choose **Custom Hit Sounds**.

Remove or disable other mods that change hit sounds (for example QuestSounds hit sounds) while using this one.

## Using it
- **Custom sounds** toggle: ON replaces the block hit sound, OFF is the original game.
- Eight built-in sounds: Soft Future Click, Digital Laser, Metallic Impact, Electronic Pop, Retro Arcade Hit,
  Energy Burst, Robotic Click, Deep Sci-Fi Impact. **Play** previews, **Select** chooses.
- **Volume** slider: 0 to 100 %.
- **Import Sounds**: browse headset storage (starts in Download), preview, import.
- Imported sounds can be renamed or deleted (press Delete twice).
- Settings are saved to `settings.cfg` in the mod folder.

## Where the sounds live

    /sdcard/ModData/com.beatgames.beatsaber/Mods/CustomHitSounds/Sounds/     your sounds
    /sdcard/ModData/com.beatgames.beatsaber/Mods/CustomHitSounds/BuiltIn/    the eight built-ins

## Copy sounds from a Windows PC over USB
1. Connect the Quest 3S with a USB-C data cable.
2. In the headset, accept the prompt to allow access to files/data.
3. In File Explorer open **This PC > Quest 3S > Internal shared storage > ModData > com.beatgames.beatsaber > Mods > CustomHitSounds > Sounds**.
   The folder appears after the game has started once with the mod.
4. Copy your `.ogg` files there.
5. They show up when you open the menu, or within about 3 seconds if it is open. No reinstall needed.

## Which files work
OGG **Vorbis**, mono or stereo, at most 5 seconds and 5 MB. Opus, MP3 and WAV are rejected.
Convert with Audacity (Export > OGG Vorbis) or `ffmpeg -i in.wav -c:a libvorbis out.ogg`.
For the tightest feel, trim silence from the start of the file.

## How it behaves
- Your sound plays **at the moment of a good cut**. The original game sound is timed ahead of the block instead,
  so the feel differs: there is a small audio delay (not yet measured) and no sound before the cut.
- Missed blocks are silent while the mod is on.
- Bad cuts (wrong colour, wrong direction, too soon) and bombs keep the game's own sounds.
- Two blocks cut within 8 ms play one sound, not two stacked.
- If the selected file is missing, invalid or not yet loaded, the original sound is used.
- Previews made before your first song of a session may be louder than in game.

## Troubleshooting
| Problem | Try |
|---|---|
| No "Custom Hit Sounds" entry | Check in MBF that the game is 1.45.3 and that this mod and BSML are enabled. |
| Original sound still plays | Check the toggle is ON and the menu does not say the selected sound is missing. |
| Silence on cuts | Raise the mod volume and the game's own effects volume. |
| A file is listed in red | The text beside it says why. If it says incomplete, wait for the copy to finish. |
| USB folder not visible in Windows | Start the game once, reconnect, accept the headset prompt, try another cable. |
| Import screen cannot open a folder | The patched game lacks storage access; copy over USB instead. |
| Game crashes | Disable the mod in MBF to confirm it is the cause, then export a log from MBF and send it. |

## Test checklist (all still to be done on a headset)
- [ ] Mod loads on 1.45.3 and the menu opens
- [ ] A good cut plays the custom sound and no original underneath (include double blocks, sliders, chains)
- [ ] OFF restores the original sound
- [ ] All 8 built-ins preview and play in a song
- [ ] Import from Download works; a USB-copied file appears
- [ ] Rename and delete work, keyboard included
- [ ] Volume changes preview and in-game loudness
- [ ] Settings survive a game restart and a headset restart
- [ ] Menu music, UI clicks, bombs, walls and bad cuts sound normal
- [ ] Menu layout is readable and nothing overlaps
- [ ] Cut-to-sound delay feels acceptable

## What has been tested
On Linux only: `bash tests/run_tests.sh` runs the checks on OGG validation, import, rename, delete, folder
scanning, settings persistence and the sound files. Game class names and hook signatures were read from
bs-cordl `version/v4503_0_0`, and menu calls from BSML `0.6.7` source. That is reading, not compiling.

## Layout
    sounds/           eight original OGG files (regenerate: python3 tools/generate_sounds.py)
    src/core/         library, validation, settings (no game dependencies)
    src/quest/        audio playback, hooks, menu, entry point
    qpm.json          dependencies     mod.template.json   qmod manifest template
