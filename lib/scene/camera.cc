#include "vulkgraph/scene/camera.hh"
#include "vulkgraph/logger.hh"
#include <cmath>

namespace vulkgraph::scene {

Camera::Camera(const util::Timer &timer, const util::InputTracer &input)
    : timer_(timer), input_(input) {}

Camera::~Camera() { destroy(); }

void Camera::create() {
  destroy();
  pitch_ = glm::clamp(pitch_, -89.0f, 89.0f);
  updateVectors();
  created_ = true;
}

void Camera::destroy() noexcept { created_ = false; }

void Camera::update(const CameraDesc &desc) {
  if (!desc.isValid()) {
    VULKGRAPH_SCENE_ERROR("Invalid camera descriptor");
  }
  locked_ = desc.locked;
  movement_speed_ = desc.movementSpeed;
  mouse_sensitivity_ = desc.mouseSensitivity;
  fov_ = desc.fov;
  aspect_ratio_ = desc.aspectRatio;
  near_plane_ = desc.nearPlane;
  far_plane_ = desc.farPlane;
  position_ = desc.pos;
  world_up_ = desc.worldUp;
  yaw_ = desc.yaw;
  pitch_ = desc.pitch;
  create();
}

void Camera::restore(const CameraSnapshot &snapshot) {
  if (!snapshot.isValid()) {
    VULKGRAPH_SCENE_ERROR("Invalid camera snapshot");
  }
  locked_ = snapshot.locked;
  movement_speed_ = snapshot.movementSpeed;
  mouse_sensitivity_ = snapshot.mouseSensitivity;
  fov_ = snapshot.fov;
  aspect_ratio_ = snapshot.aspectRatio;
  near_plane_ = snapshot.nearPlane;
  far_plane_ = snapshot.farPlane;
  position_ = snapshot.pos;
  world_up_ = snapshot.worldUp;
  yaw_ = snapshot.yaw;
  pitch_ = snapshot.pitch;
  create();
}

auto Camera::snapshot() const noexcept -> CameraSnapshot {
  CameraSnapshot state;
  state.locked = locked_;
  state.movementSpeed = movement_speed_;
  state.mouseSensitivity = mouse_sensitivity_;
  state.fov = fov_;
  state.aspectRatio = aspect_ratio_;
  state.nearPlane = near_plane_;
  state.farPlane = far_plane_;
  state.pos = position_;
  state.worldUp = world_up_;
  state.yaw = yaw_;
  state.pitch = pitch_;
  return state;
}

void Camera::aspect(float ratio) {
  if (!std::isfinite(ratio) || ratio <= 0.0f) {
    VULKGRAPH_SCENE_ERROR("Camera aspect ratio must be finite and positive");
  }
  aspect_ratio_ = ratio;
}

void Camera::track() {
  if (!created_) {
    VULKGRAPH_SCENE_ERROR("Camera tracked before create");
  }
  if (locked_) {
    return;
  }

  const float distance = movement_speed_ * timer_.deltaTime();
  if (input_.isKeyDown(util::key::w) || input_.isKeyDown(util::key::up)) {
    position_ += front_ * distance;
  }
  if (input_.isKeyDown(util::key::a) || input_.isKeyDown(util::key::left)) {
    position_ -= right_ * distance;
  }
  if (input_.isKeyDown(util::key::s) || input_.isKeyDown(util::key::down)) {
    position_ -= front_ * distance;
  }
  if (input_.isKeyDown(util::key::d) || input_.isKeyDown(util::key::right)) {
    position_ += right_ * distance;
  }
  if (input_.isKeyDown(util::key::space)) {
    position_ += world_up_ * distance;
  }
  if (input_.isKeyDown(util::key::leftShift)) {
    position_ -= world_up_ * distance;
  }

  zoom(static_cast<float>(input_.scrollOffset().y));

  const auto delta = input_.cursorDelta();
  if (input_.isMouseButtonDown(util::mouseButton::left) &&
      !input_.wasMouseButtonPressed(util::mouseButton::left) &&
      (delta.x != 0.0 || delta.y != 0.0)) {
    yaw_ += static_cast<float>(delta.x) * mouse_sensitivity_;
    pitch_ =
        glm::clamp(pitch_ - static_cast<float>(delta.y) * mouse_sensitivity_,
                   -89.0f, 89.0f);
    updateVectors();
  }
}

void Camera::zoom(float scrollOffset) {
  if (scrollOffset == 0.0f) {
    return;
  }

  constexpr float kMinFov = 1.0f;
  constexpr float kMaxFov = 120.0f;
  constexpr float kZoomSpeed = 2.0f;

  fov_ -= scrollOffset * kZoomSpeed;
  fov_ = glm::clamp(fov_, kMinFov, kMaxFov);
}

void Camera::updateVectors() {
  const auto azimuth = glm::radians(yaw_);
  const auto elevation = glm::radians(pitch_);
  const auto horizontal = std::cos(elevation);
  front_ = glm::normalize(glm::vec3{std::cos(azimuth) * horizontal,
                                    std::sin(elevation),
                                    std::sin(azimuth) * horizontal});
  right_ = glm::normalize(glm::cross(front_, world_up_));
  up_ = glm::normalize(glm::cross(right_, front_));
}

} // namespace vulkgraph::scene
