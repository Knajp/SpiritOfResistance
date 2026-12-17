#ifndef RENDERER_HPP
#define RENDERER_HPP

#include <GLFW/glfw3.h>
#include <volk/volk.h>
#include <vulkan/vulkan_core.h>
#include <vma/vk_mem_alloc.h>
#include <vector>

#include <optional>

#include "Shader.hpp"

namespace game::RenderUtil
{
struct QueueFamilyIndices
{
  std::optional<uint32_t> graphicsFamily;
  std::optional<uint32_t> presentFamily;
  std::optional<uint32_t> transferFamily;
  std::optional<uint32_t> computeFamily;

  bool isComplete() const
  {
    return graphicsFamily.has_value() && transferFamily.has_value() && computeFamily.has_value() && presentFamily.has_value();
  }
};

struct RendererContext 
{
  VkDevice device;
  QueueFamilyIndices familyIndices;
  VkQueue graphicsQueue;
  VkQueue transferQueue;
  VkQueue computeQueue;
  VkQueue presentQueue;
  VmaAllocator allocator;
  VkDescriptorSet globalDescriptorSet; 
};

struct SwapchainSupportDetails
{
  std::vector<VkSurfaceFormat2KHR> surfaceFormats;
  std::vector<VkPresentModeKHR> presentModes;
  VkSurfaceCapabilities2KHR capabilities;
};

struct FrameResources
{
  VkSemaphore imageAcquiredSemaphore;
  VkCommandPool commandPool;
  VkCommandBuffer commandBuffer;
};

}
namespace game
{
class Renderer
{
public:
  static Renderer& getInstance()
  {
    static Renderer instance;
    return instance;
  }

  void initRenderer(GLFWwindow* window)
  {
    createVulkanInstance();
    createWindowSurface(window);
    createDebugMessenger(); 
    pickPhysicalDevice();
    createLogicalDevice();
    createSwapchain(window);
    mGraphicsPipeline = createGraphicsPipeline(mGraphicsPipelineLayout, shader::ShaderTool::createShaderModule("src/shader/shader.vert", EShLangVertex, mDevice), shader::ShaderTool::createShaderModule("/src/shader/shader.frag", EShLangFragment, mDevice));
    createSyncResources();
    createCommandBuffer();
  }

  RenderUtil::RendererContext getRendererContext() const
  {
    RenderUtil::QueueFamilyIndices familyIndices = findFamilyIndices(mPhysicalDevice);
    RenderUtil::RendererContext context{
      .device = mDevice,
      .familyIndices = familyIndices,
      .graphicsQueue = mGraphicsQueue,
      .transferQueue = mTransferQueue,
      .computeQueue = mComputeQueue,
      .presentQueue = mPresentQueue,
      .allocator = mVmaAllocator
    };

    return context;
  }

  void renderScene(GLFWwindow* window);
private:
  constexpr static uint32_t MAXFRAMESINFLIGHT = 3;
  
  void createVulkanInstance();
  void initializeVMA();
  void createDebugMessenger();
  void pickPhysicalDevice();
  void createLogicalDevice();
  void createWindowSurface(GLFWwindow* window);
  void createSwapchain(GLFWwindow* window);
  void createSyncResources();
  void createCommandBuffer();
  void createDescriptorSets();

  RenderUtil::QueueFamilyIndices findFamilyIndices(VkPhysicalDevice device) const;
  RenderUtil::SwapchainSupportDetails querySwapchainSupport(VkPhysicalDevice device) const;

  VkPipeline createGraphicsPipeline(VkPipelineLayout& layout, VkShaderModule vertexShaderModule, VkShaderModule fragmentShaderModule);

  void destroySwapchain();

  VkInstance mInstance = VK_NULL_HANDLE;
  VmaAllocator mVmaAllocator;
  VkPhysicalDevice mPhysicalDevice = VK_NULL_HANDLE;
  VkDebugUtilsMessengerEXT mDebugMessenger = VK_NULL_HANDLE;
  VkDevice mDevice = VK_NULL_HANDLE;

  VkSurfaceKHR mWindowSurface;
  
  bool mRequireSwapchainRecreate = false;
  VkSwapchainKHR mSwapchain;
  std::vector<VkImage> mSwapchainImages;
  std::vector<VkImageView> mSwapchainImageViews;
  std::vector<VkSemaphore> mRenderFinishedSemaphores;

  VkPresentModeKHR mPresentMode;
  VkSurfaceFormat2KHR mSwapchainFormat;
  VkExtent2D mSwapchainExtent;
  VkPresentModeKHR mSwapchainPresentMode;
  VkPipeline mGraphicsPipeline;
  VkPipelineLayout mGraphicsPipelineLayout;
  VkShaderModule mVertexShaderModule;
  VkShaderModule mFragmentShaderModule;

  VkQueue mGraphicsQueue = VK_NULL_HANDLE;
  VkQueue mTransferQueue = VK_NULL_HANDLE;
  VkQueue mComputeQueue = VK_NULL_HANDLE;
  VkQueue mPresentQueue = VK_NULL_HANDLE;
  
  VkFormat mDepthFormat{VK_FORMAT_D32_SFLOAT};
  VkImage mDepthImage;
  VmaAllocation mDepthImageAllocation;
  VkImageView mDepthImageView;
  VkSemaphore mTimelineSemaphore;

  VkDescriptorSet mGlobalDescriptorSet;
  VkDescriptorPool mGlobalDescriptorPool;
  VkDescriptorSetLayout mGlobalSetLayout;

  std::vector<RenderUtil::FrameResources> mFrameResources;
  uint32_t mFrameIndex = 0;
  uint64_t mNextSignalValue = MAXFRAMESINFLIGHT + 1;
};

}
#endif 
