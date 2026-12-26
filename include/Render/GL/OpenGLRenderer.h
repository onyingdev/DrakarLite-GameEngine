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
        void finishWindow() override;
        void beginCanvasBox(const glm::vec2& position, const glm::vec2& size) override;
        void initUI() override;
        void beginUI() override;
        void drawUI() override;
        void shutdownUI() override;

    private:
        // window size
        int m_width  = 0;
        int m_height = 0;

        // where the picture sits on the window, without the black bars. Set by finishWindow
        int m_pictureX      = 0;
        int m_pictureY      = 0;
        int m_pictureWidth  = 0;
        int m_pictureHeight = 0;

        // internal resolution: the scene is drawn at this size, then scaled onto the window
        int m_renderWidth  = 0;
        int m_renderHeight = 0;
        unsigned int m_fbo          = 0;
        unsigned int m_colorTexture = 0;
        unsigned int m_depthBuffer  = 0;
};