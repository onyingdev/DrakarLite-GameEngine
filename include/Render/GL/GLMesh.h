#pragma once

#include <glad/glad.h>
#include <cstddef>
#include <vector>
#include "Render/API/IMesh.h"
#include "Render/Assets/ModelData.h"

//specific OpenGL mesh rendering

class GLMesh : public IMesh {
    public:
        GLMesh(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices)
        {
            glGenVertexArrays(1, &m_vao);
            glGenBuffers(1, &m_vbo);
            glGenBuffers(1, &m_ebo);

            glBindVertexArray(m_vao);

            glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
            glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ebo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Position));
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Normal));
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, TexCoords));

            glBindVertexArray(0);

            m_indexCount = static_cast<GLsizei>(indices.size());
        }

        ~GLMesh() override
        {
            release();
        }

        GLMesh(const GLMesh&) = delete;
        GLMesh& operator=(const GLMesh&) = delete;

        GLMesh(GLMesh&& other) noexcept
            : m_vao(other.m_vao), m_vbo(other.m_vbo), m_ebo(other.m_ebo), m_indexCount(other.m_indexCount)
        {
            other.m_vao = other.m_vbo = other.m_ebo = 0;
            other.m_indexCount = 0;
        }

        GLMesh& operator=(GLMesh&& other) noexcept
        {
            if (this != &other) {
                release();
                m_vao = other.m_vao;
                m_vbo = other.m_vbo;
                m_ebo = other.m_ebo;
                m_indexCount = other.m_indexCount;
                other.m_vao = other.m_vbo = other.m_ebo = 0;
                other.m_indexCount = 0;
            }
            return *this;
        }

        //Geometry draw call
        void Draw() const override
        {
            glBindVertexArray(m_vao);
            glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, nullptr);
            glBindVertexArray(0);
        }

        void DrawInstanced(GLsizei amount) const
        {
            glBindVertexArray(m_vao);
            glDrawElementsInstanced(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, nullptr, amount);
            glBindVertexArray(0);
        }

    private:
        //Clear buffers
        void release()
        {
            if (m_ebo) glDeleteBuffers(1, &m_ebo);
            if (m_vbo) glDeleteBuffers(1, &m_vbo);
            if (m_vao) glDeleteVertexArrays(1, &m_vao);
            m_vao = m_vbo = m_ebo = 0;
        }

        GLuint  m_vao = 0;
        GLuint  m_vbo = 0;
        GLuint  m_ebo = 0;
        GLsizei m_indexCount = 0;
};
