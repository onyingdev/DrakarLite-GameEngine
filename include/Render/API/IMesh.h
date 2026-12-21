#pragma once

//New class differed from the original v1, mesh processing differs from other APIs so we need and interface for these

class IMesh {
    public:
        virtual ~IMesh() = default;

        virtual void Draw() const = 0;
};
