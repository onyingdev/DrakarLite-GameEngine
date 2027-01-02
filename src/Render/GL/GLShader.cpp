#include "Render/GL/GLShader.h"

#include <glm/gtc/type_ptr.hpp>
#include <stdexcept>

GLShader::GLShader(const std::vector<ShaderStage>& stages)
{
    std::vector<GLuint> shaders;
    std::string error;

    for (const ShaderStage& stage : stages) {
        const char* src = stage.code.c_str();
        const GLuint shader = glCreateShader(stage.kind);
        shaders.push_back(shader);
        glShaderSource(shader, 1, &src, nullptr);
        glCompileShader(shader);

        GLint ok = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[1024] = "";
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            error += "[GLShader] " + stage.name + ":\n" + log;
        }
    }

    if (error.empty()) {
        m_program = glCreateProgram();
        for (GLuint shader : shaders) glAttachShader(m_program, shader);
        glLinkProgram(m_program);

        GLint ok = 0;
        glGetProgramiv(m_program, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[1024] = "";
            glGetProgramInfoLog(m_program, sizeof(log), nullptr, log);
            glDeleteProgram(m_program);
            m_program = 0;
            error = "[GLShader] these don't fit together:\n";
            for (const ShaderStage& stage : stages) error += "  " + stage.name + "\n";
            error += log;
        }
    }

    for (GLuint shader : shaders) glDeleteShader(shader);
    if (!error.empty()) throw std::runtime_error(error);
}

GLShader::~GLShader()
{
    if (m_program) glDeleteProgram(m_program);
}

void GLShader::use() const
{
    glUseProgram(m_program);
}

bool GLShader::has(const std::string& name) const
{
    return glGetUniformLocation(m_program, name.c_str()) != -1;
}

void GLShader::setBool(const std::string& name, bool value) const
{
    glUniform1i(glGetUniformLocation(m_program, name.c_str()), value ? 1 : 0);
}

void GLShader::setInt(const std::string& name, int value) const
{
    glUniform1i(glGetUniformLocation(m_program, name.c_str()), value);
}

void GLShader::setFloat(const std::string& name, float value) const
{
    glUniform1f(glGetUniformLocation(m_program, name.c_str()), value);
}

void GLShader::setVec2(const std::string& name, const glm::vec2& value) const
{
    glUniform2fv(glGetUniformLocation(m_program, name.c_str()), 1, glm::value_ptr(value));
}

void GLShader::setVec3(const std::string& name, const glm::vec3& value) const
{
    glUniform3fv(glGetUniformLocation(m_program, name.c_str()), 1, glm::value_ptr(value));
}

void GLShader::setVec4(const std::string& name, const glm::vec4& value) const
{
    glUniform4fv(glGetUniformLocation(m_program, name.c_str()), 1, glm::value_ptr(value));
}

void GLShader::setMat3(const std::string& name, const glm::mat3& value) const
{
    glUniformMatrix3fv(glGetUniformLocation(m_program, name.c_str()), 1, GL_FALSE, glm::value_ptr(value));
}

void GLShader::setMat4(const std::string& name, const glm::mat4& value) const
{
    glUniformMatrix4fv(glGetUniformLocation(m_program, name.c_str()), 1, GL_FALSE, glm::value_ptr(value));
}

void GLShader::setTexture(const std::string& name, int slot, unsigned int texture) const
{
    glActiveTexture(GL_TEXTURE0 + slot);
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(glGetUniformLocation(m_program, name.c_str()), slot);
}
