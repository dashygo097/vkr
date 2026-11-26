#include "vkr/scene/camera.hh"
#include "vkr/logger.hh"
#include <cmath>

namespace vkr::scene {

Camera::Camera(const util::Timer &timer, const util::InputTracer &input)
    : timer_(timer), input_(input) {}

Camera::~Camera() { destroy(); }

void Camera::create() {
  if (!desc_.isValid()) {
    VKR_SCENE_ERROR("Invalid camera descriptor");
  }
  destroy();
  desc_.pitch = glm::clamp(desc_.pitch, -89.0f, 89.0f);
  updateVectors();
  created_ = true;
}

void Camera::destroy() noexcept {
  created_ = false;
  desc_.firstMouse = true;
  desc_.lastX = 0.0f;
  desc_.lastY = 0.0f;
}

void Camera::update(const CameraDesc &desc) {
  if (!desc.isValid()) {
    VKR_SCENE_ERROR("Invalid camera descriptor");
  }
  desc_ = desc;
  create();
}

void Camera::aspect(float ratio) {
  if (!std::isfinite(ratio) || ratio <= 0.0f) {
    VKR_SCENE_ERROR("Camera aspect ratio must be finite and positive");
  }
  desc_.aspectRatio = ratio;
}

void Camera::track() {
  track({true, input_.isMouseButtonDown(util::mouseButton::left), true});
}

void Camera::track(const CameraInput &enabled) {
  if (!created_) {
    VKR_SCENE_ERROR("Camera tracked before create");
  }
  if (desc_.locked) {
    desc_.firstMouse = true;
    return;
  }

  if (enabled.keyboard) {
    trackKeyboard();
  }
  if (enabled.zoom) {
    updateZoom(static_cast<float>(input_.scrollOffset().y));
  }

  const auto cursor = input_.cursorPosition();
  const auto x = static_cast<float>(cursor.x);
  const auto y = static_cast<float>(cursor.y);
  if (enabled.rotate && !desc_.firstMouse) {
    mouseMove(x - desc_.lastX, desc_.lastY - y);
  }
  desc_.lastX = x;
  desc_.lastY = y;
  desc_.firstMouse = false;
}

void Camera::trackKeyboard() {
  const float deltaTime = timer_.deltaTime();

  if (input_.isKeyDown(util::key::w)) {
    moveForward(deltaTime);
  }
  if (input_.isKeyDown(util::key::s)) {
    moveBackward(deltaTime);
  }
  if (input_.isKeyDown(util::key::a)) {
    moveLeft(deltaTime);
  }
  if (input_.isKeyDown(util::key::d)) {
    moveRight(deltaTime);
  }
  if (input_.isKeyDown(util::key::space)) {
    moveUp(deltaTime);
  }
  if (input_.isKeyDown(util::key::leftShift)) {
    moveDown(deltaTime);
  }
}

void Camera::updateZoom(float scrollOffset) {
  if (scrollOffset == 0.0f) {
    return;
  }

  constexpr float kMinFov = 1.0f;
  constexpr float kMaxFov = 120.0f;
  constexpr float kZoomSpeed = 2.0f;

  desc_.fov -= scrollOffset * kZoomSpeed;
  desc_.fov = glm::clamp(desc_.fov, kMinFov, kMaxFov);
}

} // namespace vkr::scene
