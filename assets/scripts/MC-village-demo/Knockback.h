#pragma once

#include "Core/Scene/EntityObjects.h"

// give one to every entity that can be thrown back. Without it a hit doesn't move the entity
// the script in Knockback.cpp does the moving, so the EntityObjects needs a "Knockback" component too
struct Knockback {
    glm::vec3 velocity{0.0f};   // meters per second, slows down by itself
    float height = 0.0f;        // how far above the ground it is right now, in meters
    float resistance = 0.0f;    // 0 = flies the whole way, 0.5 = half as hard, 1 = doesn't move at all
};

// throws an entity away, with a small hop. away = from the attacker to the entity, any length
//   knockBack(zombies->entities, zombie, zombiePosition - myPosition, 6.0f);
inline void knockBack(Entities& entities, Entity entity, glm::vec3 away, float strength) {
    Knockback* knockback = entities.get<Knockback>(entity);
    away.y = 0.0f;
    const float length = glm::length(away);
    if (!knockback || length < 0.0001f) return;

    strength *= 1.0f - knockback->resistance;

    // replaces the old velocity: added up, a whole horde would shoot someone into space
    knockback->velocity   = away / length * strength;
    knockback->velocity.y = strength * 0.5f;
}
