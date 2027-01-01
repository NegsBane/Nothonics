# Customization

Characters that players make themselves: what can be changed about them, by species and sex, as data. This module knows the rules of
it, and draws nothing.

| Part | What it does |
|---|---|
| `Catalog.h` | Reads the files. A `Sheet` is everything that one species and sex can choose |
| `Config.h` | What somebody chose, as JSON: only what differs from the usual |
| `Traits.h` | What it comes to: a value for every feature. Whoever draws the character asks these |
| `Rules.h` | What goes together and what does not; `whyNot()` says why |
| `Check.h` | `validate()`, `repair()`, and `convert()` to another species or sex |
| `Presets.h` | Starting points, a player's own presets, and codes that can be sent to others |
| `Randomize.h` | People by chance |
| `Editor.h` | All of it for an editor: changes, undo, locks, layers |
| `Web/` | The same in TypeScript, for web pages |
| `Modules/Creator` | A panel in the engine's own user interface that builds itself from the catalog |

The files for people are in `Packs/Models/Assets/Customization`, and the pack Models draws them. The demo *Creator* of the Sandbox shows
everything together.

## Using it

```cpp
Catalog catalog;
for (const String& text : files) catalog.add(text.view()); // the order counts: those of the game last
if (!catalog.finish()) for (const String& problem : catalog.problems()) log(problem);

Config config;
config.parse(saved, catalog);                   // what is unknown is left out, what is out of range is moved into it
const Traits traits(catalog, config);
traits.share("body.height");                    // -1 … 1, 0 is usual for the species
traits.is("species.tail", "spade");
traits.color("hair.color");                     // 0xC45A26

Editor editor(catalog, config);
editor.begin();                                 // a slider is taken …
editor.setNumber(Name("body.height"), 183.0);   // … and dragged
editor.end();                                   // one step for undo()
editor.random({.seed = 5, .scope = {&hair, 1}});
write(editor.config().toJson(catalog));
```

In TypeScript (`Web/`, no dependencies: copy the folder) configurations are plain objects that are never changed; what changes something
returns another one.

```ts
import { Catalog, Editor, Traits, newConfig, randomPerson, readConfig, tabs, toText } from './customization';

const catalog = new Catalog([...files, gameFile]);           // parsed JSON, or text
const editor = new Editor(catalog, readConfig(saved, catalog) ?? newConfig('elf', 'female', 7));
const stop = editor.onChange(() => draw(editor.traits));
editor.set('hair.color', '#c45a26');
for (const tab of tabs(catalog, editor.sheet)) …;            // categories, their groups, and the features in them
const someone = randomPerson(catalog, 'orc', 'male', { seed: 71 });
```

`catalog.problems` reads all species at once; without it each is read when it is asked for.

### A configuration

```json
{"v": 1, "species": "elf", "sex": "female", "seed": 71, "set": {"body.height": 183, "hair.style": "braid", "hair.color": "#c45a26",
 "deco.tattoos": [{"design": "leafVine", "place": "shoulderR", "size": 0.8}]}}
```

Sliders have numbers, toggles `true` or `false`, colors `"#rrggbb"`, choices the id of an option, layers a list of objects, pictures
text (the game says what it means). `seed` is for what is left to chance, such as where freckles sit. It is written in the order of the
catalog, so equal characters have equal texts.

## The files

Each file is an object. All keys may be left out, and everything may be spread over several files.

| Key | What is in it |
|---|---|
| `species` | `{"elf": {"name", "sexes": ["female", "male"], "age": {"adult", "old", "max"}, "like": "human"}}`. `like`: it has all features and the body of the other one, besides its own |
| `category`, `groups`, `features` | One category with what is in it. A category or group that exists gets what is new |
| `categories` | Several of them: `[{"category": …, "groups": […], "features": […]}, …]` |
| `palettes` | `{"hair": ["#1a1512", …]}`: suggestions of colors by name. The last file that has one counts |
| `lists` | `{"designs": [option, …]}`: options that several features share. Files add to each other's |
| `rules`, `presets`, `schemes` | See below. One with the same id takes the place of the earlier one |
| `random` | How chance goes about features, over what they say themselves: `{"hair.color": {…}}` |
| `change` | Changes to features that exist: `{"body.height": {"max": 210}}` |
| `disable`, `enable` | What is turned off, and on again |

**Categories** have `id`, `name`, `text`, `order` (of the tabs) and `focus`. **Groups** have `id`, `name`, `text`, `focus` (where a
camera should look: `body`, `upper`, `lower`, `arms`, `back`, `head`, `side`, `face`, `eyes`, `mouth`) and `expression` (the face that shows them
best).

**Features**:

| Key | For | What it says |
|---|---|---|
| `id` | all | `category.name`. Never change one: saved characters have it |
| `name`, `text`, `group` | all | For the editor |
| `kind` | all | `slider`, `choice`, `color`, `toggle`, `layers`, `picture` |
| `default` | all but layers | What is usual |
| `only`, `not` | all | The species that have it, or do not |
| `when` | all | Conditions without which it changes nothing. An editor does not show it then, and `Traits` give its default |
| `for` | all | Other values for some: `[{"species": ["elf"], "sex": "male", "default": 186, "max": 206}]`. The last that fits counts |
| `min`, `max`, `step`, `unit`, `low`, `high` | slider | Range, steps (none: as fine as one likes), unit, and words for both ends |
| `choices` | choice | Options, or `{"list": "designs", "kind": ["tattoo", "rune"]}` |
| `swatches` | color | Colors, or the name of a palette. Every other color can be chosen, too |
| `max`, `fields` | layers | How many at most, and the features of each layer |
| `random` | all | See below |

**Options** have `id`, `name`, `only`, `not`, `kind` (for lists), `theme` (the species it comes from; others may wear it), `focus` and `random`
(what chance does with the other fields of the layer). Whatever else stands there is in `Option::data`.

**Conditions**: `{"id": "species.horns", "not": "none"}`, with one of `is`, `not`, `in`, `notIn`, `above`, `below`; toggles count as `true` and
`false`, layers by how many there are. Several in a list all have to hold; `{"any": […]}` needs one of them.

**Rules**: while `if` holds, `must` has to hold as well. If it does not, the values in `set` are set; but where the last change (or a lock) is
about one of those, `back` is done instead. So hooves bring animal legs with them, and taking the legs away takes the hooves away. `only` names
species, `text` is what the user is told.

**Presets** have `id`, `name`, `text`, `kind` (`height`, `weight`, `body`, `look`), `only`, `sex` and `set`. Values are plain, or `{"share": 0.5}`:
halfway from the default to the end of the range, whatever that is for the species. A preset takes away what another one of its kind has
brought. `clear` names what is reset before (`"hair"`, `"*"`).

### Chance

| Key | For | What it says |
|---|---|---|
| `false` | all | Chance leaves it alone |
| `chance` | all | How often it is anything but the default |
| `spread` | slider | How far around the default, as a share of the range (0.35 if nothing is said) |
| `min`, `max` | slider | Not outside of these; `"share": true`: they are shares of the range |
| `with` | slider | Goes with others: `{"body.fat": 0.45}`, or against them with less than 0 |
| `weights` | choice, color | How often each is taken, 1 if nothing is said |
| `in`, `not` | choice, color | Only these; not these |
| `first` | color | Only the first so many swatches |
| `near` | color | A shade of another color: `{"id": "hair.color", "lighter": [-0.3, 0.1]}`, darker with less than 0 |
| `match` | color | Only swatches that are lighter than another color by that much, or darker |
| `vary` | color | How much lighter or darker than the swatch it may be |
| `count`, `fields`, `distinct` | layers | How many at most, the same for each field, and fields that are never the same in two layers |
| `is` | all | Exactly this |
| `sex`, `species` | all | Other values for some: `{"sex": {"male": {…}}, "species": {"orc": {…, "sex": {…}}}}` |

What stands in later files, and at last the `constraints` of the caller, is laid over what stands before, key by key. A constraint may also be the
value itself:

```json
{"body.height": {"min": 160, "max": 175}, "hair.style": {"not": ["mohawk"]}, "hair.beard": "none", "makeup.paint": false}
```

**Schemes** are colors, or anything else, that go together. Chance takes one of each `group`: `{"id": "scales.moss", "group": "scales", "only":
["cinderscale"], "weight": 1, "set": {…}}`.

`strength` goes from 0 (everybody is nearly usual) over 0.5 (as people are) to 1 (wild). Every feature has a chance of its own, so a new
feature, or a lock, changes nothing about the others: the same seed goes on giving the same people as long as the numbers here stay.

## What a game does with it

In a file of its own, after the others (for the pack Models: `Wardrobe::extend(json)`):

```json
{
  "disable": ["expression", "body/arms", "eyes.effect", "hair.style:mohawk", "designs:pentagram", "species:orc", "preset:look.ember", "rule:goatee", "deco.tattoos.glow"],
  "enable": ["body.hands"],
  "change": {
    "body.height": {"max": 210},
    "hair.style": {"default": "bob", "choices+": [{"id": "starCrown", "name": "Star crown"}]},
    "species.horns": {"only+": ["human"]}
  },
  "lists": {"designs": [{"id": "guildMark", "name": "Mark of the guild", "kind": "tattoo"}]},
  "categories": [{"category": {"id": "voice", "name": "Voice", "order": 11}, "groups": [{"id": "sound", "name": "Sound"}],
    "features": [{"id": "voice.pitch", "name": "Pitch", "group": "sound", "kind": "slider", "min": -1, "max": 1, "default": 0}]}]
}
```

- `disable` takes a category, `category/group`, a feature, one option (`feature:option`), one of a list everywhere (`list:option`), the field of a layer
  (`feature.field`), `species:…`, `preset:…`, `rule:…` and `scheme:…`. The last word about something counts, so a game can turn off a category and turn
  one feature of it on again.
- Characters that were saved with something that is turned off now are read without it.
- What a game adds has to be drawn by the game. `Traits` have its values like all others.

## Tests

`CustomizationTests` tests the module. `Tests/vectors/cases.json` holds cases for both languages: what goes in, what is done, and what comes out,
to the last digit. The engine says what is right. For a new case write it with `"out": null` and let the engine fill it in:

    CustomizationTests --filter=Vectors.Fill --argument=<path of cases.json>
    node Modules/Customization/Web/test.cjs

The second also checks the files of the pack Models: whether rules, presets and chance speak of things that exist, and whether presets and people
by chance are valid for every species. With `--engine=<path of CustomizationTests.exe>` both make the same people and compare them. It needs Node 22.18 or later.

Everything that counts numbers is written twice, in `Source/*.cpp` and in `Web/*.ts`: change both. Only `+ - * /` and rounding down are used, since other
functions differ in their last digits from one computer to the next.
