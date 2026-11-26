#ifndef RESOURCEMANAGER_H
#define RESOURCEMANAGER_H

#include <iostream>
#include "structs.hpp"
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_core.h>
#include "Rend/Renderer.hpp"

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
  VkCommandPool mCommandPool;

  RenderUtil::RendererContext mRendererContext;

  VkCommandBuffer startTransientCommandBuffer() const;
  void createResourceManagerCommandPool();
  std::pair<uint32_t, VkBuffer> createImage(VkCommandBuffer commandBuffer, unsigned char* imageData, uint32_t width, uint32_t height, int channels);
};
}
#endif 
