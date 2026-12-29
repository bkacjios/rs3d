# Mods

A mod is a folder in `mods`, beside the game's `DATA` folder. The game loads every one it finds there; nothing has to be switched on.
Its files go by the names they have in the game's data (the editor's asset browser shows them):

```
mods\my_mod\data\imp_stuff\tiefighter_HMT   replaces the game's file imp_stuff/tiefighter_HMT
mods\my_mod\data\my_mod\ship_HMT            the game has no such file: it is added under this name
```

`data` is the group of the files, `data` or `data2`. Upper and lower case do not matter.

- To switch a mod off, put `_` in front of its folder's name, or take it out of `mods`.
- Where two mods have the same file, the one whose folder comes first in the alphabet wins. `rogue_re.log` says which files were taken
  and which were not.
- `-mod <name>` loads only that mod, also one with `_` in front; `-nomods` loads none.
- The editor saves into `mods\editor`, so the game shows what was saved there. The editor itself uses only the mod it edits.
- A whole archive (`DATA.HDR` and `DATA.DAT` in the mod's folder, File > Export archive in the editor) stands for all of the game's data.
  It is used with `-mod <name>` only.

An added file does nothing by itself yet: something has to ask for it by its name. Ships from a file in a mod are planned.

Give away only what you made yourself. The game's own files, also changed ones, are copyrighted.
