#version 330 core

layout (location = 0) in vec3 aPos;

out vec2  localPos;

uniform mat4  view;
uniform mat4  projection;
uniform vec3  bodyDirection;
uniform float bodySize;

void  main()
{
  vec3  reference = vec3(0.0, 0.0, 1.0); // 基準ベクトル
  vec3  right = normalize(cross(bodyDirection, reference));
  vec3  up = normalize(cross(right, bodyDirection));
  vec3  position = bodyDirection +
                   (right * aPos.x + up * aPos.y) * bodySize;
  vec4  pos = projection * view * vec4(position, 1.0);
//  gl_Position = pos.xyww;
  gl_Position = pos;
  localPos = aPos.xy;
}
