#include "world/VegetationGenerator.hpp"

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
      return (value < 5u) ? VegetationType::DECIDUOUS : VegetationType::NONE;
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
      return 0;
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
      const int vegetationHeight = getVegetationHeight(posX, posZ, type);
      vegetations[index].height = getGroundHeight(actualX, actualZ) + vegetationHeight;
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
    
    const int radius = vegetation.type == VegetationType::CACTUS ? 0 : MAX_RADIUS;
    
    // 葉が現在のXZ座標に届かない木を除外する
    const int dx = std::abs(worldX - vegetation.actualX);
    const int dz = std::abs(worldZ - vegetation.actualZ);

    if (dx > radius || dz > radius)
      continue;

    // 候補として登録する
    column.candidates[column.candidateCount++] = {&vegetation, dx, dz};

    // 候補植生の最高位置を更新する
    const int vegetationMaxY = vegetation.type == VegetationType::CACTUS ?
                                vegetation.height : vegetation.height + 1;
    column.maxVegetationY = std::max(column.maxVegetationY, vegetationMaxY);
  }

  return column;
}

// 地形のBlockIDに植生を反映する
BlockID VegetationGenerator::applyVegetation(
    BlockID id, int worldY, int groundHeight,
    const VegetationColumn& column) const
{  
  for (int k = 0; k < column.candidateCount; ++k)
  {
    const VegetationCandidate& candidate = column.candidates[k];
    const VegetationType  type = candidate.vegetationPtr->type;
    const int heightCenter = candidate.vegetationPtr->height;
    const int dx = candidate.dx;
    const int dz = candidate.dz;
    const bool  isTrunk = (dx == 0 && dz == 0 && 
                            groundHeight < worldY && worldY <= heightCenter);

    if (type == VegetationType::CACTUS && isTrunk)
        id = BLOCK_CACTUS;
    else if (type == VegetationType::DECIDUOUS)
    {
      const int radius = (worldY == heightCenter) ? MAX_RADIUS : 1;
      if (isTrunk)
        id = BLOCK_WOOD;
      if (id == BLOCK_AIR &&
          heightCenter - 1 <= worldY && worldY <= heightCenter + 1)
      {
        if (!(dx == MAX_RADIUS && dz == MAX_RADIUS) && dx <= radius && dz <= radius)
          id = BLOCK_LEAVES;
      }
    }
  }

  return id;
}