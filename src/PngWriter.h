#pragma once
#include <string>
#include <vector>
#include <cstdint>

// Minimal dependency-free PNG writer (8-bit RGB/RGBA, zlib "stored" blocks).
// Used only by the built-in screenshot mode so the project needs no image
// libraries and no external image assets.
bool writePNG(const std::string& path, int width, int height, int channels,
              const unsigned char* pixelsBottomUp);

std::vector<unsigned char> encodePNG(int width, int height, int channels,
                                     const unsigned char* pixelsBottomUp);
