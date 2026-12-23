#pragma once

#include "Core/Scene/Component.h"
#include "Render/API/IModel.h"

struct MeshComponent : Component {
    const IModel* model = nullptr;   // shared and locked, the component doesn't own it

    std::unique_ptr<Component> clone() const override { return std::make_unique<MeshComponent>(*this); }

    void draw(const glm::mat4& world, IShader& shader) const override {
        if (!model) return;
        shader.setMat4("model", world);
        model->Draw();
    }
};
