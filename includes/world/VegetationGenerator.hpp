#pragma once

#include "voxel/VoxCommon.hpp"
#include <array>
#include <functional>

class ChunkData;

class VegetationGenerator {
private:
  Seed  seed_;

  int             getTreeOffsetX(int treeX, int treeZ) const;
  int             getTreeOffsetZ(int treeX, int treeZ) const;
  VegetationType  getVegetationType(int posX, int posZ, BiomeType biome) const;
  int             getVegetationHeight(int posX, int posZ, VegetationType type) const;
  int             getVegetationRadius(int posX, int posZ, 
                                      VegetationType type, int vegetationHeight) const;

public:
  // 植物の情報
  struct VegetationInfo {
    int             actualX;
    int             actualZ;
    int             groundHeight;
    int             vegetationHeight;
    int             radius;
    VegetationType  type;
  };

  // 現在の座標に影響する植生
  struct VegetationCandidate {
    const VegetationInfo* vegetationPtr;
    int                   dx;
    int                   dz;
  };

  // あるXZ座標の垂直方向の列に影響する植生候補を管理する
  struct VegetationColumn {
    // 現在のXZ座標に影響する植生候補（最大9個）
    std::array<VegetationCandidate, 9>  candidates{};
    // 配列内の有効な植生候補数
    int candidateCount = 0;
    // 植生が到達する最高Y座標（海抜ではなくワールド座標）
    // AIR最適化に使用する。植生候補がない場合は0 
    int maxVegetationY = 0;
  };

  VegetationGenerator() = delete;
  explicit VegetationGenerator(Seed seed);
  ~VegetationGenerator() = default;
  VegetationGenerator(const VegetationGenerator& other) = delete;
  VegetationGenerator& operator=(const VegetationGenerator& other) = delete;

  // 9本の候補情報を得る
  std::array<VegetationInfo, 9>  generateVegetationInfos(
      int cx, int cz, 
      const std::function<int(int, int)>& getGroundHeight,
      const std::function<BiomeType(int, int)>& getBiome) const;
  
  // 候補をしぼる
  VegetationColumn  collectVegetationCandidates(
      const std::array<VegetationInfo, 9>& vegetations,
      int worldX, int worldZ) const;
  
  // 地形のBlockIDに植生を反映する
  BlockID applyVegetation(
      BlockID id, int worldY, const VegetationColumn& column) const;
  // 広葉樹生成
  BlockID getDeciduousBlock(BlockID id, int worldY, int heightCenter,
                            int dx, int dz, int maxRadius, bool isTrunk) const;
  // サボテン生成
  BlockID getCactusBlock(BlockID id, bool isTrunk) const;
  // 針葉樹生成
  BlockID getConiferBlock(BlockID id, int worldY, bool isTrunk,
                          const VegetationCandidate& candidate) const;

};
