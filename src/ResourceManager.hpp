#ifndef RESOURCEMANAGER_H
#define RESOURCEMANAGER_H

#include <iostream>
#include "structs.hpp"
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_core.h>
#include "Rend/Renderer.hpp"
#include <filesystem>
#include <tinygltf/tiny_gltf_v3.h>

namespace game 
{
namespace Resources
{
struct GPUimage
{
  VkImage image = VK_NULL_HANDLE;
  VkImageView imageView = VK_NULL_HANDLE;
  VmaAllocation allocation = VK_NULL_HANDLE;
};
struct GPUbuffer
{
  VkBuffer buffer = VK_NULL_HANDLE;
  uint64_t deviceAddress;
  VmaAllocation allocation = VK_NULL_HANDLE;
};
struct Texture
{
  uint32_t imageID = 0;
  uint32_t samplerID = 0;
};
struct Material
{
  glm::vec4 baseColor = glm::vec4(1,1,1,1);
  uint32_t textureIndex = 0;
};
struct SubMesh
{
  size_t vertexStart = 0;
  size_t vertexCount = 0;
  size_t indexStart = 0;
  size_t indexCount = 0;
  uint32_t materialId = 0;
};
struct Mesh
{
  std::string name;
  std::vector<SubMesh> submeshes;
};
}
class ResourceManager
{
public:
  static ResourceManager& getInstance()
  {
    static ResourceManager instance;
    return instance;
  }

  void init(const RenderUtil::RendererContext& context)
   {
    mRendererContext = context;
  }
private:
  ResourceManager();

  constexpr static size_t VERTEXBYTES = 64 * 1024 * 1024; // 64 megabytes for vertices NOLINT
  constexpr static size_t INDEXBYTES = 32 * 1024 * 1024; // 32 megabytes for indices NOLINT
  constexpr static uint32_t TOTALVERTICES = VERTEXBYTES / sizeof(Vertex);
  constexpr static uint32_t TOTALINDICES = INDEXBYTES / sizeof(uint32_t);

  std::vector<Vertex> mVertexData;
  std::vector<uint32_t> mIndexData;
  size_t mGlobalVertexOffset = 0;
  size_t mGlobalIndexOffset = 0;

  VkCommandPool mCommandPool;

  RenderUtil::RendererContext mRendererContext;

  VkCommandBuffer startTransientCommandBuffer() const;
  void createResourceManagerCommandPool();
  std::pair<uint32_t, Resources::GPUbuffer> createImage(VkCommandBuffer commandBuffer, unsigned char* imageData, uint32_t width, uint32_t height, int channels);
  Resources::GPUbuffer createBuffer(VkBufferUsageFlags usageFlags, size_t byteSize, bool mappable, VmaMemoryUsage memUsage);
  void mapCopyBufferData(const Resources::GPUbuffer& buffer, size_t offset, void* data, size_t byteSize);
  void submitTransientCommandBuffer(VkCommandBuffer commandBuffer) const;

  void loadGLTF(const std::string& filepath);
  std::vector<Image> loadImages(const tg3_model& model, const std::filesystem::path& imageDir);
  std::vector<uint32_t> uploadImages(const std::vector<Image>& images);
  std::vector<uint32_t> loadSamplers(const tg3_model& model);
  std::vector<uint32_t> loadTextures(const tg3_model& model, const std::vector<uint32_t>& imageIds, const std::vector<uint32_t>& samplerIds);
  std::vector<uint32_t> loadMaterials(const tg3_model& model, const std::vector<uint32_t>& textureIds);
  std::vector<uint32_t> loadMeshes(const tg3_model& model, const std::vector<uint32_t>& materialIds);
  uint32_t addBuffer(const Resources::GPUbuffer& buffer);

  constexpr static uint32_t mWhitePixelImageID = 0;
  constexpr static uint32_t MAXTEXTURES = 1024;

  std::vector<Resources::GPUimage> mImages;
  std::vector<VkSampler> mSamplers;
  std::vector<Resources::Texture> mTextures;
  std::vector<Resources::Material> mMaterials;
  std::vector<Resources::Mesh> mMeshes;
  std::vector<Resources::GPUbuffer> mBuffers;
  uint32_t mVertexBufferId;
  uint32_t mIndexBufferId;
  NodeWorld& mNodeWorld = NodeWorld::getInstance();
  uint32_t importNode(NodeWorld& nodeWorld, const tg3_model& model, int32_t nodeIndex, uint32_t parentId, uint32_t prevSiblingId, std::vector<uint32_t>& meshIds);
  uint32_t mRootNodeId = 0;
  uint32_t mLastRootNodeId = 0;
  
  void updateTextureDescriptors();
  VkDescriptorSet mGlobalDescriptorSet;
};
}
#endif 
