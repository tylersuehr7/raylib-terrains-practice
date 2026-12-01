#pragma once

#include "raylib.h"

class IScene {
public:
    virtual ~IScene() = default;
    virtual void on_enter() = 0;
    virtual void on_exit() = 0;
    virtual void on_update() = 0;
    virtual void on_draw_3d(const Camera3D& camera) = 0;
    virtual void on_draw_2d() = 0;
};
