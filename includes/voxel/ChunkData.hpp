// ブロックの配置情報 4096個のBlockIDを保存
#pragma once

#include "voxel/VoxCommon.hpp"
#include <array>
#include <cstdint>

class ChunkData {
private:
  std::unique_ptr<std::array<BlockID, VOXEL_CHUNK_VOLUME>> blocks_;
  uint16_t nonAirCount_;

public:
  ChunkData();
  ~ChunkData() = default;
  ChunkData(const ChunkData& other) = delete;
  ChunkData&  operator=(const ChunkData& other) = delete;

  BlockID getBlockID(int x, int y, int z) const;
  void    setBlock(int x, int y, int z, BlockID id);
  bool    isInside(int x, int y, int z) const;
  bool    isEmpty() const;
};
