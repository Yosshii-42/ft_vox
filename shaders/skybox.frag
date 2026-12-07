#version 330 core

in vec3 TexCoords;

out vec4  fragColor;

uniform float skyLightStrength;
uniform float underGroundFactor;
uniform vec3  sunDirection;

float hashStar(vec3 cell);
vec3  calcBaseSkyColor(vec3 direction);
float calcStarBrightness(vec3 direction);
float calcTwilightStrength(vec3 direction, float sunHeight);

void main()
{
  vec3  direction = normalize(TexCoords);
  float heightFactor = 0.5f + direction.y * 0.5f;
  const vec3  nightColor = vec3(5.0f, 10.0f, 25.0f) / 255.0f;
  const vec3  starColor = vec3(1.0);
  const vec3  underGroundColor = vec3(8.0, 8.0, 8.0) / 255.0;

  // 空の色指定
  vec3  skyColor = calcBaseSkyColor(direction);

  skyColor = mix(nightColor, skyColor, skyLightStrength);

  // 朝焼け、夕焼け
  float sunHeight = abs(sunDirection.y);
  if (sunHeight < 0.20)
  {
    float twilightStrength = calcTwilightStrength(direction, sunHeight);
    const vec3 twilightColor = vec3(255.0, 140.0, 65.0) / 255.0;

    skyColor = mix(skyColor, twilightColor, twilightStrength);
  }

  // 星空
  if (skyLightStrength < 1.0 && underGroundFactor < 1.0 && direction.y > 0.0)
  {
    float nightFactor = pow(1.0f - skyLightStrength, 0.2f);
    float brightnessFactor = calcStarBrightness(direction) * nightFactor;

    skyColor = mix(skyColor, starColor, brightnessFactor);
  }

  skyColor = mix(skyColor, underGroundColor, underGroundFactor);

  fragColor = vec4(skyColor, 1.0);
}

// 関数定義
float hashStar(vec3 cell)
{
  float value = dot(cell, vec3(127.1, 311.7, 74.7));
  return fract(sin(value) * 43758.5453);
}

vec3  calcBaseSkyColor(vec3 direction)
{
  // 空の色指定
  const vec3  topColor = vec3(173.0, 218.0, 253.0) / 255.0;
  const vec3  horizonColor = vec3(80.0, 145.0, 195.0) / 255.0;
  const vec3  bottomColor = vec3(18.0, 16.0, 16.0) / 255.0;

  float heightFactor = 0.5f + direction.y * 0.5f;

  if (heightFactor >= 0.5f)
  {
    float factor = (heightFactor - 0.5f) * 2.0f;
    return mix(horizonColor, topColor, factor);
  }

  float factor = heightFactor * 2.0f;
  return  mix(bottomColor, horizonColor, factor);
}

float calcStarBrightness(vec3 direction)
{
  // 星空の作成
  vec3  starPos = direction * 100.0;
  vec3  starCell = floor(starPos);
  float starRandom = hashStar(starCell);

  if (starRandom <= 0.8)
    return 0.0;
  
  float starCenterX = mix(0.2f, 0.8f, hashStar(starCell + vec3(17.0f, 0.0f, 0.0f)));
  float starCenterY = mix(0.2f, 0.8f, hashStar(starCell + vec3(0.0f, 31.0f, 0.0f)));
  float starCenterZ = mix(0.2f, 0.8f, hashStar(starCell + vec3(0.0f, 0.0f, 47.0f)));
  vec3  starCenter = vec3(starCenterX, starCenterY, starCenterZ);
  
  vec3  starLocalPos = fract(starPos);
  float starDistance = distance(starLocalPos, starCenter);
  float starRadius = mix(0.05f, 0.15f, hashStar(starCell + vec3(59.0f, 71.0f, 83.0f)));

  if (starDistance >= starRadius)
    return 0.0;

  float brightnessFactor = (starRandom - 0.80f) / 0.20f;
  return mix(0.30f, 1.00f, brightnessFactor);
}

float calcTwilightStrength(vec3 direction, float sunHeight)
{
  float twilightFactor = clamp(1.0f - sunHeight / 0.2f, 0.0, 1.0);
  float sunDirectionFactor = max(0.0f, dot(direction, sunDirection));

  sunDirectionFactor = pow(sunDirectionFactor, 3.0f);

  float horizonFactor = 1.0f - abs(direction.y);
  
  return twilightFactor * sunDirectionFactor * horizonFactor;
}
