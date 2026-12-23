# The editor

The editor shows and changes the scenes of a game, and plays them.

- [Starting it](#starting-it)
- [The window](#the-window)
- [Looking around](#looking-around)
- [Selecting and moving](#selecting-and-moving)
- [Objects](#objects)
- [The inspector](#the-inspector)
- [Assets](#assets)
- [Models](#models)
- [Terrain](#terrain)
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

Changes made by other programs show at once. A double click opens scenes, prefabs and `.model` files here, and all other files in the program that Windows has for them.

## Models

**File > Model** makes a new model, a cube to begin with. A double click on a `.model` file in the asset browser opens one. It gets a tab beside that of the scene, and the inspector shows its tools. Files from other programs (`.glb`, `.gltf`, `.obj`) stay as they are and open in the program that belongs to them.

**1**, **2** and **3** choose whether vertices, edges or faces are selected. What was selected stays, as far as it can. A double click selects a whole loop of edges, or the whole part. The arrows and rings move, turn and scale what is selected; with **Shift**, faces and the edges of holes are pulled out instead, which makes new walls.

Each tool works with useful numbers at once. Its settings then appear at the top of the inspector, and changing them does the same step over again.

| Tool | Does |
|---|---|
| Shapes | Adds a box, sphere, cylinder, cone, torus, capsule or plane |
| Extrude (**Ctrl+E**) | Pulls out faces, or edges at a hole |
| Inset (**I**) | Makes a smaller face in each |
| Bevel (**Ctrl+B**) | Takes the sharpness off edges |
| Cut a loop (**Ctrl+R**) | Cuts all around, across the selected edge |
| Bridge (**B**) | Joins two faces, or two holes |
| Fill (**P**) | Closes a hole, or makes a face between vertices |
| Merge (**M**), Weld | One vertex of all that are selected, or of all that are at the same place |
| Dissolve (**Shift+Delete**) | Makes one face of two |
| Combine | The selected part with the others: together, cut out of them, or what both share |
| Mirror, Subdivide, Origin | Adds the other half; makes the model finer; puts it on the ground |

- **Subdivisions** make the model in the game finer and rounder, while one still works on the few faces that it is made from. The lines show those.
- **Materials:** each has a `.material` file, or a color of its own. "Give it to the selected faces" assigns it.
- **Texture coordinates (U)** opens a window with the picture of the material. "Unwrap" lays the faces out flat. A click takes a corner or a whole part, and dragging moves it, turns it with **Ctrl** or scales it with **Shift**.
- **Red lines** are edges with a face on one side only. Combining needs parts without them.
- **Export as .glb** is for other programs. The game takes the `.model` file itself, and the cooker packs it like any other model.

Saving changes the model in all scenes at once.

## Terrain

**File > Terrain** makes new land, flat to begin with. A double click on a `.terrain` file opens one. It gets a tab of its own, and its tools are in the inspector, in five groups. **1** to **5** change between them.

**1 Land** is for all of it at once.

- **Size:** how many samples there are along each side, and how long the sides are. More land is added all around, or what is there is stretched.
- **Begin with** hills, mountains, an island, dunes or canyons. Then change the noise that they are made of, let the land fall into the sea, or let rain and slides wear it down. This runs in the background, and what was sculpted by hand stays on top of it.
- **Heights from a picture** takes a heightmap from another program (`.png`, `.pgm`, or raw `.r16` and `.r32`), and writes one.

**2 Shape** has the brushes. Hold the left button and drag. **[** and **]** change the size of a brush, **Shift+[** and **Shift+]** its strength. Any brush smooths while **Shift** is held.

| Brush | Does | With **Ctrl** |
|---|---|---|
| Raise | Raises the ground | Lowers it |
| Smooth | Evens it out | |
| Flatten | Brings it to the height where one begins, or to a given one | |
| Roughen | Adds bumps | The other way round |
| Weather | Lets slide what is too steep | |
| Stamp | Puts down a hill, crater, table mountain, ridge or picture, which moves until the button is released | Downward |
| Hole | Takes the ground away, for caves | Closes the hole |

**3 Ground** has up to four layers, such as grass, dirt and rock. Each has a color, pictures, and rules for where it is by itself: at some heights, or where it is steep. Drag on the land to paint the selected layer. From then on, the land keeps what is painted, and "By the rules again" forgets it.

**4 Plants** are grass, or any model many times: trees, stones, fences. Rules say how many there are, on which ground and how steep. They grow everywhere that the rules allow. With "Nowhere" they grow only where you paint them; **Ctrl** takes them away. The game grows them around the camera, and gives those with a collider one everywhere.

**5 Paths** are roads and rivers. Make a new one, then click on the land to set its points. Points can be dragged; a click on the line adds one between two, and **Delete** removes the selected one. The ground follows at once, and it comes back when the path moves on. Roads can be painted with a layer, or have a material as a surface. A river digs its bed and always flows down.

Saving writes the `.terrain` file, which is text, and pictures beside it whose names begin with `_`: heights, painted layers, holes and plants. The cooker packs all of them into one. Pictures that you made yourself are never written over.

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
| **Ctrl+W** | Close the tab |
| **F5**, **F6**, **F7** | Play or stop, pause, one frame |
| **7**, **1**, **3**, **5** on the number pad | From above, from the front, from the right, perspective |

Copied objects are text, in the format of scene files.

In models:

| Key | Does |
|---|---|
| **1**, **2**, **3** | Vertices, edges, faces |
| **L** | Selects all that is connected |
| **Alt+L**, **Shift+Alt+L** | The loop of the edge, and the ring beside it |
| **.**, **,** | More around the selection, less |
| **Ctrl+I** | What is not selected |
| **Z** | See through the model, and select what is behind |
| **U** | Texture coordinates |

In terrain:

| Key | Does |
|---|---|
| **1** to **5** | Land, shape, ground, plants, paths |
| **[**, **]** | A smaller brush, a larger one |
| **Shift+[**, **Shift+]** | A weaker brush, a stronger one |
| **Shift** and the left button | Smooths, with any brush |
| **Ctrl** and the left button | Does the opposite: lowers, closes holes, takes plants away |
| **Delete**, **Escape** | Removes the selected point or path; selects nothing |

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
