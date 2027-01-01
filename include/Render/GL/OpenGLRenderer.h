#pragma once

#include <glad/glad.h>
#include "Render/API/IRenderer.h"

class OpenGLRenderer : public IRenderer {
    public:
        OpenGLRenderer() = default;
        ~OpenGLRenderer() override;

        OpenGLRenderer(const OpenGLRenderer&) = delete;
        OpenGLRenderer& operator=(const OpenGLRenderer&) = delete;

        void init(const RendererCreateInfo& createInfo) override;
        void onResize(int framebufferWidth, int framebufferHeight) override;
        void beginScene() override;
        void beginCanvasBox(const glm::vec2& position, const glm::vec2& size) override;
        void finishWindow(bool showPicture) override;
        std::uint64_t pictureTexture() const override { return m_colorTexture; }
        void initUI() override;
        void beginUI() override;
        void drawUI() override;
        void shutdownUI() override;

    private:
        // window size
        int m_width  = 0;
        int m_height = 0;

        // internal resolution: the picture is drawn at this size, then scaled onto the window or the Game panel
        int m_renderWidth  = 0;
        int m_renderHeight = 0;
        glm::vec3 m_backgroundColor = glm::vec3(0.0f);
        unsigned int m_fbo          = 0;
        unsigned int m_colorTexture = 0;
        unsigned int m_depthBuffer  = 0;
};