#include "world/VegetationGenerator.hpp"
#include <algorithm>

namespace
{
  constexpr std::array<std::array<int, 15>, 9>  CONIFER_RADIUS_TABLE = {{
    {0, 1, 1, 2, 2, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,},
    {0, 1, 1, 2, 1,  2, -1, -1, -1, -1, -1, -1, -1, -1, -1,},
    {0, 1, 1, 2, 1,  2,  2, -1, -1, -1, -1, -1, -1, -1, -1,},
    {0, 1, 1, 2, 1,  2,  1,  2, -1, -1, -1, -1, -1, -1, -1,},
    {0, 1, 1, 2, 1,  2,  1,  2, -1, -1, -1, -1, -1, -1, -1,},
    {0, 1, 1, 2, 1,  2,  2,  3, -1, -1, -1, -1, -1, -1, -1,},
    {0, 1, 1, 2, 1,  2,  2,  3,  2,  3, -1, -1, -1, -1, -1,},
    {0, 1, 1, 2, 1,  2,  2,  3,  2,  3, -1, -1, -1, -1, -1,},
    {0, 1, 1, 2, 1,  2,  2,  3,  2,  3,  2,  3, -1, -1, -1,}
  }};
// 9行（高さ7〜15）
// 各行15要素
// 頂点は半径0
// 葉の生成範囲内で幹が露出しない
// 高さ7〜11の最大半径は2
// 高さ12〜15の最大半径は3
// 未使用部分は -1
}

VegetationGenerator::VegetationGenerator(Seed seed)
  : seed_(seed)
{}


int VegetationGenerator::getTreeOffsetX(int treeX, int treeZ) const
{
  return static_cast<int>(hashCoords(treeX, treeZ, seed_) % 5u) - 2;
}

int VegetationGenerator::getTreeOffsetZ(int treeX, int treeZ) const
{
  return static_cast<int>(
    hashCoords(treeX, treeZ, seed_ ^ 0x9e3779b97f4a7c15ULL) % 5u) - 2;
}

VegetationType  VegetationGenerator::getVegetationType(
  int posX, int posZ, BiomeType biome) const
{
  const std::uint64_t value = hashCoords(posX, posZ, seed_ ^ 0xbf58476d1ce4e5b9ULL) % 100u;

  switch (biome)
  {
    case (BiomeType::FOREST):
      return (value < 80u) ? VegetationType::DECIDUOUS : VegetationType::NONE;
    case (BiomeType::PLAINS):
      return (value < 10u) ? VegetationType::DECIDUOUS : VegetationType::NONE;
    case (BiomeType::SNOW_MOUNTAINS):
      return (value < 30u) ? VegetationType::CONIFER : VegetationType::NONE;
    case (BiomeType::DESERT):
      return (value < 10u) ? VegetationType::CACTUS : VegetationType::NONE;
  }
  return VegetationType::NONE;
}

int VegetationGenerator::getVegetationHeight(
    int posX, int posZ, VegetationType type) const
{
  switch (type)
  {
    case VegetationType::NONE:
    return 0;
    case VegetationType::DECIDUOUS:
    return 5;
    case VegetationType::CACTUS:
      return static_cast<int>(hashCoords(posX, posZ, seed_ ^ 0x94d049bb133111ebULL) % 3u + 2u);
    case VegetationType::CONIFER:
      return static_cast<int>(hashCoords(posX, posZ, seed_ ^ 0x93d049bb133111ebULL) % 9u + 7u);
  }
  return 0;
}

int VegetationGenerator::getVegetationRadius(int, int, VegetationType type, int vegetationHeight) const
{
  switch (type)
  {
    case VegetationType::NONE:
      return 0;
    case VegetationType::DECIDUOUS:
      return 2;
    case VegetationType::CACTUS:
      return 0;
    case VegetationType::CONIFER:
    {
      const std::array<int, 15>& radii = CONIFER_RADIUS_TABLE[vegetationHeight - 7];
      return *std::max_element(radii.begin(), radii.end());
    }
  }
  return 0;
}

std::array<VegetationGenerator::VegetationInfo, 9>  VegetationGenerator::generateVegetationInfos(
    int cx, int cz, 
    const std::function<int(int, int)>& getGroundHeight,
    const std::function<BiomeType(int, int)>& getBiome) const
{
  std::array<VegetationInfo, 9> vegetations{};  // 周りも含めて9本分保存

  // 9本の木のデータを保存
  for (int j = 0; j < 3; ++j)
  {
    for (int i = 0; i < 3; ++i)
    {
      int posX = cx * VOXEL_CHUNK_SIZE + 8 * i;
      int posZ = cz * VOXEL_CHUNK_SIZE + 8 * j;
      int index = j * 3 + i;

      int actualX = posX + getTreeOffsetX(posX, posZ); // offset分ずらす
      int actualZ = posZ + getTreeOffsetZ(posX, posZ); // offset分ずらす
      BiomeType biome = getBiome(actualX, actualZ);
      VegetationType type = getVegetationType(posX, posZ, biome);
      
      vegetations[index].actualX = actualX;
      vegetations[index].actualZ = actualZ;
      vegetations[index].type = type;
      if (type == VegetationType::NONE)
      continue;
      vegetations[index].groundHeight = getGroundHeight(actualX, actualZ);
      vegetations[index].vegetationHeight = getVegetationHeight(posX, posZ, type);
      vegetations[index].radius = getVegetationRadius(posX, posZ, type, vegetations[index].vegetationHeight);
    }
  }
  
  return vegetations;
}

VegetationGenerator::VegetationColumn VegetationGenerator::collectVegetationCandidates(
    const std::array<VegetationInfo, 9>& vegetations,
    int worldX, int worldZ) const
{
  VegetationColumn  column;
  for (const VegetationInfo& vegetation: vegetations)
  {
    // 実際には植生しないものを除外する
    if (vegetation.type == VegetationType::NONE)
      continue;
    
    const int radius = vegetation.radius;
    
    // 葉が現在のXZ座標に届かない木を除外する
    const int dx = std::abs(worldX - vegetation.actualX);
    const int dz = std::abs(worldZ - vegetation.actualZ);

    if (dx > radius || dz > radius)
      continue;

    // 候補として登録する
    column.candidates[column.candidateCount++] = {&vegetation, dx, dz};

    // 候補植生の最高位置を更新する
    const int topY = vegetation.groundHeight + vegetation.vegetationHeight;
    const int vegetationMaxY = vegetation.type == VegetationType::DECIDUOUS ?
                                topY + 1 : topY;
    column.maxVegetationY = std::max(column.maxVegetationY, vegetationMaxY);
  }

  return column;
}

// 地形のBlockIDに植生を反映する
BlockID VegetationGenerator::applyVegetation(
    BlockID id, int worldY, const VegetationColumn& column) const
{  
  for (int k = 0; k < column.candidateCount; ++k)
  {
    const VegetationCandidate& candidate = column.candidates[k];
    const VegetationType  type = candidate.vegetationPtr->type;
    const int   heightCenter = candidate.vegetationPtr->groundHeight +
                             candidate.vegetationPtr->vegetationHeight;
    const int   dx = candidate.dx;
    const int   dz = candidate.dz;
    const int   maxRadius = candidate.vegetationPtr->radius;
    const bool  isTrunk = (dx == 0 && dz == 0 && 
                           candidate.vegetationPtr->groundHeight < worldY &&
                           worldY <= heightCenter);

    switch (type)
    {
      case VegetationType::CACTUS:
        id = getCactusBlock(id, isTrunk);
        break;
      case VegetationType::DECIDUOUS:
        id = getDeciduousBlock(id, worldY, heightCenter, dx, dz, maxRadius, isTrunk);
        break;
      case VegetationType::CONIFER:
        id = getConiferBlock(id, worldY, isTrunk, candidate);
        break;
      default:
        break;
    }
  }

  return id;
}

BlockID VegetationGenerator::getDeciduousBlock(BlockID id, int worldY, int heightCenter,
                                               int dx, int dz, int maxRadius, bool isTrunk) const
{
  const int radius = (worldY == heightCenter) ? maxRadius : 1;
  if (isTrunk)
    return BLOCK_WOOD;
  if (id == BLOCK_AIR &&
      heightCenter - 1 <= worldY && worldY <= heightCenter + 1)
  {
    if (!(dx == maxRadius && dz == maxRadius) && dx <= radius && dz <= radius)
      return BLOCK_LEAVES;
  }
  return id;
}

BlockID VegetationGenerator::getCactusBlock(BlockID id, bool isTrunk) const
{
  if (isTrunk)
    return BLOCK_CACTUS;
  return id;
}

BlockID VegetationGenerator::getConiferBlock(BlockID id, int worldY, bool isTrunk,
                                             const VegetationCandidate& candidate) const
{
  const VegetationInfo* info = candidate.vegetationPtr;
  const int groundHeight = info->groundHeight;
  const int vegetationHeight = info->vegetationHeight;
  const int topY = groundHeight + vegetationHeight;

  if (isTrunk &&  worldY < topY)
    return BLOCK_CONIFER_LOG;
  if (id != BLOCK_AIR)
    return id;

  const int distanceFromTop = topY - worldY;
  if (distanceFromTop < 0 || vegetationHeight <= distanceFromTop)
    return id;
  const int currentRadius = CONIFER_RADIUS_TABLE[vegetationHeight - 7][distanceFromTop];
  if (currentRadius < 0)
    return id;

  const int leavesStartY = groundHeight + vegetationHeight / 3 + 1;
  if (worldY < leavesStartY || topY < worldY)
    return id;

  const int dx = candidate.dx;
  const int dz = candidate.dz;
  if (dx > currentRadius || dz > currentRadius)
    return id;
  if (currentRadius > 0 && dx == currentRadius && dz == currentRadius)
    return id;

  return BLOCK_CONIFER_LEAVES_SNOW;  
}