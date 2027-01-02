#pragma once

#include <glad/glad.h>
#include <string>
#include <vector>
#include "Render/API/IShader.h"

struct ShaderStage {
    GLenum kind;        // like GL_VERTEX_SHADER
    std::string name;   // for the messages
    std::string code;
};

class GLShader : public IShader {
    public:
        // throws with the driver's message when there is a mistake in the code
        explicit GLShader(const std::vector<ShaderStage>& stages);
        ~GLShader() override;

        GLShader(const GLShader&) = delete;
        GLShader& operator=(const GLShader&) = delete;

        void use() const override;
        bool has(const std::string& name) const override;

        void setBool (const std::string& name, bool value) const override;
        void setInt  (const std::string& name, int value) const override;
        void setFloat(const std::string& name, float value) const override;
        void setVec2 (const std::string& name, const glm::vec2& value) const override;
        void setVec3 (const std::string& name, const glm::vec3& value) const override;
        void setVec4 (const std::string& name, const glm::vec4& value) const override;
        void setMat3 (const std::string& name, const glm::mat3& value) const override;
        void setMat4 (const std::string& name, const glm::mat4& value) const override;
        void setTexture(const std::string& name, int slot, unsigned int texture) const override;

        GLuint id() const { return m_program; }

    private:
        GLuint m_program = 0;
};
