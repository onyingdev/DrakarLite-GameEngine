#pragma once

#include "Core/Components/ScriptBase.h"

// tools: always, also when the game is stopped
// put them in World::tools, nothing else is updated while stopped
struct EngineScript : ScriptBase {
    bool canRun() const override { return true; }
};
