#include "voxel/ChunkData.hpp"
#include <stdexcept>

ChunkData::ChunkData()
  : blocks_(nullptr), nonAirCount_(0)
{
}

BlockID ChunkData::getBlockID(int x, int y, int z) const
{
  if (blocks_ == nullptr)
    return (BLOCK_AIR);
  if (isInside(x, y, z) == false)
    return (BLOCK_AIR);

  return ((*blocks_)[blockIndex(x, y, z)]);
}

void  ChunkData::setBlock(int x, int y, int z, BlockID id)
{
  if (isInside(x, y, z) == false)
    throw std::out_of_range("Block coordinates out of range");

  if (blocks_ == nullptr && id == BLOCK_AIR)
    return;

  if (blocks_ == nullptr)
  {
    blocks_ = std::make_unique<std::array<BlockID, VOXEL_CHUNK_VOLUME>>();
    blocks_->fill(BLOCK_AIR);
  }

  const int     index = blockIndex(x, y, z);
  const BlockID oldID = (*blocks_)[index];
  (*blocks_)[index] = id;
  
  if (oldID == BLOCK_AIR && id != BLOCK_AIR)
    ++nonAirCount_;
  else if (oldID != BLOCK_AIR && id == BLOCK_AIR)
    --nonAirCount_;
  if (isEmpty())
    blocks_.reset();
}

bool  ChunkData::isInside(int x, int y, int z) const
{
  return (0 <= x && x < VOXEL_CHUNK_SIZE &&
          0 <= y && y < VOXEL_CHUNK_SIZE &&
          0 <= z && z < VOXEL_CHUNK_SIZE);
}

bool  ChunkData::isEmpty() const
{
  return (nonAirCount_ == 0);
}
