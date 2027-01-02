#pragma once

#include <string>
#include "Core/Scene/Component.h"
#include "Render/API/IModel.h"
#include "Render/API/Material.h"

struct MeshComponent : Component {
    const IModel* model = nullptr;
    std::string modelPath;

    const Material* material = nullptr;   // shared too. Null = the normal look
    std::string materialPath;

    // replaces the material's values, only for this object. Only names the material has in its file
    //   mesh->values["uExplode"] = 0.5f;
    ShaderValues values;

    void fields(Fields& f) override {
        f.add("model", modelPath);
        f.add("material", materialPath);
    }
    void fieldsChanged() override;   // shows the model and material of the new paths

    // starts the material's shader with its values and returns it, or returns normal when there is none
    const IShader& startShader(const IShader& normal) const;

    void draw(const glm::mat4& world, IShader& shader) const override {
        if (!model) return;
        const IShader& used = startShader(shader);
        used.setMat4("model", world);
        model->Draw();
        if (&used != &shader) shader.use();
    }
};
