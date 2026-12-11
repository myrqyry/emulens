#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "shared/artwork_palette_v1.h"
#ifdef __cplusplus
extern "C" {
#endif
struct audio_optics_frame {
  uint64_t stamp;
  float contour[3];
  bool multiband;
};
bool artwork_optics_read(const char *uuid,synapse_artwork_palette_v1 *out);
bool audio_optics_read(const char *source,const char *filter,struct audio_optics_frame *out);
#ifdef __cplusplus
}
#endif
