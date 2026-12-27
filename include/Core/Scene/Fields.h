#pragma once

#include <string>

// a component shows its values to this, by name. Whoever needs them brings its own version:
// loading fills them in from a file. Saving and the inspector can use the same list later
struct Fields {
    virtual ~Fields() = default;

    virtual void add(const std::string& name, float& value) = 0;
    virtual void add(const std::string& name, bool& value) = 0;
    virtual void add(const std::string& name, std::string& value) = 0;
};
