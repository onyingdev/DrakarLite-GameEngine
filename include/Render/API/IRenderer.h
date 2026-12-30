// renderer interface, agnostic backend. Makes use of factory pattern
#pragma once

#include <cstdint>
#include <glm/glm.hpp>
#include "Render/API/RendererCreateInfo.h"

//include render settings
// include render types (lights, uniforms, models, camera, material etc)
// i think I should decouple the render types onto separete files, the og engine has
// all in the same file and can be hard to review

class IRenderer {
    public:
        virtual ~IRenderer() = default;

        // initialization. framebuffer size is the final window
        virtual void init(const RendererCreateInfo& createInfo) = 0;

        // TODO: once we include render settings by yaml/json implement this function
        // should also consider of passing EVERYTHING via VFS instead of skipping certain files.
        //virtual void applySettings(const RenderSettings& settings) = 0;
        //virtual const RenderSettings& settings() const = 0;

        /// The window was resized. Affects only the present pass.
        virtual void onResize(int framebufferWidth, int framebufferHeight) = 0;

        //virtual void beginScene(const CameraView& camera) = 0;
        virtual void beginScene() = 0; // no camera for now
        //virtual void setLights(const LightSet& lights) = 0;
        //virtual void submit(const RenderItem& item) = 0;
        //virtual void endScene() = 0;

        //set environment cubemaps and ambient lights
        //
        // draw wireframe debugger
        //
        // resize taget, for when we have models and we have to rescale them for each resize so perspective is not distorted
        //
        // flush scene
        //
        /// Call after the scene and before finishWindow. Everything drawn next goes into this box, on top of the scene.
        /// position = top-left corner, 0..1 of the picture. size = pixels of the picture, so it scales along with it.
        virtual void beginCanvasBox(const glm::vec2& position, const glm::vec2& size) = 0;

        /// The picture is ready. Clears the window for the editor, and puts the picture on it if no panel shows it.
        virtual void finishWindow(bool showPicture) = 0;

        /// The finished picture, for ImGui::Image. In OpenGL its number, another API can give a pointer.
        virtual std::uint64_t pictureTexture() const = 0;

        // the renderer's half of ImGui: drawing it. The window has the other half
        virtual void initUI() = 0;
        virtual void beginUI() = 0;   // every frame, before ImGui::NewFrame
        virtual void drawUI() = 0;    // after ImGui::Render, straight onto the window
        virtual void shutdownUI() = 0;

};
