// tools/rv: the one thing of the engine's bitmap.h that the renderer asks for
#pragma once
#include <cstdint>
inline void (*Bitmap_before_free)(const uint16_t *pixels);
