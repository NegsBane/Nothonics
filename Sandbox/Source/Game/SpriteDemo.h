#pragma once

#include <Game/WorldDemo.h>

#include <Nothonics/Packs/Pixels/Pictures.h>
#include <Nothonics/Render/TileMap.h>

namespace sandbox {

using nt::packs::pixels::Picture;

// Physics in 2D: things to throw around, a cart, a bridge and a wheel that turns, drawn with sprites and tiles, by day or
// by the light of lamps.
class SpriteDemo final : public WorldDemo {
public:
    SpriteDemo() : WorldDemo("Sprites") {}

private:
    bool flat() const override { return true; }
    bool build() override;
    void frame(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;

    Entity sprite(nt::render::SpriteTexture texture, nt::Vec2 at, nt::Vec2 size, nt::f32 layer = 0.0f, nt::LinearColor color = {1, 1, 1, 1});
    Entity solid(Entity entity, const nt::physics::Shape2D& shape, bool moves = true, nt::f32 bounce = 0.1f);
    Entity add(nt::Vec2 at, nt::u32 kind);
    void buildLand();
    void buildMachines();
    void joinLater(Entity a, Entity b, nt::physics::Joint2DDesc desc);

    nt::render::SpriteTexture m_pictures[static_cast<nt::u32>(Picture::Count)] = {};
    nt::render::SpriteTexture m_dot = 0, m_hills = 0;
    nt::render::TileMap m_map;
    nt::render::TileSet m_set;
    struct Waiting {
        Entity a, b;
        nt::physics::Joint2DDesc desc;
    };
    nt::Array<Waiting> m_waiting; // for their bodies
    nt::Array<Entity> m_things, m_slimes, m_lamps;
    Entity m_cart, m_hero;
    nt::physics::JointId m_wheels[2], m_drag;
    nt::input::Action *m_take = nullptr, *m_add = nullptr, *m_drive = nullptr;
    nt::u32 m_kind = 0, m_made = 0;
    bool m_night = false, m_drawing = false;
    nt::f32 m_light = 1.0f;
};

} // namespace sandbox
