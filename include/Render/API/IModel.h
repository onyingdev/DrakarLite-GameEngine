#pragma once

#include <vector>
#include <glm/glm.hpp>

//model interface, different for specific backend, used in combination of custom format loader.

class IModel {
    public:
        virtual ~IModel() = default;

        virtual void Draw() const = 0;

        // one copy per matrix, all sent at once. The shader's "instanced" must be on
        virtual void DrawInstanced(const std::vector<glm::mat4>& matrices) const = 0;
};
