#pragma once

#include <glad/glad.h>
#include <vector>
#include "Render/API/IModel.h"
#include "Render/Assets/ModelData.h"
#include "Render/GL/GLMesh.h"

class GLModel : public IModel {
    public:
        explicit GLModel(const ModelData& data);
        ~GLModel() override;

        GLModel(const GLModel&) = delete;
        GLModel& operator=(const GLModel&) = delete;

        void Draw() const override;

    private:
        std::vector<GLMesh> m_meshes;
        std::vector<int>    m_meshTexture;
        std::vector<GLuint> m_textures;
        GLuint              m_whiteTexture = 0;
};
