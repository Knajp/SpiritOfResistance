#ifndef STRUCTS_H
#define STRUCTS_H 

#include <glm/glm.hpp>

namespace game
{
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
