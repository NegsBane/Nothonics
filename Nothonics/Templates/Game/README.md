# @TITLE@

A game made with Nothonics. It starts as a small one: roll the ball with WASD, the arrow keys or a gamepad and collect the coins.

- `Source/`: the game's code. It can change while the game runs: build `@NAME@Code`, and the game starts again with it by itself. To let it go on where it is instead, see `Runtime/GameModule.h`.
- `Assets/`: its pictures, sounds, levels and scripts. While the game runs, changes show at once: try `Levels/First.txt` and `Scripts/Coin.script`. The engine's `Docs/Scripting.md` tells what scripts can do.
- `Icon.png`: the icon of the program and its setup

| What | Command |
| --- | --- |
| Configure, once | `cmake --preset windows-debug` |
| Build | `cmake --build --preset windows-debug` |
| Build the code while the game runs | `cmake --build --preset windows-debug --target @NAME@Code` |
| Run | `%LOCALAPPDATA%\Nothonics\games\@NAME@\windows-debug\@NAME@.exe` |
| Edit scenes, and play them | `%LOCALAPPDATA%\Nothonics\games\@NAME@\windows-debug\@NAME@Editor.exe`: see the engine's `Docs/Editor.md` |
| See it in a browser | `cmake --preset web-debug`, then `cmake --build --preset web-debug --target @NAME@_serve` |
| Setup program for players | `cmake --preset windows-shipping`, then `cmake --build --preset windows-shipping --target @NAME@_package` |
| Files for a Web server | `cmake --preset web-shipping`, then `cmake --build --preset web-shipping --target @NAME@_package` |

In VS Code, F5 builds and runs the game.
