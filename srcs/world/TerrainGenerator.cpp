#include "world/TerrainGenerator.hpp"

#include "voxel/ChunkData.hpp"
#include "world/PerlinNoise.hpp"
#include <cmath>
#include <algorithm>
#include <limits>

TerrainGenerator::TerrainGenerator(Seed seed)
  : perlin_(seed), vegetationGenerator_(seed)
{}

void  TerrainGenerator::generateChunk(int cx, int cy, int cz,
                                      ChunkData& chunk) const
{
  const int chunkMinY = cy * VOXEL_CHUNK_SIZE;
  // 9本の植生データを取る
  const auto vegetations = vegetationGenerator_.generateVegetationInfos(
      cx, cz,
      [this](int actualX, int actualZ)
      {
        return getGroundHeight(actualX, actualZ);
      },
      [this](int actualX, int actualZ)
      {
        return getBiome(actualX, actualZ);
      }); 

  for (int z = 0; z < VOXEL_CHUNK_SIZE; ++z)
  {
    int worldZ = cz * VOXEL_CHUNK_SIZE + z;
    
    for (int x = 0; x < VOXEL_CHUNK_SIZE; ++x)
    {
      int       worldX = cx * VOXEL_CHUNK_SIZE + x;        
      int       groundHeight = getGroundHeight(worldX, worldZ);
      BiomeType biome = getBiome(worldX, worldZ);
        
      // 候補を絞る
      const auto column = vegetationGenerator_.collectVegetationCandidates(
          vegetations, worldX, worldZ);
 
      // ブロックが存在し得る最高Y座標を求める
      const int maxBlockY = std::max({0, groundHeight, column.maxVegetationY});

      if (chunkMinY > maxBlockY)
        continue;

      for (int y = 0; y < VOXEL_CHUNK_SIZE; ++y)
      {
        BlockID id = BLOCK_AIR;
        int worldY = chunkMinY + y;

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

        // 植物を生成する
        id = vegetationGenerator_.applyVegetation(id, worldY, groundHeight, column);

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

  if (biomeNoise < -0.19)
    return BiomeType::DESERT;
  if (biomeNoise < 0.0)
    return BiomeType::PLAINS;
  if (biomeNoise < 0.19)
    return BiomeType::FOREST;
  return BiomeType::SNOW_MOUNTAINS;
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
