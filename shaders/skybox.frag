#version 330 core

in vec3 TexCoords;

out vec4  fragColor;

uniform float skyLightStrength;
uniform float underGroundFactor;
uniform vec3  sunDirection;

#define TOP_COLOR           (vec3(173.0, 218.0, 253.0) / 255.0)
#define HORIZON_COLOR       (vec3(80.0, 145.0, 195.0) / 255.0)
#define BOTTOM_COLOR        (vec3(18.0, 16.0, 16.0) / 255.0)
#define NIGHT_COLOR         (vec3(5.0, 10.0, 25.0) / 255.0)
#define STAR_COLOR          (vec3(1.0))
#define UNDER_GROUND_COLOR  (vec3(8.0, 8.0, 8.0) / 255.0)
#define SUN_SIDE_COLOR      (vec3(255.0, 140.0, 65.0) / 255.0)
#define OPPOSITE_SIDE_COLOR (vec3(180.0, 140.0, 180.0) / 255.0)

float hashStar(vec3 cell);

vec3  calcBaseSkyColor(vec3 direction);
float calcStarBrightness(vec3 direction);
float calcStarFactor(vec3 direction);
vec3  calcTwilightColor(vec3 direction);
float calcTwilightStrength(vec3 direction);

vec3  applyDayNight(vec3 skyColor);
vec3  applyTwilight(vec3 skyColor, vec3 direction);
vec3  applyStars(vec3 skyColor, vec3 direction);
vec3  applyUnderGround(vec3 skyColor);

void main()
{
  vec3  direction = normalize(TexCoords);

  vec3  skyColor = calcBaseSkyColor(direction);

  skyColor = applyDayNight(skyColor);
  skyColor = applyTwilight(skyColor, direction);
  skyColor = applyStars(skyColor, direction);
  skyColor = applyUnderGround(skyColor);

  fragColor = vec4(skyColor, 1.0);
}

// 関数定義
float hashStar(vec3 cell)
{
  float value = dot(cell, vec3(127.1, 311.7, 74.7));
  return fract(sin(value) * 43758.5453);
}

// 基本の空色の計算
vec3  calcBaseSkyColor(vec3 direction)
{
  float heightFactor = 0.5f + direction.y * 0.5f;

  if (heightFactor >= 0.5f)
  {
    float factor = (heightFactor - 0.5f) * 2.0f;
    return mix(HORIZON_COLOR, TOP_COLOR, factor);
  }

  float factor = heightFactor * 2.0f;
  return  mix(BOTTOM_COLOR, HORIZON_COLOR, factor);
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

float calcStarFactor(vec3 direction)
{
  float sunDepth = -sunDirection.y;
  float nightFactor = smoothstep(0.1, 0.3, sunDepth);
  float starHorizonFactor = smoothstep(0.0, 0.2, direction.y);
  return calcStarBrightness(direction) * nightFactor * starHorizonFactor;
}

vec3  calcTwilightColor(vec3 direction)
{
  float sunFactor = (dot(direction, sunDirection) + 1.0) / 2.0;
  return mix(OPPOSITE_SIDE_COLOR, SUN_SIDE_COLOR, sunFactor);
}

float calcTwilightStrength(vec3 direction)
{
  float sunAltitude = degrees(asin(sunDirection.y));
  float fadeIn = clamp((15.0 - sunAltitude) / (15.0 - 5.0), 0.0, 1.0);
  float fadeOut = clamp(1.0 + sunAltitude / (0.0 - (-6.0)), 0.0, 1.0);
  float twilightFactor = fadeIn * fadeOut;
  float twilightHorizonFactoror = clamp(1.0 - direction.y, 0.0, 1.0);

  return twilightFactor * twilightHorizonFactoror;
}

vec3  applyDayNight(vec3 skyColor)
{
  return mix(NIGHT_COLOR, skyColor, skyLightStrength);
}

vec3  applyTwilight(vec3 skyColor, vec3 direction)
{
  float twilightStrength = calcTwilightStrength(direction);
  vec3  twilightColor = calcTwilightColor(direction);
  return mix(skyColor, twilightColor, twilightStrength);  
}

vec3  applyStars(vec3 skyColor, vec3 direction)
{
  if (underGroundFactor >= 1.0)
    return skyColor;

  float starFactor = calcStarFactor(direction);
  return mix(skyColor, STAR_COLOR, starFactor);
}

vec3  applyUnderGround(vec3 skyColor)
{
  return mix(skyColor, UNDER_GROUND_COLOR, underGroundFactor);
}
