#include "ResourceManager.hpp"
#include "Logger.hpp"
#include "Rend/Renderer.hpp"
#include <glm/vector_relational.hpp>
#include <vulkan/vulkan_core.h>

namespace game
{
ResourceManager::ResourceManager()
{
  mVertexData.resize(TOTALVERTICES);
  mIndexData.resize(TOTALINDICES);

  uint32_t whitePixelData = 0xFFFFFFFF; // NOLINT
  Image whitePixel{
    .width = 1,
    .height = 1,
    .channels = 4,
    .data = reinterpret_cast<unsigned char*>(&whitePixelData)
  };

  VkCommandBuffer whiteImgCmdBuff = startTransientCommandBuffer();
  auto [whiteImageId, whiteStagingBuffer] = createImage(whiteImgCmdBuff, whitePixel.data, whitePixel.width, whitePixel.height, 4);
}

void ResourceManager::createResourceManagerCommandPool()
{
  VkCommandPoolCreateInfo createInfo{
    .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
    .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
    .queueFamilyIndex = mRendererContext.familyIndices.transferFamily.value(),
  };

  if(vkCreateCommandPool(mRendererContext.device, &createInfo, nullptr, &mCommandPool) != VK_SUCCESS)
  {
    spdlog::error("Failed to create resource manager command pool!");
    throw std::runtime_error("err");
  }
}

VkCommandBuffer ResourceManager::startTransientCommandBuffer() const
{
  VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
  VkCommandBufferAllocateInfo allocInfo{
    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
    .commandPool = mCommandPool,
    .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
    .commandBufferCount = 1,
  }; 

  if(vkAllocateCommandBuffers(mRendererContext.device, &allocInfo, &commandBuffer) != VK_SUCCESS)
  {
    spdlog::error("Failed to allocate transient command buffer!");
    throw std::runtime_error("err");
  }

  VkCommandBufferBeginInfo beginInfo{
    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO
  };
  if(vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS)
  {
    spdlog::error("Failed to begin transient command buffer!");
    throw std::runtime_error("err");
  }

  return commandBuffer;
}
std::pair<uint32_t, VkBuffer> ResourceManager::createImage(VkCommandBuffer commandBuffer, unsigned char* imageData, uint32_t width, uint32_t height, int channels)
{
  VkFormat imageFormat = VK_FORMAT_R8G8B8A8_SRGB;
  VkImageCreateInfo imageCreateInfo{
    .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
    .imageType = VK_IMAGE_TYPE_2D,
    .format = imageFormat,
    .extent = {.width = width, .height = height, .depth = 1},
    .mipLevels = 1,
    .arrayLayers = 1,
    .samples = VK_SAMPLE_COUNT_1_BIT,
    .tiling = VK_IMAGE_TILING_OPTIMAL,
    .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
    .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED 
  };
  Resources::GPUimage image;
  
  VmaAllocationCreateInfo allocationInfo{.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
  if(vmaCreateImage(mRendererContext.allocator, &imageCreateInfo, &allocationInfo, &image.image, &image.allocation, nullptr ) != VK_SUCCESS)
  {
    spdlog::error("Failed to create image!");
    throw std::runtime_error("err");
  }

  VkImageViewCreateInfo imageViewCreateInfo{
    .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
    .image = image.image,
    .viewType = VK_IMAGE_VIEW_TYPE_2D,
    .format = imageFormat,
    .subresourceRange = {
      .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
      .levelCount = 1,
      .layerCount = 1,
    }
  };

  if(vkCreateImageView(mRendererContext.device, &imageViewCreateInfo, nullptr, &image.imageView) != VK_SUCCESS)
  {
    spdlog::error("Failed to create image view!");
    throw std::runtime_error("err");
  };



}
}
