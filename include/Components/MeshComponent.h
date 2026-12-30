#pragma once

#include <string>
#include "Core/Scene/Component.h"
#include "Render/API/IModel.h"

struct MeshComponent : Component {
    const IModel* model = nullptr;   // shared and locked, the component doesn't own it
    std::string modelPath;           // the file it came from. The loader reads this and fills in model

    void fields(Fields& f) override { f.add("model", modelPath); }
    void fieldsChanged() override;   // shows the model of the new path

    void draw(const glm::mat4& world, IShader& shader) const override {
        if (!model) return;
        shader.setMat4("model", world);
        model->Draw();
    }
};
