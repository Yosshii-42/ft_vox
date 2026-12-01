#include "world/TerrainGenerator.hpp"

#include "voxel/ChunkData.hpp"
#include <cmath>
#include <algorithm>
#include <limits>

TerrainGenerator::TerrainGenerator(Seed seed)
  : seed_(seed)
{
  (void)seed_;
}

void  TerrainGenerator::generateChunk(int cx, int cy, int cz,
                                      ChunkData& chunk) const
{
  const int trunkHeight = 5;        // 幹の高さ
  const int maxRadius = 2;          // 葉の最大幅
  std::array<TreeInfo, 9> trees{};  // 周りも含めて9本分保存
  const int chunkMinY = cy * VOXEL_CHUNK_SIZE;

  // 9本の木のデータを保存
  for (int j = 0; j < 3; ++j)
  {
    for (int i = 0; i < 3; ++i)
    {
      int treeX = cx * VOXEL_CHUNK_SIZE + 8 * i;
      int treeZ = cz * VOXEL_CHUNK_SIZE + 8 * j;
      int index = j * 3 + i;

      int actualTreeX = treeX + getTreeOffsetX(treeX, treeZ); // offset分ずらす
      int actualTreeZ = treeZ + getTreeOffsetZ(treeX, treeZ); // offset分ずらす
      BiomeType biome = getBiome(actualTreeX, actualTreeZ);

      trees[index].actualX = actualTreeX;
      trees[index].actualZ = actualTreeZ;
      trees[index].height = getGroundHeight(actualTreeX, actualTreeZ) + trunkHeight;
      trees[index].canGenerate = shouldGenerateTree(treeX, treeZ, biome);
    }
  }

  for (int z = 0; z < VOXEL_CHUNK_SIZE; ++z)
  {
    int worldZ = cz * VOXEL_CHUNK_SIZE + z;
    
    for (int x = 0; x < VOXEL_CHUNK_SIZE; ++x)
    {
      int worldX = cx * VOXEL_CHUNK_SIZE + x;        
      int groundHeight = getGroundHeight(worldX, worldZ);
      int maxBlockY = std::max(0, groundHeight);
      BiomeType biome = getBiome(worldX, worldZ);

      // 候補を絞る
      std::array<TreeCandidate, 9> candidates{};
      int candidateCount = 0;  
      for (const TreeInfo& tree: trees)
      {
        if (!tree.canGenerate)
          continue;
        
        // 葉が現在のXZ座標に届かない木を除外する
        int dx = std::abs(worldX - tree.actualX);
        int dz = std::abs(worldZ - tree.actualZ);

        if (dx > maxRadius || dz > maxRadius)
          continue;

        candidates[candidateCount] = {&tree, dx, dz};
        ++candidateCount;
        maxBlockY = std::max(maxBlockY, tree.height + 1);
      }
      
      if (chunkMinY > maxBlockY)
        continue;

      for (int y = 0; y < VOXEL_CHUNK_SIZE; ++y)
      {
        BlockID id = BLOCK_AIR;
        int worldY = cy * VOXEL_CHUNK_SIZE + y;

        if (worldY == 0)
          id = BLOCK_BEDROCK;
        else if (worldY < groundHeight - 3 && worldY > 0)
          id = BLOCK_STONE;
        else if (worldY == groundHeight)
        {
          // biome判定
          switch (biome)
          {
            case BiomeType::DESERT:
              id = BLOCK_SAND;
              break;
            case BiomeType::PLAINS:
            case BiomeType::FOREST:
              id = BLOCK_GRASS;
              break;
            case BiomeType::SNOW_MOUNTAINS:
              id = BLOCK_SNOW;
              break;
          }
        }
        else if (worldY <= groundHeight && worldY > 0)
          id = BLOCK_DIRT;

        // テスト用の空洞
        if (worldX >= 8 && worldX < 24 &&
            worldY >= 3 && worldY < 20 &&
            worldZ >= 8 && worldZ < 24)
        {
          id = BLOCK_AIR;
        }

        // 木を生成する
        for (int k = 0; k < candidateCount; ++k)
        {
          const TreeCandidate& candidate = candidates[k];
          const int heightCenter = candidate.treePtr->height;
          const int dx = candidate.dx;
          const int dz = candidate.dz;
          int radius = (worldY == heightCenter) ? maxRadius : 1;

          if (dx == 0 && dz == 0 &&
              groundHeight < worldY && worldY <= groundHeight + trunkHeight)
            id = BLOCK_WOOD;
          if (id == BLOCK_AIR &&
              heightCenter - 1 <= worldY && worldY <= heightCenter + 1)
          {
            if (!(dx == maxRadius && dz == maxRadius) && dx <= radius && dz <= radius)
              id = BLOCK_LEAVES;
          }
        }

        if (id != BLOCK_AIR)
          chunk.setBlock(x, y, z, id);
      }
    }
  }
}

BiomeType TerrainGenerator::getBiome(int worldX, int worldZ) const
{
  double  x = static_cast<double>(worldX);
  double  z = static_cast<double>(worldZ);

  double  biomeNoise = perlin_.noise(x * 0.001, z * 0.001);

  if (biomeNoise < -0.2)
    return BiomeType::DESERT;
  if (biomeNoise < 0.0)
    return BiomeType::PLAINS;
  if (biomeNoise < 0.2)
    return BiomeType::FOREST;
  return BiomeType::SNOW_MOUNTAINS;
}

bool  TerrainGenerator::shouldGenerateTree(int treeX, int treeZ, BiomeType biome) const
{
  unsigned int  value = hashCoords(treeX, treeZ) % 100u;

  switch (biome)
  {
    case (BiomeType::FOREST):
      return (value < 80u);
    case (BiomeType::PLAINS):
      return (value < 10u);
    case (BiomeType::SNOW_MOUNTAINS):
      return (value < 5u); 
    case (BiomeType::DESERT):
      return (false);
  }
  return false;
}

int TerrainGenerator::getTreeOffsetX(int treeX, int treeZ) const
{
  return static_cast<int>(hashCoords(treeX, treeZ) % 5u) - 2;
}

int TerrainGenerator::getTreeOffsetZ(int treeX, int treeZ) const
{
  return static_cast<int>(hashCoords(treeX + 1, treeZ) % 5u) - 2;
}

int TerrainGenerator::getGroundHeight(int worldX, int worldZ) const
{
  double  x = static_cast<double>(worldX);
  double  z = static_cast<double>(worldZ);

  double  large = perlin_.noise(x * 0.01, z * 0.01) * 16.0;
  double  medium = perlin_.noise(x * 0.03, z * 0.03) * 8.0;
  double  small = perlin_.noise(x * 0.09, z * 0.09) * 3.0;

  // 山岳地帯
  double  mountainNoise = perlin_.noise(x * 0.003, z * 0.003);

  double  mountain = std::max(0.0, mountainNoise - 0.1) * 120.0;

  double  height = 85.0 + large + medium + small + mountain;

  return (static_cast<int>(std::floor(height)));
}
