#include "fly_camera.hpp"

#include <cmath>

#include "math.hpp"
#include "raylib.h"
#include "raymath.h"

FlyCamera::FlyCamera() {
  camera_.fovy = 60.0f;
  camera_.projection = CAMERA_PERSPECTIVE;
  camera_.up = {0.0f, 1.0f, 0.0f};
  camera_.position = {0.0f, 0.0f, 0.0f};
  camera_.target = forward();  // position (origin) + forward
}

Vector3 FlyCamera::forward() const {
  // Spherical-to-Cartesian: yaw sweeps around +Y, pitch tilts up/down.
  return Vector3{cosf(pitch_in_radians_) * cosf(yaw_), sinf(pitch_in_radians_), cosf(pitch_in_radians_) * sinf(yaw_)};
}

void FlyCamera::look_at(Vector3 target) {
  const Vector3 dir = Vector3Normalize(Vector3Subtract(target, camera_.position));
  pitch_in_radians_ = asinf(dir.y);
  yaw_ = atan2f(dir.z, dir.x);
  camera_.target = Vector3Add(camera_.position, forward());
}

void FlyCamera::update(float dt) {
  // Capture/release the cursor on the button edges (not every frame).
  const bool just_pressed = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
  if (just_pressed) {
    DisableCursor();
    looking_ = true;
  } else if (IsMouseButtonReleased(MOUSE_BUTTON_RIGHT)) {
    EnableCursor();
    looking_ = false;
  }

  // Mouse look. Skip the press frame so the cursor-centering jump isn't applied.
  if (looking_ && !just_pressed) {
    const Vector2 mouse_delta = GetMouseDelta();
    yaw_ += mouse_delta.x * look_sensitivity_;
    pitch_in_radians_ -= mouse_delta.y * look_sensitivity_;
    pitch_in_radians_ = clamp(pitch_in_radians_, -1.55f, 1.55f);  // avoid the poles
  }

  const Vector3 front = forward();
  const Vector3 right = Vector3Normalize(Vector3CrossProduct(front, camera_.up));

  // Accumulate movement along the camera's own basis, then apply it once.
  Vector3 move = {0.0f, 0.0f, 0.0f};
  if (IsKeyDown(KEY_W)) move = Vector3Add(move, front);
  if (IsKeyDown(KEY_S)) move = Vector3Subtract(move, front);
  if (IsKeyDown(KEY_D)) move = Vector3Add(move, right);
  if (IsKeyDown(KEY_A)) move = Vector3Subtract(move, right);
  if (IsKeyDown(KEY_E)) move = Vector3Add(move, camera_.up);
  if (IsKeyDown(KEY_Q)) move = Vector3Subtract(move, camera_.up);

  float speed = move_speed_;
  if (IsKeyDown(KEY_LEFT_SHIFT)) speed *= 3.0f;

  // Normalize so moving diagonally isn't faster, then scale by speed * dt.
  if (Vector3Length(move) > 0.0f) {
    move = Vector3Scale(Vector3Normalize(move), speed * dt);
    camera_.position = Vector3Add(camera_.position, move);
  }

  // Keep the look target one unit ahead so raylib renders the right direction.
  camera_.target = Vector3Add(camera_.position, front);
}
