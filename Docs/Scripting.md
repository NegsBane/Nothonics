# Scripting

Scripts say what the things in a game do. They are text files that end in `.script`, and they change while the game runs: save the file, and what uses it goes on with the new code.

- [A first script](#a-first-script)
- [The language](#the-language)
- [What the engine calls](#what-the-engine-calls)
- [Entities](#entities)
- [The game](#the-game)
- [Waiting](#waiting)
- [Several scripts](#several-scripts)
- [Saved games](#saved-games)
- [Changes while the game runs](#changes-while-the-game-runs)
- [Mistakes](#mistakes)
- [Lists of everything](#lists-of-everything)
- [From C++](#from-c)

## A first script

`Assets/Door.script`:

```
prop speed = 90        // degrees per second
prop key = ""          // the name of the key that opens it

let open = false

fn onEnter(other) {
    if open or other.name != "Player" { return }
    if key != "" and not game[key] {
        print("The door needs the {key} key")
        return
    }
    open = true
    playSound("@Sounds/Creak.wav", {position: self.worldPosition})
}

fn update(dt) {
    if open { self.rotation.y = approach(self.rotation.y, 90, speed * dt) }
}
```

An entity gets it with the component `Script`. In a scene or prefab:

```json
{"name": "Door", "components": {
    "Collider": {"shape": "Box", "halfExtents": [1, 1, 1], "trigger": true},
    "Script": {"script": "@Door.script", "properties": {"speed": 45, "key": "gold"}}
}}
```

Each entity has its own variables. `self` is the entity. What is declared with `prop` can be another value for each entity.

## The language

### Values

| Value | Examples |
|---|---|
| Nothing | `null` |
| Yes or no | `true`, `false` |
| Numbers | `12`, `0.5`, `1e6`, `0xFF` |
| Texts | `"Hello {name}, you have {coins + 1} coins"`, `"{height:2}"` with two decimals |
| Vectors | `vec(1, 2, 3)` with `.x`, `.y` and `.z` |
| Lists | `[1, 2, "three"]` |
| Maps | `{name: "Ada", "first name": 1}` |
| Functions | `fn(x) => x * 2` |
| Ranges | `0..10`: from 0 up to 10, without the 10 |

Only `null` and `false` count as no in conditions: `0` and `""` count as yes.

Vectors are copied, like numbers: a change to a copy does not change the other one. Lists and maps are shared; `copy()` makes another one.

### Variables and functions

```
let count = 0
let names = ["Ada", "Grace"]

fn greet(name, loud = false) {
    let text = "Hello {name}"
    return loud ? text.upper() : text
}
fn half(x) => x / 2                          // the short form
let isTall = fn(person) => person.height > 2   // a function is a value
```

Functions see the variables around them, and keep them.

### Conditions and loops

```
fn examples(list, prices) {
    if list.size == 0 { print("empty") }
    else if list.size > 100 { print("full") }
    else { print("fine") }

    for item in list { print(item) }
    for name, price in prices { print("{name}: {price}") }
    for i in 0..10 step 2 { print(i) }
    for i in 3..0 step -1 { print(i) }

    let n = 1
    while true {
        n *= 2
        if n < 10 { continue }
        break
    }
}
```

### Signs

| | |
|---|---|
| `+` `-` `*` `/` `%` | also with vectors; `+` joins texts too |
| `==` `!=` `<` `<=` `>` `>=` | |
| `and` `or` `not` | |
| `a ? b : c` | `b` if `a`, else `c` |
| `a ?? b` | `b` if `a` is null |
| `a?.name` | null if `a` is null, instead of an error |
| `=` `+=` `-=` `*=` `/=` `%=` | |
| `list[0]` `list[-1]` `map["key"]` | `-1` is the last one; `map.key` is the same as `map["key"]` |

A statement ends with its line. `//` begins a comment, and `/* */` encloses one. Angles are in degrees.

## What the engine calls

A script has those of these functions that it needs:

| Function | When |
|---|---|
| `start()` | once, before anything else, when all entities of the scene are there |
| `update(dt)` | every frame; `dt` are the seconds since the last one |
| `fixedUpdate(dt)` | before every step of the physics, always with the same `dt`: for forces and speeds |
| `lateUpdate(dt)` | after animations and movement of this frame: for cameras |
| `stop()` | when the entity or its script goes |
| `onHit(other, hit)` | it has touched another body; `hit` has `position`, `normal` (toward the other) and `impulse` |
| `onPart(other)` | they no longer touch |
| `onEnter(other)`, `onExit(other)` | a body is inside a trigger, or no longer; both sides get it |
| `onArrive()`, `onUnreachable()` | an entity with a `NavAgent` is at its goal, or there is no way |
| `onAnimation(name, value)` | an event in an animation |
| `onClick(id)`, `onChange(id, value)` | a button, or a slider or toggle, in the entity's `Layout` |
| `onLevel(path)` | another level is shown |
| `loaded()` | instead of `start()`, when a saved game brings the entity back |
| `reloaded()` | the file has changed |

While the game is paused, only `onClick` and `onChange` are called. A script whose component has `"always": true` also gets `update`, for menus.

## Entities

```
fn start() {
    let lamp = self.child("Lamp")
    lamp.Light.intensity = 200
    lamp.position.y += 0.5

    let box = create({
        name: "Box", position: vec(0, 5, 0),
        Collider: {shape: "Box", halfExtents: vec(0.5, 0.5, 0.5)},
        RigidBody: {mass: 10}
    })
    box.push(vec(0, 0, -20))

    let coin = spawn("@Coin.prefab", {position: self.worldPosition + vec(0, 1, 0)})
    wait(10)
    destroy(coin, box)
}
```

- **Components** are members of the entity, by the names that they have in scenes, and so are the members of components. A component that the entity does not have is `null`.
- `position`, `rotation` and `scale` are relative to the parent. `rotation` is in degrees about x, y and z, as in scenes.
- `destroy` takes effect when the scripts of this moment are through. From then on, everything but `alive` is an error for such an entity.
- `spawn` waits until the prefab is loaded. Paths in properties and paths given to `preload` are loaded in advance.

## The game

`game` is a map that all scripts share: for the score, for quests, for what has been found. It is in saved games.

```
fn onEnter(other) {
    game.coins = (game.coins ?? 0) + 1
    send("coinTaken", self)
    destroy(self)
}
```

`send("coinTaken", value)` calls `onCoinTaken(value)` of every script that has such a function. `entity.send(...)` does it for one entity.

```
fn update(dt) {
    let way = vec(axis("Keyboard/A", "Keyboard/D"), 0, axis("Keyboard/W", "Keyboard/S"))
    self.Character.velocity = way.normalized() * 5
    if pressed("jump") and self.grounded { self.jump(6) }
}
```

Input is an action of the game by its name (`"jump"`, or `"playing/jump"` with its context), or a key, button or stick (`"Keyboard/Space"`, `"Mouse/Left"`, `"Gamepad/South"`).

## Waiting

Functions can wait, and go on later where they were:

```
fn start() {
    while true {
        self.Light.intensity = 0
        wait(0.5)
        self.Light.intensity = 200
        wait(0.5)
    }
}
fn onHit(other) {
    let way = run(flash, 3)          // begins it, and goes on here at once
    waitUntil(fn() => way.done)
    destroy(self)
}
fn flash(times) {
    for i in 0..times { self.scale = 1.2; wait(0.1); self.scale = 1; wait(0.1) }
}
```

- `wait()` without a time waits for the next frame.
- While an `update` waits, there is no other `update` of this script.
- What waits ends when the entity is gone. Time stands still while the game is paused.

## Several scripts

```
import "@Shared/Tools.script" as tools

fn start() {
    print(tools.distanceText(self, find("Player")))
    find("Player").script.hurt(10)
}
```

What several scripts import is there once, with its variables. `entity.script` is the script of another entity, with its functions and variables.

## Saved games

```
fn onEnter(other) {
    if saveGame("auto", "The harbor") { print("Saved") }
}
```

Saved are the entities with the component `Saved`, with the variables of their scripts, and `game`. Functions and what waits are not: `loaded()` can begin it again.

## Changes while the game runs

In development, a script that is saved in the editor takes over at once. Variables and properties that have changed since the start keep their values; all others are as in the new file. `start` is not called again, and what was waiting ends: `reloaded()` can begin it again. While a file has a mistake, the script before it goes on.

## Mistakes

The log says what is wrong and where, with the functions that led there:

```
Door: Door.script:12: RigidBody has no "mas"
    in open, Door.script:12
    in onEnter, Door.script:7
```

A function that the engine calls and that fails is not called again until the file changes. The game goes on. A function that never ends is stopped. When the assets are packed for a release, scripts with mistakes are reported, and so are paths of files that are missing.

## Lists of everything

### Numbers and vectors

| | |
|---|---|
| `abs` `floor` `ceil` `sign` `sqrt` `exp` `log` | |
| `round(x, digits)` | without digits: to a whole number |
| `pow(x, y)` `min(a, b, ...)` `max(a, b, ...)` `clamp(x, least, most)` | `min` and `max` also take a list |
| `sin` `cos` `tan` `asin` `acos` `atan(y, x)` | degrees |
| `angleBetween(a, b)` | the short way from one angle to the other |
| `lerp(a, b, part)` | also vectors |
| `approach(from, to, most)` | goes there, but not farther than `most` |
| `random()` `random(most)` `random(least, most)` | |
| `randomInt(least, most)` | both can come |
| `randomSeed(number)` | the same numbers each time |
| `pi` `infinity` | |
| `vector.length` `.normalized()` `.dot(v)` `.cross(v)` `.distance(v)` | |

### Texts

`size`, `upper()`, `lower()`, `trim()`, `contains(text)`, `startsWith(text)`, `endsWith(text)`, `find(text)`, `slice(from, to)`, `replace(old, new)`, `split(between)`, `repeat(times)`.

`text(value, decimals)` makes a text, `number(text)` a number (null if it is none), `character(code)` a letter.

### Lists

| | |
|---|---|
| `size` `first` `last` | |
| `add(item)` `addAll(list)` `insert(at, item)` | |
| `remove(item)` `removeAt(at)` `pop()` `clear()` | |
| `contains(item)` `find(item)` | `find`: where it is, or null |
| `copy()` `slice(from, to)` `join(between)` | |
| `sort()` `sort(fn(a, b) => a.age < b.age)` `reverse()` `shuffle()` | they change the list |
| `pick()` | any one of them |
| `each(f)` `map(f)` `filter(f)` `any(f)` `all(f)` `firstWhere(f)` `reduce(f, start)` | |
| `best(fn(item) => value)` | the one with the greatest value |

### Maps

`size`, `keys()`, `values()`, `has(key)`, `get(key, otherwise)`, `remove(key)`, `clear()`, `copy()`. A key with the name of one of these is reached with brackets: `map["size"]`.

### Time and tasks

`time()`, `frame()`, `wait(seconds)`, `waitUntil(function)`, `run(function, values...)`, `stop(task)`, `after(seconds, function)`, `every(seconds, function)`. A task has `done` and `result`.

### Entities

| | |
|---|---|
| `create({...})` `spawn(path, {...})` `destroy(entities...)` | both take `name`, `position`, `rotation`, `scale` and `parent`; `create` also components |
| `find(name)` `findAll(name)` `allWith(component)` | |
| `name` `parent` `children` `child(name)` `alive` `script` | `child` looks at any depth |
| `position` `rotation` `scale` | relative to the parent |
| `worldPosition` `forward` `right` `up` `toWorld(point)` `toLocal(point)` | |
| `distance(other)` `lookAt(other)` | an entity or a point |
| `has(component)` `add(component, {...})` `remove(component)` | |
| `send(event, value)` | |

### Physics and movement

| | |
|---|---|
| `velocity` `angularVelocity` | meters and radians per second |
| `push(impulse, point)` | kg m/s; without a point: at its center |
| `grounded` `jump(speed)` | of a `Character` |
| `goTo(target)` `follow(entity)` `halt()` | of a `NavAgent` |
| `raycast(from, direction, distance, ignore)` | null, or `entity`, `position`, `normal` and `distance`. From an entity, it does not hit that one |
| `raycast2D(from, direction, distance, ignore)` | |
| `overlap(center, radius)` | the entities whose bodies are there |
| `underMouse(distance)` | like `raycast` |

### Animations, sounds and interfaces

| | |
|---|---|
| `play(name, fade)` | an animation of a `Model` or `Animator` |
| `setParameter(name, value)` `parameter(name)` `trigger(name)` | of an `Animator` |
| `playSound(path, {volume, pitch, position, bus})` | for sounds that follow something, there is the component `Sound` |
| `setText(id, value)` `setValue(id, value)` `setVisible(id, yes)` `setDisabled(id, yes)` `setChecked(id, yes)` | of elements in the entity's `Layout` |
| `valueOf(id)` `isChecked(id)` | |
| `tr(key)` `setLanguage(name)` | texts from `.strings` files |

### Input

`pressed(input)`, `held(input)`, `released(input)`, `axis(input)`, `axis(negative, positive)`, `stick(action)`, `mouse()`.

### Levels, saved games and the rest

| | |
|---|---|
| `changeLevel(path, {fadeOut, fadeIn, atLeast, waits, remember})` `restartLevel({...})` `showLevel()` | `showLevel` is for levels that wait |
| `addLevel(path, position)` `removeLevel(level, remember)` `level()` `levelProgress()` | |
| `saveGame(slot, title)` `loadGame(slot)` `savedGames()` | |
| `setPaused(yes)` `isPaused()` `setTimeScale(factor)` `quit()` | |
| `game` `send(event, value)` `preload(path)` | |
| `print(values...)` `type(value)` `assert(condition, text)` `error(text)` | |
| `drawLine(from, to, color)` | for one frame, to see what happens |

## From C++

[Scripts.h](../Nothonics/Modules/Runtime/Include/Nothonics/Runtime/Scripts.h) has functions of the game for scripts, calls into scripts, and events in both directions. [Vm.h](../Nothonics/Modules/Script/Include/Nothonics/Script/Vm.h) is the language without the engine.
