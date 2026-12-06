#pragma once

#include <string>
#include <vector>

namespace TexturePaths
{
  const std::vector<std::string> terrain = {
    "textures/dirt.png",              // 0
    "textures/stone.png",             // 1
    "textures/bedrock.png",           // 2
    "textures/dirt_top.png",          // 3
    "textures/wood.png",              // 4
    "textures/wood_top.png",          // 5
    "textures/leaves.png",            // 6
    "textures/grass_side.png",        // 7
    "textures/grass.png",             // 8
    "textures/sand.png",              // 9
    "textures/snow.png",              // 10
    "textures/snow_side.png",         // 11
    "textures/snow_dirt.png",         // 12
    "textures/cactus.png",            // 13
    "textures/cactus_side.png",       // 14
    "textures/conifer_log.png",       // 15
    "textures/conifer_leaves.png",    // 16
    "textures/conifer_leaves_snow.png"// 17
  };

  const std::vector<std::string> skybox = {
    "textures/clouds1_east.bmp",
    "textures/clouds1_west.bmp",
    "textures/clouds1_up.bmp",
    "textures/clouds1_down.bmp",
    "textures/clouds1_north.bmp",
    "textures/clouds1_south.bmp"   
  };

  const std::string fontset =
    "textures/fontset.png";
}
