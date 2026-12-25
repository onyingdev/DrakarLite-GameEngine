#pragma once

#include "Core/Components/ScriptBase.h"

// game code: only while playing
struct Script : ScriptBase {
    bool canRun() const override { return world().live != nullptr; }
};
