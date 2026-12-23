# The editor

The editor shows and changes the scenes of a game, and plays them.

- [Starting it](#starting-it)
- [The window](#the-window)
- [Looking around](#looking-around)
- [Selecting and moving](#selecting-and-moving)
- [Objects](#objects)
- [The inspector](#the-inspector)
- [Assets](#assets)
- [Prefabs](#prefabs)
- [Playing](#playing)
- [The project](#the-project)
- [Cook and launch](#cook-and-launch)
- [All keys](#all-keys)
- [For the code of the game](#for-the-code-of-the-game)

## Starting it

There are two ways:

- **`NtEditor <asset folder> [scene]`** is for games that need no C++ of their own: scenes, scripts and the engine's components. For example, `NtEditor Sandbox/Assets Levels/Island.scene` opens the island of the Sandbox. If the folder does not exist, the editor makes it.
- **`<game>Editor`** is the same editor with the code of a game in it. It knows the game's components, and it plays the game itself. `nt_add_game(... EDITOR)` makes it; projects from the template have it already.

Without a scene, the editor opens the one from last time, then the project's first scene, then a new one.

## The window

The scene is in the middle. Around it are:

| Window | What it is for |
|---|---|
| Objects | Everything in the scene, as a tree |
| Inspector | What the selected object consists of |
| Assets | The files of the project |
| Console | Messages of the editor and the game, commands and console variables |
| Profiler | What takes how long. Under **Windows** |
| History | All steps, to go back to any of them. Under **Windows** |
| Project settings | Title, first scene, gravity and more. Under **Windows** |

Drag a window by its title or its tab to put it somewhere else: at a side, beside another one, or as a tab. The editor remembers the arrangement for each project. **Windows > Everything in its place** brings the first one back.

## Looking around

| Do this | To |
|---|---|
| Hold the right mouse button, with **W A S D**, **Q** and **E** | fly. **Shift** is faster, and the wheel sets the speed |
| **Alt** and the left button | go around what is in the middle |
| Middle button | move sideways |
| Wheel | come closer or go away |
| **F** | see all that is selected, or everything |

The toolbar switches between one, two and four views. Any view can look from above, from the front or from the right, without perspective (**View**, or the number keys 7, 1, 3 and 5).

Lamps, cameras, sounds and empty objects have no surface. They show as small signs that can be clicked.

## Selecting and moving

Click an object to select it. **Ctrl** or **Shift** adds more, and dragging over an empty place selects all in the box. The last one that was selected has the brighter outline; the inspector shows that one.

**W** moves, **E** rotates, **R** scales, and **Q** shows no arrows. Drag an arrow for one direction, a square for two, or the middle for all. **X** switches between the axes of the world and those of the object.

**Snap** moves in steps, and the field beside it sets their size. **Ctrl** while dragging turns it on or off for that moment. **Escape** while dragging puts everything back.

## Objects

Drag objects in the tree to change their order, or into another one to make them its children. They stay where they are in the world. The field at the top finds objects by name or by component.

A right click offers the rest: rename, duplicate, group, hide, lock and prefabs. Objects that are hidden are not in the game either. Those that are locked cannot be selected in the scene, which is good for the ground.

Every step can be undone, as often as you like.

## The inspector

It shows the place of an object and all its components. Drag a number to change it, or double-click it to type.

- **Add a component** lists all that the engine and the game have.
- Files are chosen from a list, or dragged there from the assets.
- Other objects are chosen in the same way, or dragged from the tree.
- Scripts show their `prop` lines, so each object can have its own values.
- **Edit as text** shows a component as it is in the file.

## Assets

Drag a file into the scene to place it:

| File | What happens |
|---|---|
| Models, prefabs | They stand where the mouse is |
| Pictures, sounds, terrain | A new object with them |
| Scripts, collision shapes | They go to the object under the mouse; without one, to a new object |
| Materials | They go to the object under the mouse |
| Scenes | An object with everything of that scene in it |

Files from the Windows Explorer can be dropped into the window. They are copied into the folder that the asset window shows.

Changes made by other programs show at once. A double click opens scenes and prefabs here, and all other files in the program that Windows has for them.

## Prefabs

A prefab is an object with all that is in it, as a file, for things that are used many times. **Make a prefab** saves the selected object as one, and the object becomes the first use of it. Dragging the file into scenes makes more.

A change of the prefab shows in all of them. What an object has that is different from its prefab stays its own. **Unpack the prefab** turns it into ordinary objects.

## Playing

**F5** plays the scene as it is at that moment, saved or not. The game gets its own copy, so nothing that happens in it changes the scene.

A scene without a camera is seen from where you looked at it.

Click into the picture and the game gets the keys; click beside it and the editor has them again. **F6** lets the game stand still, **F7** goes on by one frame, and **F5** ends it. Scripts, materials and other files can change while it runs.

## The project

`Project.settings` in the asset folder holds what is the same for the whole game: its title, first scene, window, steps per second and gravity. The window **Project settings** writes it, and `runGame` reads it, so there is nothing to compile.

## Cook and launch

**File > Cook and launch** packs all assets as they will be on the players' computers, and starts the game from the package. It is the way to find files that are missing or damaged. Save the scene first: the package holds what is in the files.

To make a setup program or a Web page for players, build the target `<game>_package`.

## All keys

| Key | |
|---|---|
| **Q**, **W**, **E**, **R** | Select, move, rotate, scale |
| **X** | Axes of the world or of the object |
| **F** | See the selection |
| **G** | Grid |
| **H** | Hide or show |
| **F2** | Rename |
| **Delete** | Delete |
| **Ctrl+Z**, **Ctrl+Y** or **Ctrl+Shift+Z** | Undo, redo |
| **Ctrl+C**, **Ctrl+X**, **Ctrl+V**, **Ctrl+D** | Copy, cut, paste, duplicate |
| **Ctrl+G** | Group |
| **Ctrl+A**, **Escape** | Select all, nothing |
| **Ctrl+N**, **Ctrl+O** | New scene, open |
| **Ctrl+S**, **Ctrl+Shift+S** | Save, save as |
| **F5**, **F6**, **F7** | Play or stop, pause, one frame |
| **7**, **1**, **3**, **5** on the number pad | From above, from the front, from the right, perspective |

Copied objects are text, in the format of scene files.

## For the code of the game

```cmake
nt_add_game(MyGame
    HOST Source/Main.cpp
    SOURCES Source/MyGame.cpp
    ASSETS Assets
    EDITOR)
```

One of the sources has `NT_GAME(MyGame)`. Then:

```cpp
struct MyGame : runtime::Game {
    // The editor asks for these too, so that it can show and change them
    void onTypes(runtime::ComponentTypes& types) override { types.add<Door>("Door", &describeDoor); }

    bool onStart(runtime::Engine& engine) override {
        // The editor plays the scene that is open; otherwise startScene is empty
        engine.levels().change(startScene.empty() ? "Levels/First.scene" : startScene.view());
        return true;
    }
};
```

While scenes are edited, nothing moves: physics, scripts, animations and the systems of the game do not run.

A game without C++ needs no class at all. `runtime::SceneGame` opens the first scene of the project settings, and scripts do the rest.
