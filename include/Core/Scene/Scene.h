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

    // the first game item with this name, children included, or null
    // doesn't look inside nested scenes: names repeat there, so go step by step
    GameItem* find(const std::string& itemName) const;
};
