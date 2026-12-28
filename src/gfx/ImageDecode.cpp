#include "gfx/ImageDecode.h"

#include "render3d/ImportLimits.h"

#include <stb_image.h>

#include <cmath>
#include <cstdint>
#include <cstring>

#if defined(TS_HAS_TINYEXR)
#include <tinyexr.h>
#endif

namespace ts {
namespace tombstone {
namespace gfx {

namespace {

constexpr int kMaxEdge = render3d::kHardMaxTextureEdge;

bool fail(std::string* error, const std::string& why) {
  if (error) *error = why;
  return false;
}

std::uint32_t u32le(const unsigned char* p) {
  return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8) | (std::uint32_t(p[2]) << 16) | (std::uint32_t(p[3]) << 24);
}
std::uint32_t u32be(const unsigned char* p) {
  return (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) | (std::uint32_t(p[2]) << 8) | p[3];
}
std::uint64_t u64le(const unsigned char* p) {
  return std::uint64_t(u32le(p)) | (std::uint64_t(u32le(p + 4)) << 32);
}

unsigned char clamp8(float v) {
  if (v <= 0.f) return 0;
  if (v >= 1.f) return 255;
  return static_cast<unsigned char>(v * 255.f + 0.5f);
}

void tonemap_rgba(const float* src, int w, int h, std::vector<unsigned char>* rgba) {
  rgba->resize(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4u);
  for (int i = 0; i < w * h; ++i) {
    const float r = src[i * 4 + 0], g = src[i * 4 + 1], b = src[i * 4 + 2], a = src[i * 4 + 3];
    // Reinhard, then a cheap gamma so a .hdr plate is visible as a sprite.
    const float lr = r / (1.f + r), lg = g / (1.f + g), lb = b / (1.f + b);
    (*rgba)[static_cast<std::size_t>(i) * 4u + 0] = clamp8(std::pow(lr, 1.f / 2.2f));
    (*rgba)[static_cast<std::size_t>(i) * 4u + 1] = clamp8(std::pow(lg, 1.f / 2.2f));
    (*rgba)[static_cast<std::size_t>(i) * 4u + 2] = clamp8(std::pow(lb, 1.f / 2.2f));
    (*rgba)[static_cast<std::size_t>(i) * 4u + 3] = clamp8(a);
  }
}

bool size_ok(int w, int h, std::string* error) {
  if (w <= 0 || h <= 0) return fail(error, "image decode failed: bad dimensions");
  if (w > kMaxEdge || h > kMaxEdge) {
    return fail(error, "image is " + std::to_string(w) + "x" + std::to_string(h) + ", over the " +
                           std::to_string(kMaxEdge) + " limit");
  }
  return true;
}

void rgb565(std::uint16_t c, unsigned char* rgb) {
  rgb[0] = static_cast<unsigned char>(((c >> 11) & 31) * 255 / 31);
  rgb[1] = static_cast<unsigned char>(((c >> 5) & 63) * 255 / 63);
  rgb[2] = static_cast<unsigned char>((c & 31) * 255 / 31);
}

void decode_dxt_colors(const unsigned char* block, unsigned char* out, bool dxt1) {
  const std::uint16_t c0 = static_cast<std::uint16_t>(block[0] | (block[1] << 8));
  const std::uint16_t c1 = static_cast<std::uint16_t>(block[2] | (block[3] << 8));
  unsigned char rgb[4][3];
  rgb565(c0, rgb[0]);
  rgb565(c1, rgb[1]);
  if (c0 > c1 || !dxt1) {
    for (int i = 0; i < 3; ++i) {
      rgb[2][i] = static_cast<unsigned char>((2 * rgb[0][i] + rgb[1][i]) / 3);
      rgb[3][i] = static_cast<unsigned char>((rgb[0][i] + 2 * rgb[1][i]) / 3);
    }
  } else {
    for (int i = 0; i < 3; ++i) rgb[2][i] = static_cast<unsigned char>((rgb[0][i] + rgb[1][i]) / 2);
    rgb[3][0] = rgb[3][1] = rgb[3][2] = 0;
  }
  std::uint32_t bits = u32le(block + 4);
  for (int i = 0; i < 16; ++i) {
    const int idx = static_cast<int>(bits & 3u);
    bits >>= 2;
    out[i * 4 + 0] = rgb[idx][0];
    out[i * 4 + 1] = rgb[idx][1];
    out[i * 4 + 2] = rgb[idx][2];
    out[i * 4 + 3] = (dxt1 && c0 <= c1 && idx == 3) ? 0 : 255;
  }
}

void decode_dxt5_alpha(const unsigned char* block, unsigned char* out) {
  const int a0 = block[0], a1 = block[1];
  int a[8] = {a0, a1};
  if (a0 > a1) {
    for (int i = 1; i <= 6; ++i) a[i + 1] = ((7 - i) * a0 + i * a1) / 7;
  } else {
    for (int i = 1; i <= 4; ++i) a[i + 1] = ((5 - i) * a0 + i * a1) / 5;
    a[6] = 0;
    a[7] = 255;
  }
  std::uint64_t bits = 0;
  for (int i = 0; i < 6; ++i) bits |= std::uint64_t(block[2 + i]) << (8 * i);
  for (int i = 0; i < 16; ++i) {
    out[i * 4 + 3] = static_cast<unsigned char>(a[bits & 7u]);
    bits >>= 3;
  }
}

bool decode_dxt(const unsigned char* data, std::size_t size, int w, int h, int kind, std::vector<unsigned char>* rgba,
                std::string* error) {
  const int bw = (w + 3) / 4, bh = (h + 3) / 4;
  const int block = kind == 1 ? 8 : 16;
  const std::size_t need = static_cast<std::size_t>(bw) * static_cast<std::size_t>(bh) * static_cast<std::size_t>(block);
  if (size < need) return fail(error, "DDS DXT data is truncated");
  rgba->assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4u, 0);
  unsigned char tile[16 * 4];
  for (int by = 0; by < bh; ++by) {
    for (int bx = 0; bx < bw; ++bx) {
      const unsigned char* b = data + (static_cast<std::size_t>(by) * bw + bx) * block;
      if (kind == 1) {
        decode_dxt_colors(b, tile, true);
      } else if (kind == 3) {
        decode_dxt_colors(b + 8, tile, false);
        for (int i = 0; i < 16; ++i) {
          const int nibble = (b[i / 2] >> ((i & 1) * 4)) & 0xF;
          tile[i * 4 + 3] = static_cast<unsigned char>(nibble * 17);
        }
      } else {
        decode_dxt_colors(b + 8, tile, false);
        decode_dxt5_alpha(b, tile);
      }
      for (int y = 0; y < 4; ++y) {
        const int py = by * 4 + y;
        if (py >= h) break;
        for (int x = 0; x < 4; ++x) {
          const int px = bx * 4 + x;
          if (px >= w) break;
          std::memcpy(rgba->data() + (static_cast<std::size_t>(py) * w + px) * 4u, tile + (y * 4 + x) * 4, 4);
        }
      }
    }
  }
  return true;
}

int mask_shift(std::uint32_t mask) {
  if (!mask) return 0;
  int s = 0;
  while ((mask & 1u) == 0) {
    mask >>= 1;
    ++s;
  }
  return s;
}
int mask_bits(std::uint32_t mask) {
  int n = 0;
  while (mask) {
    n += mask & 1u;
    mask >>= 1;
  }
  return n;
}
unsigned char expand_bits(std::uint32_t v, int bits) {
  if (bits <= 0) return 255;
  if (bits >= 8) return static_cast<unsigned char>(v >> (bits - 8));
  return static_cast<unsigned char>((v * 255) / ((1u << bits) - 1u));
}

bool decode_dds(const unsigned char* data, std::size_t size, std::vector<unsigned char>* rgba, int* width, int* height,
                std::string* error) {
  if (size < 128 || std::memcmp(data, "DDS ", 4) != 0) return false;
  if (u32le(data + 4) != 124) return fail(error, "DDS header is not 124 bytes");
  const int h = static_cast<int>(u32le(data + 12));
  const int w = static_cast<int>(u32le(data + 16));
  if (!size_ok(w, h, error)) return false;
  const unsigned char* pf = data + 76;
  const std::uint32_t pf_flags = u32le(pf + 4);
  const std::uint32_t fourcc = u32le(pf + 8);
  const std::uint32_t bits = u32le(pf + 12);
  const std::uint32_t rmask = u32le(pf + 16), gmask = u32le(pf + 20), bmask = u32le(pf + 24), amask = u32le(pf + 28);
  const unsigned char* pix = data + 128;
  std::size_t pix_n = size - 128;
  int dxt = 0;
  if (pf_flags & 0x4) {  // FOURCC
    if (fourcc == 0x31545844) dxt = 1;       // DXT1
    else if (fourcc == 0x33545844) dxt = 3;  // DXT3
    else if (fourcc == 0x35545844) dxt = 5;  // DXT5
    else if (fourcc == 0x30315844) {         // DX10
      if (size < 148) return fail(error, "DDS DX10 header is truncated");
      const std::uint32_t dxgi = u32le(data + 128);
      pix = data + 148;
      pix_n = size - 148;
      if (dxgi == 71 || dxgi == 72) dxt = 1;
      else if (dxgi == 74 || dxgi == 75) dxt = 3;
      else if (dxgi == 77 || dxgi == 78) dxt = 5;
      else if (dxgi == 28 || dxgi == 29 || dxgi == 87 || dxgi == 91) {
        // uncompressed RGBA / BGRA handled below with synthetic masks
      } else {
        return fail(error, "DDS DXGI format " + std::to_string(dxgi) + " is not supported");
      }
      if (dxgi == 28 || dxgi == 29) {
        const std::size_t need = static_cast<std::size_t>(w) * h * 4u;
        if (pix_n < need) return fail(error, "DDS pixels are truncated");
        rgba->assign(pix, pix + need);
        if (width) *width = w;
        if (height) *height = h;
        return true;
      }
      if (dxgi == 87 || dxgi == 91) {
        const std::size_t need = static_cast<std::size_t>(w) * h * 4u;
        if (pix_n < need) return fail(error, "DDS pixels are truncated");
        rgba->resize(need);
        for (std::size_t i = 0; i < need; i += 4) {
          (*rgba)[i + 0] = pix[i + 2];
          (*rgba)[i + 1] = pix[i + 1];
          (*rgba)[i + 2] = pix[i + 0];
          (*rgba)[i + 3] = pix[i + 3];
        }
        if (width) *width = w;
        if (height) *height = h;
        return true;
      }
    } else {
      return fail(error, "DDS FourCC is not DXT1/3/5 or DX10");
    }
  }
  if (dxt) {
    if (!decode_dxt(pix, pix_n, w, h, dxt, rgba, error)) return false;
    if (width) *width = w;
    if (height) *height = h;
    return true;
  }
  if (bits != 32 && bits != 24) return fail(error, "DDS uncompressed layout is not 24- or 32-bit");
  const int bpp = static_cast<int>(bits / 8);
  const std::size_t need = static_cast<std::size_t>(w) * h * bpp;
  if (pix_n < need) return fail(error, "DDS pixels are truncated");
  rgba->resize(static_cast<std::size_t>(w) * h * 4u);
  const int rs = mask_shift(rmask), gs = mask_shift(gmask), bs = mask_shift(bmask), as = mask_shift(amask);
  const int rb = mask_bits(rmask), gb = mask_bits(gmask), bb = mask_bits(bmask), ab = mask_bits(amask);
  for (int i = 0; i < w * h; ++i) {
    std::uint32_t v = 0;
    for (int b = 0; b < bpp; ++b) v |= std::uint32_t(pix[i * bpp + b]) << (8 * b);
    (*rgba)[static_cast<std::size_t>(i) * 4u + 0] = expand_bits((v & rmask) >> rs, rb);
    (*rgba)[static_cast<std::size_t>(i) * 4u + 1] = expand_bits((v & gmask) >> gs, gb);
    (*rgba)[static_cast<std::size_t>(i) * 4u + 2] = expand_bits((v & bmask) >> bs, bb);
    (*rgba)[static_cast<std::size_t>(i) * 4u + 3] = amask ? expand_bits((v & amask) >> as, ab) : 255;
  }
  if (width) *width = w;
  if (height) *height = h;
  return true;
}

bool copy_rgba_rows(const unsigned char* src, std::size_t src_n, int w, int h, bool bgra, std::vector<unsigned char>* rgba,
                    std::string* error) {
  const std::size_t need = static_cast<std::size_t>(w) * h * 4u;
  if (src_n < need) return fail(error, "KTX pixels are truncated");
  rgba->resize(need);
  if (!bgra) {
    std::memcpy(rgba->data(), src, need);
    return true;
  }
  for (std::size_t i = 0; i < need; i += 4) {
    (*rgba)[i + 0] = src[i + 2];
    (*rgba)[i + 1] = src[i + 1];
    (*rgba)[i + 2] = src[i + 0];
    (*rgba)[i + 3] = src[i + 3];
  }
  return true;
}

bool decode_ktx(const unsigned char* data, std::size_t size, std::vector<unsigned char>* rgba, int* width, int* height,
                std::string* error) {
  static const unsigned char ktx1[12] = {0xAB, 'K', 'T', 'X', ' ', '1', '1', 0xBB, '\r', '\n', 0x1A, '\n'};
  static const unsigned char ktx2[12] = {0xAB, 'K', 'T', 'X', ' ', '2', '0', 0xBB, '\r', '\n', 0x1A, '\n'};
  if (size >= 12 && std::memcmp(data, ktx1, 12) == 0) {
    if (size < 64) return fail(error, "KTX header is truncated");
    const bool swap = u32le(data + 12) == 0x01020304u;
    auto rd = [&](int off) { return swap ? u32be(data + off) : u32le(data + off); };
    const std::uint32_t glType = rd(16), glFormat = rd(24);
    const int w = static_cast<int>(rd(36)), h = static_cast<int>(rd(40));
    if (!size_ok(w, h, error)) return false;
    const std::uint32_t kv = rd(60);
    std::size_t off = 64 + kv;
    if (off + 4 > size) return fail(error, "KTX image is truncated");
    const std::uint32_t image_size = swap ? u32be(data + off) : u32le(data + off);
    off += 4;
    if (glType != 0x1401) return fail(error, "KTX type is not unsigned bytes");
    const bool rgba8 = glFormat == 0x1908;
    const bool bgra8 = glFormat == 0x80E1;
    if (!rgba8 && !bgra8) return fail(error, "KTX format is not RGBA8 / BGRA8 (compressed KTX is not read)");
    if (!copy_rgba_rows(data + off, size - off, w, h, bgra8, rgba, error)) return false;
    (void)image_size;
    if (width) *width = w;
    if (height) *height = h;
    return true;
  }
  if (size >= 12 && std::memcmp(data, ktx2, 12) == 0) {
    if (size < 80) return fail(error, "KTX2 header is truncated");
    const std::uint32_t vk = u32le(data + 12);
    const int w = static_cast<int>(u32le(data + 20)), h = static_cast<int>(u32le(data + 24));
    const std::uint32_t levels = u32le(data + 40);
    const std::uint32_t super = u32le(data + 44);
    if (!size_ok(w, h, error)) return false;
    if (super != 0) return fail(error, "KTX2 supercompression (Basis / Zstd) is not decoded; export uncompressed KTX2 or PNG");
    if (levels == 0) return fail(error, "KTX2 has no mip levels");
    const std::size_t index = 80;
    if (size < index + 24) return fail(error, "KTX2 level index is truncated");
    const std::uint64_t byte_off = u64le(data + index);
    const std::uint64_t byte_len = u64le(data + index + 8);
    if (byte_off > size || byte_len > size - byte_off) return fail(error, "KTX2 level 0 is outside the file");
    const bool rgba8 = vk == 37 || vk == 43;  // R8G8B8A8 UNORM / SRGB
    const bool bgra8 = vk == 44 || vk == 50;
    if (!rgba8 && !bgra8) return fail(error, "KTX2 vkFormat " + std::to_string(vk) + " is not uncompressed RGBA8");
    if (!copy_rgba_rows(data + byte_off, static_cast<std::size_t>(byte_len), w, h, bgra8, rgba, error)) return false;
    if (width) *width = w;
    if (height) *height = h;
    return true;
  }
  return false;
}

bool decode_exr(const unsigned char* data, std::size_t size, std::vector<unsigned char>* rgba, int* width, int* height,
                std::string* error) {
  if (size < 4 || data[0] != 0x76 || data[1] != 0x2f || data[2] != 0x31 || data[3] != 0x01) return false;
#if defined(TS_HAS_TINYEXR)
  float* out = nullptr;
  int w = 0, h = 0;
  const char* err = nullptr;
  const int rc = LoadEXRFromMemory(&out, &w, &h, data, size, &err);
  if (rc != TINYEXR_SUCCESS) {
    const std::string why = err ? err : "EXR decode failed";
    if (err) FreeEXRErrorMessage(err);
    return fail(error, why);
  }
  if (!size_ok(w, h, error)) {
    free(out);
    return false;
  }
  tonemap_rgba(out, w, h, rgba);
  free(out);
  if (width) *width = w;
  if (height) *height = h;
  return true;
#else
  (void)rgba;
  (void)width;
  (void)height;
  return fail(error, "OpenEXR support was not built");
#endif
}

}  // namespace

bool decode_image_memory(const unsigned char* data, std::size_t size, std::vector<unsigned char>* rgba, int* width,
                         int* height, std::string* error) {
  if (!data || size == 0) return fail(error, "empty image");
  if (size > 0x7fffffffu) return fail(error, "image file is larger than 2 GB");
  if (decode_dds(data, size, rgba, width, height, error)) return true;
  if (error && !error->empty() && size >= 4 && std::memcmp(data, "DDS ", 4) == 0) return false;
  if (error) error->clear();
  if (decode_ktx(data, size, rgba, width, height, error)) return true;
  if (error && !error->empty() && size >= 4 && data[0] == 0xAB && data[1] == 'K') return false;
  if (error) error->clear();
  if (decode_exr(data, size, rgba, width, height, error)) return true;
  if (error && !error->empty() && size >= 4 && data[0] == 0x76 && data[1] == 0x2f) return false;
  if (error) error->clear();

  int iw = 0, ih = 0, ic = 0;
  if (stbi_info_from_memory(data, static_cast<int>(size), &iw, &ih, &ic) && !size_ok(iw, ih, error)) return false;

  if (stbi_is_hdr_from_memory(data, static_cast<int>(size))) {
    int w = 0, h = 0, comp = 0;
    float* px = stbi_loadf_from_memory(data, static_cast<int>(size), &w, &h, &comp, 4);
    if (!px) {
      const char* why = stbi_failure_reason();
      return fail(error, std::string("HDR decode failed: ") + (why ? why : "unknown"));
    }
    if (!size_ok(w, h, error)) {
      stbi_image_free(px);
      return false;
    }
    tonemap_rgba(px, w, h, rgba);
    stbi_image_free(px);
    if (width) *width = w;
    if (height) *height = h;
    return true;
  }

  int w = 0, h = 0, comp = 0;
  unsigned char* px = stbi_load_from_memory(data, static_cast<int>(size), &w, &h, &comp, 4);
  if (!px) {
    const char* why = stbi_failure_reason();
    return fail(error, std::string("decode failed: ") + (why ? why : "unknown"));
  }
  if (!size_ok(w, h, error)) {
    stbi_image_free(px);
    return false;
  }
  if (rgba) {
    const auto n = static_cast<std::uint64_t>(w) * static_cast<std::uint64_t>(h) * 4ull;
    rgba->assign(px, px + static_cast<std::size_t>(n));
  }
  stbi_image_free(px);
  if (width) *width = w;
  if (height) *height = h;
  return true;
}

}  // namespace gfx
}  // namespace tombstone
}  // namespace ts
