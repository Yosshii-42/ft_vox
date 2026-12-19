#include "world/CelestialBody.hpp"

CelestialBody::CelestialBody(float size, const Vec3& color)
  : size_(size), color_(color)
{
  setupMesh();
}

CelestialBody::~CelestialBody()
{
  glDeleteBuffers(1, &VBO_);
  glDeleteVertexArrays(1, &VAO_);
}

void  CelestialBody::setupMesh()
{
  if (VAO_ == 0)
    glGenVertexArrays(1, &VAO_);
  if (VBO_ == 0)
    glGenBuffers(1, &VBO_);

  glBindVertexArray(VAO_);
  glBindBuffer(GL_ARRAY_BUFFER, VBO_);

  float vertices[] = {
    -1.0f, -1.0f, 0.0f, // A
     1.0f, -1.0f, 0.0f, // B
     1.0f,  1.0f, 0.0f, // C

     1.0f,  1.0f, 0.0f, // C
    -1.0f,  1.0f, 0.0f, // D
    -1.0f, -1.0f, 0.0f  // A
  };

  glBufferData(GL_ARRAY_BUFFER,
               sizeof(vertices),
               vertices,
               GL_STATIC_DRAW);

  // position location = 0
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE,
                          sizeof(float) * 3, (void*)0);
  glEnableVertexAttribArray(0);

  // unbind
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindVertexArray(0);
}

void  CelestialBody::draw() const
{
  glBindVertexArray(VAO_);
  glDrawArrays(GL_TRIANGLES, 0, 6);
  glBindVertexArray(0);
}

float CelestialBody::getSize() const
{
  return size_;
}

const Vec3& CelestialBody::getColor() const
{
  return color_;
}
