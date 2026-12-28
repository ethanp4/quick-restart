# QuickRestart

This mod enables quick restart functionality similar to osu!

By default, hold the pause button for 0.25 seconds to restart on solo play at either: gameplay, pause menu, immediately after failing.

The button and time are configurable in in-game mod settings

## Installing 

Download the .qmod and install via mbf

## Building

See requirements at [BSMG Wiki](https://bsmg.wiki/modding/quest/intro.html). This branch needs [QPM2](https://github.com/QuestPackageManager/QPM.CLI/releases/tag/bleeding2)

```sh
qpm2 ndk resolve -d
qpm2 restore
qpm2 qmod zip
```

## Credits

* [Metalit](https://github.com/Metalit), [Lauriethefish](https://github.com/Lauriethefish), [Fern](https://github.com/Fernthedev), [Bobby Shmurner](https://github.com/BobbyShmurner) for: [this template](https://github.com/Metalit/quest-mod-template)
* [Metalit](https://github.com/Metalit), [Sc2ad](https://github.com/Sc2ad), [zoller27osu](https://github.com/zoller27osu), [jakibaki](https://github.com/jakibaki) for: [beatsaber-hook](https://github.com/QuestPackageManager/beatsaber-hook)
* [Fern](https://github.com/Fernthedev) for: [QPM](https://github.com/QuestPackageManager/QPM.CLI), [bs-cordl](https://github.com/QuestPackageManager/bs-cordl), [paperlog](https://github.com/Fernthedev/paperlog)