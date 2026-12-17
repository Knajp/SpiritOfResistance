#ifndef STRUCTS_H
#define STRUCTS_H 

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_decompose.hpp>
#include <vulkan/vulkan.h>
#include <vma/vk_mem_alloc.h>
#include <vector>

namespace game
{
struct Node
{
private:
  glm::vec3 mTranslation = glm::vec3(0.0f);
  glm::vec3 mScale = glm::vec3(1.0f);
  glm::quat mRotation = glm::quat(1, 0, 0, 0);
  glm::mat4 mTransformation = glm::mat4(1.0f);
  bool mDirty = false;
public:
  uint32_t meshId;
  uint32_t parentId;
  uint32_t nextSiblingId;
  uint32_t firstChildId;

  glm::vec3 getTranslation() const {return mTranslation;} 
  void setTranslation(const glm::vec3& translation) 
  {
    mTranslation = translation;
    mDirty = true;
  }

  glm::vec3 getScale() const {return mScale;}
  void setScale(const glm::vec3& scale)
  {
    mScale = scale;
    mDirty = true;
  }
  
  glm::quat getRotation() const {return mRotation;}
  void setRotation(const glm::quat& rotation)
  {
    mRotation = rotation;
    mDirty = true;
  }

  glm::mat4 getTransform()
  {
    if(mDirty)
    {
      glm::mat4 matTranslate = glm::translate(glm::mat4(1.0f), mTranslation);
      glm::mat4 matRotate = glm::mat4_cast(mRotation);
      glm::mat4 matScale = glm::scale(glm::mat4(1.0f), mScale);
      mTransformation = matTranslate * matRotate * matScale;
      mDirty = false;
    }
    return mTransformation;
  }
  void setTransform(glm::mat4& transform)
  {
    glm::vec3 skew;
    glm::vec4 perspective;
    glm::decompose(transform, mScale, mRotation, mTranslation, skew, perspective);

    mTransformation = transform;
    mDirty = false;
  }
};

struct FrameConstants
{
  uint64_t vertexBufferAddress = 0;
  uint64_t materialBufferAddress = 0;
  uint64_t renderItemsAddress = 0;
};
class NodeWorld
{
  std::vector<Node> mNodes;
  size_t mMaxNodes = 0;

  NodeWorld() = default;
public:
  static NodeWorld& getInstance()
  {
    static NodeWorld instance;
    return instance;
  }
  void init(const size_t maxNodes)
  {
    mMaxNodes = maxNodes;
    mNodes.reserve(mMaxNodes);
  }

  size_t maxNodes() const {return mMaxNodes;}
  
  std::pair<Node&, uint32_t> createNode()
  {
    assert(mNodes.size() < mMaxNodes && "Node world is at max capacity");

    mNodes.push_back(Node{});
    uint32_t nodeId = mNodes.size();
    return {mNodes[nodeId - 1], nodeId};
  }

  Node& getNode(const uint32_t& nodeId)
  {
    assert(nodeId > 0 && "Tried retrieving a node with nil ID.");

    return mNodes[nodeId - 1];
  }
};
struct Vertex
{
  glm::vec3 position;
  glm::vec3 color;
  glm::vec3 normal;
  glm::vec2 uv;
};
struct Image
{
  int width;
  int height;
  int channels;
  unsigned char* data;
};

}
#endif 
