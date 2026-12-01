#include "Render/GL/OpenGLRenderer.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>

OpenGLRenderer::~OpenGLRenderer() {
    // later: delete VAOs, buffers, framebuffers... (the window must still be alive here)
}

void OpenGLRenderer::init(const RendererCreateInfo& info) {
    if (!info.window)
        throw std::runtime_error("[OpenGLRenderer] no window given");

    GLLoaderFn loader = info.window->glLoader();
    if (!loader)
        throw std::runtime_error("[OpenGLRenderer] window has no GL loader (not an OpenGL window?)");

    if (!gladLoadGLLoader(loader))
        throw std::runtime_error("[OpenGLRenderer] failed to load OpenGL functions");

    glEnable(GL_DEPTH_TEST);
    glClearColor(0.2f, 0.3f, 0.3f, 1.0f); //TODO: get from settings
    onResize(info.window->width(), info.window->height());

    std::cout << "[OpenGLRenderer] OpenGL " << (const char*)glGetString(GL_VERSION) << "\n";
}

void OpenGLRenderer::onResize(int framebufferWidth, int framebufferHeight) {
    m_width  = framebufferWidth;
    m_height = std::max(1, framebufferHeight); // a minimized window reports 0
    glViewport(0, 0, m_width, m_height);
}

void OpenGLRenderer::beginScene() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
}

void OpenGLRenderer::finishWindow() {
    // nothing yet: the window swaps buffers. Used once we draw to an offscreen framebuffer.
}