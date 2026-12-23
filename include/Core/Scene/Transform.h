#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

//transform is not a component anymore. Its built in for each type of Item (canvas or GameItem)

struct Transform3D {
    glm::vec3 position{0.0f};   // relative to the parent
    glm::vec3 rotation{0.0f};   // degrees
    glm::vec3 scale{1.0f};

    glm::mat4 matrix() const {
        glm::mat4 m = glm::translate(glm::mat4(1.0f), position);
        m = glm::rotate(m, glm::radians(rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
        m = glm::rotate(m, glm::radians(rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
        m = glm::rotate(m, glm::radians(rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
        return glm::scale(m, scale);
    }
};

struct Transform2D {
    glm::vec2 position{0.0f};   // top-left corner, 0..1 of the parent's box (the window if no parent)
    glm::vec2 size{100.0f};     // pixels, so shapes don't stretch with the window
    float rotation = 0.0f;      // degrees
};
