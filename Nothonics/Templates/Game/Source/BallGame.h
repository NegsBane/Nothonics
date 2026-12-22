#pragma once

#include <Nothonics/Asset/Loaders.h>
#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Runtime/Game.h>

// Roll the ball and collect the coins. Levels are text files: # wall, o coin, @ start of the ball.
class BallGame final : public nt::runtime::Game {
public:
    bool onStart(nt::runtime::Engine& engine) override;
    void onUpdate(nt::runtime::Engine& engine, nt::f64 deltaSeconds) override;
    void onUi(nt::runtime::Engine& engine, nt::ui::Context& ui) override;

private:
    void buildLevel(nt::StringView text);
    void push();    // a fixed step: the player's input moves the ball
    void collect(); // each frame: coins that the ball has touched
    void follow();  // each frame, last: the camera
    nt::runtime::Entity add(nt::Vec3 position, nt::render::MeshId mesh, nt::render::MaterialId material);

    nt::runtime::Engine* m_engine = nullptr;
    nt::input::Action* m_move = nullptr;
    nt::input::Action* m_restart = nullptr;

    nt::asset::AssetHandle<nt::asset::Blob> m_levelFile;
    nt::asset::AssetHandle<nt::runtime::ColorTexture> m_groundTexture;
    nt::asset::AssetHandle<nt::audio::Sound> m_coinSound;
    nt::u32 m_levelVersion = 0;

    nt::render::MeshId m_ballMesh = nt::render::kInvalidMesh, m_wallMesh = nt::render::kInvalidMesh, m_coinMesh = nt::render::kInvalidMesh, m_groundMesh = nt::render::kInvalidMesh;
    nt::render::MaterialId m_ballLook, m_wallLook, m_coinLook, m_groundLook;

    nt::Array<nt::runtime::Entity> m_level; // everything that a restart removes
    nt::Array<nt::runtime::Entity> m_coins;
    nt::runtime::Entity m_ball, m_camera;
    nt::Vec3 m_start;
    nt::u32 m_total = 0;
};
