#pragma once

#include <GLFW/glfw3.h>
#include "Render/API/IWindow.h"

struct GLFWMouse;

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
        std::vector<std::unique_ptr<IInputDevice>> createInputDevices() override;
        void initUI() override;
        void beginUI() override;
        void drawDetachedUI() override;
        void shutdownUI() override;
        GLLoaderFn glLoader() const override;

    private:
        // GLFW calls plain functions, so these are static; they find the object through the user pointer
        static void framebufferSizeCallback(GLFWwindow* window, int width, int height);
        static void scrollCallback(GLFWwindow* window, double x, double y);

        GLFWwindow* m_window = nullptr;
        GLFWMouse*  m_mouse  = nullptr;   // owned by the InputManager, only used to pass the wheel on
        int m_width  = 0;
        int m_height = 0;
};