#pragma once

#include "game/game_state_machine.hpp"
#include "graphics/surface.hpp"

class Raycaster;
class EntityThread;
class Drawer;
class MazeGenerator;
class Player;

class RenderManager {
public:
    RenderManager(Raycaster& rc, EntityThread& entities,
                  Drawer& drawer, MazeGenerator& maze, Player& player);

    // Cast the scene into the raycaster buffers once per frame.
    void prepare(float wall_height);
    // Draw the prepared scene into any display surface.
    void draw(Surface surface, GameStateMachine::State state, float wall_height);

private:
    Raycaster& rc_;
    EntityThread& entities_;
    Drawer& drawer_;
    MazeGenerator& maze_;
    Player& player_;
};
