#pragma once

#include "Core/Components/EngineScript.h"

// play / stop. Has to be an EngineScript: a normal one could never start a stopped game
struct PlayControls : EngineScript {
    std::unique_ptr<Component> clone() const override { return std::make_unique<PlayControls>(*this); }

    void tick(float /*dt*/) override {
        if (!input().pressed("Play")) return;

        if (world().live) world().stop();
        else              world().play();
        input().setGroup("Gameplay", world().live != nullptr);
    }
};
