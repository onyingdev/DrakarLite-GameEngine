#include "Components/MeshComponent.h"
#include "Core/engine.h"
#include "Core/Scene/ComponentTypes.h"

void MeshComponent::fieldsChanged() {
    Engine& engine = Engine::instance();
    model = engine.files().exists(modelPath) ? engine.scenes().loadModel(modelPath) : nullptr;
    material = engine.files().exists(materialPath) ? engine.scenes().materials.load(materialPath) : nullptr;
}

const IShader& MeshComponent::startShader(const IShader& normal) const {
    if (!material || !material->program) return normal;
    const IShader& shader = *material->program;
    shader.use();

    for (const auto& [name, standard] : material->values) {
        const auto own = values.find(name);
        const ShaderValue& value = own == values.end() ? standard : own->second;
        if (auto* yes    = std::get_if<bool>(&value))      shader.setBool(name, *yes);
        if (auto* number = std::get_if<float>(&value))     shader.setFloat(name, *number);
        if (auto* two    = std::get_if<glm::vec2>(&value)) shader.setVec2(name, *two);
        if (auto* three  = std::get_if<glm::vec3>(&value)) shader.setVec3(name, *three);
        if (auto* four   = std::get_if<glm::vec4>(&value)) shader.setVec4(name, *four);
    }

    int slot = 1;   // 0 is the model's own texture
    for (const auto& [name, texture] : material->textures) shader.setTexture(name, slot++, texture);
    return shader;
}

REGISTER_COMPONENT(MeshComponent, "Mesh");
