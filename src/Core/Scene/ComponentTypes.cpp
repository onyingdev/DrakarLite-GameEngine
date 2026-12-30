#include "Core/Scene/ComponentTypes.h"

// inside a function, so the list is made the first time someone asks. As a global it could be made after the first component
ComponentTypes& allComponents() {
    static ComponentTypes types;
    return types;
}
