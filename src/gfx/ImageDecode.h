#pragma once

// Shared image decode for the editor, the game and model importers.
// stb_image covers PNG / JPEG / TGA / BMP / GIF / PSD / HDR / PNM.
// Extra readers: Source VTF (registered), DDS (DXT1/3/5 and uncompressed),
// KTX / KTX2 (uncompressed RGBA), OpenEXR (tinyexr). Pixels come back as
// tightly packed RGBA8, top row first. HDR and EXR are tone-mapped.

#include <cstddef>
#include <string>
#include <vector>

namespace ts {
namespace tombstone {
namespace gfx {

bool decode_image_memory(const unsigned char* data, std::size_t size, std::vector<unsigned char>* rgba,
                         int* width, int* height, std::string* error);

}  // namespace gfx
}  // namespace tombstone
}  // namespace ts
