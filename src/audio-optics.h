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
struct timeline_optics_frame {
  uint64_t stamp;
  float level;
  int signal;
};
bool timeline_optics_read(int signal,struct timeline_optics_frame *out);
float timeline_optics_level(const struct timeline_optics_frame *frame,int signal,uint64_t now);
bool artwork_optics_read(const char *uuid,synapse_artwork_palette_v1 *out);
bool audio_optics_read(const char *source,const char *filter,struct audio_optics_frame *out);
#ifdef __cplusplus
}
#endif
