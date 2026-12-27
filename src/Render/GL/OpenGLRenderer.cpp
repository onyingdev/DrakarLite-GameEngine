#include "Render/GL/OpenGLRenderer.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <imgui.h>
#include <imgui_impl_opengl3.h>

OpenGLRenderer::~OpenGLRenderer() {
    // the window must still be alive here
    if (m_fbo) { // 0 means init failed early, and OpenGL may not be loaded
        glDeleteFramebuffers(1, &m_fbo);
        glDeleteTextures(1, &m_colorTexture);
        glDeleteRenderbuffers(1, &m_depthBuffer);
    }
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
    onResize(info.window->width(), info.window->height());

    // offscreen target at the internal resolution
    m_renderWidth  = std::max(1, info.render.renderWidth);
    m_renderHeight = std::max(1, info.render.renderHeight);

    glGenFramebuffers(1, &m_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);

    glGenTextures(1, &m_colorTexture);
    glBindTexture(GL_TEXTURE_2D, m_colorTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_renderWidth, m_renderHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_colorTexture, 0);

    glGenRenderbuffers(1, &m_depthBuffer);
    glBindRenderbuffer(GL_RENDERBUFFER, m_depthBuffer);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, m_renderWidth, m_renderHeight);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_depthBuffer);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("[OpenGLRenderer] render target is incomplete");

    std::cout << "[OpenGLRenderer] OpenGL " << (const char*)glGetString(GL_VERSION) << "\n";
}

void OpenGLRenderer::onResize(int framebufferWidth, int framebufferHeight) {
    m_width  = framebufferWidth;
    m_height = std::max(1, framebufferHeight); // a minimized window reports 0
}

void OpenGLRenderer::beginScene() {
    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo); // draw offscreen, not on the window
    glViewport(0, 0, m_renderWidth, m_renderHeight);
    glClearColor(0.2f, 0.3f, 0.3f, 1.0f); //TODO: get from settings
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
}

void OpenGLRenderer::finishWindow() {
    // biggest size that fits the window without stretching the picture
    float scale = std::min((float)m_width / m_renderWidth, (float)m_height / m_renderHeight);
    m_pictureWidth  = (int)(m_renderWidth * scale);
    m_pictureHeight = (int)(m_renderHeight * scale);
    m_pictureX = (m_width - m_pictureWidth) / 2;
    m_pictureY = (m_height - m_pictureHeight) / 2;

    glBindFramebuffer(GL_FRAMEBUFFER, 0); // 0 = the real window
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f); // black bars
    glClear(GL_COLOR_BUFFER_BIT);

    glBindFramebuffer(GL_READ_FRAMEBUFFER, m_fbo);
    glBlitFramebuffer(0, 0, m_renderWidth, m_renderHeight,
                      m_pictureX, m_pictureY, m_pictureX + m_pictureWidth, m_pictureY + m_pictureHeight,
                      GL_COLOR_BUFFER_BIT, GL_LINEAR);
}

void OpenGLRenderer::beginCanvasBox(const glm::vec2& position, const glm::vec2& size) {
    int w = (int)size.x;
    int h = (int)size.y;
    int x = m_pictureX + (int)(position.x * m_pictureWidth);
    int y = m_pictureY + m_pictureHeight - (int)(position.y * m_pictureHeight) - h; // OpenGL counts y from the bottom

    glBindFramebuffer(GL_FRAMEBUFFER, 0); // the real window
    glViewport(x, y, w, h);

    // forget the depth of this box only, so nothing drawn earlier can cover it
    glScissor(x, y, w, h);
    glEnable(GL_SCISSOR_TEST);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
}

void OpenGLRenderer::initUI()     { ImGui_ImplOpenGL3_Init("#version 460"); }
void OpenGLRenderer::beginUI()    { ImGui_ImplOpenGL3_NewFrame(); }
void OpenGLRenderer::shutdownUI() { ImGui_ImplOpenGL3_Shutdown(); }

void OpenGLRenderer::drawUI() {
    glBindFramebuffer(GL_FRAMEBUFFER, 0); // the real window
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}
