#pragma once

#include <glad/glad.h>
#include <vector>
#include "Render/API/IModel.h"
#include "Render/API/RenderSettings.h"
#include "Render/Assets/ModelData.h"
#include "Render/GL/GLMesh.h"

class GLModel : public IModel {
    public:
        explicit GLModel(const ModelData& data, TextureFilter filter = TextureFilter::Trilinear);
        ~GLModel() override;

        GLModel(const GLModel&) = delete;
        GLModel& operator=(const GLModel&) = delete;

        void Draw() const override;
        void DrawInstanced(const std::vector<glm::mat4>& matrices) const override;

    private:
        void bindTexture(size_t mesh) const;

        std::vector<GLMesh> m_meshes;
        std::vector<int>    m_meshTexture;
        std::vector<GLuint> m_textures;
        GLuint              m_whiteTexture = 0;
        GLuint              m_matrices = 0;   // for DrawInstanced, filled again on every call
};
