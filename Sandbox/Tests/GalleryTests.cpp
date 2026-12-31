#include <Game/Demo.h>
#include <Game/GalleryScreen.h>

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace sandbox;
using platform::Event, platform::EventType, platform::Key, platform::MouseButton;
using Place = GalleryCatalog::Place;

namespace {

Aabb boxOf(Vec3 size, Vec3 middle = {}) { return Aabb::fromCenterExtents(middle, size * 0.5f); }

// Where a point is in the picture of a camera: x and y from -1 to 1 inside it. False behind the camera.
bool seen(const OrbitCamera& camera, f32 fovY, f32 aspect, Vec3 point, Vec2& at) {
    const Vec3 local = conjugate(camera.rotation()).rotate(point - camera.position());
    if (local.z > -camera.nearPlane()) return false;
    const f32 tanY = tan(fovY * 0.5f);
    at = {local.x / (-local.z * tanY * aspect), local.y / (-local.z * tanY)};
    return true;
}

// The Gallery's screen in a window, with a hand on the mouse and the keyboard, and a model of a size that is known.
struct Screen {
    ui::Context ui;
    GalleryScreen gallery;
    Vec2 extent;
    GalleryScreen::Facts facts;

    explicit Screen(Vec2 size, f32 scale = 1.0f) : extent(size) {
        ui.setScale(scale);
        gallery.turns = false; // tests turn it themselves
        facts.bounds = boxOf({4, 3, 5}, {0, 1.5f, 0});
        frames();
    }
    void frames(u32 count = 60) { // long enough for all scrolling, and for no double click
        for (u32 i = 0; i < count; ++i) {
            ui.beginFrame(extent, 1.0 / 60.0);
            gallery.draw(ui, extent, 1.0f / 60.0f, facts);
            ui.endFrame();
        }
    }
    void key(Key key, u8 modifiers = 0) {
        Event e{};
        e.type = EventType::KeyDown;
        e.key.key = key, e.key.modifiers = modifiers;
        gallery.onEvent(e);
    }
    void type(const char* letters) {
        for (; *letters; ++letters) key(static_cast<Key>(static_cast<u32>(Key::A) + static_cast<u32>(*letters - 'a')));
    }
    void move(Vec2 to) {
        Event e{};
        e.type = EventType::MouseMove;
        e.mouseMove = {static_cast<i32>(to.x), static_cast<i32>(to.y)};
        gallery.onEvent(e);
    }
    void press(Vec2 at, MouseButton button = MouseButton::Left, u8 modifiers = 0) {
        Event e{};
        e.type = EventType::MouseButtonDown;
        e.mouseButton = {button, modifiers, static_cast<i32>(at.x), static_cast<i32>(at.y)};
        gallery.onEvent(e);
    }
    void release(MouseButton button = MouseButton::Left) {
        Event e{};
        e.type = EventType::MouseButtonUp;
        e.mouseButton.button = button;
        gallery.onEvent(e);
    }
    void click(Vec2 at) { press(at), release(); }
    void wheel(f32 delta) {
        Event e{};
        e.type = EventType::MouseWheel;
        e.mouseWheel.delta = delta;
        gallery.onEvent(e);
    }
    void touch(EventType type, Vec2 at) {
        Event e{};
        e.type = type;
        e.touch.id = 3;
        e.touch.x = at.x, e.touch.y = at.y;
        gallery.onEvent(e);
    }
    StringView name() const { return gallery.item().name.view(); }
    StringView group() const { return gallery.catalog().group(gallery.shown().place.group).name.view(); }
    StringView pack() const { return gallery.catalog().group(gallery.shown().place.group).pack.view(); }
    bool inWindow(const ui::Rect& rect) const { return rect.min.x >= 0.0f && rect.min.y >= 0.0f && rect.max.x <= extent.x && rect.max.y <= extent.y; }
    static bool inView(const PickList& list, u32 index) {
        const ui::Rect item = list.itemRect(index);
        return item.min.y >= list.view().min.y - 1.0f && item.max.y <= list.view().max.y + 1.0f;
    }
};

} // namespace

// --- What there is to show --------------------------------------------------------------------------------------------

NT_TEST(Gallery, IsADemoOfTheSandbox) {
    const u32 index = findDemo("gallery");
    NT_REQUIRE(index != kMaxU32);
    NT_EXPECT(StringView(demos()[index].description).size() > 20 && demos()[index].details && StringView(demos()[index].details).size() > 80);
}

NT_TEST(Gallery, ThePacksAndTheirGroups) {
    const GalleryCatalog catalog;
    NT_REQUIRE(catalog.packs() == 4u);
    NT_EXPECT(catalog.packName(0) == "Models" && catalog.packName(1) == "Medieval" && catalog.packName(2) == "Seafaring" && catalog.packName(3) == "Nature");
    u32 kinds = 0, groups = 0;
    for (u32 g = 0; g < catalog.groups(); ++g) {
        const GalleryGroup& group = catalog.group(g);
        NT_EXPECT(!group.items.empty() && !group.name.empty());
        NT_EXPECT(catalog.packName(catalog.packOf(g)) == group.pack.view());
        if (g > 0 && catalog.packOf(g) == catalog.packOf(g - 1)) NT_EXPECT(group.name.view() != catalog.group(g - 1).name.view());
        if (group.pack.view() != "Models") continue;
        ++groups;
        kinds += group.items.size();
        // Each is the kind of the pack with that name, with all of its versions
        for (const GalleryItem& item : group.items) {
            NT_EXPECT(item.source == GallerySource::Models);
            NT_EXPECT_EQ(item.id, packs::models::findKind(String::format("%s/%s", group.name.cStr(), item.name.cStr()).view()));
            NT_EXPECT_EQ(item.versions, packs::models::versionsOf(item.id));
            NT_EXPECT(item.versions >= 1u);
        }
    }
    NT_EXPECT_EQ(kinds, packs::models::kinds()); // none is left out
    NT_EXPECT(groups >= 10u);                    // buildings, furniture, trees, rocks ...
    NT_EXPECT_EQ(catalog.firstGroupOf(0), 0u);
    NT_EXPECT_EQ(catalog.firstGroupOf(1), groups);
    NT_EXPECT(catalog.models() > kinds + 30u); // and what the other packs build
    NT_EXPECT_EQ(catalog.group(catalog.firstGroupOf(1)).items.size(), 22u); // everything of Medieval that breaks
}

NT_TEST(Gallery, AModelIsFoundByItsName) {
    const GalleryCatalog catalog;
    const Place oak = catalog.find("Trees/Oak");
    NT_REQUIRE(oak.found());
    NT_EXPECT(catalog.group(oak.group).name.view() == "Trees" && catalog.item(oak).name.view() == "Oak");
    NT_EXPECT(catalog.find("oak") == oak);               // the first of that name, in any letters
    NT_EXPECT(catalog.find("Models/Trees/Oak") == oak);
    NT_EXPECT(catalog.find("models/oak") == oak);
    const Place other = catalog.find("Nature/Oak");      // the one that the code grows
    NT_REQUIRE(other.found());
    NT_EXPECT(other != oak && catalog.group(other.group).pack.view() == "Nature" && catalog.item(other).source == GallerySource::Nature);
    NT_EXPECT(catalog.find("Nature/Plants/Oak") == other);
    const Place crate = catalog.find("Medieval/Crate");
    NT_REQUIRE(crate.found());
    NT_EXPECT(catalog.item(crate).source == GallerySource::Breakable);
    NT_EXPECT(catalog.find("Seafaring/Ship").found() && catalog.find("Buildings/House").found() && catalog.find("Furniture/Ring").found());
    NT_EXPECT(!catalog.find("Trees/Crate").found() && !catalog.find("Nothing").found() && !catalog.find("").found() && !catalog.find("a/b/c/d").found());
}

NT_TEST(Gallery, TypingFindsTheNextNameThatBeginsSo) {
    const GalleryCatalog catalog;
    const Place house = catalog.find("Buildings/House");
    NT_REQUIRE(house.found());
    // In its own group first, from where it is; with `further` from the next one on
    NT_EXPECT(catalog.findStart("h", house, false) == house);
    const Place next = catalog.findStart("h", house, true);
    NT_REQUIRE(next.found());
    NT_EXPECT(next != house && catalog.item(next).name[0] == 'H');
    if (next.group == house.group) NT_EXPECT(catalog.findStart("ha", house, false) == next); // "Hatch" comes before "House"
    // Then in the groups after it, and around to those before
    const Place oak = catalog.findStart("oak", house, false);
    NT_REQUIRE(oak.found());
    NT_EXPECT(catalog.item(oak).name.view() == "Oak" && oak.group > house.group);
    const Place ape = catalog.findStart("ape", house, false);
    NT_REQUIRE(ape.found());
    NT_EXPECT(ape.group < house.group);
    NT_EXPECT(!catalog.findStart("qqq", house, false).found() && !catalog.findStart("", house, false).found());
    // The only one with its letter comes back to itself
    const Place only = catalog.findStart("old", catalog.find("Nature/Old tree"), true);
    NT_EXPECT(only == catalog.find("Nature/Old tree"));
}

NT_TEST(Gallery, VersionsGoAround) {
    NT_EXPECT_EQ(stepVersion(1, 1, 4), 2u);
    NT_EXPECT_EQ(stepVersion(4, 1, 4), 1u);
    NT_EXPECT_EQ(stepVersion(1, -1, 4), 4u);
    NT_EXPECT_EQ(stepVersion(3, -1, 4), 2u);
    NT_EXPECT_EQ(stepVersion(2, 9, 4), 3u);
    NT_EXPECT_EQ(stepVersion(2, -9, 4), 1u);
    NT_EXPECT_EQ(stepVersion(1, 1, 1), 1u);
    NT_EXPECT_EQ(stepVersion(1, -1, 1), 1u);
    NT_EXPECT_EQ(stepVersion(9, 1, 4), 1u); // one that is not there counts as the last
    NT_EXPECT_EQ(stepVersion(0, 1, 4), 2u);
    NT_EXPECT_EQ(stepVersion(5, 0, 0), 1u);
}

// --- The camera -------------------------------------------------------------------------------------------------------

NT_TEST(Gallery, TheCameraGoesAroundWhatItLooksAt) {
    OrbitCamera camera;
    camera.target = {2, 1, -3}, camera.distance = 10.0f, camera.yaw = 0.0f, camera.pitch = 0.0f;
    NT_EXPECT_NEAR(length(camera.position() - Vec3{2, 1, 7}), 0.0f, 1e-4f); // in front of the model, whose front is +z
    const f32 yaws[] = {0.0f, 0.7f, 1.6f, 3.1f, 4.4f, 6.0f}, pitches[] = {-1.5f, -0.6f, 0.0f, 0.35f, 1.2f, 1.5f};
    for (const f32 yaw : yaws) {
        for (const f32 pitch : pitches) {
            camera.yaw = yaw, camera.pitch = pitch;
            const Vec3 from = camera.position();
            NT_EXPECT_NEAR(length(from - camera.target), 10.0f, 1e-3f);
            // It looks at the target, and its head is up
            NT_EXPECT_NEAR(length(camera.rotation().rotate({0, 0, -1}) - (camera.target - from) / 10.0f), 0.0f, 1e-3f);
            NT_EXPECT(camera.rotation().rotate({0, 1, 0}).y > 0.0f);
            NT_EXPECT_NEAR(camera.rotation().rotate({1, 0, 0}).y, 0.0f, 1e-4f);
            NT_EXPECT_NEAR(from.y - camera.target.y, 10.0f * sin(pitch), 1e-3f);
        }
    }
    // To the right: the camera goes around to the model's right side (+x)
    camera.yaw = camera.pitch = 0.0f;
    camera.orbit(kHalfPi, 0.0f);
    NT_EXPECT_NEAR(length(camera.position() - Vec3{12, 1, -3}), 0.0f, 1e-3f);
    // All the way around, and on
    for (u32 i = 0; i < 9; ++i) camera.orbit(1.0f, 0.0f);
    NT_EXPECT(camera.yaw >= 0.0f && camera.yaw < kTwoPi);
    // Over the top and under the bottom, but not past them
    camera.orbit(0.0f, 5.0f);
    NT_EXPECT_NEAR(camera.pitch, OrbitCamera::kSteepest, 1e-5f);
    NT_EXPECT(camera.position().y > camera.target.y + 9.9f); // looks down on it
    camera.orbit(0.0f, -9.0f);
    NT_EXPECT_NEAR(camera.pitch, -OrbitCamera::kSteepest, 1e-5f);
    NT_EXPECT(camera.position().y < camera.target.y - 9.9f); // and at its underside
}

NT_TEST(Gallery, TheCameraComesCloserAndMovesAside) {
    OrbitCamera camera;
    camera.frame(boxOf({4, 3, 5}, {0, 1.5f, 0}), 0.6f, 1.5f);
    const f32 home = camera.distance;
    camera.zoom(1.0f);
    NT_EXPECT_NEAR(camera.distance, home * 0.875f, 1e-4f);
    camera.zoom(-1.0f);
    NT_EXPECT_NEAR(camera.distance, home, 1e-3f);
    camera.zoom(500.0f);
    NT_EXPECT(camera.distance > 0.0f && camera.distance < 0.5f); // close, but not through it
    NT_EXPECT_NEAR(camera.distance, camera.nearest, 1e-5f);
    NT_EXPECT(camera.nearPlane() < camera.distance);
    camera.zoom(-500.0f);
    NT_EXPECT_NEAR(camera.distance, camera.farthest, 1e-3f);
    NT_EXPECT(camera.farthest > 3.0f * home);

    // What is dragged to the right goes to the right in the picture, by as much
    camera.frame(boxOf({4, 3, 5}, {0, 1.5f, 0}), 0.6f, 1.5f);
    const Vec3 thing = camera.target;
    Vec2 before, after;
    NT_REQUIRE(seen(camera, 0.6f, 1.5f, thing, before));
    camera.pan({0.25f, 0.0f}); // a quarter of the view's height
    NT_REQUIRE(seen(camera, 0.6f, 1.5f, thing, after));
    NT_EXPECT_NEAR(after.x - before.x, 0.5f / 1.5f, 1e-3f); // the picture is 2 high and 2 * 1.5 wide in these numbers
    NT_EXPECT_NEAR(after.y, before.y, 1e-4f);
    camera.pan({0.0f, 0.25f}); // and down (y of the mouse grows downwards, that of the picture upwards)
    Vec2 lower;
    NT_REQUIRE(seen(camera, 0.6f, 1.5f, thing, lower));
    NT_EXPECT_NEAR(lower.y - after.y, -0.5f, 1e-3f);
    NT_EXPECT_NEAR(camera.distance, home, 1e-4f);
}

NT_TEST(Gallery, EveryModelIsAllInThePicture) {
    // A ring, a chair, a house, a tower, a fence, a rug, a castle; one that does not stand in the middle
    const Aabb boxes[] = {boxOf({0.02f, 0.006f, 0.02f}), boxOf({0.6f, 1.1f, 0.6f}, {0, 0.55f, 0}), boxOf({7, 9, 7}, {0, 4.5f, 0}), boxOf({4, 31, 4}, {0, 15.5f, 0}),
                          boxOf({12, 1.2f, 0.2f}, {0, 0.6f, 0}), boxOf({3, 0.02f, 2}), boxOf({150, 42, 120}, {0, 21, 0}), boxOf({2, 2, 2}, {40, 3, -25})};
    const f32 aspects[] = {16.0f / 9.0f, 1.0f, 0.55f, 2.6f}, pitches[] = {0.35f, 0.0f, -0.5f, 1.1f};
    constexpr f32 kFov = GalleryScreen::kFovY;
    for (const Aabb& box : boxes) {
        for (const f32 aspect : aspects) {
            for (const f32 pitch : pitches) {
                OrbitCamera camera;
                camera.pitch = pitch;
                camera.frame(box, kFov, aspect);
                NT_EXPECT_NEAR(length(camera.target - box.center()), 0.0f, 1e-5f);
                NT_EXPECT(camera.nearest < camera.distance && camera.farthest > camera.distance);
                f32 largest = 0.0f;
                for (u32 step = 0; step < 48; ++step) { // while it turns
                    camera.yaw = kTwoPi * static_cast<f32>(step) / 48.0f;
                    for (u32 corner = 0; corner < 8; ++corner) {
                        const Vec3 point{(corner & 1) ? box.max.x : box.min.x, (corner & 2) ? box.max.y : box.min.y, (corner & 4) ? box.max.z : box.min.z};
                        Vec2 at;
                        NT_REQUIRE(seen(camera, kFov, aspect, point, at)); // not behind the camera, nor cut off in front of it
                        NT_EXPECT(abs(at.x) <= 1.0f && abs(at.y) <= 1.0f);
                        largest = max(largest, max(abs(at.x), abs(at.y)));
                    }
                }
                NT_EXPECT(largest > 0.85f); // and it fills the view: not a dot in the middle
            }
        }
    }
    // Nothing to frame: still a camera that looks at something
    OrbitCamera camera;
    camera.frame(Aabb::empty(), kFov, 1.5f);
    NT_EXPECT(camera.distance > 0.5f && camera.distance < 20.0f);
}

// --- The screen -------------------------------------------------------------------------------------------------------

NT_TEST(Gallery, TheListsAreBesideTheView) {
    const Vec2 usual[] = {{1600, 900}, {1024, 640}, {1920, 1080}, {3840, 2160}, {1280, 720}, {1024, 768}, {800, 600}};
    for (const Vec2 size : usual) {
        Screen screen(size);
        const GalleryScreen& g = screen.gallery;
        NT_EXPECT(!g.stacked());
        NT_EXPECT(g.groupList().panel().max.x <= g.nameList().panel().min.x && g.nameList().panel().max.x <= g.viewPanel().min.x);
        NT_EXPECT(screen.inWindow(g.groupList().panel()) && screen.inWindow(g.nameList().panel()) && screen.inWindow(g.viewPanel()));
        // The model has most of the window
        NT_EXPECT(g.viewRect().width() > 0.4f * size.x && g.viewRect().height() > 0.5f * size.y);
        NT_EXPECT(g.viewRect().min.x >= g.viewPanel().min.x && g.viewRect().max.x <= g.viewPanel().max.x && g.viewRect().max.y <= g.viewPanel().max.y);
        NT_EXPECT(g.nameList().view().height() > 8.0f * g.nameList().itemRect(0).height());
        for (u32 i = 0; i < GalleryScreen::kSwitches; ++i) {
            if (i == GalleryScreen::kPart) NT_EXPECT(g.switchRect(i).empty()); // this model has no rooms
            else NT_EXPECT(!g.switchRect(i).empty() && g.switchRect(i).min.x >= g.viewRect().min.x && g.switchRect(i).max.x <= g.viewRect().max.x && g.switchRect(i).max.y < g.viewRect().center().y);
        }
        for (u32 i = 0; i < 2; ++i) NT_EXPECT(g.stepRect(i == 1).min.x > g.viewPanel().min.x && g.stepRect(i == 1).max.x <= g.viewPanel().max.x && g.stepRect(i == 1).min.y >= g.viewRect().max.y);
        NT_EXPECT(g.stepRect(false).max.x < g.stepRect(true).min.x);
    }
    Screen dense({3840, 2160}, 2.0f);
    NT_EXPECT(!dense.gallery.stacked() && dense.inWindow(dense.gallery.viewPanel()));
}

NT_TEST(Gallery, NarrowWindowsHaveTheViewAboveTheLists) {
    const Vec2 narrow[] = {{480, 800}, {400, 700}, {600, 900}};
    for (const Vec2 size : narrow) {
        Screen screen(size);
        const GalleryScreen& g = screen.gallery;
        NT_EXPECT(g.stacked());
        NT_EXPECT(g.viewPanel().max.y <= g.groupList().panel().min.y && g.viewPanel().max.y <= g.nameList().panel().min.y);
        NT_EXPECT(g.groupList().panel().max.x <= g.nameList().panel().min.x);
        NT_EXPECT(screen.inWindow(g.groupList().panel()) && screen.inWindow(g.nameList().panel()) && screen.inWindow(g.viewPanel()));
        NT_EXPECT(g.viewRect().width() > 0.85f * size.x && g.viewRect().height() > 0.3f * size.y);
        NT_EXPECT(g.nameList().view().height() > 3.0f * g.nameList().itemRect(0).height()); // some names at least
        for (u32 i = 0; i < GalleryScreen::kSwitches; ++i) NT_EXPECT(g.switchRect(i).empty() || (g.switchRect(i).min.x >= g.viewRect().min.x && g.switchRect(i).max.x <= g.viewRect().max.x));
    }
    // Hardly a window at all: nothing breaks
    Screen tiny({60, 40});
    tiny.key(Key::Down), tiny.wheel(1.0f), tiny.click({30, 20});
    tiny.frames(3);
    NT_EXPECT(tiny.gallery.shown().place.found());
}

NT_TEST(Gallery, KeysChooseModelVersionAndGroup) {
    Screen screen({1600, 900});
    GalleryScreen& g = screen.gallery;
    g.show(g.catalog().find("Trees/Oak"));
    NT_REQUIRE(screen.name() == "Oak" && screen.group() == "Trees");
    const u32 group = g.shown().place.group, item = g.shown().place.item, count = g.catalog().group(group).items.size(), versions = g.item().versions;
    NT_REQUIRE(versions > 1u && count > 3u);

    // Left and Right: the versions, around
    NT_EXPECT_EQ(g.shown().version, 1u);
    screen.key(Key::Right);
    NT_EXPECT_EQ(g.shown().version, 2u);
    screen.key(Key::Left), screen.key(Key::Left);
    NT_EXPECT_EQ(g.shown().version, versions);
    screen.key(Key::Right);
    NT_EXPECT_EQ(g.shown().version, 1u);
    NT_EXPECT(screen.name() == "Oak");

    // Up and Down: the models of the group, around; each begins with its first version
    screen.key(Key::Right);
    screen.key(Key::Down);
    NT_EXPECT_EQ(g.shown().place.item, item + 1);
    NT_EXPECT_EQ(g.shown().place.group, group);
    NT_EXPECT_EQ(g.shown().version, 1u);
    screen.key(Key::Up);
    NT_EXPECT(screen.name() == "Oak");
    screen.key(Key::Home);
    NT_EXPECT_EQ(g.shown().place.item, 0u);
    screen.key(Key::Up);
    NT_EXPECT_EQ(g.shown().place.item, count - 1);
    screen.key(Key::Down);
    NT_EXPECT_EQ(g.shown().place.item, 0u);
    screen.key(Key::End);
    NT_EXPECT_EQ(g.shown().place.item, count - 1);
    for (u32 i = 0; i < count; ++i) { // and every one is reached, and in view
        screen.key(Key::Down);
        screen.frames(30);
        NT_EXPECT_EQ(g.shown().place.item, i);
        NT_EXPECT_EQ(g.nameList().selected(), i);
        NT_EXPECT(Screen::inView(g.nameList(), i));
    }

    // Tab: the groups, through all packs and around
    const u32 groups = g.catalog().groups();
    screen.key(Key::Tab);
    NT_EXPECT_EQ(g.shown().place.group, (group + 1) % groups);
    NT_EXPECT_EQ(g.shown().place.item, 0u);
    NT_EXPECT_EQ(g.nameList().count(), g.catalog().group(g.shown().place.group).items.size());
    screen.key(Key::Tab, platform::kModifierShift);
    NT_EXPECT_EQ(g.shown().place.group, group);
    bool medieval = false, nature = false;
    for (u32 i = 0; i < groups; ++i) {
        screen.key(Key::Tab);
        screen.frames(30);
        medieval |= screen.pack() == "Medieval", nature |= screen.pack() == "Nature";
        NT_EXPECT(Screen::inView(g.groupList(), g.groupList().selected()));
        NT_EXPECT_EQ(g.groupList().selected(), g.shown().place.group);
    }
    NT_EXPECT(medieval && nature);
    NT_EXPECT_EQ(g.shown().place.group, group);
}

NT_TEST(Gallery, TypingFindsAModel) {
    Screen screen({1600, 900});
    GalleryScreen& g = screen.gallery;
    g.show(g.catalog().find("Buildings/House"));
    screen.type("oak"); // not in this group: in one after it
    NT_EXPECT(screen.name() == "Oak" && screen.group() == "Trees");
    NT_EXPECT(g.typed() == "oak");
    NT_EXPECT(g.nameList().selected() == g.shown().place.item && g.groupList().selected() == g.shown().place.group);
    screen.frames(120); // a pause: a new word
    NT_EXPECT(g.typed().empty());
    screen.type("p");
    const Place first = g.shown().place;
    NT_EXPECT(screen.name()[0] == 'P' && screen.group() == "Trees");
    screen.frames(120);
    screen.type("p"); // the same letter again: the next one
    NT_EXPECT(screen.name()[0] == 'P' && g.shown().place != first);
    screen.frames(120);
    const Place before = g.shown().place;
    screen.type("xxx"); // nothing begins so: it stays
    NT_EXPECT(g.shown().place == before);
    // Keys with Ctrl are not letters, and neither is a key that is held
    screen.frames(120);
    screen.key(Key::O, platform::kModifierControl);
    NT_EXPECT(g.shown().place == before);
}

NT_TEST(Gallery, ClicksChooseInTheLists) {
    Screen screen({1600, 900});
    GalleryScreen& g = screen.gallery;
    screen.click(g.groupList().itemRect(3).center());
    NT_EXPECT_EQ(g.shown().place.group, 3u);
    NT_EXPECT_EQ(g.shown().place.item, 0u);
    screen.frames(10);
    screen.click(g.nameList().itemRect(4).center());
    NT_EXPECT_EQ(g.shown().place.item, 4u);
    NT_EXPECT_EQ(g.shown().place.group, 3u);
    // Moving over names changes nothing
    screen.move(g.nameList().itemRect(1).center());
    screen.frames(5);
    NT_EXPECT_EQ(g.shown().place.item, 4u);
    // The arrows beside the number of the version
    g.show(g.catalog().find("Trees/Oak"));
    screen.frames(10);
    screen.click(g.stepRect(true).center());
    NT_EXPECT_EQ(g.shown().version, 2u);
    screen.frames(40);
    screen.click(g.stepRect(false).center());
    screen.frames(40);
    screen.click(g.stepRect(false).center());
    NT_EXPECT_EQ(g.shown().version, g.item().versions);
    // The wheel over a list scrolls it, and leaves the choice and the camera alone
    const f32 distance = g.camera.distance, top = g.nameList().itemRect(0).min.y;
    g.show(g.catalog().find("Furniture/AlchemyTable"));
    screen.frames(40);
    NT_REQUIRE(g.nameList().scrolls());
    screen.move(g.nameList().panel().center());
    screen.wheel(-3.0f);
    screen.frames(60);
    NT_EXPECT(g.nameList().itemRect(0).min.y < top - 50.0f);
    NT_EXPECT(screen.name() == "AlchemyTable");
    NT_EXPECT_EQ(g.camera.distance, distance);
    // A finger drags the list, and chooses when it only taps
    const f32 dragged = g.nameList().itemRect(0).min.y;
    screen.touch(EventType::TouchBegin, g.nameList().panel().center());
    screen.touch(EventType::TouchMove, g.nameList().panel().center() + Vec2{0, -90});
    screen.touch(EventType::TouchEnd, g.nameList().panel().center() + Vec2{0, -90});
    screen.frames(5);
    NT_EXPECT(g.nameList().itemRect(0).min.y < dragged - 60.0f);
    NT_EXPECT(screen.name() == "AlchemyTable");
    u32 visible = 0;
    while (visible < g.nameList().count() && !Screen::inView(g.nameList(), visible)) ++visible;
    NT_REQUIRE(visible < g.nameList().count());
    screen.touch(EventType::TouchBegin, g.nameList().itemRect(visible).center());
    screen.touch(EventType::TouchEnd, g.nameList().itemRect(visible).center());
    NT_EXPECT_EQ(g.shown().place.item, visible);
}

NT_TEST(Gallery, TheMouseTurnsTheCameraInTheView) {
    Screen screen({1600, 900});
    GalleryScreen& g = screen.gallery;
    const Vec2 middle = g.viewRect().center();
    const f32 high = g.viewRect().height();
    NT_EXPECT_NEAR(length(g.camera.target - Vec3{0, 1.5f, 0}), 0.0f, 1e-4f); // set for the model's box
    const OrbitCamera home = g.camera;

    // It turns by itself until somebody takes it
    g.turns = true;
    screen.frames(30);
    NT_EXPECT(g.camera.yaw > home.yaw + 0.1f);
    NT_EXPECT_NEAR(g.camera.pitch, home.pitch, 1e-6f);
    screen.press(middle);
    NT_EXPECT(!g.turns);
    const f32 yaw = g.camera.yaw;
    // Drag to the right: the model turns with the hand, so the camera goes left around it. Down: it comes over the top
    screen.move(middle + Vec2{0.2f * high, 0});
    NT_EXPECT_NEAR(g.camera.yaw, yaw - 0.2f * kPi, 1e-3f);
    screen.move(middle + Vec2{0.2f * high, 0.2f * high});
    NT_EXPECT_NEAR(g.camera.pitch, home.pitch + 0.2f * kPi, 1e-3f);
    screen.move(middle + Vec2{0.25f * high, 3.0f * high});
    NT_EXPECT_NEAR(g.camera.pitch, OrbitCamera::kSteepest, 1e-5f); // from straight above
    screen.move(middle + Vec2{0.25f * high, -3.0f * high});
    NT_EXPECT_NEAR(g.camera.pitch, -OrbitCamera::kSteepest, 1e-5f); // and from below
    NT_EXPECT_NEAR(g.camera.distance, home.distance, 1e-4f);
    NT_EXPECT_NEAR(length(g.camera.target - home.target), 0.0f, 1e-5f);
    screen.release();
    const f32 after = g.camera.yaw;
    screen.move(middle);
    screen.frames(20);
    NT_EXPECT_EQ(g.camera.yaw, after); // the button is up, and it stays where it was left

    // The wheel comes closer, the right button moves what is looked at
    screen.wheel(2.0f);
    NT_EXPECT_NEAR(g.camera.distance, home.distance * 0.875f * 0.875f, 1e-3f);
    screen.press(middle, MouseButton::Right);
    screen.move(middle + Vec2{0.1f * high, 0});
    screen.release(MouseButton::Right);
    NT_EXPECT(length(g.camera.target - home.target) > 0.05f);
    NT_EXPECT_EQ(g.camera.yaw, after);
    // Shift and the left button too
    const Vec3 target = g.camera.target;
    screen.press(middle, MouseButton::Left, platform::kModifierShift);
    screen.move(middle + Vec2{0, 0.1f * high});
    screen.release();
    NT_EXPECT(length(g.camera.target - target) > 0.05f);
    NT_EXPECT_EQ(g.camera.yaw, after);

    // Two quick clicks put everything back
    screen.frames(60);
    screen.click(middle);
    screen.frames(4);
    screen.click(middle);
    NT_EXPECT_NEAR(g.camera.yaw, home.yaw, 1e-5f);
    NT_EXPECT_NEAR(g.camera.pitch, home.pitch, 1e-5f);
    NT_EXPECT_NEAR(g.camera.distance, home.distance, 1e-4f);
    NT_EXPECT_NEAR(length(g.camera.target - home.target), 0.0f, 1e-5f);
    // A drag that begins in a list does not turn the camera
    screen.frames(60);
    screen.press(g.nameList().panel().center());
    screen.move(middle);
    screen.release();
    NT_EXPECT_NEAR(g.camera.yaw, home.yaw, 1e-5f);
}

NT_TEST(Gallery, KeysTurnTheCameraAndSetTheSwitches) {
    Screen screen({1600, 900});
    GalleryScreen& g = screen.gallery;
    const OrbitCamera home = g.camera;
    const Place place = g.shown().place;
    screen.key(Key::Right, platform::kModifierShift);
    NT_EXPECT(g.camera.yaw > home.yaw);
    screen.key(Key::Up, platform::kModifierShift);
    NT_EXPECT(g.camera.pitch > home.pitch);
    screen.key(Key::Left, platform::kModifierControl);
    NT_EXPECT(length(g.camera.target - home.target) > 0.01f);
    screen.key(Key::Equals);
    NT_EXPECT(g.camera.distance < home.distance);
    screen.key(Key::Minus), screen.key(Key::Minus);
    NT_EXPECT(g.camera.distance > home.distance);
    NT_EXPECT(g.shown().place == place && g.shown().version == 1u); // the arrows with Shift or Ctrl do not choose
    screen.key(Key::Num0);
    NT_EXPECT_NEAR(g.camera.yaw, home.yaw, 1e-5f);
    NT_EXPECT_NEAR(g.camera.distance, home.distance, 1e-4f);
    NT_EXPECT_NEAR(length(g.camera.target - home.target), 0.0f, 1e-5f);

    // The switches: keys, and clicks on them
    NT_EXPECT(g.grid && !g.person && g.sky && !g.turns);
    screen.key(Key::Num1), screen.key(Key::Num2), screen.key(Key::Num4), screen.key(Key::Space);
    NT_EXPECT(!g.grid && g.person && !g.sky && g.turns);
    screen.key(Key::Num3);
    NT_EXPECT(!g.turns);
    screen.click(g.switchRect(GalleryScreen::kGrid).center());
    screen.click(g.switchRect(GalleryScreen::kPerson).center());
    screen.click(g.switchRect(GalleryScreen::kSky).center());
    screen.click(g.switchRect(GalleryScreen::kTurn).center());
    NT_EXPECT(g.grid && !g.person && g.sky && g.turns);
    NT_EXPECT(g.artStyle == render::ArtStyle::Realistic);
    screen.key(Key::Num6);
    NT_EXPECT(g.artStyle == render::ArtStyle::Anime);
    screen.key(Key::Num6);
    NT_EXPECT(g.artStyle == render::ArtStyle::PixelArt);
    screen.click(g.switchRect(GalleryScreen::kStyle).center());
    NT_EXPECT(g.artStyle == render::ArtStyle::Realistic);
    const f32 yaw = g.camera.yaw;
    screen.frames(5);
    NT_EXPECT(g.camera.yaw != yaw); // a click on a switch is not a hand on the view
    screen.key(Key::Right, platform::kModifierShift);
    NT_EXPECT(!g.turns); // a key that turns it is
    screen.key(Key::Minus);
    screen.click(g.switchRect(GalleryScreen::kReset).center());
    NT_EXPECT_NEAR(g.camera.distance, home.distance, 1e-4f);

    // Rooms and the simpler shape, for a model that has them: the switch appears, and goes through what there is
    NT_EXPECT(g.switchRect(GalleryScreen::kPart).empty());
    screen.key(Key::Num5);
    NT_EXPECT(g.shown().part == GalleryScreen::Part::Outside);
    screen.facts.hasRooms = screen.facts.hasFar = true;
    screen.frames(2);
    NT_REQUIRE(!g.switchRect(GalleryScreen::kPart).empty());
    screen.key(Key::Num5);
    NT_EXPECT(g.shown().part == GalleryScreen::Part::WithRooms);
    screen.click(g.switchRect(GalleryScreen::kPart).center());
    NT_EXPECT(g.shown().part == GalleryScreen::Part::Far);
    screen.key(Key::Num5);
    NT_EXPECT(g.shown().part == GalleryScreen::Part::Outside);
    screen.facts.hasRooms = false;
    screen.frames(2);
    screen.key(Key::Num5);
    NT_EXPECT(g.shown().part == GalleryScreen::Part::Far);
    screen.facts.hasFar = false; // another model without them: from outside again
    screen.frames(2);
    NT_EXPECT(g.shown().part == GalleryScreen::Part::Outside && g.switchRect(GalleryScreen::kPart).empty());
}

NT_TEST(Gallery, ANewModelIsFramedAndTheWindowKeepsIt) {
    Screen screen({1600, 900});
    GalleryScreen& g = screen.gallery;
    const f32 small = g.camera.distance;
    // A larger one: the camera steps back and looks at its middle, from the same side
    g.camera.orbit(1.0f, 0.2f);
    const f32 yaw = g.camera.yaw, pitch = g.camera.pitch;
    screen.facts.bounds = boxOf({60, 6, 50}, {0, 3, 0}); // wide and low: the width of the view decides
    screen.frames(2);
    NT_EXPECT(g.camera.distance > 5.0f * small);
    NT_EXPECT_NEAR(length(g.camera.target - Vec3{0, 3, 0}), 0.0f, 1e-4f);
    NT_EXPECT_NEAR(g.camera.yaw, yaw, 1e-6f);
    NT_EXPECT_NEAR(g.camera.pitch, pitch, 1e-6f);
    // Another window: all of it is still in the picture
    const f32 wide = g.camera.distance;
    screen.extent = {500, 1000};
    screen.frames(2);
    NT_EXPECT(g.stacked() && g.camera.distance != wide);
    const f32 aspect = g.viewRect().width() / g.viewRect().height();
    for (u32 corner = 0; corner < 8; ++corner) {
        const Aabb& box = screen.facts.bounds;
        Vec2 at;
        NT_REQUIRE(seen(g.camera, GalleryScreen::kFovY, aspect, {(corner & 1) ? box.max.x : box.min.x, (corner & 2) ? box.max.y : box.min.y, (corner & 4) ? box.max.z : box.min.z}, at));
        NT_EXPECT(abs(at.x) <= 1.0f && abs(at.y) <= 1.0f);
    }
    // But a distance that the player chose stays, whatever the window does
    screen.wheel(3.0f);
    const f32 chosen = g.camera.distance;
    screen.extent = {1600, 900};
    screen.frames(2);
    NT_EXPECT_EQ(g.camera.distance, chosen);
    // The same model again (another part of it, say) leaves the camera alone
    screen.frames(2);
    NT_EXPECT_EQ(g.camera.distance, chosen);

    // The figure for scale stands beside the model, on the ground, and is in the picture while it is shown
    screen.facts.bounds = boxOf({0.6f, 0.3f, 0.4f}, {0, 0.15f, 0}); // a small thing
    screen.frames(2);
    const f32 alone = g.camera.distance;
    const Vec3 feet = GalleryScreen::personFeet(screen.facts.bounds);
    NT_EXPECT(feet.x > screen.facts.bounds.max.x + 0.2f && feet.y == 0.0f);
    screen.key(Key::Num2);
    screen.frames(2);
    NT_EXPECT(g.person && g.camera.distance > 2.0f * alone);
    const f32 view = g.viewRect().width() / g.viewRect().height();
    Vec2 head, foot;
    NT_REQUIRE(seen(g.camera, GalleryScreen::kFovY, view, feet + Vec3{0, GalleryScreen::kPersonHigh, 0}, head) && seen(g.camera, GalleryScreen::kFovY, view, feet, foot));
    NT_EXPECT(abs(head.x) < 1.0f && abs(head.y) < 1.0f && abs(foot.x) < 1.0f && abs(foot.y) < 1.0f);
    screen.key(Key::Num2);
    screen.frames(2);
    NT_EXPECT_NEAR(g.camera.distance, alone, 1e-4f);

    // A model that is on its way, and one that cannot be read: the screen says so, and goes on
    screen.facts.state = GalleryScreen::Facts::State::Loading;
    screen.frames(2);
    screen.facts.state = GalleryScreen::Facts::State::Failed;
    screen.facts.bounds = Aabb::empty();
    screen.frames(2);
    screen.key(Key::Down);
    screen.frames(2);
    NT_EXPECT_EQ(g.shown().place.item, 1u); // the list still works
}
