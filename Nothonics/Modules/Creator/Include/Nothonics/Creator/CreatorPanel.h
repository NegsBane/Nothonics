#pragma once

#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Customization/Editor.h>
#include <Nothonics/UI/Context.h>

// The editor of a character (Customization/Editor.h) as a window of the engine's own user interface. It builds itself from the
// catalog: a tab for each category, a button for each group, and for each feature what its kind needs. What a game turns off is not
// there, and what it adds is there by itself. Games with an interface of their own take it as an example.
//
//   CreatorPanel panel;
//   each frame:
//     if (panel.draw(ui, editor) == CreatorPanel::Asked::Save) write(editor.config().toJson(catalog)), editor.markSaved();
//     camera goes to panel.focus();
//     if (editor.looks() != dressed) dress again with editor.config();
namespace nt::custom {

class CreatorPanel {
public:
    enum class Asked : u8 { Nothing, Save, Load, Done };

    // What it shows besides the features
    bool species = true, sexes = true, presets = true, random = true;
    bool files = true;     // buttons for Save and Load
    StringView done;       // a button with these words at the end; empty: none
    u32 seed = 1;          // for the next person by chance: set it once to something that is not always the same
    f64 strength = 0.5;    // of chance

    Asked draw(ui::Context& ui, Editor& editor, const ui::WindowDesc& desc = {.position = {16, 16}, .size = {440, 680}});
    // The same without a window: into the one that the caller has begun
    Asked contents(ui::Context& ui, Editor& editor);

    // Where the camera should look: body, upper, lower, arms, back, head, side, face, eyes or mouth
    Name focus() const { return m_focus; }
    // The face that shows best what is being changed, such as a grin for teeth; empty: the usual one
    Name expression() const { return m_expression; }
    // Opens the tab and the group of a feature, or a category, or "category/group", or "presets"
    void show(const Editor& editor, Name what);
    Name category() const { return m_category; }
    Name group() const { return m_group; }

    // Presets of the player's own, as JSON: the game keeps them (`ownChanged` is set when there is one more or less)
    Array<String> own;
    bool ownChanged = false;

    // Where a feature was drawn in the last frame, in pixels: for tests, and for arrows in tutorials. Empty: it was not.
    ui::Rect rectOf(Name feature) const;

private:
    enum class Icon : u8 { Reset, Lock, Dice, Up, Down, Copy, Remove, Previous, Next };
    bool icon(ui::Context& ui, StringView id, Icon which, StringView tip, bool on = false);
    void top(ui::Context& ui, Editor& editor, Asked& asked);
    void tabs(ui::Context& ui, Editor& editor);
    void presetTab(ui::Context& ui, Editor& editor);
    void groupHead(ui::Context& ui, Editor& editor, const Category& category, const Group& group);
    void feature(ui::Context& ui, Editor& editor, const Feature& feature);
    void layers(ui::Context& ui, Editor& editor, const Feature& feature);
    // One value, of a feature or of the field of a layer. True: `value` is another one now.
    // `beside` draws what stands at the right of it.
    bool single(ui::Context& ui, const Editor& editor, const Feature& feature, Value& value, bool inLayer, FunctionRef<void()> beside);
    void message(ui::Context& ui, const Editor& editor);

    Name m_category, m_group, m_focus{"body"}, m_expression;
    bool m_presetTab = false;
    HashMap<Name, u32> m_layer; // which one is open
    struct Place {
        Name feature;
        ui::Rect rect;
    };
    Array<Place> m_places, m_placesBefore;
    String m_name, m_code, m_said;
    // What stands against the options of the choice that is open
    Name m_asked;
    u32 m_askedLooks = 0;
    Array<String> m_against;
};

} // namespace nt::custom
