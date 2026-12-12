# QuickRestart

This mod enables quick restart functionality similar to osu!

By default, hold the pause button for 0.25 seconds to restart on solo play at either: gameplay, pause menu, immediately after failing.

The button and time are configurable in in-game mod settings

## Installing 

Upload the .qmod for your version on mbf or

Download the release for your version and push via adb
`adb push libquickrestart.so /sdcard/ModData/com.beatgames.beatsaber/Modloader/mods/libquickrestart.so`

## Building

See requirements at [BSMG Wiki](https://bsmg.wiki/modding/quest/intro.html)

```sh
qpm ndk resolve
qpm restore
qpm qmod zip
```