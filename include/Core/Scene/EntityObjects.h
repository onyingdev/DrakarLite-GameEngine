#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <tuple>
#include <typeindex>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include "Core/Scene/Object.h"

// a number, not an object. The data is in the lists below
struct Entity {
    std::uint32_t index      = 0;
    std::uint32_t generation = 0;   // goes up when the index is used again, so an old Entity is noticed. 0 = no entity

    bool operator==(const Entity&) const = default;
};

// lets Entities work on every list without knowing the types
struct IDataList {
    virtual ~IDataList() = default;
    virtual void remove(std::uint32_t index) = 0;
    virtual void reserve(std::size_t amount) = 0;
};

// all the data of one type, packed without holes
template<typename T>
struct DataList : IDataList {
    std::vector<T>      values;
    std::vector<Entity> owners;   // owners[i] has values[i]
    std::vector<int>    places;   // where in values an entity's data is, by its index. -1 = it has none

    // null if the entity has none
    T* find(std::uint32_t index) {
        if (index >= places.size() || places[index] == -1) return nullptr;
        return &values[places[index]];
    }

    void set(Entity entity, const T& value) {
        if (T* old = find(entity.index)) { *old = value; return; }
        if (entity.index >= places.size()) places.resize(entity.index + 1, -1);
        places[entity.index] = (int)values.size();
        values.push_back(value);
        owners.push_back(entity);
    }

    // the last one fills the gap
    void remove(std::uint32_t index) override {
        if (!find(index)) return;
        const int place = places[index];
        values[place] = values.back();
        owners[place] = owners.back();
        places[owners[place].index] = place;
        places[index] = -1;   // after the line above: the removed one can be the last one itself
        values.pop_back();
        owners.pop_back();
    }

    void reserve(std::size_t amount) override {
        values.reserve(amount);
        owners.reserve(amount);
        places.reserve(amount);
    }
};

// calls function(0), function(1) ... up to amount, split over all processor cores. Works for any loop
//   parallelFor(1000, [&](int i) { results[i] = slowWork(i); });
// several calls run at the same time, so each one may only write to its own things, like results[i]
// below minimum it uses one thread, because waking the others costs time too. Lower it when every call is slow
template<typename Function>
void parallelFor(int amount, Function function, int minimum = 2000) {
    #pragma omp parallel for if (amount >= minimum)
    for (int i = 0; i < amount; i++) function(i);
}

// many simple things that follow the same rules. Each has its own data, stored per type
struct Entities {
    std::vector<std::uint32_t> generations;   // the current one of every index
    std::vector<char> asleep;                 // 1 = sleeping, by index
    std::vector<std::uint32_t> freeIndices;   // to use again
    std::vector<Entity> marked;               // destroyed, removed at the next flush
    std::map<std::type_index, std::unique_ptr<IDataList>> lists;   // one per data type, made when first used
    std::size_t reserved = 0;                 // how many there is room for. tryCreate stops there, create goes on

    template<typename T>
    DataList<T>& data() {
        std::unique_ptr<IDataList>& found = lists[std::type_index(typeid(T))];
        if (!found) {
            found = std::make_unique<DataList<T>>();
            found->reserve(reserved);
        }
        return static_cast<DataList<T>&>(*found);
    }

    // makes room up front, so nothing has to grow while playing. Lists made later get the same room
    void reserve(std::size_t amount) {
        reserved = amount;
        generations.reserve(amount);
        asleep.reserve(amount);
        freeIndices.reserve(amount);
        marked.reserve(amount);
        for (auto& [type, list] : lists) list->reserve(amount);
    }

    bool alive(Entity entity) const {
        return entity.index < generations.size() && generations[entity.index] == entity.generation;
    }

    // sleeping ones too, and destroyed ones until flush: they all take up room
    std::size_t count() const { return generations.size() - freeIndices.size(); }

    // always works: grows when there is no room left
    Entity create() {
        if (freeIndices.empty()) {
            generations.push_back(1);
            asleep.push_back(0);
            return { (std::uint32_t)generations.size() - 1, 1 };
        }
        const std::uint32_t index = freeIndices.back();
        freeIndices.pop_back();
        return { index, generations[index] };
    }

    // never grows: when it's full you get an entity that isn't alive, and add ignores that one
    Entity tryCreate() {
        if (count() >= reserved) return {};
        return create();
    }

    // only marks it: it stays until flush, so this is safe inside each
    void destroy(Entity entity) { marked.push_back(entity); }

    // each skips a sleeping one, so it isn't updated or drawn, but it keeps its data. Safe inside each
    // remember which ones you put to sleep: each can't find them to wake them up
    void sleep(Entity entity) { if (alive(entity)) asleep[entity.index] = 1; }
    void wake(Entity entity)  { if (alive(entity)) asleep[entity.index] = 0; }

    // really removes the marked ones. Once per frame, after the systems
    void flush() {
        for (Entity entity : marked) {
            if (!alive(entity)) continue;   // marked twice
            for (auto& [type, list] : lists) list->remove(entity.index);
            generations[entity.index]++;
            asleep[entity.index] = 0;       // the next one with this index starts awake
            freeIndices.push_back(entity.index);
        }
        marked.clear();
    }

    // adding a type it already has replaces the value
    // don't create, add or remove inside each: the lists would change while we go through them
    template<typename T>
    void add(Entity entity, const T& value) { if (alive(entity)) data<T>().set(entity, value); }

    template<typename T>
    void remove(Entity entity) { if (alive(entity)) data<T>().remove(entity.index); }

    // null if it has none. Don't keep the pointer: the next add or remove can move the data
    template<typename T>
    T* get(Entity entity) {
        const auto found = lists.find(std::type_index(typeid(T)));   // not data<T>(): that one makes the list, not safe in eachParallel
        if (found == lists.end() || !alive(entity)) return nullptr;
        return static_cast<DataList<T>&>(*found->second).find(entity.index);
    }

    // calls the function for every entity that is awake and has all these types. Fastest with the rarest type first
    //   entities.each<Velocity, Place>([&](Entity entity, Velocity& velocity, Place& place) { ... });
    template<typename First, typename... Others, typename Function>
    void each(Function function) { eachImpl<First, Others...>(function, false); }

    // the same with parallelFor, in no particular order
    // the function may only change the data it is given: no create, add, destroy or sleep, and no counting in a shared variable
    template<typename First, typename... Others, typename Function>
    void eachParallel(Function function) { eachImpl<First, Others...>(function, true); }

    // ----- inside, only each and eachParallel need these

    template<typename First, typename... Others, typename Function>
    void eachImpl(Function function, bool parallel) {
        DataList<First>& first = data<First>();
        [[maybe_unused]] std::tuple<DataList<Others>&...> others(data<Others>()...);   // looked up once, not per entity

        auto visit = [&](int i) {
            const Entity entity = first.owners[i];
            if (asleep[entity.index]) return;
            callIfComplete(function, entity, &first.values[i], std::get<DataList<Others>&>(others).find(entity.index)...);
        };

        const int amount = (int)first.values.size();
        if (parallel) {
            parallelFor(amount, visit);
        } else {
            for (int i = 0; i < amount; i++) visit(i);
        }
    }

    // a null means the entity doesn't have that type, then it's left out
    template<typename Function, typename... Data>
    static void callIfComplete(Function& function, Entity entity, Data*... found) {
        if ((found && ...)) function(entity, *found...);
    }
};

// ----------------- data the engine itself uses. A script can add any struct of its own next to these

// relative to the EntityObjects, so the entities follow when it moves
struct Place {
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};   // not angles like Transform3D: nobody types these in, and it's faster
    glm::vec3 scale{1.0f};
};
struct Velocity { glm::vec3 value{0.0f}; };   // units per second
struct Spin {
    glm::vec3 axis{0.0f, 1.0f, 0.0f};         // has length 1
    float speed = 0.0f;                       // degrees per second
};
// takes up room on the ground: two entities with this can't stand inside each other, also not from different EntityObjects
// seen from above it's a circle, and height doesn't count. Only against other entities, not against a Collider
struct Solid {
    float radius = 0.5f;                      // in the scene's units, the scale of the Place doesn't change it
    float weight = 1.0f;                      // more than 0. When two push each other, the heavier one moves less
};
// a wall for everyone with a Solid. It turns with its Place and never moves by itself, and height doesn't count here either
struct SolidBox {
    glm::vec2 halfSize{0.5f};                 // from the middle to the sides, x and z. The scale of the Place doesn't change it
    glm::vec2 center{0.0f};                   // moves it away from the Place, x and z. For a model whose origin isn't in the middle
};

// an object in a scene like GameObject and CanvasObject, but it holds many entities
// its components are shared by all of them: one Mesh for the look, and a script runs once and not once per entity
struct EntityObjects : Object {
    Transform3D transform;
    int reserve = 0;     // how many entities to make room for. The room itself is only made in makeLive
    Entities entities;   // only while playing, the recipe has none

    EntityObjects* asEntityObjects() override { return this; }

    std::unique_ptr<EntityObjects> makeLive(Scene* in = nullptr) const;
    void start();
    void update(float dt);   // the scripts, then moves and spins every entity

    // every entity that is awake, with one call per mesh of the model. parentWorld = where the parent is in the world
    void draw(const glm::mat4& parentWorld, IShader& shader);
};

// moves entities with a Solid out of each other, and out of every SolidBox. The scene calls this once per frame, after everything moved
void pushEntitiesApart(const std::vector<std::unique_ptr<EntityObjects>>& pools);
