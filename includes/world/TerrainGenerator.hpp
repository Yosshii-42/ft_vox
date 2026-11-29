// どの座標に何のブロックを置くか決定
#pragma once

#include "voxel/VoxCommon.hpp"
#include "world/PerlinNoise.hpp"

class ChunkData;

class TerrainGenerator {
private:
  struct TreeInfo {
    int   actualX;
    int   actualZ;
    int   height;
    bool  canGenerate;
  };

  struct TreeCandidate {
    const TreeInfo* treePtr;
    int             dx;
    int             dz;
  };

  Seed        seed_;
  PerlinNoise perlin_;

  int       getGroundHeight(int worldX, int worldZ) const;
  BiomeType getBiome(int worldX, int worldZ) const;
  bool      shouldGenerateTree(int treeX, int treeZ, BiomeType biome) const;
  int       getTreeOffsetX(int treeX, int treeZ) const;
  int       getTreeOffsetZ(int treeX, int treeZ) const;

public:
  TerrainGenerator() = delete;
  explicit TerrainGenerator(Seed seed);
  ~TerrainGenerator() = default;

  void  generateChunk(int cx, int cy, int cz,
                      ChunkData& chunk) const;
};
