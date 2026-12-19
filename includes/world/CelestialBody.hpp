#pragma once

#include <glad/glad.h>
#include <gl/Shader.hpp>
#include "math/Vec3.hpp"

class CelestialBody {
private:
  GLuint  VAO_ = 0;;
  GLuint  VBO_ = 0;;
  float   size_;
  Vec3    color_;  

public:
  CelestialBody(float size, const Vec3& color);
  ~CelestialBody();
  CelestialBody(const CelestialBody& other) = delete;
  CelestialBody& operator=(const CelestialBody& other) = delete;

  void  setupMesh();
  void  draw() const;
  float       getSize() const;
  const Vec3& getColor() const;
};
