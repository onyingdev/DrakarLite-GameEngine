#pragma once

#include <string>
#include "Core/Scene/Component.h"
#include "Render/API/IModel.h"

struct MeshComponent : Component {
    const IModel* model = nullptr;   // shared and locked, the component doesn't own it
    std::string modelPath;           // the file it came from. The loader reads this and fills in model

    std::unique_ptr<Component> clone() const override { return std::make_unique<MeshComponent>(*this); }

    void fields(Fields& f) override { f.add("model", modelPath); }

    void draw(const glm::mat4& world, IShader& shader) const override {
        if (!model) return;
        shader.setMat4("model", world);
        model->Draw();
    }
};
