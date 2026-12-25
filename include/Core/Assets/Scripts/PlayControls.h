#pragma once

#include "Core/Components/EngineScript.h"

// play / stop / pause. Has to be an EngineScript: a normal one could never start a stopped game
struct PlayControls : EngineScript {
    std::unique_ptr<Component> clone() const override { return std::make_unique<PlayControls>(*this); }

    void tick(float /*dt*/) override {
        if (input().pressed("Play")) {
            if (world().live) world().stop();
            else              world().play();
        }

        if (input().pressed("Pause") && world().live) {
            world().paused = !world().paused;
            if (world().paused) input().open("Pause");   // on top of Gameplay, so the player stops listening
            else                input().close("Pause");
        }
    }
};
