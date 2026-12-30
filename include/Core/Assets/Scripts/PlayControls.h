#pragma once

#include "Core/Components/EngineScript.h"

// play / stop / pause with the keys, the editor's toolbar has buttons for the same. Has to be an EngineScript: a normal one could never start a stopped game
struct PlayControls : EngineScript {
    void tick(float /*dt*/) override {
        if (input().pressed("Play")) {
            if (world().live) world().stop();
            else              world().play();
        }

        if (input().pressed("Pause") && world().live) world().paused = !world().paused;
    }
};
