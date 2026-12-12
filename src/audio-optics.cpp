#include "audio-optics.h"
#include "shared/hyperdsp_telemetry_v1.hpp"
#include <algorithm>
#include <cstring>
bool audio_optics_read(const char *source,const char *filter,struct audio_optics_frame *out)
{
  *out={};
  hyperdsp::FilterTelemetryFrame snapshot{};
  if(!synapse::read_transient_v1(source,filter,snapshot))return false;
  out->stamp=snapshot.stamp;
  out->multiband=snapshot.node.kind==hyperdsp::TelemetryKind::BandTransient;
  std::copy(snapshot.node.peak.begin(),snapshot.node.peak.end(),out->contour);
  return true;
}

// Same optional observation contract as HyperShader. Called on the
// existing control task, never the graphics callback.
bool artwork_optics_read(const char *uuid,synapse_artwork_palette_v1 *out)
{
  *out={};
  if(!uuid||std::strlen(uuid)!=36||!obs_initialized())return false;
  auto *source=obs_get_source_by_uuid(uuid);
  if(!source)return false;
  auto *module=obs_get_module("jkps-overlay");
  auto read=module?reinterpret_cast<synapse_artwork_palette_reader_v1>(
      os_dlsym(obs_get_module_lib(module),"jkps_artwork_palette_v1")):nullptr;
  const bool ok=!obs_source_removed(source)&&obs_source_enabled(source)&&
      obs_source_showing(source)&&read&&read(uuid,out,sizeof(*out))&&
      synapse_artwork_palette_valid(out,os_gettime_ns());
  obs_source_release(source);
  if(!ok)*out={};
  return ok;
}

#include "shared/audience_envelope_v1.hpp"
#include "shared/music_intent_v1.h"
bool timeline_optics_read(int signal,struct timeline_optics_frame *out)
{
  *out={};
  if(signal==1){
    synapse::AudienceEnvelopeV1 frame{};
    if(!synapse::read_audience_v1(frame))return false;
    *out={frame.timestamp_ns,frame.level,signal};
    return true;
  }
  if(signal<2||signal>=2+SYNAPSE_MUSIC_INTENT_FIELDS)return false;
  auto *module=obs_get_module("timeline");
  auto reader=module?reinterpret_cast<synapse_music_intent_reader_v1>(
    os_dlsym(obs_get_module_lib(module),"timeline_music_intent_v1")):nullptr;
  synapse_music_intent_v1 frame{};
  if(!reader||!reader(&frame,sizeof(frame))||!synapse_music_intent_valid(&frame,os_gettime_ns()))return false;
  *out={frame.timestamp_ns,frame.levels[signal-2],signal};
  return true;
}
float timeline_optics_level(const struct timeline_optics_frame *f,int signal,uint64_t now)
{
  if(!f||signal!=f->signal||signal<1||signal>=2+SYNAPSE_MUSIC_INTENT_FIELDS||
     !f->stamp||f->stamp>now||!std::isfinite(f->level)||f->level<0||f->level>1)return 0.f;
  const auto age=now-f->stamp;
  if(signal==1?age>synapse::audience_fresh_ns:age>=100000000ULL)return 0.f;
  return f->level;
}
