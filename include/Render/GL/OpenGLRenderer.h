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

    private:
        int m_width  = 0;
        int m_height = 0;
};