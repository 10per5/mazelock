#include "render_manager.hpp"

#include "graphics/raycaster.hpp"
#include "drawer.hpp"
#include "algorithm/maze.hpp"
#include "entity/entity_thread.hpp"
#include "player/player.hpp"
#include "ui/minimap.hpp"

RenderManager::RenderManager(Raycaster& rc, EntityThread& entities,
                             Drawer& drawer, MazeGenerator& maze, Player& player)
    : rc_(rc), entities_(entities), drawer_(drawer)
    , maze_(maze), player_(player) {}

void RenderManager::prepare(float wall_height) {
    rc_.cast(maze_, player_.pos_x(), player_.pos_y(),
             player_.dir_x(), player_.dir_y(), wall_height);

    auto& cb = rc_.color_buffer();
    const auto& db = rc_.depth_buffer();
    entities_.render_sprites(cb.data(), db.data(), entities_.camera(),
                             rc_.render_width(), rc_.render_height(),
                             wall_height);
}

void RenderManager::draw(Surface surface, GameStateMachine::State state,
                         float wall_height) {
    if (!surface.valid()) return;

    bool locked = (state == GameStateMachine::State::LOCKED);
    drawer_.frame(surface, rc_, wall_height,
                  locked ? 0u : entities_.screen_overlay_color(),
                  locked ? 0.0f : entities_.screen_overlay_alpha());

    if (!locked)
        draw_minimap(surface, maze_, entities_.entities(),
                     player_.pos_x(), player_.pos_y(),
                     player_.dir_x(), player_.dir_y(),
                     player_.path());
}
