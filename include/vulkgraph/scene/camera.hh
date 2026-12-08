#pragma once

#include "vulkgraph/util/input_tracer.hh"
#include "vulkgraph/util/timer.hh"
#include <cmath>
#include <glm/common.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace vulkgraph::scene {

struct CameraDesc {
  // config
  bool locked{false};
  float movementSpeed{0.0f};
  float mouseSensitivity{0.0f};
  float fov{45.0f};
  float aspectRatio{0.0f};
  float nearPlane{0.1f};
  float farPlane{1000.0f};

  // Initial pose
  glm::vec3 pos{0.0f, 0.0f, 0.0f};
  glm::vec3 worldUp{0.0f, 1.0f, 0.0f};
  float yaw{-90.0f};
  float pitch{0.0f};

  [[nodiscard]] auto isValid() const noexcept -> bool {
    const auto upLengthSquared = glm::dot(worldUp, worldUp);
    return std::isfinite(nearPlane) && std::isfinite(farPlane) &&
           nearPlane > 0.0f && farPlane > nearPlane && std::isfinite(fov) &&
           fov > 0.0f && fov < 180.0f && std::isfinite(aspectRatio) &&
           aspectRatio >= 0.0f && std::isfinite(movementSpeed) &&
           std::isfinite(mouseSensitivity) && std::isfinite(pos.x) &&
           std::isfinite(pos.y) && std::isfinite(pos.z) && std::isfinite(yaw) &&
           std::isfinite(pitch) && std::isfinite(upLengthSquared) &&
           upLengthSquared > 0.0f;
  }
};

struct CameraSnapshot {
  bool locked{false};
  float movementSpeed{0.0f};
  float mouseSensitivity{0.0f};
  float fov{45.0f};
  float aspectRatio{0.0f};
  float nearPlane{0.1f};
  float farPlane{1000.0f};
  glm::vec3 pos{0.0f, 0.0f, 0.0f};
  glm::vec3 worldUp{0.0f, 1.0f, 0.0f};
  float yaw{-90.0f};
  float pitch{0.0f};

  [[nodiscard]] auto isValid() const noexcept -> bool {
    const auto upLengthSquared = glm::dot(worldUp, worldUp);
    return std::isfinite(nearPlane) && std::isfinite(farPlane) &&
           nearPlane > 0.0f && farPlane > nearPlane && std::isfinite(fov) &&
           fov > 0.0f && fov < 180.0f && std::isfinite(aspectRatio) &&
           aspectRatio >= 0.0f && std::isfinite(movementSpeed) &&
           std::isfinite(mouseSensitivity) && std::isfinite(pos.x) &&
           std::isfinite(pos.y) && std::isfinite(pos.z) && std::isfinite(yaw) &&
           std::isfinite(pitch) && std::isfinite(upLengthSquared) &&
           upLengthSquared > 0.0f;
  }
};

class Camera {
public:
  explicit Camera(const util::Timer &timer, const util::InputTracer &input);
  ~Camera();

  Camera(const Camera &) = delete;
  auto operator=(const Camera &) -> Camera & = delete;

  void create();
  void destroy() noexcept;
  void update(const CameraDesc &desc);
  void track();
  void aspect(float ratio);
  void zoom(float scrollOffset);

  [[nodiscard]] auto valid() const noexcept -> bool { return created_; }

  void restore(const CameraSnapshot &snapshot);
  [[nodiscard]] auto snapshot() const noexcept -> CameraSnapshot;

  [[nodiscard]] auto pos() const noexcept -> glm::vec3 { return position_; }
  [[nodiscard]] auto front() const noexcept -> glm::vec3 { return front_; }
  [[nodiscard]] auto up() const noexcept -> glm::vec3 { return up_; }
  [[nodiscard]] auto view() const -> glm::mat4 {
    return glm::lookAt(position_, position_ + front_, up_);
  }
  [[nodiscard]] auto proj() const -> glm::mat4 {
    glm::mat4 proj = glm::perspective(glm::radians(fov_), aspect_ratio_,
                                      near_plane_, far_plane_);
    proj[1][1] *= -1;
    return proj;
  }

  [[nodiscard]] auto isLocked() const noexcept -> bool { return locked_; }

private:
  // dependencies
  const util::Timer &timer_;
  const util::InputTracer &input_;

  bool locked_{false};
  float movement_speed_{0.0f};
  float mouse_sensitivity_{0.0f};
  float fov_{45.0f};
  float aspect_ratio_{0.0f};
  float near_plane_{0.1f};
  float far_plane_{1000.0f};

  glm::vec3 position_{0.0f, 0.0f, 0.0f};
  glm::vec3 front_{0.0f, 0.0f, -1.0f};
  glm::vec3 up_{0.0f, 1.0f, 0.0f};
  glm::vec3 right_{1.0f, 0.0f, 0.0f};
  glm::vec3 world_up_{0.0f, 1.0f, 0.0f};
  float yaw_{-90.0f};
  float pitch_{0.0f};

  bool created_{false};

  // helpers
  void updateVectors();
};

} // namespace vulkgraph::scene
