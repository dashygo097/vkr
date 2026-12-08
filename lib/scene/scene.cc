#include "vulkgraph/scene/scene.hh"

namespace vulkgraph::scene {

Scene::Scene(const core::Device &device, const core::CommandPool &commandPool,
             uint32_t framesInFlight)
    : device_(device), command_pool_(commandPool),
      frames_in_flight_(framesInFlight) {
  if (frames_in_flight_ == 0) {
    VULKGRAPH_SCENE_ERROR("Scene requires at least one frame slot");
  }
}

Scene::~Scene() = default;

auto Scene::uniformBuffer(std::string_view name)
    -> std::vector<res::UniformBuffer> & {
  const auto resource = findUniformBuffer(name);
  if (!resource) {
    VULKGRAPH_SCENE_ERROR("Uniform buffer resource not found: {}", name);
  }
  return resource->get();
}

auto Scene::uniformBuffer(std::string_view name) const
    -> const std::vector<res::UniformBuffer> & {
  const auto resource = findUniformBuffer(name);
  if (!resource) {
    VULKGRAPH_SCENE_ERROR("Uniform buffer resource not found: {}", name);
  }
  return resource->get();
}

auto Scene::findUniformBuffer(std::string_view name)
    -> std::optional<std::reference_wrapper<std::vector<res::UniformBuffer>>> {
  const auto it = uniform_buffers_.find(std::string(name));
  if (it == uniform_buffers_.end()) {
    return std::nullopt;
  }
  return it->second;
}

auto Scene::findUniformBuffer(std::string_view name) const -> std::optional<
    std::reference_wrapper<const std::vector<res::UniformBuffer>>> {
  const auto it = uniform_buffers_.find(std::string(name));
  if (it == uniform_buffers_.end()) {
    return std::nullopt;
  }
  return it->second;
}

void Scene::destroyUniformBuffer(std::string_view name) {
  uniform_buffers_.erase(std::string(name));
}

auto Scene::mesh(std::string_view name) -> IMesh & {
  const auto resource = findMesh(name);
  if (!resource) {
    VULKGRAPH_SCENE_ERROR("Mesh resource not found: {}", name);
  }
  return resource->get();
}

auto Scene::mesh(std::string_view name) const -> const IMesh & {
  const auto resource = findMesh(name);
  if (!resource) {
    VULKGRAPH_SCENE_ERROR("Mesh resource not found: {}", name);
  }
  return resource->get();
}

auto Scene::findMesh(std::string_view name)
    -> std::optional<std::reference_wrapper<IMesh>> {
  return findResource(meshes_, name);
}

auto Scene::findMesh(std::string_view name) const
    -> std::optional<std::reference_wrapper<const IMesh>> {
  return findResource(meshes_, name);
}

void Scene::destroyMesh(std::string_view name) {
  if (selected_mesh_name_ == name) {
    selected_mesh_name_.clear();
  }
  meshes_.erase(std::string(name));
}

auto Scene::hasMesh(std::string_view name) const -> bool {
  const auto resource = findMesh(name);
  return resource && resource->get().isValid();
}

auto Scene::meshCount() const noexcept -> size_t { return meshes_.size(); }

auto Scene::selectedMeshName() const noexcept -> const std::string & {
  return selected_mesh_name_;
}

void Scene::selectMesh(std::string name) {
  selected_mesh_name_ = hasMesh(name) ? std::move(name) : std::string{};
}

void Scene::clearSelectedMesh() { selected_mesh_name_.clear(); }

auto Scene::createTexture(std::string name, res::Texture2DDesc desc)
    -> res::Texture2D & {
  validateNewResource(textures_, name, "texture");

  auto texture = std::make_unique<res::Texture2D>(device_, command_pool_);
  texture->update(desc);

  auto &result = *texture;
  textures_.emplace(std::move(name), std::move(texture));
  return result;
}

auto Scene::loadTexture(std::string name, const std::filesystem::path &path)
    -> res::Texture2D & {
  return createTexture(std::move(name),
                       res::Texture2DDesc::textureFile(path.string()));
}

auto Scene::texture(std::string_view name) -> res::Texture2D & {
  const auto resource = findTexture(name);
  if (!resource) {
    VULKGRAPH_SCENE_ERROR("Texture resource not found: {}", name);
  }
  return resource->get();
}

auto Scene::texture(std::string_view name) const -> const res::Texture2D & {
  const auto resource = findTexture(name);
  if (!resource) {
    VULKGRAPH_SCENE_ERROR("Texture resource not found: {}", name);
  }
  return resource->get();
}

auto Scene::findTexture(std::string_view name)
    -> std::optional<std::reference_wrapper<res::Texture2D>> {
  return findResource(textures_, name);
}

auto Scene::findTexture(std::string_view name) const
    -> std::optional<std::reference_wrapper<const res::Texture2D>> {
  return findResource(textures_, name);
}

auto Scene::createCubemap(std::string name, res::CubemapDesc desc)
    -> res::Cubemap & {
  validateNewResource(cubemaps_, name, "cubemap");

  auto cubemap = std::make_unique<res::Cubemap>(device_, command_pool_);
  cubemap->update(desc);

  auto &result = *cubemap;
  cubemaps_.emplace(std::move(name), std::move(cubemap));
  return result;
}

auto Scene::createCubemap(std::string name,
                          const std::array<std::string, 6> &facePaths,
                          VkFormat format) -> res::Cubemap & {
  return createCubemap(std::move(name),
                       res::CubemapDesc::files(facePaths, format));
}

auto Scene::cubemap(std::string_view name) -> res::Cubemap & {
  const auto resource = findCubemap(name);
  if (!resource) {
    VULKGRAPH_SCENE_ERROR("Cubemap resource not found: {}", name);
  }
  return resource->get();
}

auto Scene::cubemap(std::string_view name) const -> const res::Cubemap & {
  const auto resource = findCubemap(name);
  if (!resource) {
    VULKGRAPH_SCENE_ERROR("Cubemap resource not found: {}", name);
  }
  return resource->get();
}

auto Scene::findCubemap(std::string_view name)
    -> std::optional<std::reference_wrapper<res::Cubemap>> {
  return findResource(cubemaps_, name);
}

auto Scene::findCubemap(std::string_view name) const
    -> std::optional<std::reference_wrapper<const res::Cubemap>> {
  return findResource(cubemaps_, name);
}

void Scene::destroyTexture(std::string_view name) {
  textures_.erase(std::string(name));
}

void Scene::destroyCubemap(std::string_view name) {
  cubemaps_.erase(std::string(name));
}

auto Scene::uniformBufferCount() const noexcept -> size_t {
  return uniform_buffers_.size();
}

auto Scene::textureCount() const noexcept -> size_t { return textures_.size(); }

auto Scene::cubemapCount() const noexcept -> size_t { return cubemaps_.size(); }

auto Scene::listUniformBufferNames() const -> std::vector<std::string> {
  return listResourceNames(uniform_buffers_);
}

auto Scene::listTextureNames() const -> std::vector<std::string> {
  return listResourceNames(textures_);
}

auto Scene::listCubemapNames() const -> std::vector<std::string> {
  return listResourceNames(cubemaps_);
}

auto Scene::listMeshNames() const -> std::vector<std::string> {
  return listResourceNames(meshes_);
}

} // namespace vulkgraph::scene
