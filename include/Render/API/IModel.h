#pragma once

//model interface, different for specific backend, used in combination of custom format loader.

class IModel {
    public:
        virtual ~IModel() = default;

        virtual void Draw() const = 0;
};
