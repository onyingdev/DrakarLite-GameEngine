#pragma once

#include <GLFW/glfw3.h>
#include "Render/API/IWindow.h"

class GLFWWindow : public IWindow {
    public:
        GLFWWindow(int width, int height, const char* title);
        ~GLFWWindow() override;

        GLFWWindow(const GLFWWindow&) = delete;
        GLFWWindow& operator=(const GLFWWindow&) = delete;

        void pollEvents() override;
        void swapBuffers() override;
        bool shouldClose() const override;
        void requestQuit() override;

        int width() const override  { return m_width; }
        int height() const override { return m_height; }

        double time() const override;
        GLLoaderFn glLoader() const override;

    private:
        // GLFW calls plain functions, so this is static; it finds the object through the user pointer
        static void framebufferSizeCallback(GLFWwindow* window, int width, int height);

        GLFWwindow* m_window = nullptr;
        int m_width  = 0;
        int m_height = 0;
};