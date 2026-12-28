# syan's Better UX for Bloodborne

A small menu mod for Bloodborne 1.09 on PC, for the native port **bbport** and for [**syan's Better Co-op**](https://github.com/erik-bobinski/syans-Better-Co-op) (BBSC). One file, on and off with a tick in the launcher, where it is called **Better Menus**.

## What it does

**Next item preview.** A small box next to the current quick item shows what D-pad down switches to. Status effect icons move over to make room.

![Next item preview](images/next-item.png)

**Back to the first item.** Hold D-pad down for about half a second to return to the first quick item.

**Discard Selected.** Mark items across all inventory tabs and discard them together, after a Yes/No question. Equipped and key items cannot be marked.

![Discard Selected](images/discard-selected.png)

**Recent Items.** A first inventory tab with the last 100 different items you picked up, bought, were given or traded, newest on top. It appears after the first item you get with the mod on.

![Recent Items tab](images/recent-items.png)

## Install

1. Download the zip from [Releases](https://github.com/erik-bobinski/bloodborne-syans-better-ux/releases/latest) and unzip it.
2. Put `Better Menus.xml` into the port's `patches` folder.
3. In the launcher, tick **Better Menus** under Mods & patches > Third-party patches.
4. Start the game.

To remove it, delete the file.

## Good to know

- The Recent Items list is kept in the character's save, in 1024 bytes at its end that the game does not use. The save still loads without the mod; the list then starts anew.
- It works in co-op with Better Co-op, item trading included. Your partners do not need it. Version 1.0 switches trading off there, so use 1.1 or later.
- The normal bbport turns third-party patches off for online play and its own co-op.
- It adds to the menu files the game loads, so it works together with mods that change the HUD or the item lists.
- The new texts are English in every language.

Tested with bbport 1.9.9 and Better Co-op 1.6.5.

## Build

`src/build.py` compiles the code and writes the patch file. It needs Python 3, clang and lld from [MSYS2](https://www.msys2.org) in `C:\msys64\clang64`, and a bbport folder that has started the game once: it reads the port's own scripts and your copy of the game from there.

```
python src/build.py C:/bbport-windows out
```

It checks that every place it changes holds the original 1.09 bytes and that nothing overlaps bbport's own patches.

`src/test_movies.py BBPORT_FOLDER GAME_FOLDER` runs the menu file changes on every menu file of your game (needs `pip install unicorn`).

| File | What it is |
|---|---|
| `src/better_menus.c` | the four features |
| `src/movies.c` | changes the menu files while the game loads them |
| `src/stubs.s` | the entry points from the game's code |
| `src/game.ld` | addresses in the 1.09 game program |

No game files are included.

## License

[MIT](LICENSE)
