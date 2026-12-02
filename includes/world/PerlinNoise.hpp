#pragma once

#include "voxel/VoxCommon.hpp"

class PerlinNoise {
private:
  Seed  seed_;

  // 再現可能なランダム値を作る
  double  gradientDot(int ix, int iz, double dx, double dy) const;
  // 混ぜる割合を滑らかにする
  static double fade(double t);
  // 2つの値を混ぜる
  static double lerp(double a, double b, double t);

public:
  PerlinNoise(Seed seed);
  ~PerlinNoise();
  PerlinNoise(const PerlinNoise& other) = delete;
  PerlinNoise& operator=(const PerlinNoise& other) = delete;

  double  noise(double x, double z) const;
};
