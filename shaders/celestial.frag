#version 330 core

in vec2  localPos;

out vec4  fragColor;

uniform vec3  bodyColor;

void  main()
{
  float radius = length(localPos);
  if (radius > 1.0)
    discard;
  fragColor = vec4(bodyColor, 1.0);
}