#include "Render/GL/GLShader.h"

#include <glm/gtc/type_ptr.hpp>
#include <fstream>
#include <sstream>
#include <stdexcept>

GLShader::GLShader(const std::string& vertexPath, const std::string& fragmentPath)
{
    const std::string paths[2] = { vertexPath, fragmentPath };
    const GLenum kinds[2] = { GL_VERTEX_SHADER, GL_FRAGMENT_SHADER };
    GLuint shaders[2] = { 0, 0 };

    for (int i = 0; i < 2; i++) {
        std::ifstream file(paths[i]);
        if (!file.is_open()) {
            if (shaders[0]) glDeleteShader(shaders[0]);
            throw std::runtime_error("[GLShader] cannot open " + paths[i]);
        }
        std::stringstream text;
        text << file.rdbuf();
        const std::string code = text.str();
        const char* src = code.c_str();

        shaders[i] = glCreateShader(kinds[i]);
        glShaderSource(shaders[i], 1, &src, nullptr);
        glCompileShader(shaders[i]);

        GLint ok = 0;
        glGetShaderiv(shaders[i], GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[1024];
            glGetShaderInfoLog(shaders[i], sizeof(log), nullptr, log);
            for (GLuint s : shaders) if (s) glDeleteShader(s);
            throw std::runtime_error("[GLShader] " + paths[i] + ":\n" + log);
        }
    }

    m_program = glCreateProgram();
    for (GLuint s : shaders) glAttachShader(m_program, s);
    glLinkProgram(m_program);
    for (GLuint s : shaders) glDeleteShader(s);

    GLint ok = 0;
    glGetProgramiv(m_program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(m_program, sizeof(log), nullptr, log);
        glDeleteProgram(m_program);
        m_program = 0;
        throw std::runtime_error("[GLShader] link failed (" + vertexPath + ", " + fragmentPath + "):\n" + log);
    }
}

GLShader::~GLShader()
{
    if (m_program) glDeleteProgram(m_program);
}

void GLShader::use() const
{
    glUseProgram(m_program);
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
