// renderer interface, agnostic backend. Makes use of factory pattern
#pragma once
//include render settings
// include render types (lights, uniforms, models, camera, material etc)
// i think I should decouple the render types onto separete files, the og engine has
// all in the same file and can be hard to review

class IRenderer {
    public:
        virtual ~IRenderer() = default;

        // initialization. framebuffer size is the final window
        virtual bool init(int framebufferWidth, int framebufferHeight) = 0;

        // TODO: once we include render settings by yaml/json implement this function
        //virtual void applySettings(const RenderSettings& settings) = 0;
        //virtual const RenderSettings& settings() const = 0;

        /// The window was resized. Affects only the present pass.
        virtual void onResize(int framebufferWidth, int framebufferHeight) = 0;

        //virtual void beginScene(const CameraView& camera) = 0;
        //virtual void setLights(const LightSet& lights) = 0;
        //virtual void submit(const RenderItem& item) = 0;
        //virtual void endScene() = 0;

        //set environment cubemaps and ambient lights
        //
        // draw wireframe debugger
        //
        // resize taget
        //
        // flush scene
        //
        virtual void finishWindow() {}

};
