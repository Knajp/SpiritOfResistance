#include "ResourceManager.hpp"
#include <stdexcept>
#include <tinygltf/tiny_gltf_v3.h>
#include <filesystem>
#include "Logger.hpp"
#include "Rend/Renderer.hpp"
#include <glm/vector_relational.hpp>
#include <unordered_map>
#include <vulkan/vulkan.h>
#include <tinygltf/stb_image.h>
#include <glm/gtc/type_ptr.hpp>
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
  submitTransientCommandBuffer(whiteImgCmdBuff);
  vmaDestroyBuffer(mRendererContext.allocator, whiteStagingBuffer.buffer, whiteStagingBuffer.allocation);

  VkSamplerCreateInfo samplerInfo{
    .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
    .magFilter = VK_FILTER_NEAREST,
    .minFilter = VK_FILTER_NEAREST,
    .addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
    .addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT,
    .addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
    .compareEnable = VK_FALSE 
  };

  VkSampler sampler = VK_NULL_HANDLE;
  if(vkCreateSampler(mRendererContext.device, &samplerInfo, nullptr, &sampler) != VK_SUCCESS)
  {
    spdlog::error("Failed to create image sampler!");
    throw std::runtime_error("err");
  }

  mSamplers.push_back(sampler);
  const uint32_t samplerID = mSamplers.size();
  
  mTextures.push_back({.imageID = whiteImageId, .samplerID = samplerID}); 

  loadGLTF("/home/lenovo/dev/GLTFmodels/mario_kart_8_deluxe_-_los_angeles_laps_tour/scene.gltf");

  Node& rootNode = mNodeWorld.getNode(mRootNodeId);
  rootNode.setScale({0.01f, 0.01f, 0.01f}); // NOLINT 
  rootNode.setTranslation({0.0f, -5.0f, 0.0f}); // NOLINT
  
  Resources::GPUbuffer vertexBufferStage = createBuffer(VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VERTEXBYTES, true, VMA_MEMORY_USAGE_AUTO);
  if(!vertexBufferStage.buffer)
  {
    spdlog::error("Failed to create vertex staging buffer!");
    throw std::runtime_error("err");
  }

  Resources::GPUbuffer indexBufferStage = createBuffer(VK_BUFFER_USAGE_TRANSFER_SRC_BIT, INDEXBYTES, true, VMA_MEMORY_USAGE_AUTO);
  if(!indexBufferStage.buffer)
  {
    spdlog::error("Failed to create index staging buffer!");
    throw std::runtime_error("err");
  }

  Resources::GPUbuffer vertexBuffer = createBuffer(VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, VERTEXBYTES, false, VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE);
  if(!vertexBuffer.buffer)
  {
    spdlog::error("Failed to create vertex buffer!");
    throw std::runtime_error("err");
  }
  mVertexBufferId = addBuffer(vertexBuffer);
  mapCopyBufferData(vertexBufferStage, 0, mVertexData.data(), VERTEXBYTES);

  Resources::GPUbuffer indexBuffer = createBuffer(VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, INDEXBYTES, false, VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE);
  if(!indexBuffer.buffer)
  {
    spdlog::error("Failed to create index buffer!");
    throw std::runtime_error("err");
  }
  mIndexBufferId = addBuffer(indexBuffer);
  mapCopyBufferData(indexBufferStage, 0, mIndexData.data(), INDEXBYTES);

  VkCommandBuffer geoCmdBuffer = startTransientCommandBuffer();
  VkBufferCopy vertCopy{.srcOffset = 0, .dstOffset = 0, .size = VERTEXBYTES};
  vkCmdCopyBuffer(geoCmdBuffer, vertexBufferStage.buffer, vertexBuffer.buffer, 1, &vertCopy);

  VkBufferCopy idxCopy{.srcOffset = 0, .dstOffset = 0, .size = INDEXBYTES};
  vkCmdCopyBuffer(geoCmdBuffer, indexBufferStage.buffer, indexBuffer.buffer, 1, &idxCopy);

  submitTransientCommandBuffer(geoCmdBuffer);

  vmaDestroyBuffer(mRendererContext.allocator, vertexBufferStage.buffer, vertexBufferStage.allocation);
  vmaDestroyBuffer(mRendererContext.allocator, indexBufferStage.buffer, indexBufferStage.allocation);

  updateTextureDescriptors();

  const size_t matDataBytes = mMaterials.size() * sizeof(Resources::Material);
  Resources::GPUbuffer matBuffer = createBuffer(VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, matDataBytes, true, VMA_MEMORY_USAGE_AUTO);

  if(!matBuffer.buffer)
  {
    spdlog::error("Failed to create material buffer!");
    throw std::runtime_error("err");
  }

  addBuffer(matBuffer);
  mapCopyBufferData(matBuffer, 0, mMaterials.data(), matDataBytes);
  
}

void ResourceManager::updateTextureDescriptors()
{
  std::vector<VkDescriptorImageInfo> imageInfos(mTextures.size());

  for(const auto& texture : mTextures)
  {
    imageInfos.push_back(VkDescriptorImageInfo{
      .sampler = mSamplers[texture.samplerID - 1],
      .imageView = mImages[texture.imageID - 1].imageView,
      .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
    });
  }
  VkWriteDescriptorSet setWrite{
    .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
    .dstSet = mRendererContext.globalDescriptorSet,
    .dstBinding = 0,
    .dstArrayElement = 0,
    .descriptorCount = static_cast<uint32_t>(imageInfos.size()),
    .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
    .pImageInfo = imageInfos.data()
  };

  vkUpdateDescriptorSets(mRendererContext.device, 1, &setWrite, 0, nullptr);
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
std::pair<uint32_t, Resources::GPUbuffer> ResourceManager::createImage(VkCommandBuffer commandBuffer, unsigned char* imageData, uint32_t width, uint32_t height, int channels)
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

  VkImageMemoryBarrier2 barrier
  {
    .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
    .srcStageMask = VK_PIPELINE_STAGE_2_NONE,
    .srcAccessMask = VK_ACCESS_2_NONE,
    .dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
    .dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
    .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
    .image = image.image,
    .subresourceRange = {
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .levelCount = 1,
        .layerCount = 1 
    }
  };
  
  VkDependencyInfo depInfo{
    .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
    .imageMemoryBarrierCount = 1,
    .pImageMemoryBarriers = &barrier 
  };

  vkCmdPipelineBarrier2(commandBuffer, &depInfo);
  
  const size_t byteSize = (size_t)width * height * channels; 
  Resources::GPUbuffer stagingBuffer = createBuffer(VK_BUFFER_USAGE_TRANSFER_DST_BIT, byteSize, true, VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE);
  mapCopyBufferData(stagingBuffer, 0, imageData, byteSize);

  VkBufferImageCopy imageCopy{
    .imageSubresource = {
      .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
      .mipLevel = 0,
      .baseArrayLayer = 0,
      .layerCount = 1 
    },
    .imageExtent = {
      .width = width,
      .height = height,
      .depth = 1 
    }
  };

  vkCmdCopyBufferToImage(commandBuffer, stagingBuffer.buffer, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &imageCopy);

  VkImageMemoryBarrier2 copyBarrier{
    .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
    .srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
    .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
    .dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
    .dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT,
    .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
    .newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    .image = image.image,
    .subresourceRange = {
      .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
      .baseMipLevel = 0,
      .levelCount = 1,
      .baseArrayLayer = 0,
      .layerCount = 1 
    }
  };

  VkDependencyInfo copyDepInfo{
    .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
    .imageMemoryBarrierCount = 1,
    .pImageMemoryBarriers = &copyBarrier 
  };

  vkCmdPipelineBarrier2(commandBuffer, &copyDepInfo);

  mImages.push_back(image);
  const uint32_t imageId = mImages.size();
  return {
    imageId,
    stagingBuffer
  };
}

Resources::GPUbuffer ResourceManager::createBuffer(VkBufferUsageFlags usageFlags, size_t byteSize, bool mappable, VmaMemoryUsage memUsage) // NOLINT
{
  VkBufferCreateInfo createInfo {
    .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
    .size = byteSize,
    .usage = usageFlags,
    .sharingMode = VK_SHARING_MODE_EXCLUSIVE
  };

  VmaAllocationCreateInfo allocInfo{
    .flags = mappable ? VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT : 0u,
    .usage = memUsage 
  };

  Resources::GPUbuffer gpuBuff;
  if(vmaCreateBuffer(mRendererContext.allocator, &createInfo, &allocInfo, &gpuBuff.buffer, &gpuBuff.allocation, nullptr) != VK_SUCCESS)
  {
    spdlog::error("Failed to create gpu buffer!");
    throw std::runtime_error("err");
  }

  if(usageFlags & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT)
  {
    VkBufferDeviceAddressInfo bdaInfo{
      .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
      .buffer = gpuBuff.buffer 
    };
    gpuBuff.deviceAddress = vkGetBufferDeviceAddress(mRendererContext.device, &bdaInfo);
  }
  return gpuBuff;
}
void ResourceManager::mapCopyBufferData(const Resources::GPUbuffer& buffer, size_t offset, void* data, size_t byteSize)
{
  void* buffPtr = nullptr;
  if(vmaMapMemory(mRendererContext.allocator, buffer.allocation, &buffPtr) != VK_SUCCESS)
  {
    spdlog::error("Failed to map buffer memory!");
    throw std::runtime_error("err");
  }
  memcpy(static_cast<char*>(buffPtr) + offset, data, byteSize);
  vmaUnmapMemory(mRendererContext.allocator, buffer.allocation);
}

void ResourceManager::submitTransientCommandBuffer(VkCommandBuffer commandBuffer) const 
{
  vkEndCommandBuffer(commandBuffer);

  VkSubmitInfo submitInfo{
    .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
    .commandBufferCount = 1,
    .pCommandBuffers = &commandBuffer 
  };

  vkQueueSubmit(mRendererContext.transferQueue, 1, &submitInfo, VK_NULL_HANDLE);
  vkQueueWaitIdle(mRendererContext.transferQueue);
  vkFreeCommandBuffers(mRendererContext.device, mCommandPool, 1, &commandBuffer);
}

void ResourceManager::loadGLTF(const std::string& filepath)
{
  if(!std::filesystem::exists(filepath))
  {
    spdlog::warn("File doesn't exist" + filepath);
    return;
  }

  spdlog::info("** Loading GLTF: " + filepath);

  tg3_model model;
  tg3_parse_options parseOptions;
  tg3_error_stack errorStack;

  tg3_parse_options_init(&parseOptions);
  tg3_error_stack_init(&errorStack);
  tg3_error_code result = tg3_parse_file(&model, &errorStack, filepath.c_str(), filepath.size(), &parseOptions);

  if(result == TG3_OK)
  {
    spdlog::error("Failed to parse GLTF file; Errors found: ");
    for(int i = 0; i < errorStack.count; i++)
    {
        spdlog::error(errorStack.entries[i].message);
    }
    tg3_error_stack_free(&errorStack);
    return;
  }
  tg3_error_stack_free(&errorStack);

  std::filesystem::path imageDir = std::filesystem::path(filepath).parent_path();
  std::vector<Image> images = loadImages(model, imageDir);
  std::vector<uint32_t> imageIDs = uploadImages(images);

  for(const auto& image : images)
  {
    stbi_image_free(image.data);
  }

  std::vector<uint32_t> samplerIds = loadSamplers(model);
  std::vector<uint32_t> textureIds = loadTextures(model, imageIDs, samplerIds);
  std::vector<uint32_t> materialIds = loadMaterials(model, textureIds);
  std::vector<uint32_t> modelIds = loadMeshes(model, materialIds);

  const tg3_scene* scene = &model.scenes[model.default_scene != -1 ? model.default_scene : 0];

  for(int i = 0; i < scene->nodes_count; i++)
  {
    uint32_t nodeId = importNode(mNodeWorld, model, scene->nodes[i], 0, mLastRootNodeId, modelIds);

    if(!mRootNodeId)
    {
      mRootNodeId = nodeId;
      mLastRootNodeId = nodeId;
    }
    else mLastRootNodeId = nodeId;

  }

  tg3_model_free(&model);
  spdlog::info("Finished loading gltf scene!");
}

std::vector<Image> loadImages(const tg3_model& model, const std::filesystem::path& imageDir)
{
  std::vector<Image> images(model.images_count);
  for(int i = 0; i < model.images_count; i++)
  {
    Image &img = images[i];
    std::filesystem::path imagePath = imageDir / model.images[i].uri.data;

    spdlog::info("Loading image: " + imagePath.string());
    img.data = stbi_load(imagePath.string().c_str(), &img.width, &img.height, &img.channels, 4);
    if(!img.data)
    {
      spdlog::error("Failed to load image!");
      throw std::runtime_error("err");
    }
  }
  return images;
}
std::vector<uint32_t> ResourceManager::uploadImages(const std::vector<Image>& images)
{
  VkCommandBuffer commandBuffer = startTransientCommandBuffer();
  std::vector<Resources::GPUbuffer> stagingBuffers;
  stagingBuffers.reserve(images.size());

  std::vector<uint32_t> imageIds(images.size());
  for(int i = 0; i < images.size(); i++)
  {
    const Image& image = images[i];
    if(image.data)
    {
      auto [imageId, stagingTexBuffer] = createImage(commandBuffer, image.data, image.width, image.height, image.channels);
      imageIds[i] = imageId;
      stagingBuffers.push_back(stagingTexBuffer);
    }
    else imageIds[i] = mWhitePixelImageID;
  }
  submitTransientCommandBuffer(commandBuffer);

  for(auto& stagingBuffer : stagingBuffers)
    vmaDestroyBuffer(mRendererContext.allocator, stagingBuffer.buffer, stagingBuffer.allocation);

  return imageIds;
}
std::vector<uint32_t> ResourceManager::loadSamplers(const tg3_model& model)
{
  std::vector<uint32_t> samplerIds(model.samplers_count);
  for(int i = 0; i < model.samplers_count; i++)
  {
    const tg3_sampler& tgSampler = model.samplers[i];
    const static std::unordered_map<int32_t, std::tuple<VkFilter, VkSamplerMipmapMode, float>> filterMap{
      {TG3_TEXTURE_FILTER_NEAREST, {VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_NEAREST, 0.25f}},
      {TG3_TEXTURE_FILTER_LINEAR, {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_NEAREST, 0.25f}},
      {TG3_TEXTURE_FILTER_NEAREST_MIPMAP_NEAREST, {VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_LOD_CLAMP_NONE}},
      {TG3_TEXTURE_FILTER_LINEAR_MIPMAP_LINEAR, {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR, VK_LOD_CLAMP_NONE}},
      {TG3_TEXTURE_FILTER_NEAREST_MIPMAP_LINEAR, {VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_LINEAR, VK_LOD_CLAMP_NONE}},
      {TG3_TEXTURE_FILTER_LINEAR_MIPMAP_NEAREST, {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_LOD_CLAMP_NONE}}
    };
    const static std::unordered_map<int32_t, VkSamplerAddressMode> wrapMap{
      {TG3_TEXTURE_WRAP_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT},
      {TG3_TEXTURE_WRAP_MIRRORED_REPEAT, VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT},
      {TG3_TEXTURE_WRAP_CLAMP_TO_EDGE, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE}
    };

    VkSamplerCreateInfo samplerInfo{
      .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
      .magFilter = (tgSampler.mag_filter == -1) ? VK_FILTER_LINEAR : std::get<0>(filterMap.at(tgSampler.mag_filter)),
      .minFilter = (tgSampler.min_filter == -1) ? VK_FILTER_LINEAR : std::get<0>(filterMap.at(tgSampler.min_filter)),
      .mipmapMode = (tgSampler.min_filter == -1) ? VK_SAMPLER_MIPMAP_MODE_LINEAR : std::get<1>(filterMap.at(tgSampler.min_filter)),
      .addressModeU = (tgSampler.wrap_s == -1) ? VK_SAMPLER_ADDRESS_MODE_REPEAT : wrapMap.at(tgSampler.wrap_s),
      .addressModeV = (tgSampler.wrap_t == -1) ? VK_SAMPLER_ADDRESS_MODE_REPEAT : wrapMap.at(tgSampler.wrap_t),
      .addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
      .compareEnable = VK_FALSE,
      .minLod = 0.0f,
      .maxLod = (tgSampler.min_filter == -1) ? VK_LOD_CLAMP_NONE : std::get<2>(filterMap.at(tgSampler.min_filter))
    };

    VkSampler sampler = VK_NULL_HANDLE;
    if(vkCreateSampler(mRendererContext.device, &samplerInfo, nullptr, &sampler) != VK_SUCCESS)
    {
      spdlog::error("Failed to create sampler!");
      samplerIds[i] = mTextures[0].samplerID;
    }
    else
    {
      mSamplers.push_back(sampler);
      samplerIds[i] = mSamplers.size();
    }
  }

  return samplerIds;
}

std::vector<uint32_t> ResourceManager::loadTextures(const tg3_model& model, const std::vector<uint32_t>& imageIds, const std::vector<uint32_t>& samplerIds)
{
  assert(mTextures.size() + model.textures_count <= MAXTEXTURES && "Exceeding max texture count");
  std::vector<uint32_t> textureIds(model.textures_count);
  for(int i = 0; i < model.textures_count; i++)
  {
    const tg3_texture& texture = model.textures[i];
    mTextures.push_back({
      .imageID  = imageIds[texture.source],
      .samplerID = samplerIds[texture.sampler]
    });
    textureIds[i] = mTextures.size();
  }

  return textureIds;
}

std::vector<uint32_t> ResourceManager::loadMaterials(const tg3_model& model, const std::vector<uint32_t>& textureIds)
{
  std::vector<uint32_t> materialIds(model.materials_count);

  for(int i = 0; i < model.materials_count; i++)
  {
    const tg3_material* mat = &model.materials[i];
    mMaterials.push_back(Resources::Material{
      .baseColor = {
        mat->pbr_metallic_roughness.base_color_factor[0],
        mat->pbr_metallic_roughness.base_color_factor[1],
        mat->pbr_metallic_roughness.base_color_factor[2],
        mat->pbr_metallic_roughness.base_color_factor[3]
      },
      .textureIndex = mat->pbr_metallic_roughness.base_color_texture.index == -1 ? textureIds[mat->pbr_metallic_roughness.base_color_texture.index] : textureIds[0]
    });
    materialIds[i] = mMaterials.size();
  }

  return materialIds;
}

std::vector<uint32_t> ResourceManager::loadMeshes(const tg3_model& model, const std::vector<uint32_t>& materialIds)
{
  std::vector<uint32_t> meshIds(model.meshes_count);
  for(int i = 0; i < model.meshes_count; i++)
  {
    Resources::Mesh mesh;
    const tg3_mesh* tgmesh = &model.meshes[i];
    mesh.name = tgmesh->name.data != nullptr ? tgmesh->name.data : "No name";

    auto writeAttrib = [this, &model]<typename T>(T Vertex::*member, const tg3_str_int_pair* attr)
      {
        const tg3_accessor* accessor = &model.accessors[attr->value];
        const tg3_buffer_view* bufferView = &model.buffer_views[accessor->buffer_view];
        const tg3_buffer* buffer = &model.buffers[bufferView->buffer];
        const size_t bufferOffset = bufferView->byte_offset + accessor->byte_offset;
        const size_t stride = bufferView->byte_stride != 0 ? bufferView->byte_stride : sizeof(T);

        for(uint64_t idx = 0; idx < accessor->count; idx++)
        {
          const size_t elementOffset = bufferOffset + idx * stride;
          const float* data = reinterpret_cast<const float*>(buffer->data.data + elementOffset);
          if constexpr (std::is_same<T, glm::vec3>()) 
            mVertexData[mGlobalVertexOffset + elementOffset].*member = glm::vec3(data[0], data[1], data[2]);
          else if constexpr(std::is_same<T, glm::vec2>())
            mVertexData[mGlobalVertexOffset + elementOffset].*member = glm::vec2(data[0], data[1] );
        }

      };

    mesh.submeshes.resize(tgmesh->primitives_count);
    for(int s = 0; s < tgmesh->primitives_count; s++)
    {
      const tg3_primitive* submesh = &tgmesh->primitives[s];
      mesh.submeshes[s].materialId = materialIds[submesh->material];
      mesh.submeshes[s].vertexStart = mGlobalVertexOffset;

      for(int a = 0; submesh->attributes_count; a++)
      {
        const tg3_str_int_pair* attrib = &submesh->attributes[a];
        if(strcmp(attrib->key.data, "POSITION") == 0)
        {
          const tg3_accessor* accessor = &model.accessors[attrib->value];
          assert(accessor->type == TG3_TYPE_VEC3 && accessor->component_type == TG3_COMPONENT_TYPE_FLOAT);
          assert(mGlobalVertexOffset + accessor->count <= mVertexData.size() && "Not enough space to load vertices!");

          mesh.submeshes[s].vertexCount = accessor->count;
          writeAttrib(&Vertex::position, attrib);
        }
        else if(strcmp(attrib->key.data, "NORMAL") == 0)
        {
          const tg3_accessor* accessor = &model.accessors[attrib->value];
          assert(accessor->type == TG3_TYPE_VEC3 && accessor->component_type == TG3_COMPONENT_TYPE_FLOAT);
          writeAttrib(&Vertex::normal, attrib);
        }
        else if(strcmp(attrib->key.data, "COLOR_0") == 0)
        {
          const tg3_accessor* accessor = &model.accessors[attrib->value];
          assert(accessor->type == TG3_TYPE_VEC3 && accessor->component_type == TG3_COMPONENT_TYPE_FLOAT);
          writeAttrib(&Vertex::color, attrib);
        }
        else if(strcmp(attrib->key.data, "TEXCOORD_0") == 0)
        {
          const tg3_accessor* accessor = &model.accessors[attrib->value];
          assert(accessor->type == TG3_TYPE_VEC2 && accessor->component_type == TG3_COMPONENT_TYPE_FLOAT);
          writeAttrib(&Vertex::uv, attrib);
        }
      }
      mGlobalVertexOffset += mesh.submeshes[s].vertexCount;

      if(submesh->indices != -1)
      {
        const tg3_accessor* accessor = &model.accessors[submesh->indices];
        const tg3_buffer_view* bufferView = &model.buffer_views[accessor->buffer_view];
        const tg3_buffer* buffer = &model.buffers[bufferView->buffer];
        assert(mGlobalIndexOffset + accessor->count <= mIndexData.size() && "Not enough space to load indices!");

        mesh.submeshes[s].indexStart = mGlobalIndexOffset;
        mesh.submeshes[s].indexCount = accessor->count;

        if(accessor->component_type == TG3_COMPONENT_TYPE_UNSIGNED_INT)
        {
          const uint32_t* bufferData = reinterpret_cast<const uint32_t*>(buffer->data.data + bufferView->byte_offset + accessor->byte_offset);

          memcpy(&mIndexData[mGlobalIndexOffset], bufferData, accessor->count * sizeof(uint32_t));
        }
        else if(accessor->component_type == TG3_COMPONENT_TYPE_UNSIGNED_SHORT)
        {
          const uint16_t* bufferData = reinterpret_cast<const uint16_t*>(buffer->data.data + bufferView->byte_offset + accessor->byte_offset);

          for(uint64_t idx = 0; idx < accessor->count; idx++)
          {
            mIndexData[mGlobalIndexOffset + idx] = static_cast<uint32_t>(bufferData[idx]);
          }
        }
        mGlobalIndexOffset += mesh.submeshes[s].indexCount;
      }
    }
    mMeshes.push_back(std::move(mesh));
    meshIds[i] = mMeshes.size();
  }
  return meshIds;
}
uint32_t ResourceManager::importNode(NodeWorld& nodeWorld, const tg3_model& model, int32_t nodeIndex, uint32_t parentId, uint32_t prevSiblingId, std::vector<uint32_t>& meshIds)
{
  const tg3_node& tgnode = model.nodes[nodeIndex];

  auto [node, nodeId] = nodeWorld.createNode();
  node.parentId = parentId;

  if(tgnode.has_matrix)
  {
    glm::mat4 transform(1.0f);
    float* transformPtr = glm::value_ptr(transform);

    constexpr uint16_t mat4ValueCount = 16;
    for(int i = 0; i < mat4ValueCount; i++)
      transformPtr[i] = static_cast<float>(tgnode.matrix[i]);
    
    node.setTransform(transform);
  }
  else
  {
    glm::vec3 position(
      tgnode.translation[0],
      tgnode.translation[1],
      tgnode.translation[2]
    );
    glm::quat rotation(
      static_cast<float>(tgnode.rotation[3]),
      static_cast<float>(tgnode.rotation[0]),
      static_cast<float>(tgnode.rotation[1]),
      static_cast<float>(tgnode.rotation[2])
    );
    glm::vec3 scale(
      tgnode.scale[0],
      tgnode.scale[1],
      tgnode.scale[2]
    );

    node.setTranslation(position);
    node.setRotation(rotation);
    node.setScale(scale);
  }

  if(tgnode.mesh != -1)
    node.meshId = meshIds[tgnode.mesh];

  if(prevSiblingId)
    nodeWorld.getNode(prevSiblingId).nextSiblingId = nodeId;

  uint32_t lastChildId = 0;
  for(int i = 0; i < tgnode.children_count; i++)
  {
    int32_t childId = tgnode.children[i];
    lastChildId = importNode(nodeWorld, model, childId, nodeId, lastChildId, meshIds);

    if(!node.firstChildId)
      node.firstChildId = lastChildId;
  }

  return nodeId;
}
uint32_t ResourceManager::addBuffer(const Resources::GPUbuffer& buffer)
{
  mBuffers.push_back(buffer);
  return mBuffers.size();
}
}
