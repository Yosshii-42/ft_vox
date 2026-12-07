#pragma once

#include <glad/glad.h>

class SkyBox {
private:
  GLuint  VAO_ = 0;
  GLuint  VBO_ = 0;

public:
  SkyBox();
  ~SkyBox();
  SkyBox(const SkyBox& other) = delete;
  SkyBox& operator=(const SkyBox& other) = delete;

  void  setupMesh();
  void  draw() const;
};
