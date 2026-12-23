#pragma once

#include <memory>
#include <string>
#include <vector>
#include "Core/Scene/Item.h"

struct Scene {
    std::string name;
    std::vector<std::unique_ptr<GameItem>> gameItems;
    std::vector<std::unique_ptr<CanvasItem>> canvasItems;

    // a separate copy to play with. Nested scenes are copied too, once for every placement
    std::shared_ptr<Scene> makeLive() const;
    void start();
    void update(float dt);
};
