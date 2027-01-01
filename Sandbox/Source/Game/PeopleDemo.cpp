#include <Game/PeopleDemo.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Customization/Randomize.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>

namespace sandbox {

using namespace nt;
using namespace nt::characters;
using namespace nt::runtime;

namespace {
CVar<String> gFile("sandbox.peopleFile", "", "People demo: a file with those who are shown; empty: a woman and a man of each race");
CVar<String> gView("sandbox.peopleView", "body", "People demo: body, upper, lower, hands, feet, face or eyes");
CVar<f32> gYaw("sandbox.peopleYaw", 20.0f, "People demo: how far they are turned, degrees; 0 looks at the camera, 180 away from it");
CVar<f32> gPitch("sandbox.peoplePitch", 4.0f, "People demo: how far the camera looks down, degrees");
CVar<f32> gZoom("sandbox.peopleZoom", 1.0f, "People demo: 2 shows everything twice as large");
CVar<f32> gApart("sandbox.peopleApart", 0.0f, "People demo: meters between two of them; 0: what the view needs");
CVar<i32> gMood("sandbox.peopleMood", 0, "People demo: 1 they walk, 2 they run, 3 they crouch, 4 they lie, 5 arms and legs apart as in a turnaround, 6 ready to go, 7 armed, 8 they strike, 9 they ride, 10 they climb, 11 they row, 12 they block, 13 they draw a bow, 14 they swim, 15 they aim with a longbow, 16 they turn on the spot, 17 they run and stop");
CVar<f32> gWind("sandbox.peopleWind", 0.0f, "People demo: wind from the left of the picture, m/s");
CVar<f32> gAside("sandbox.peopleAside", 0.0f, "People demo: the camera stands so many meters further to the right");
CVar<f32> gHigher("sandbox.peopleHigher", 0.0f, "People demo: and so many higher");
CVar<bool> gEqual("sandbox.peopleEqual", false, "People demo: all are shown equally tall, to compare how they are built");
CVar<f32> gSun("sandbox.peopleSun", 0.6f, "People demo: where the sun stands, radians; 0 is behind the camera");
CVar<bool> gPlain("sandbox.peoplePlain", true, "People demo: a gray wall behind them instead of the sky");

bool armed() { return gMood.get() == 7 || gMood.get() == 8 || gMood.get() == 12 || gMood.get() == 13; }

// Heights are shares of a person: 1 is the top of the head
struct View {
    const char* name;
    f32 middle, tall, wide; // of a person of 1.8 m, in meters
};
constexpr View kViews[] = {{"body", 0.92f, 2.05f, 1.0f}, {"upper", 1.35f, 0.95f, 0.75f}, {"lower", 0.48f, 1.1f, 0.65f}, {"hands", 0.8f, 0.42f, 0.8f}, {"feet", 0.13f, 0.36f, 0.5f}, {"face", 1.63f, 0.36f, 0.34f}, {"eyes", 1.683f, 0.06f, 0.14f}};

// Arms and legs apart, as people stand in the drawings that they are modeled after
void spread(Person& person, animation::Pose& pose, Span<Transform> model, f32, void*) {
    const animation::Skeleton& skeleton = person.kit().skeleton;
    pose = skeleton.restPose();
    for (u32 side = 0; side < 2; ++side) {
        const f32 out = side ? 1.0f : -1.0f;
        pose.joints[side ? kShoulderR : kShoulderL].rotation = Quat::fromAxisAngle({0, 0, 1}, out * 0.56f), pose.joints[side ? kElbowR : kElbowL].rotation = Quat::fromAxisAngle({1, 0, 0}, 0.12f);
        pose.joints[side ? kThighR : kThighL].rotation = Quat::fromAxisAngle({0, 0, 1}, out * 0.09f), pose.joints[side ? kAnkleR : kAnkleL].rotation = Quat::fromAxisAngle({0, 0, 1}, -out * 0.09f);
    }
    animation::localToModel(skeleton, pose.joints.span(), model);
}

const View& view() {
    for (const View& one : kViews) {
        if (StringView(gView.get()) == one.name) return one;
    }
    return kViews[0];
}
} // namespace

bool PeopleDemo::build() {
    free = false;
    ground(60.0f, 0x6A6A6A, 0x666666);
    setSun(0.75f, gSun.get(), 80000.0f, 0xFFF4E8);
    if (gPlain.get()) dimSky(Vec3{2600.0f, 2700.0f, 2800.0f}, Vec3{1500.0f, 1550.0f, 1600.0f}); // a plain wall, lighter above

    String text;
    JsonDocument file(heapAllocator());
    if (const String path(gFile.get()); path.empty()) {
        text = "{\"people\": [";
        const char* const sexes[] = {"female", "male"};
        const char* const races[] = {"human", "elf", "dwarf", "halfling", "orc", "gnome", "cinderscale", "fenhorn"};
        for (const char* const race : races) {
            for (const char* const sex : sexes) text.appendFormat("%s{\"custom\": {\"species\": \"%s\", \"sex\": \"%s\", \"seed\": 7}}", text.view().endsWith("[") ? "" : ", ", race, sex);
        }
        text.append("]}");
    } else if (platform::readTextFile(path.cStr(), text) != platform::FileError::None) NT_LOG_ERROR("People", "Cannot read %s", path.cStr());
    if (!file.parse(text.view())) NT_LOG_ERROR("People", "The file is not JSON: line %u, %s", file.error().line, file.error().message ? file.error().message : "");

    if (gMood.get() == 15) m_bow.make(engine());
    if (armed()) m_armory.create(engine());
    if (gMood.get() == 9) {
        CreatureLook horse;
        horse.model = Name("Horse"), horse.saddle = true;
        wardrobe().dress(horse, 4, m_horse);
    }
    if (gMood.get() == 14) { // water that nobody sees
        ForceZone water;
        water.field = physics::ForceField::water(0.0f);
        world().create(LocalTransform{Transform::fromTranslation({0, 2.3f, 0})}, water);
    }
    const View& seen = view();
    const Span<const JsonValue> all = file.root()["people"].items();
    f32 x = 0.0f;
    for (const JsonValue& written : all) {
        UniquePtr<Shown> one = makeUnique<Shown>(armed());
        one->arms = String(written["arms"].asString());
        FolkLook look;
        look.garment = FolkLook::Garment::None, look.footwear = FolkLook::Footwear::Bare, look.fists = false, look.undressed = true, look.detail = 2.0f;
        readFolk(written["look"], look);
        String config;
        if (written["custom"].isObject()) {
            JsonWriter writer(config);
            writeJson(writer, written["custom"]);
        }
        // {"chance": {"species": "elf", "sex": "female", "seed": 7}}: somebody as chance makes them
        if (written["chance"].isObject() && !wardrobe().catalog()) engine().assets().finishLoading();
        if (const JsonValue& chance = written["chance"]; chance.isObject() && wardrobe().catalog()) {
            custom::Config somebody;
            custom::RandomOptions options;
            options.seed = static_cast<u32>(chance["seed"].asNumber());
            if (custom::randomPerson(somebody, *wardrobe().catalog(), Name(chance["species"].asString()), Name(chance["sex"].asString()), options)) {
                JsonWriter writer(config);
                somebody.write(writer, *wardrobe().catalog());
            }
        }
        const f32 apart = gApart.get() > 0.0f ? gApart.get() : seen.wide;
        one->x = x + apart * 0.5f, x += apart;
        one->yaw = kPi + (gYaw.get() + static_cast<f32>(written["yaw"].asNumber())) * kDegreesToRadians;
        one->size = look.height;
        wardrobe().dress(look, 7, one->kit, config.view());
        m_shown.push(move(one));
    }
    // Whole people in rows of eight, one above the other
    m_rows = seen.tall > 2.0f ? (m_shown.size() + 7) / 8 : 1;
    m_width = max(m_rows > 1 ? x * 8.0f / static_cast<f32>(m_shown.size()) : x, seen.wide);
    for (u32 i = 0; i < m_shown.size() && m_rows > 1; ++i) m_shown[i]->x -= static_cast<f32>(i / 8) * m_width, m_shown[i]->lift = static_cast<f32>(m_rows - 1 - i / 8) * seen.tall;
    return true;
}

void PeopleDemo::clear() {
    for (UniquePtr<Shown>& one : m_shown) {
        if (&one->person != &one->alone) one->fighter.destroy();
        else one->archer.destroy(), one->person.destroy();
        one->horse.destroy(), wardrobe().release(one->kit);
    }
    m_shown.clear();
}

void PeopleDemo::frame(f32 dt) {
    m_time += dt;
    const View& seen = view();
    // The camera looks from far away, so that nobody is seen from the side
    constexpr f32 kFov = 0.22f;
    const Vec2 screen = screenSize();
    const bool faces = seen.middle > 1.5f; // all of them at one height, however long their legs and necks are
    constexpr f32 kFacesUp = 0.9f;
    const f32 aspect = screen.x / max(screen.y, 1.0f), tall = max(seen.tall * static_cast<f32>(m_rows), m_width / aspect) / max(gZoom.get(), 0.1f), away = max(tall * 0.5f / tan(kFov * 0.5f), 6.0f), down = gPitch.get() * kDegreesToRadians;
    lens().fovY = 2.0f * atan2(tall * 0.5f, away); // (and a face from just as far, as through a long lens)
    Vec3 middle{gAside.get(), seen.middle + seen.tall * 0.5f * static_cast<f32>(m_rows - 1) + gHigher.get() + (faces ? kFacesUp : 0.0f), 0.0f};
    if (const i32 mood = gMood.get(); (mood == 1 || mood == 2 || mood == 14 || mood == 17) && !m_shown.empty() && m_shown[0]->person.exists()) { // with those who go somewhere
        const Shown& first = *m_shown[0];
        const Vec3 feet = first.person.shownFeet();
        middle.x += feet.x - (first.x - m_width * 0.5f), middle.z += feet.z;
    }
    look.translation = middle + Vec3{0.0f, sin(down) * away, cos(down) * away};
    look.rotation = Quat::lookRotation(middle - look.translation);
    if (wardrobe().waiting() > 0) return;
    for (UniquePtr<Shown>& one : m_shown) {
        if (one->person.exists()) {
            if (&one->person != &one->alone) one->fighter.update(dt, {.block = gMood.get() == 12, .attack = gMood.get() == 8}, one->person.feet() + one->person.facing() * 2.0f + Vec3{0, 0.2f, 0}, true), gMood.get() == 13 && one->fighter.cast(true), one->fighter.place(nullptr);
            if (gMood.get() == 15) {
                const Vec3 target = Vec3{one->x - m_width * 0.5f, 1.5f, 0} + Vec3{-sin(one->yaw), 0, -cos(one->yaw)} * 20.0f;
                one->archer.update({.aim = true, .draw = m_time > 1.6f, .target = target}, dt, nullptr);
                one->person.turn(one->yaw + one->archer.stance(), 9.0f, dt);
            }
            continue;
        }
        if (one->kit.size > 0.0f) one->size = gEqual.get() ? 1.0f : one->kit.size;
        // Whole people stand on the ground. For the rest each has a step to stand on, so that all faces are at one height
        const bool whole = seen.tall > 2.0f;
        if (!whole) one->lift = max(seen.middle * (1.0f - one->size), 0.0f);
        if (faces) one->lift = kFacesUp + 1.58f - inverse(one->kit.skeleton.inverseBind[kHead]).transformPoint({}).y * one->size;
        const f32 at = one->x - m_width * 0.5f;
        if (one->lift > 0.02f) block({at, one->lift - 0.02f, 0.0f}, Vec3{whole ? 0.9f : 0.4f, 0.04f, 0.5f}, paint(0x6A6A6A, 0.9f));
        const Vec3 feet{at, max(one->lift, 0.0f) + 0.01f, 0.0f};
        if (&one->person != &one->alone) {
            using packs::medieval::Weapon;
            using packs::medieval::OffHand;
            const u32 number = static_cast<u32>(&one - m_shown.data());
            one->fighter.create(engine(), one->kit, one->arms == "shield" || one->arms == "mace" ? m_armory.arms(one->arms == "mace" ? Weapon::Mace : Weapon::Sword, OffHand::Shield, 0, 0x7A2430) : !one->arms.empty() ? m_armory.arms(packs::medieval::weaponNamed(one->arms.view())) : number % 3 == 1 ? m_armory.arms(Weapon::Hammer) : number % 3 == 2 ? m_armory.arms(Weapon::Bow) : m_armory.arms(Weapon::Sword, OffHand::Shield, 0, 0x7A2430), feet, one->yaw, one->size);
            continue;
        }
        one->person.create(engine(), one->kit, feet, one->yaw, one->size);
        if (gMood.get() == 15) one->archer.create(engine(), one->person, m_bow.gear, {});
        if (gMood.get() == 9) {
            one->horse.create(engine(), m_horse, feet, one->yaw, 1.05f);
            one->mount.create(one->horse), one->mount.getOn(one->person);
        }
        if (gMood.get() == 10) { // a ladder of eleven rungs
            const Vec3 ahead = one->person.facing();
            Ladder ladder;
            ladder.foot = {}, ladder.top = Vec3{0, 3.3f, 0} + ahead * 0.9f, ladder.rungs = 11, ladder.rung = Vec3{0, 0.3f, 0} + ahead * 0.42f, ladder.next = {0, 0.3f, 0}, ladder.ends = Vec3{0, 3.9f, 0} + ahead * 0.42f, ladder.width = 0.5f;
            world().create(LocalTransform{Transform::fromTranslation(feet)}, move(ladder));
            const Vec3 side = cross(ahead, {0, 1, 0});
            for (u32 rung = 0; rung < 11; ++rung) block(feet + Vec3{0, 0.3f * static_cast<f32>(rung + 1), 0} + ahead * 0.42f, {abs(side.x) * 0.5f + 0.03f, 0.03f, abs(side.z) * 0.5f + 0.03f}, paint(0x6A4A2A, 0.9f));
        }
        if (gMood.get() == 11) {
            const Entity boat = world().create(LocalTransform{Transform{feet + Vec3{0, 0.42f, 0}, Quat::fromAxisAngle({0, 1, 0}, one->yaw), Vec3{1.0f}}});
            one->person.sitIn(boat, {0, 0.1f * one->size, 0}, 0.0f);
            one->person.rower.on = true;
        }
        one->person.atEase = gMood.get() != 6;
        if (gMood.get() == 5) one->person.adjust = &spread;
    }
}

void PeopleDemo::step(f32 dt) {
    const i32 mood = gMood.get();
    for (UniquePtr<Shown>& one : m_shown) {
        if (!one->person.exists()) continue;
        if (&one->person != &one->alone) one->fighter.step(dt);
        if (mood == 9) one->mount.stand(dt);
        if (mood == 10) one->person.turn(one->yaw, 10.0f, dt), one->person.walk(one->person.facing() * (m_time < 1.2f ? 1.0f : 0.0f), dt);
        if (mood == 11) { // the oars go round
            Rower::Grips& grips = one->person.rower.grips;
            const Vec3 hips = one->kit.skeleton.rest[kHips].translation;
            const f32 t = m_time * 2.2f;
            for (u32 side = 0; side < 2; ++side) grips.hands[side] = hips + Vec3{side ? 0.14f : -0.14f, 0.24f + 0.05f * sin(t), -0.42f - 0.16f * cos(t)} / one->size;
            grips.feet = hips + Vec3{0, -0.42f, -0.56f} / max(one->size, 0.6f);
        }
    }
    for (UniquePtr<Shown>& one : m_shown) {
        if (!one->person.exists()) continue;
        one->person.wind = {gWind.get(), 0.0f, 0.0f};
        if (mood == 16) one->person.turn(one->yaw + (modulo(m_time, 2.4f) < 1.2f ? 1.9f : 0.0f), 7.0f, dt), one->person.walk({}, dt);
        if (mood == 17) one->person.walk(one->person.facing() * (modulo(m_time, 2.4f) < 1.2f ? 4.5f : 0.0f), dt);
        if (mood == 3) one->person.crouch(true);
        if (mood == 4) one->person.lie(true);
        if (mood == 1 || mood == 2 || mood == 14) one->person.walk(one->person.facing() * (mood == 2 ? 4.5f : 1.5f), dt); // all as fast, so that the camera can go along
    }
}

} // namespace sandbox
