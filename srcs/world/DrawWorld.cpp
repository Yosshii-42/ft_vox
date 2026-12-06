#include "world/DrawWorld.hpp"
#include "world/TerrainGenerator.hpp"
#include "voxel/VoxCommon.hpp"
#include "voxel/ChunkMesh.hpp"
#include "math/Frustum.hpp"
#include "math/Vec2.hpp"
#include <set>
#include <GLFW/glfw3.h>
#include <chrono>
#include <limits>

// 参照先のgeneratorの寿命に注意が必要
DrawWorld::DrawWorld(TerrainGenerator& generator)
  : loader_(generator) {}

DrawWorld::~DrawWorld() {}

int DrawWorld::getRenderRadius() const
{
  return (renderRadius_);
}

// camera direction
void  DrawWorld::setForward(const Vec3& forward)
{
  loader_.setForward(forward);
}

// block: bx,by,bzはワールド座標
void  DrawWorld::setBlock(int bx, int by, int bz, BlockID id)
{
  ChunkCoord  coord = toChunkCoord(bx, by, bz);
  ChunkData*  chunk = getMutableChunk(coord);

  if (chunk == nullptr)
    return;

  LocalCoord  local = toLocalCoord(bx, by, bz);
  if (chunk->getBlockID(local.x, local.y, local.z) == id)
    return;

  chunk->setBlock(local.x, local.y, local.z, id);
  markChunkDirty(coord);

  // ブロックがチャンク境界にある場合、隣接チャンクも更新対象に登録する

  // x方向
  if (local.x == 0)
    markChunkDirty({coord.x - 1, coord.y, coord.z});
  else if (local.x == VOXEL_CHUNK_SIZE - 1)
    markChunkDirty({coord.x + 1, coord.y, coord.z});

  // y方向
  if (local.y == 0)
    markChunkDirty({coord.x, coord.y - 1, coord.z});
  else if (local.y == VOXEL_CHUNK_SIZE - 1)
    markChunkDirty({coord.x, coord.y + 1, coord.z});

  // z方向
  if (local.z == 0)
    markChunkDirty({coord.x, coord.y, coord.z - 1});
  else if (local.z == VOXEL_CHUNK_SIZE - 1)
    markChunkDirty({coord.x, coord.y, coord.z + 1});
}

void  DrawWorld::markChunkDirty(const ChunkCoord& coord)
{
  if (getChunk(coord) == nullptr)
    return;
  
  dirtyChunks_.insert(coord);
}

void  DrawWorld::updateDirtyChunks(const Camera& camera)
{
  int count = 0;
  double  searchMs = 0;
  double  meshMs = 0;
  Vec3  pos = camera.getPosition();
  ChunkCoord  center = toChunkCoord(
    static_cast<int>(std::floor(pos.x)),
    static_cast<int>(std::floor(pos.y)),
    static_cast<int>(std::floor(pos.z))
  );

  auto  start = std::chrono::steady_clock::now();
  while (count < 20 && !dirtyChunks_.empty())
  {
    auto  nearest = dirtyChunks_.end();
    double  minLength = std::numeric_limits<double>::max();
    
    auto  searchStart = std::chrono::steady_clock::now();
    for (auto it = dirtyChunks_.begin(); it != dirtyChunks_.end(); ++it)
    {
      double  dx = it->x - center.x;
      double  dy = it->y - center.y;
      double  dz = it->z - center.z;
      double  squareLength = (dx * dx + dy * dy + dz * dz);

      if (squareLength < minLength)
      {
        minLength = squareLength;
        nearest = it;
      }
    }
    auto  searchEnd = std::chrono::steady_clock::now();
    // pendingに登録されたチャンクのメッシュを再生成する
    ChunkCoord  coord = *nearest;
    dirtyChunks_.erase(nearest);
    auto  meshStart = std::chrono::steady_clock::now();
    buildMesh(coord);
    auto  meshEnd = std::chrono::steady_clock::now();
    ++count;

    searchMs += std::chrono::duration<double, std::milli>(
    searchEnd - searchStart).count();
    meshMs += std::chrono::duration<double, std::milli>(
    meshEnd - meshStart).count();
    auto  now = std::chrono::steady_clock::now();
    double  elapsedMs = std::chrono::duration<double, std::milli>(
      now - start).count();
    if (elapsedMs >= 5.0)
      break;
  }
  (void)searchMs;
  (void)meshMs;
}

// chunk
void  DrawWorld::addChunk(const ChunkCoord& coord, std::unique_ptr<ChunkData> chunk)
{
  if (chunks_.find(coord) != chunks_.end())
    return ;

  chunks_[coord] = std::move(chunk);
}

const ChunkData*  DrawWorld::getChunk(const ChunkCoord& coord) const
{
  auto it = chunks_.find(coord);

  if (it == chunks_.end())
    return nullptr;

  return it->second.get();
}

ChunkData*  DrawWorld::getMutableChunk(const ChunkCoord& coord)
{
  auto it = chunks_.find(coord);

  if (it == chunks_.end())
    return nullptr;

  return it->second.get();
}

// チャンク生成要求
void  DrawWorld::loadAround(const ChunkCoord& center)
{
  currentCenter_ = center;
  auto removeChunks = loader_.setCenter(center, renderRadius_);

  for (const ChunkCoord& coord: removeChunks)
    pendingChunks_.erase(coord);

  for (int cy = 0; cy < WORLD_CHUNK_HEIGHT; ++cy)
  {
    for (int cz = center.z - renderRadius_; cz <= center.z + renderRadius_; ++cz)
    {
      for (int cx = center.x - renderRadius_; cx <= center.x + renderRadius_; ++cx)
      {
        ChunkCoord  coord{cx, cy, cz};

        if (getChunk(coord) != nullptr)
        {
          continue;
        }

        if (pendingChunks_.find(coord) == pendingChunks_.end() &&
            chunks_.find(coord) == chunks_.end())
        {
          loader_.requestChunk(coord);
          pendingChunks_.insert(coord);
        }  
      }
    }
  }
}

// 非同期生成結果の回収
void  DrawWorld::collectLoadedChunks()
{
  // pollResult(result) で、キューからチャンクの所有権を受け取る
  // addChunk() で、chunks_ に所有権を移す
  // result.chunk は nullptr になる
  // 次の pollResult(result) で、新しいチャンクの所有権を受け取る
  // ChunkLoader::ChunkResult  result;
  auto  start = std::chrono::steady_clock::now();
  constexpr double  MAX_COLLECT_MS = 2.0;
  ChunkLoader::ChunkResult result;

  while (true)
  {
    auto  now = std::chrono::steady_clock::now();
    double  elapsedMs = std::chrono::duration<double, std::milli>(now - start).count();

    if (elapsedMs >= MAX_COLLECT_MS)
      break;
    
    if (!loader_.pollResult(result))
      break;

    if (isOutsideRadius(result.coord.x, result.coord.z, currentCenter_, renderRadius_))
    {
      result.chunk.reset();
      pendingChunks_.erase(result.coord);
      continue;
    }

    const bool  isEmpty = result.chunk->isEmpty();
    addChunk(result.coord, std::move(result.chunk));
    pendingChunks_.erase(result.coord);

    if (isEmpty)
      continue;
    
    // メッシュの新規生成・再構築が必要なチャンク
    markChunkDirty(result.coord);
    const ChunkCoord  neighbors[] = {
      {result.coord.x - 1, result.coord.y, result.coord.z},
      {result.coord.x + 1, result.coord.y, result.coord.z},
      {result.coord.x, result.coord.y - 1, result.coord.z},
      {result.coord.x, result.coord.y + 1, result.coord.z},
      {result.coord.x, result.coord.y, result.coord.z - 1},
      {result.coord.x, result.coord.y, result.coord.z + 1}
    };

    for (const ChunkCoord& neighbor : neighbors)
    {
      const ChunkData*  neighborChunk = getChunk(neighbor);
      if (neighborChunk != nullptr && !neighborChunk->isEmpty())
        markChunkDirty(neighbor);
    }
  }
}  

// 不要なチャンクの破棄
void  DrawWorld::unloadFarChunks(int centerCx, int centerCz)
{
  for (auto it = chunks_.begin(); it != chunks_.end();)
  {
    const ChunkCoord& coord = it->first;

    if (std::abs(centerCx - coord.x) > renderRadius_ + 1 ||
        std::abs(centerCz - coord.z) > renderRadius_ + 1)
    {
      const ChunkCoord neighbors[] = {
        {coord.x - 1, coord.y, coord.z},
        {coord.x + 1, coord.y, coord.z},
        {coord.x, coord.y - 1, coord.z},
        {coord.x, coord.y + 1, coord.z},
        {coord.x, coord.y, coord.z - 1},
        {coord.x, coord.y, coord.z + 1}
      };

      for (const ChunkCoord& neighbor : neighbors)
      {
        if (getChunk(neighbor) != nullptr)
          markChunkDirty(neighbor);
      }

      dirtyChunks_.erase(coord);
      meshes_.erase(coord);
      it = chunks_.erase(it);
    }
    else
      ++it;
  }
}

// mesh upload()はメインスレッドで呼び出す
void  DrawWorld::buildMesh(const ChunkCoord& coord)
{
  const ChunkData*  chunkData = getChunk(coord);   
  if (chunkData == nullptr)
    return;
  
  if (chunkData->isEmpty())
  {
    meshes_.erase(coord);
    return;
  }
    
  std::vector<Vertex> vertices;

  for (int face = 0; face < 6; ++face)
  {
  #ifdef DEBUG_NORMAL_MESH
    calcVertex(coord, vertices, face);
  #else
      if (face == 0 || face == 1)
        calcGreedyVertexUVx(coord, vertices, face);
      else if (face == 2 || face == 3)
        calcGreedyVertexUVy(coord, vertices, face);
      else
        calcGreedyVertexUVz(coord, vertices, face);
  #endif
  }

  ChunkMesh*  mesh = getMesh(coord);
  if (mesh != nullptr)
  {
    mesh->upload(vertices); // ->GPU
  }
  else
  {
    auto  newMesh = std::make_unique<ChunkMesh>();
  
    newMesh->upload(vertices);  // ->GPU
    addMesh(coord, std::move(newMesh));
  }
}

void  DrawWorld::buildAllMeshes()
{
  for (const auto& chunk : chunks_)
    buildMesh(chunk.first); // チャンク座標
}

// ChunkMeshはVAO,VBOなどのGPUリソースを所有しているのでコピーできない
void  DrawWorld::addMesh(const ChunkCoord& coord, std::unique_ptr<ChunkMesh> mesh)
{
  if (meshes_.find(coord) != meshes_.end())
    return ;

  meshes_[coord] = std::move(mesh); // ChunkMeshの所有権をworldに移す
}

ChunkMesh*  DrawWorld::getMesh(const ChunkCoord& coord)
{
  auto it = meshes_.find(coord);

  if (it == meshes_.end())
    return nullptr;

  return it->second.get();
}

const ChunkMesh*  DrawWorld::getMesh(const ChunkCoord& coord) const
{
  auto it = meshes_.find(coord);

  if (it == meshes_.end())
    return nullptr;

  return it->second.get();
}

BlockID DrawWorld::getBlock(int bx, int by, int bz) const
{
  ChunkCoord  coord = toChunkCoord(bx, by, bz);
  LocalCoord  local = toLocalCoord(bx, by, bz);

  const ChunkData*  chunk = getChunk(coord);
  if (chunk == nullptr)
    return (BLOCK_AIR);
  return (chunk->getBlockID(local.x, local.y, local.z));
}

float DrawWorld::getTextureLayer(BlockID id, int face) const
{
  switch (id)
  {
  case BLOCK_DIRT:
    if (face == 3)              return 3.0f;  // dirt_top.png
    return 0.0f;                              // dirt.png
  case BLOCK_STONE:             return 1.0f;  // stone.png
  case BLOCK_BEDROCK:           return 2.0f;  // bedrock.png
  case BLOCK_WOOD:
    if (face == 2 || face == 3) return 5.0f;  // BLOCK_WOOD_TOP
    return 4.0f;                              // wood.png
  case BLOCK_LEAVES:            return 6.0f;  // leaves.png
  case BLOCK_GRASS:
    if (face == 3)              return 8.0f;  // grass.png
    if (face == 2)              return 0.0f;  // dirt.png
    return 7.0f;                              // grass_side.png
  case BLOCK_SAND:              return 9.0f;  // sand.png
  case BLOCK_SNOW:
    if (face == 2 || face == 3) return 10.0f; // snow.png
    return 11.0f;                             // snow_side.png
  case BLOCK_SNOW_DIRT:
    if (face == 3)              return 10.0f; // snow.png
    if (face == 2)              return 0.0f;  // dirt.png
    return 12.0f;                             // snow_dirt.png
  case BLOCK_CACTUS:
    if (face == 2 || face == 3) return 13.0f; // cactus.png
    return 14.0f;                             // cactus_side.png
  case BLOCK_CONIFER_LOG:
    if (face == 2 || face == 3) return 5.0f;  // wood_top.png
    return 15.0f;                             // conifer_log.png
  case BLOCK_CONIFER_LEAVES:    return 16.0f; // conifer_leaves.png
  case BLOCK_CONIFER_LEAVES_SNOW: 
    if (face == 2)              return 16.0f; // conifer_leaves.png
    if (face == 3)              return 10.0;  // snow.png
    return 17.0f;                             // conifer_leaves_snow.png
  default:                      return 0.0f;
  }
}

size_t  DrawWorld::getRequestsCount() const
{
  return loader_.getRequestsCount();
}

size_t  DrawWorld::getResultsCount() const
{
  return loader_.getResultsCount();
}

size_t  DrawWorld::getLoaderChunkCount() const
{
  return  chunks_.size();
}


// 頂点データ作成
void  DrawWorld::calcGreedyVertexUVx(const ChunkCoord& coord,
                                  std::vector<Vertex>& vertices, int face) const
{
  const ChunkData*  chunk = getChunk(coord);
  if (chunk == nullptr)
    return;

  const int size = VOXEL_CHUNK_SIZE;

  for (int x = 0; x < size; ++x)
  {
    BlockID mask[VOXEL_CHUNK_SIZE][VOXEL_CHUNK_SIZE];

    // x面 見えているブロックを記録
    for (int y = 0; y < size; ++y)
    {
      for (int z = 0; z < size; ++z)
      {
        mask[y][z] = BLOCK_AIR;

        BlockID id = chunk->getBlockID(x, y, z);
        if (id == BLOCK_AIR)
          continue;

        BlockID neighbor;

        if (face == 0 && x > 0)
          neighbor = chunk->getBlockID(x - 1, y, z);
        else if (face == 1 && x < size - 1)
          neighbor = chunk->getBlockID(x + 1, y, z);
        else
        {
          int worldX = coord.x * size + x;
          int worldZ = coord.z * size + z;
          int worldY = coord.y * size + y;
          neighbor = getBlock(worldX + FACE_DX[face],
                       worldY + FACE_DY[face],
                       worldZ + FACE_DZ[face]);
        }
        if (neighbor == BLOCK_AIR)
          mask[y][z] = id;
      }
    }

    // 同じブロック面を統合
    for (int y = 0; y < size; ++y)
    {
      for (int z = 0; z < size; ++z)
      {
        BlockID id = mask[y][z];
        if (id == BLOCK_AIR)
          continue;

        // 横方向の幅を得る
        int width = 1;
        while (z + width < size && mask[y][z + width] == id)
          ++width;

        // 縦方向の長さを得る
        int height = 1;
        bool  canExpand = true;
        while (y + height < size && canExpand)
        {
          for (int dz = 0; dz < width; ++dz)
          {
            if (mask[y + height][z + dz] != id)
            {
              canExpand = false;  
              break;
            }
          }
          if (canExpand)
            ++height;
        }

        // 結合した面の頂点を生成
        float gx = static_cast<float>(x);
        float gy = static_cast<float>(y);
        float gz = static_cast<float>(z);
        float gw = static_cast<float>(width);
        float gh = static_cast<float>(height);

        if (face == 0)
          addGreedyFaceNegX(vertices, gx, gy, gz, gw, gh, getTextureLayer(id, face));
        else if (face == 1)
          addGreedyFacePosX(vertices, gx, gy, gz, gw, gh, getTextureLayer(id, face));

        // マスク消去
        for (int dy = 0; dy < height; ++dy)
        {
          for (int dz = 0; dz < width; ++dz)
            mask[y + dy][z + dz] = BLOCK_AIR;
        }
      }
    }
  }
}

void  DrawWorld::calcGreedyVertexUVy(const ChunkCoord& coord,
                                  std::vector<Vertex>& vertices, int face) const
{
  const ChunkData*  chunk = getChunk(coord);
  if (chunk == nullptr)
    return;

  const int size = VOXEL_CHUNK_SIZE;

  for (int y = 0; y < size; ++y)
  {
    BlockID mask[VOXEL_CHUNK_SIZE][VOXEL_CHUNK_SIZE];

    // 上面(y面)見えているブロックを記録
    for (int z = 0; z < size; ++z)
    {
      for (int x = 0; x < size; ++x)
      {
        mask[z][x] = BLOCK_AIR;

        BlockID id = chunk->getBlockID(x, y, z);
        if (id == BLOCK_AIR)
          continue;

        BlockID neighbor;

        if (face == 2 && y > 0)
          neighbor = chunk->getBlockID(x, y - 1, z);
        else if (face == 3 && y < size - 1)
          neighbor = chunk->getBlockID(x, y + 1, z);
        else
        {
          int worldX = coord.x * size + x;
          int worldY = coord.y * size + y;
          int worldZ = coord.z * size + z;
  
          neighbor = getBlock(worldX + FACE_DX[face],
                              worldY + FACE_DY[face],
                              worldZ + FACE_DZ[face]);
        }
        if (neighbor == BLOCK_AIR)
          mask[z][x] = id;
      }
    }

    // 同じブロック面を統合
    for (int z = 0; z < size; ++z)
    {
      for (int x = 0; x < size; ++x)
      {
        BlockID id = mask[z][x];
        if (id == BLOCK_AIR)
          continue;

        // 横方向の幅を得る
        int width = 1;
        while (x + width < size && mask[z][x + width] == id)
          ++width;

        // 縦方向の長さを得る
        int height = 1;
        bool  canExpand = true;
        while (z + height < size && canExpand)
        {
          for (int dx = 0; dx < width; ++dx)
          {
            if (mask[z + height][x + dx] != id)
            {
              canExpand = false;  
              break;
            }
          }
          if (canExpand)
            ++height;
        }

        // 結合した面の頂点を生成
        float gx = static_cast<float>(x);
        float gy = static_cast<float>(y);
        float gz = static_cast<float>(z);
        float gw = static_cast<float>(width);
        float gh = static_cast<float>(height);

        if (face == 2)
          addGreedyFaceNegY(vertices, gx, gy, gz, gw, gh, getTextureLayer(id, face));
        else if (face == 3)
          addGreedyFacePosY(vertices, gx, gy, gz, gw, gh, getTextureLayer(id, face));

        // マスク消去
        for (int dz = 0; dz < height; ++dz)
        {
          for (int dx = 0; dx < width; ++dx)
            mask[z + dz][x + dx] = BLOCK_AIR;
        }
      }
    }
  }
}

void  DrawWorld::calcGreedyVertexUVz(const ChunkCoord& coord,
                                  std::vector<Vertex>& vertices, int face) const
{
  const ChunkData*  chunk = getChunk(coord);
  if (chunk == nullptr)
    return;

  const int size = VOXEL_CHUNK_SIZE;

  for (int z = 0; z < size; ++z)
  {
    BlockID mask[VOXEL_CHUNK_SIZE][VOXEL_CHUNK_SIZE];

    // z面 見えているブロックを記録
    for (int y = 0; y < size; ++y)
    {
      for (int x = 0; x < size; ++x)
      {
        mask[y][x] = BLOCK_AIR;

        BlockID id = chunk->getBlockID(x, y, z);
        if (id == BLOCK_AIR)
          continue;

        BlockID neighbor;

        if (face == 4 && z > 0)
          neighbor = chunk->getBlockID(x, y, z - 1);
        else if (face == 5 && z < size - 1)
          neighbor = chunk->getBlockID(x, y, z + 1);
        else
        {
          int worldX = coord.x * size + x;
          int worldY = coord.y * size + y;
          int worldZ = coord.z * size + z;
  
          neighbor = getBlock(worldX + FACE_DX[face],
                              worldY + FACE_DY[face],
                              worldZ + FACE_DZ[face]);
        }
        if (neighbor == BLOCK_AIR)
          mask[y][x] = id;
      }
    }

    // 同じブロック面を統合
    for (int y = 0; y < size; ++y)
    {
      for (int x = 0; x < size; ++x)
      {
        BlockID id = mask[y][x];
        if (id == BLOCK_AIR)
          continue;

        // 横方向の幅を得る
        int width = 1;
        while (x + width < size && mask[y][x + width] == id)
          ++width;

        // 縦方向の長さを得る
        int height = 1;
        bool  canExpand = true;
        while (y + height < size && canExpand)
        {
          for (int dx = 0; dx < width; ++dx)
          {
            if (mask[y + height][x + dx] != id)
            {
              canExpand = false;  
              break;
            }
          }
          if (canExpand)
            ++height;
        }

        // 結合した面の頂点を生成
        float gx = static_cast<float>(x);
        float gy = static_cast<float>(y);
        float gz = static_cast<float>(z);
        float gw = static_cast<float>(width);
        float gh = static_cast<float>(height);

        if (face == 4)
          addGreedyFaceNegZ(vertices, gx, gy, gz, gw, gh, getTextureLayer(id, face));
        else if (face == 5)
          addGreedyFacePosZ(vertices, gx, gy, gz, gw, gh, getTextureLayer(id, face));

        // マスク消去
        for (int dy = 0; dy < height; ++dy)
        {
          for (int dx = 0; dx < width; ++dx)
            mask[y + dy][x + dx] = BLOCK_AIR;
        }
      }
    }
  }
}

void  DrawWorld::addGreedyFaceNegX(std::vector<Vertex>& vertices,
                                   float x, float y, float z,
                                   float w, float h, float layer) const
{
  vertices.push_back({x,     y,     z,     0, 0, layer, 0});  // A
  vertices.push_back({x,     y,     z + w, w, 0, layer, 0});  // B
  vertices.push_back({x,     y + h, z + w, w, h, layer, 0});  // C

  vertices.push_back({x,     y + h, z + w, w, h, layer, 0});  // C
  vertices.push_back({x,     y + h, z,     0, h, layer, 0});  // D
  vertices.push_back({x,     y,     z,     0, 0, layer, 0});  // A
}

void  DrawWorld::addGreedyFacePosX(std::vector<Vertex>& vertices,
                                   float x, float y, float z,
                                   float w, float h, float layer) const
{
  vertices.push_back({x + 1, y,     z + w, 0, 0, layer, 1});
  vertices.push_back({x + 1, y,     z,     w, 0, layer, 1});
  vertices.push_back({x + 1, y + h, z,     w, h, layer, 1});

  vertices.push_back({x + 1, y + h, z,     w, h, layer, 1});
  vertices.push_back({x + 1, y + h, z + w, 0, h, layer, 1});
  vertices.push_back({x + 1, y,     z + w, 0, 0, layer, 1});
}

void  DrawWorld::addGreedyFaceNegY(std::vector<Vertex>& vertices,
                                   float x, float y, float z,
                                   float w, float h, float layer) const
{
  vertices.push_back({x,     y,     z,     0, 0, layer, 2});
  vertices.push_back({x + w, y,     z,     w, 0, layer, 2});
  vertices.push_back({x + w, y,     z + h, w, h, layer, 2});

  vertices.push_back({x + w, y,     z + h, w, h, layer, 2});
  vertices.push_back({x,     y,     z + h, 0, h, layer, 2});
  vertices.push_back({x,     y,     z,     0, 0, layer, 2});
}

void  DrawWorld::addGreedyFacePosY(std::vector<Vertex>& vertices,
                                   float x, float y, float z,
                                   float w, float h, float layer) const
{
  vertices.push_back({x,     y + 1, z + h, 0, 0, layer, 3});
  vertices.push_back({x + w, y + 1, z + h, w, 0, layer, 3});
  vertices.push_back({x + w, y + 1, z,     w, h, layer, 3});

  vertices.push_back({x + w, y + 1, z,     w, h, layer, 3});
  vertices.push_back({x,     y + 1, z,     0, h, layer, 3});
  vertices.push_back({x,     y + 1, z + h, 0, 0, layer, 3});
}

void  DrawWorld::addGreedyFaceNegZ(std::vector<Vertex>& vertices,
                                   float x, float y, float z,
                                   float w, float h, float layer) const
{
  vertices.push_back({x + w, y,     z,     0, 0, layer, 4});
  vertices.push_back({x,     y,     z,     w, 0, layer, 4});
  vertices.push_back({x,     y + h, z,     w, h, layer, 4});

  vertices.push_back({x,     y + h, z,     w, h, layer, 4});
  vertices.push_back({x + w, y + h, z,     0, h, layer, 4});
  vertices.push_back({x + w, y,     z,     0, 0, layer, 4});
}

void  DrawWorld::addGreedyFacePosZ(std::vector<Vertex>& vertices,
                                   float x, float y, float z,
                                   float w, float h, float layer) const
{
  vertices.push_back({x,     y,     z + 1, 0, 0, layer, 5});
  vertices.push_back({x + w, y,     z + 1, w, 0, layer, 5});
  vertices.push_back({x + w, y + h, z + 1, w, h, layer, 5});

  vertices.push_back({x + w, y + h, z + 1, w, h, layer, 5});
  vertices.push_back({x,     y + h, z + 1, 0, h, layer, 5});
  vertices.push_back({x,     y,     z + 1, 0, 0, layer, 5});
}


// 描画
RenderStats DrawWorld::draw(Shader& shader, const Mat4& baseModel,
                      const Mat4& view, const Mat4& projection,
                      int centerCx, int centerCz) const
{
  RenderStats   stats;
  const Frustum frustum(view, projection);

  for (const auto& entry : meshes_)
  {
    const ChunkCoord&  coord = entry.first;
  
    // カメラから離れたチャンクは描画しない
    if (std::abs(centerCx - coord.x) > renderRadius_ ||
        std::abs(centerCz - coord.z) > renderRadius_)
      continue;

    const ChunkMesh*   mesh = entry.second.get();
    if (mesh == nullptr || mesh->getVertexCount() == 0)
      continue;

    const Vec3  min(coord.x * VOXEL_CHUNK_SIZE,
                    coord.y * VOXEL_CHUNK_SIZE,
                    coord.z * VOXEL_CHUNK_SIZE);
    const Vec3  max(min.x + VOXEL_CHUNK_SIZE,
                    min.y + VOXEL_CHUNK_SIZE,
                    min.z + VOXEL_CHUNK_SIZE);

    if (!frustum.intersectsAABB(min, max))
      continue;

    Mat4  model = baseModel * Mat4::translate(
      coord.x * VOXEL_CHUNK_SIZE,
      coord.y * VOXEL_CHUNK_SIZE,
      coord.z * VOXEL_CHUNK_SIZE);

    shader.setMatrices(model, view, projection);
    mesh->draw();

    // 描画したチャンクと頂点数をし集計
    ++stats.chunks;
    stats.vertices += mesh->getVertexCount();
  }
  return (stats);
}

void  DrawWorld::testChunkBoundary(TerrainGenerator& generator)
{
  ChunkCoord  coordA{0, 0, 0};
  ChunkCoord  coordB{-1, 0, 0};
  // ChunkCoord  coordC{0, -1, 0};
  // ChunkCoord  coordD{0, 0, -1};

  std::unique_ptr<ChunkData> chunkA;
  std::unique_ptr<ChunkData> chunkB;
  // std::unique_ptr<ChunkData> chunkC;
  // std::unique_ptr<ChunkData> chunkD;

  generator.generateChunk(0, 0, 0, *chunkA);
  generator.generateChunk(-1, 0, 0, *chunkB);
  // generator.generateChunk(0, -1, 0, *chunkC);
  // generator.generateChunk(0, 0, -1, *chunkD);

  addChunk(coordA, std::move(chunkA));
  addChunk(coordB, std::move(chunkB));
  // addChunk(coordC, chunkC);
  // addChunk(coordD, chunkD);

  buildMesh(coordA);
  buildMesh(coordB);
  // buildMesh(coordC);
  // buildMesh(coordD);

  // std::cout << "--- Remove boundary block ---" << std::endl;
  // setBlock(0, 0, 0, BLOCK_AIR);

  // std::cout << "--- Restore boudary block ---" << std::endl;
  // setBlock(0, 0, 0, BLOCK_STONE);

  std::cout << "--- Change multiple blocks ---" << std::endl;

  setBlock(0, 8, 8, BLOCK_AIR);


  std::cout << "Dirty chunks: " << dirtyChunks_.size() << std::endl;
}


// 古いコード
void  DrawWorld::calcVertex(const ChunkCoord& coord,
                            std::vector<Vertex>& vertices, int face) const
{
  vertices.clear();

  const ChunkData*  chunk = getChunk(coord);
  if (chunk == nullptr)
    return;

  for (int y = 0; y < VOXEL_CHUNK_SIZE; ++y)
  {
    for (int z = 0; z < VOXEL_CHUNK_SIZE; ++z)
    {
      for (int x = 0; x < VOXEL_CHUNK_SIZE;  ++x)
      {
        BlockID id = chunk->getBlockID(x, y, z);
        if (id == BLOCK_AIR)
          continue;

        float layer = getTextureLayer(id, face);

        for (int face = 0; face < 6; ++face)
        {
          // 隣接するチャンクの存在を確認する
          int bx = coord.x * VOXEL_CHUNK_SIZE + x;
          int by = coord.y * VOXEL_CHUNK_SIZE + y;
          int bz = coord.z * VOXEL_CHUNK_SIZE + z;
          BlockID neighbor = getBlock(bx + FACE_DX[face],
                                      by + FACE_DY[face],
                                      bz + FACE_DZ[face]);

          if (neighbor == BLOCK_AIR)
            addFace(vertices, x, y, z, face, layer);
        }
      }
    }
  }
}

void  DrawWorld::addFace(std::vector<Vertex>& vertices,
                         float x, float y, float z, int face, float layer) const
{
  switch(face)
  {
    case 0: addFaceNegX(vertices, x, y, z, layer); break;
    case 1: addFacePosX(vertices, x, y, z, layer); break;
    case 2: addFaceNegY(vertices, x, y, z, layer); break;
    case 3: addFacePosY(vertices, x, y, z, layer); break;
    case 4: addFaceNegZ(vertices, x, y, z, layer); break;
    case 5: addFacePosZ(vertices, x, y, z, layer); break;
  }
}

void  DrawWorld::addFaceNegX(std::vector<Vertex>& vertices,
                             float x, float y, float z, float layer) const
{
  vertices.push_back({x,     y,     z,     0, 0, layer, 0});  // A
  vertices.push_back({x,     y,     z + 1, 1, 0, layer, 0});  // B
  vertices.push_back({x,     y + 1, z + 1, 1, 1, layer, 0});  // C

  vertices.push_back({x,     y + 1, z + 1, 1, 1, layer, 0});  // C
  vertices.push_back({x,     y + 1, z,     0, 1, layer, 0});  // D
  vertices.push_back({x,     y,     z,     0, 0, layer, 0});  // A
}

void  DrawWorld::addFacePosX(std::vector<Vertex>& vertices,
                             float x, float y, float z, float layer) const
{
  vertices.push_back({x + 1, y,     z + 1, 0, 0, layer, 1});
  vertices.push_back({x + 1, y,     z,     1, 0, layer, 1});
  vertices.push_back({x + 1, y + 1, z,     1, 1, layer, 1});

  vertices.push_back({x + 1, y + 1, z,     1, 1, layer, 1});
  vertices.push_back({x + 1, y + 1, z + 1, 0, 1, layer, 1});
  vertices.push_back({x + 1, y,     z + 1, 0, 0, layer, 1});
}

void  DrawWorld::addFaceNegY(std::vector<Vertex>& vertices,
                             float x, float y, float z, float layer) const
{
  vertices.push_back({x,     y,     z,     0, 0, layer, 2});
  vertices.push_back({x + 1, y,     z,     1, 0, layer, 2});
  vertices.push_back({x + 1, y,     z + 1, 1, 1, layer, 2});

  vertices.push_back({x + 1, y,     z + 1, 1, 1, layer, 2});
  vertices.push_back({x,     y,     z + 1, 0, 1, layer, 2});
  vertices.push_back({x,     y,     z,     0, 0, layer, 2});
}

void  DrawWorld::addFacePosY(std::vector<Vertex>& vertices,
                             float x, float y, float z, float layer) const
{
  vertices.push_back({x,     y + 1, z + 1, 0, 0, layer, 3});
  vertices.push_back({x + 1, y + 1, z + 1, 1, 0, layer, 3});
  vertices.push_back({x + 1, y + 1, z,     1, 1, layer, 3});

  vertices.push_back({x + 1, y + 1, z,     1, 1, layer, 3});
  vertices.push_back({x,     y + 1, z,     0, 1, layer, 3});
  vertices.push_back({x,     y + 1, z + 1, 0, 0, layer, 3});
}

void  DrawWorld::addFaceNegZ(std::vector<Vertex>& vertices,
                             float x, float y, float z, float layer) const
{
  vertices.push_back({x + 1, y,     z,     0, 0, layer, 4});
  vertices.push_back({x,     y,     z,     1, 0, layer, 4});
  vertices.push_back({x,     y + 1, z,     1, 1, layer, 4});

  vertices.push_back({x,     y + 1, z,     1, 1, layer, 4});
  vertices.push_back({x + 1, y + 1, z,     0, 1, layer, 4});
  vertices.push_back({x + 1, y,     z,     0, 0, layer, 4});
}

void  DrawWorld::addFacePosZ(std::vector<Vertex>& vertices,
                             float x, float y, float z, float layer) const
{
  vertices.push_back({x,     y,     z + 1, 0, 0, layer, 5});
  vertices.push_back({x + 1, y,     z + 1, 1, 0, layer, 5});
  vertices.push_back({x + 1, y + 1, z + 1, 1, 1, layer, 5});

  vertices.push_back({x + 1, y + 1, z + 1, 1, 1, layer, 5});
  vertices.push_back({x,     y + 1, z + 1, 0, 1, layer, 5});
  vertices.push_back({x,     y,     z + 1, 0, 0, layer, 5});
}
