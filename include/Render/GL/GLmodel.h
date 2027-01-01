#pragma once

#include <glad/glad.h>
#include <vector>
#include "Render/API/IModel.h"
#include "Render/API/RenderSettings.h"
#include "Render/Assets/ModelData.h"
#include "Render/GL/GLMesh.h"

class GLModel : public IModel {
    public:
        explicit GLModel(const ModelData& data, TextureFilter filter = TextureFilter::Trilinear, bool faceCulling = false);
        ~GLModel() override;

        GLModel(const GLModel&) = delete;
        GLModel& operator=(const GLModel&) = delete;

        void Draw() const override;
        void DrawInstanced(const std::vector<glm::mat4>& matrices) const override;

    private:
        void bindMaterial(size_t mesh) const;

        std::vector<GLMesh> m_meshes;
        std::vector<int>    m_meshTexture;
        std::vector<bool>   m_meshCulling;   // true = the backs of its triangles aren't drawn
        std::vector<GLuint> m_textures;
        GLuint              m_whiteTexture = 0;
        GLuint              m_matrices = 0;   // for DrawInstanced, filled again on every call
};
