# syan's Better UX

Small comforts from the newer Souls games for Bloodborne 1.09 on PC, for the native port **bbport** and for [**syan's Better Co-op**](https://github.com/erik-bobinski/syans-Better-Co-op) (BBSC). One file with five features, and each has its own switch in the launcher: use all of them or only the ones you like.

## What it does

**Free Lock-On Sprint.** Sprint in any direction while locked on, as in Dark Souls 3 and Elden Ring. The original only sprints towards the target; every other direction is a slower sideways or backward run. The camera stays on the target, attacks and shots out of the sprint still go at it, and a tap of the dodge button is still a sidestep.

![Sprinting sideways and away while locked on](images/free-sprint.png)

**Next Item Preview.** A small box next to the current quick item shows what D-pad down switches to. Status effect icons move over to make room.

![Next item preview](images/next-item.png)

**Hold for First Item.** Hold D-pad down for about half a second to return to the first quick item.

**Discard Selected.** Mark items across all inventory tabs and discard them together, after a Yes/No question. Equipped and key items cannot be marked.

![Discard Selected](images/discard-selected.png)

**Recent Items.** A first inventory tab with the last 100 different items you picked up, bought, were given or traded, newest on top. It appears after the first item you get with the mod on.

![Recent Items tab](images/recent-items.png)

## Install

1. Download the zip from [Releases](https://github.com/erik-bobinski/bloodborne-syans-better-ux/releases/latest) and unzip it.
2. Put `syan's Better UX.xml` into the port's `patches` folder. **Coming from 1.2 or older: delete `Better Menus.xml` there**, the two must not be used together.
3. In the launcher, under Mods & patches > Third-party patches, all five features are listed and switched on. Switch off what you do not want.
4. Start the game. Changes apply at the next start.

To remove it, delete the file.

## Good to know

- The Recent Items list is kept in the character's save, in 1024 bytes at its end that the game does not use. The save still loads without the mod; the list then starts anew.
- A feature that is switched off leaves nothing of itself in the game.
- Everything works in co-op with Better Co-op, item trading and the free sprint included. Your partners do not need the mod: they see you run, turn and attack as usual.
- Sprinting straight at the target, a tap still jumps, as in the original. Mods that put the jump on L3 work: the jump goes where you were running.
- The normal bbport turns third-party patches off for online play and its own co-op.
- It adds to the menu files the game loads, so it works together with mods that change the HUD or the item lists.
- The new texts are English in every language.

Tested with bbport 1.9.9 and Better Co-op, at 60 and 90 FPS.

## Build

`src/build.py` compiles the code and writes the patch file. It needs Python 3, clang and lld from [MSYS2](https://www.msys2.org) in `C:\msys64\clang64`, and a bbport folder that has started the game once: it reads the port's own scripts and your copy of the game from there.

```
python src/build.py C:/bbport-windows out
```

It checks that every place it changes holds the original 1.09 bytes and that nothing overlaps bbport's own patches.

`src/test_switches.py BBPORT_FOLDER PATCH_FILE` puts all 32 mixes of the switches together with the launcher's own code and checks that each is complete.

`src/test_movies.py BBPORT_FOLDER GAME_FOLDER` runs the menu file changes on every menu file of your game (needs `pip install unicorn`).

| File | What it is |
|---|---|
| `src/sprint.c`, `sprint.s`, `sprint.ld` | the free sprint, a block of code of its own |
| `src/menus.c` | the four menu features |
| `src/switches.h` | how a menu feature knows that it is switched on |
| `src/movies.c` | changes the menu files while the game loads them |
| `src/stubs.s` | the entry points from the game's code |
| `src/game.ld` | addresses in the 1.09 game program |

No game files are included.

## License

[MIT](LICENSE)
