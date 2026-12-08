# Rewraithed

<img src="https://i.imgur.com/VXFqWWl.png"/> 

# Description

***Rewraithed*** is a work-in-progress PC port of Soul Reaver which aspires to eventually become a Deleted Scenes rendition of the game, featuring an extra "Uncut" mode where you'll get to experience the story closer to how it was originally envisioned with all planned reavers, glyphs, forges, boss fights, and more content that was excised from the game's development cycle, including the original ending. This will be achieved via performing extensive research into the aforementioned content, and by providing a competent software development kit with a full-featured level editor capable of modifying any aspect of the game world.

While the [decompilation](https://github.com/fmil95/soul-re) that this port is based on wasn't done with AI and is in fact one of the oldest matching decomps for PSX, this project uses coding agents under an *"AI is the shield, humans are the spear"* motto. In this case, AI is used to expedite the porting and SDK development processes in order to allow more time for testing and devising strategies for reinserting cut content into the game without disrupting gameplay balance and filling any necessary gaps along the way for the stuff that remained incomplete in the early console prototypes. 

The port works with the **1999-07-14** prototype and the **US retail** release of the game (pick one with Game Version in the launcher), for which you'll have to provide your own disc images: the prototype's in the `disc\proto` folder and the retail game's in `disc\retail`, next to the executables.

# Building

## Requirements

- Windows*
- Visual Studio 2022 with the "Desktop development with C++" workload
- CMake 3.24 or newer
- Python 3
- Git

*The port is currently available for Microsoft Windows only. Testers are required for a potential Linux version.

## Steps

Clone the repository with its submodules:

```
git clone --recursive https://github.com/fmil95/rewraithed.git
```

Configure a 32-bit build:

```
cmake -S . -B build -A Win32
```

Build:

```
cmake --build build --config Release
```

You can set the config parameter above to Debug instead of Release to compile an unoptimized binary. The executables are written to the `build/<config>` path. SDL2 and OpenAL Soft are downloaded automatically during configuration.
