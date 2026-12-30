#pragma once

#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

//transform is not a component anymore. Its built in for each type of Object (canvas or GameObject)

struct Transform3D {
    glm::vec3 position{0.0f};   // relative to the parent
    glm::vec3 rotation{0.0f};   // degrees around each axis: x = look up/down, y = turn left/right, z = tilt
    glm::vec3 scale{1.0f};

    glm::mat4 matrix() const {
        glm::mat4 m = glm::translate(glm::mat4(1.0f), position);
        m = m * glm::mat4_cast(orientation());
        return glm::scale(m, scale);
    }

    // the same rotation as a quaternion, for physics and smooth turning
    // only the angles are stored, so the two can never disagree
    glm::quat orientation() const {
        return glm::angleAxis(glm::radians(rotation.y), glm::vec3(0.0f, 1.0f, 0.0f))
             * glm::angleAxis(glm::radians(rotation.x), glm::vec3(1.0f, 0.0f, 0.0f))
             * glm::angleAxis(glm::radians(rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
    }

    // turns a quaternion back into angles. They can differ from the ones it was made from, but give the same rotation
    // not glm::eulerAngles: it uses another axis order
    void setOrientation(const glm::quat& q) {
        const glm::mat3 m = glm::mat3_cast(glm::normalize(q));   // m[column][row]
        const float cosX = std::sqrt(m[0][1] * m[0][1] + m[1][1] * m[1][1]);

        glm::vec3 angles;
        angles.x = std::atan2(-m[2][1], cosX);
        if (cosX > 0.0001f) {
            angles.y = std::atan2(m[2][0], m[2][2]);
            angles.z = std::atan2(m[0][1], m[1][1]);
        } else {
            // looking straight up or down: y and z turn around the same line, so y takes it all
            angles.y = std::atan2(-m[0][2], m[0][0]);
            angles.z = 0.0f;
        }
        rotation = glm::degrees(angles);
    }

    // where the object's own axes point, relative to the parent. No rotation looks towards -Z, like the camera
    glm::vec3 forward() const { return orientation() * glm::vec3(0.0f, 0.0f, -1.0f); }
    glm::vec3 right()   const { return orientation() * glm::vec3(1.0f, 0.0f, 0.0f); }
    glm::vec3 up()      const { return orientation() * glm::vec3(0.0f, 1.0f, 0.0f); }
};

struct Transform2D {
    glm::vec2 position{0.0f};   // top-left corner, 0..1 of the parent's box (the window if no parent)
    glm::vec2 size{100.0f};     // pixels, so shapes don't stretch with the window
    float rotation = 0.0f;      // degrees
};
