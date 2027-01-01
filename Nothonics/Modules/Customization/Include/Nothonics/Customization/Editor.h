#pragma once

#include <Nothonics/Customization/Check.h>
#include <Nothonics/Customization/Presets.h>
#include <Nothonics/Customization/Randomize.h>

// Somebody who is being changed: with rules, steps to take back, locks, layers and presets. It draws nothing: whoever shows it asks
// for traits() when revision() has changed.
//
//   Editor editor(catalog, config);
//   editor.begin();                                  // a slider is taken …
//   editor.setNumber(Name("body.height"), 183.0);    // … dragged …
//   editor.end();                                    // … and let go: one step for undo()
//   for (const Fired& one : editor.fired()) tell(one.rule->text);
namespace nt::custom {

class Editor {
public:
    // The species must be one of the catalog, which has to outlive the editor.
    Editor(const Catalog& catalog, Config config);

    const Catalog& catalog() const { return *m_catalog; }
    const Config& config() const { return m_now; }
    const Traits& traits() const { return m_traits; }
    const Sheet& sheet() const { return m_traits.sheet(); }
    // Changes with everything that is to be seen in an editor: values, locks, steps
    u32 revision() const { return m_revision; }
    // Changes only with the person
    u32 looks() const { return m_looks; }

    // False: there is no such feature here, or this is no value for it. Numbers out of range are moved into it.
    bool set(Name id, Value value);
    bool setNumber(Name id, f64 number); // sliders and toggles
    bool setColor(Name id, u32 color);
    bool setChoice(Name id, StringView option); // pictures, too
    // Features, "category/group", categories, or "*" for everything
    void reset(Name scope, StringView name = "Reset");

    // From begin() to end() all changes are one step: a slider that is being dragged
    void begin(StringView name = {});
    void end();
    void cancel(); // as it was at begin()
    bool dragging() const { return m_dragging; }

    bool canUndo() const { return !m_done.empty(); }
    bool canRedo() const { return !m_undone.empty(); }
    StringView undoName() const { return m_done.empty() ? StringView() : m_done.back().name.view(); } // "Height"
    StringView redoName() const { return m_undone.empty() ? StringView() : m_undone.back().name.view(); }
    bool undo() { return go(m_done, m_undone); }
    bool redo() { return go(m_undone, m_done); }

    // Layers: tattoos, marks, piercings. Later ones lie over earlier ones. They return where the layer is then, -1: it cannot be.
    i32 addLayer(Name id, const Layer& layer = {});
    i32 copyLayer(Name id, u32 at);
    bool removeLayer(Name id, u32 at);
    i32 moveLayer(Name id, u32 from, i32 to);
    bool setLayer(Name id, u32 at, Name field, f64 number, StringView text = {}); // of its field: the number, or of choices and pictures the text

    void lock(Name scope, bool on = true); // features, "category/group", categories
    bool locked(const Feature& feature) const; // by itself, or with its group or category
    bool lockedAs(Name scope) const;           // exactly this one
    const Array<Name>& locks() const { return m_locks; }

    // Everything, or a part. What is locked stays, besides what the options say.
    void random(const RandomOptions& options, StringView name = "Randomize");
    void preset(const Preset& preset);
    bool become(Name species, Name sex);
    // Somebody else altogether, as one step: loaded from a file
    void load(Config config, StringView name = "Load");

    Array<Reason> whyNot(Name feature, Name option = {}) const { return custom::whyNot(m_now, *m_catalog, feature, option); }
    // What rules did after the last change, to tell the user; what was lost with the last change of species or sex
    const Array<Fired>& fired() const { return m_fired; }
    const Array<Name>& lost() const { return m_lost; }

    void markSaved() { m_saved = m_now, ++m_revision; }
    bool changedSinceSaved() const { return !same(m_saved, m_now); }

private:
    struct Step {
        String name; // what was changed, for people
        Config config; // how it was before
    };
    const Feature* feature(Name id, Kind kind) const;
    Array<Layer> layers(Name id) const;
    void lay(const Feature& feature, Array<Layer> layers, String&& name);
    void settled(Config next, StringView name, Span<const Name> changed, bool keepLocks = true);
    void change(Config next, StringView name, Array<Fired> fired);
    void keep(Step&& step);
    void show(const Config& config);
    bool go(Array<Step>& from, Array<Step>& to);

    const Catalog* m_catalog;
    Config m_now, m_saved;
    Traits m_traits;
    Array<Step> m_done, m_undone;
    Step m_drag;
    Array<Name> m_locks, m_lost;
    Array<Fired> m_fired;
    u32 m_revision = 1, m_looks = 1;
    bool m_dragging = false;
};

} // namespace nt::custom
