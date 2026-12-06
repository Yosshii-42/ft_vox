#pragma once

#include <cstdint>
#include <iostream>

// chunk size
constexpr int VOXEL_CHUNK_SIZE = 16;
constexpr int VOXEL_CHUNK_VOLUME =
                VOXEL_CHUNK_SIZE * VOXEL_CHUNK_SIZE * VOXEL_CHUNK_SIZE;

// Block type
using BlockID = std::uint8_t;

constexpr BlockID BLOCK_AIR           = 0;
constexpr BlockID BLOCK_DIRT          = 1;
constexpr BlockID BLOCK_STONE         = 2;
constexpr BlockID BLOCK_BEDROCK       = 3;
constexpr BlockID BLOCK_WOOD          = 4;

constexpr BlockID BLOCK_LEAVES        = 5;
constexpr BlockID BLOCK_GRASS         = 6;
constexpr BlockID BLOCK_SAND          = 7;
constexpr BlockID BLOCK_SNOW          = 8;
constexpr BlockID BLOCK_SNOW_DIRT     = 9;

constexpr BlockID BLOCK_CACTUS        = 10;
constexpr BlockID BLOCK_CONIFER_LOG         = 11;
constexpr BlockID BLOCK_CONIFER_LEAVES      = 12;
constexpr BlockID BLOCK_CONIFER_LEAVES_SNOW = 13;


constexpr BlockID BLOCK_ERROR         = 255;

// Biome type
enum class BiomeType : std::uint8_t
{
  PLAINS,
  FOREST,
  DESERT,
  SNOW_MOUNTAINS
};

enum class VegetationType : std::uint8_t
{
  NONE,
  DECIDUOUS,  // 広葉樹
  CACTUS,
  CONIFER     // 針葉樹
};

// チャンク座標。TerrainGenerator の (cx, cy, cz) に対応する
struct ChunkCoord {
  int x{};
  int y{};
  int z{};
};

// チャンク内のローカル座標。各軸 0..VOXEL_CHUNK_SIZE-1
struct LocalCoord {
  int x{};
  int y{};
  int z{};
};

bool  operator==(const ChunkCoord& a, const ChunkCoord& b);
bool  operator!=(const ChunkCoord& a, const ChunkCoord& b);
bool  operator<(const ChunkCoord&a, const ChunkCoord& b);

// ブロック座標 → それを含むチャンクの座標
ChunkCoord  toChunkCoord(int bx, int by, int bz);
// ワールド座標 → それを含むチャンクの座標
LocalCoord  toLocalCoord(int bx, int by, int bz);

int floorDiv(int a);
int positiveMod(int a);

// チャンク内の配列添字
inline int  blockIndex(int x, int y, int z)
{
  return (x + VOXEL_CHUNK_SIZE * (z + VOXEL_CHUNK_SIZE * y));
}

inline constexpr int FACE_DX[6] = {-1, 1, 0, 0, 0, 0};
inline constexpr int FACE_DY[6] = {0, 0, -1, 1, 0, 0};
inline constexpr int FACE_DZ[6] = {0, 0, 0, 0, -1, 1};

inline bool  isOutsideRadius(int x, int z, const ChunkCoord& center, int radius)
{
  if (x < center.x - radius || x > center.x + radius ||
      z < center.z - radius || z > center.z + radius)
      return true;
  return false;
}

// seed
using Seed = std::uint64_t;

// 再現可能なランダム値を作る
// inline unsigned int  hashCoords(int ix, int iz)
inline std::uint64_t  hashCoords(int ix, int iz, Seed seed)
{
  std::uint64_t h = static_cast<uint64_t>(ix) * 374761393u +
                    static_cast<uint64_t>(iz) * 668265263u + seed;

  h = (h ^ (h >> 30)) * 0xbf58476d1ce4e5b9ULL;
  h = (h ^ (h >> 27)) * 0x94d049bb133111ebULL;
  return h ^ (h >> 31);
}