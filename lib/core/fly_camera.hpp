#pragma once

#include "raylib.h"

// A free-flying camera: right-mouse to look, WASD to move on the view plane,
// Q/E down/up, Shift to sprint. It wraps raylib's Camera3D and tracks its own
// yaw/pitch so orientation is unambiguous.
class FlyCamera {
public:
  FlyCamera();

  void update(float dt);
  void look_at(Vector3 target);

  const Camera3D& camera() const { return camera_; }
  Camera3D& camera() { return camera_; }

private:
  // Unit forward vector implied by the current yaw/pitch.
  Vector3 forward() const;

  Camera3D camera_{};
  float yaw_ = 0.0f;                 // radians, rotation about +Y
  float pitch_in_radians_ = 0.0f;    // radians, + looks up; clamped near ±90°
  float move_speed_ = 60.0f;         // world units per second
  float look_sensitivity_ = 0.003f;  // radians per pixel of mouse motion
  bool looking_ = false;             // right-mouse look currently active
};
