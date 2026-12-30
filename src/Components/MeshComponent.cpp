#include "Components/MeshComponent.h"
#include "Core/engine.h"
#include "Core/Scene/ComponentTypes.h"

// called for every letter typed, so it only loads once the path is a real file. Until then it shows nothing
void MeshComponent::fieldsChanged() {
    Engine& engine = Engine::instance();
    model = engine.files().exists(modelPath) ? engine.scenes().loadModel(modelPath) : nullptr;
}

REGISTER_COMPONENT(MeshComponent, "Mesh");
