#pragma once

#include <string>
#include <glm/glm.hpp>

class IShader {
    public:
        virtual ~IShader() = default;

        virtual void use() const = 0;

        // false = the shader has no uniform with this name, or doesn't do anything with it
        virtual bool has(const std::string& name) const = 0;

        virtual void setBool (const std::string& name, bool value) const = 0;
        virtual void setInt  (const std::string& name, int value) const = 0;
        virtual void setFloat(const std::string& name, float value) const = 0;
        virtual void setVec2 (const std::string& name, const glm::vec2& value) const = 0;
        virtual void setVec3 (const std::string& name, const glm::vec3& value) const = 0;
        virtual void setVec4 (const std::string& name, const glm::vec4& value) const = 0;
        virtual void setMat3 (const std::string& name, const glm::mat3& value) const = 0;
        virtual void setMat4 (const std::string& name, const glm::mat4& value) const = 0;

        // for a sampler2D. Every texture of one shader needs its own slot, 0 is the model's texture
        virtual void setTexture(const std::string& name, int slot, unsigned int texture) const = 0;
};
