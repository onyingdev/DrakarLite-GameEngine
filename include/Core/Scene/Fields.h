#pragma once

#include <string>
#include <glm/glm.hpp>

// a component shows its values to this, by name. Whoever needs them brings its own version:
// loading fills them in from a file, the inspector draws them. Saving can use the same list later
// a new kind of value gets a line here. The compiler then points at everyone who has to handle it
struct Fields {
    virtual ~Fields() = default;

    virtual void add(const std::string& name, float& value) = 0;
    virtual void add(const std::string& name, int& value) = 0;
    virtual void add(const std::string& name, bool& value) = 0;
    virtual void add(const std::string& name, std::string& value) = 0;
    virtual void add(const std::string& name, glm::vec2& value) = 0;
    virtual void add(const std::string& name, glm::vec3& value) = 0;
};
