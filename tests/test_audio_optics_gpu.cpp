#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <graphics/graphics.h>
#include <graphics/vec4.h>
#include <iostream>
#include <obs-module.h>
#include <obs.h>
#include <thread>
#include <vector>
#include "../src/lens-data.h"
#include "../src/shared/hyperdsp_telemetry_v1.hpp"
#include <array>
namespace {
constexpr unsigned W = 128, H = 128;
using Frame = std::vector<uint8_t>;
Frame fixture(int kind) {
  Frame f(W * H * 4);
  for (unsigned y = 0; y < H; ++y)
    for (unsigned x = 0; x < W; ++x) {
      auto i = (y * W + x) * 4;
      int val =
          kind == 0 ? 0
          : kind == 1
              ? ((int(x) - 64) * (int(x) - 64) + (int(y) - 64) * (int(y) - 64) <
                         81
                     ? 245
                     : 0)
          : kind == 2 ? 100
                      : ((x / 4 + y / 4) % 2 ? 210 : 40);
      f[i] = f[i + 1] = f[i + 2] = val;
      f[i + 3] = 255;
    }
  return f;
}
struct Input {
  gs_texture_t *texture = nullptr;
  std::atomic<enum gs_color_space> space{GS_CS_SRGB};
};
const char *name(void *) { return "Optics regression source"; }
void *create(obs_data_t *, obs_source_t *) { return new Input; }
void destroy(void *data) {
  auto *in = static_cast<Input *>(data);
  obs_enter_graphics();
  if (in->texture)
    gs_texture_destroy(in->texture);
  obs_leave_graphics();
  delete in;
}
enum gs_color_space colorSpace(void *data, size_t,
                               const enum gs_color_space *) {
  return static_cast<Input *>(data)->space.load();
}
uint32_t width(void *) { return W; }
uint32_t height(void *) { return H; }
void render(void *data, gs_effect_t *) {
  auto *in = static_cast<Input *>(data);
  if (!in->texture)
    return;
  auto *e = obs_get_base_effect(OBS_EFFECT_DEFAULT);
  gs_effect_set_texture(gs_effect_get_param_by_name(e, "image"), in->texture);
  while (gs_effect_loop(e, "Draw"))
    gs_draw_sprite(in->texture, 0, W, H);
}
Frame capture(obs_source_t *source, Input *input, const Frame &pixels,
              enum gs_color_space space = GS_CS_SRGB) {
  const auto format = gs_get_format_from_space(space);
  const size_t bpp = format == GS_RGBA16F ? 8 : 4;
  obs_enter_graphics();
  if (input->texture)
    gs_texture_destroy(input->texture);
  const uint8_t *p = pixels.data();
  input->space = space;
  input->texture = gs_texture_create(W, H, format, 1, &p, 0);
  obs_leave_graphics();
  std::this_thread::sleep_for(std::chrono::milliseconds(90));
  obs_enter_graphics();
  auto *rt = gs_texrender_create(format, GS_ZS_NONE);
  auto *st = gs_stagesurface_create(W, H, format);
  Frame out;
  if (rt && st && gs_texrender_begin_with_color_space(rt, W, H, space)) {
    vec4 clear{};
    gs_clear(GS_CLEAR_COLOR, &clear, 0, 0);
    gs_blend_state_push();
    gs_reset_blend_state();
    gs_enable_blending(false);
    gs_projection_push();
    gs_matrix_push();
    gs_matrix_identity();
    gs_ortho(0, W, 0, H, -100, 100);
    obs_source_video_render(source);
    gs_matrix_pop();
    gs_projection_pop();
    gs_blend_state_pop();
    gs_texrender_end(rt);
    gs_stage_texture(st, gs_texrender_get_texture(rt));
    uint8_t *m = nullptr;
    uint32_t stride = 0;
    if (gs_stagesurface_map(st, &m, &stride)) {
      if (stride >= W * bpp) {
        out.resize(W * H * bpp);
        for (unsigned y = 0; y < H; ++y)
          std::copy_n(m + y * stride, W * bpp, out.data() + y * W * bpp);
      }
      gs_stagesurface_unmap(st);
    }
  }
  if (st)
    gs_stagesurface_destroy(st);
  if (rt)
    gs_texrender_destroy(rt);
  obs_leave_graphics();
  return out;
}
size_t changed(const Frame &a,const Frame &b) {
  if(a.size()!=W*H*4||b.size()!=a.size())return 0;
  size_t n=0;
  for(size_t i=0;i<a.size();i+=4)
    if(std::abs(int(a[i])-int(b[i]))+std::abs(int(a[i+1])-int(b[i+1]))+
      std::abs(int(a[i+2])-int(b[i+2]))>3)++n;
  return n;
}
std::atomic<int> fixture_state{0};
void *dummy(obs_data_t*,obs_source_t*) {return reinterpret_cast<void*>(1);}
void dummy_destroy(void*) {}
void read_fixture(void*,calldata_t *d) {
  auto *f=static_cast<hyperdsp::FilterTelemetryFrame*>(calldata_ptr(d,"frame"));
  if(!f||f->version!=1||f->size!=sizeof(*f))return;
  const int state=fixture_state.load();
  f->stamp=os_gettime_ns()-(state==3?600000000ULL:0);
  f->node.kind=state==4?hyperdsp::TelemetryKind::Transient:hyperdsp::TelemetryKind::BandTransient;
  f->node.peak={state==1||state==3||state==4?1.f:state==2?-1.f:0.f,0.f,0.f};
  if(state==5)f->node.peak[0]=NAN;
  calldata_set_bool(d,"available",true);
}
void *create_fixture(obs_data_t*,obs_source_t *source) {
  proc_handler_add(obs_source_get_proc_handler(source),
    "void hyperdsp_filter_telemetry_v1(in ptr frame,out bool available)",read_fixture,nullptr);
  return reinterpret_cast<void*>(1);
}
long energy(const Frame &f) {
  long sum=0;
  for(size_t i=0;i<f.size();i+=4)sum+=f[i]+f[i+1]+f[i+2];
  return sum;
}
} // namespace
int main(int argc,char **argv) {
  if((argc!=3&&argc!=4&&argc!=5)||!obs_startup("en-US",nullptr,nullptr))return 2;
  bool real=argc==5;
  obs_audio_info ai{};ai.samples_per_sec=48000;ai.speakers=SPEAKERS_STEREO;
  if(!obs_reset_audio(&ai))return 3;
  obs_video_info v{};v.graphics_module="libobs-opengl";
  v.fps_num=30;v.fps_den=1;v.base_width=v.output_width=W;
  v.base_height=v.output_height=H;v.output_format=VIDEO_FORMAT_RGBA;
  v.scale_type=OBS_SCALE_DISABLE;
  if(obs_reset_video(&v)!=OBS_VIDEO_SUCCESS)return 3;
  auto load=[](const char *bin,const char *data) {
    obs_module_t *m=nullptr;
    return obs_open_module(&m,bin,data)==MODULE_SUCCESS&&obs_init_module(m);
  };
  if(!load(argv[1],argv[2])||(real&&!load(argv[3],argv[4])))return 4;
  auto *props=obs_get_source_properties("emulens");
  bool present=props&&obs_properties_get(props,"audio_source")&&
      obs_properties_get(props,"audio_filter")&&obs_properties_get(props,"audio_depth")&&
      obs_properties_get(props,"audio_band");
  if(props)obs_properties_destroy(props);
  if(!present){std::cerr<<"AUDIO_ROUTE_PROPERTIES=0"<<std::endl;obs_shutdown();return 1;}
  obs_source_info info{};info.id="audio_optics_video";info.type=OBS_SOURCE_TYPE_INPUT;
  info.output_flags=OBS_SOURCE_VIDEO|OBS_SOURCE_CUSTOM_DRAW;
  info.get_name=name;info.create=create;info.destroy=destroy;info.get_width=width;
  info.get_height=height;info.video_render=render;info.video_get_color_space=colorSpace;
  obs_register_source(&info);
  obs_source_info audio{};audio.id="audio_optics_audio";audio.type=OBS_SOURCE_TYPE_INPUT;
  audio.output_flags=OBS_SOURCE_AUDIO;audio.get_name=name;audio.create=dummy;audio.destroy=dummy_destroy;
  obs_register_source(&audio);
  if(!real) {
    obs_source_info f{};f.id="hyperdsp_transient_filter";f.type=OBS_SOURCE_TYPE_FILTER;
    f.output_flags=OBS_SOURCE_AUDIO;f.get_name=name;f.create=create_fixture;f.destroy=dummy_destroy;
    obs_register_source(&f);
  }
  auto *a=obs_source_create(audio.id,"Audio input",nullptr,nullptr);
  auto *source=obs_source_create(info.id,"Optics input",nullptr,nullptr);
  auto *hs=obs_data_create();obs_data_set_int(hs,"mode",2);
  auto *h=obs_source_create_private("hyperdsp_transient_filter","Transient",hs);
  auto *s=obs_data_create();obs_data_set_int(s,"mode",MODE_STARBURST);
  obs_data_set_string(s,"audio_source",obs_source_get_uuid(a));obs_data_set_string(s,"audio_filter","Transient");
  obs_data_set_int(s,"audio_depth",100);obs_data_set_int(s,"audio_band",1);
  obs_data_set_double(s,P_SB_INTENSITY,0);obs_data_set_double(s,P_SB_THRESHOLD,.35);
  obs_data_set_double(s,P_SB_PULSE_AMP,0);obs_data_set_double(s,P_SB_ROT_SPEED,0);
  auto *f=obs_source_create_private("emulens","Optics",s);
  if(!a||!source||!h||!f)return 5;
  auto *input=static_cast<Input*>(obs_obj_get_data(source));
  obs_source_filter_add(a,h);obs_source_filter_add(source,f);
  obs_set_output_source(0,source);obs_set_output_source(1,a);
  props=obs_source_properties(f);
  auto *sources=obs_properties_get(props,"audio_source");
  auto *filters=obs_properties_get(props,"audio_filter");
  bool source_list=false,filter_list=false;
  for(size_t i=0;sources&&i<obs_property_list_item_count(sources);++i)
    source_list|=std::strcmp(obs_property_list_item_string(sources,i),obs_source_get_uuid(a))==0;
  for(size_t i=0;filters&&i<obs_property_list_item_count(filters);++i)
    filter_list|=std::strcmp(obs_property_list_item_string(filters,i),"Transient")==0;
  auto *group=obs_properties_get(props,"group_audio_optics");
  bool visibility=group&&obs_property_visible(group);
  auto *mode=obs_properties_get(props,"mode");
  auto *preview=obs_data_create();obs_data_set_int(preview,"mode",MODE_BOKEH);
  obs_property_modified(mode,preview);visibility=visibility&&!obs_property_visible(group);
  obs_data_set_int(preview,"mode",MODE_HANDHELD);obs_property_modified(mode,preview);
  visibility=visibility&&obs_property_visible(group);obs_data_release(preview);obs_properties_destroy(props);
  auto light=fixture(1),grid=fixture(3),dark=fixture(0);
  auto draw=[&](const Frame &pixels) {return capture(source,input,pixels);};
  auto update=[&](){obs_source_update(f,s);};
  if(argc==4){
    auto *props=obs_source_properties(f);
    auto *group=obs_properties_get(props,"group_timeline_optics");
    auto *signal=obs_properties_get(props,"timeline_signal");
    bool controls=group&&obs_property_visible(group)&&signal&&obs_property_list_item_count(signal)==10&&
        obs_properties_get(props,"timeline_depth");
    if(group){
      auto *preview=obs_data_create();
      obs_data_set_int(preview,"mode",MODE_BOKEH);
      obs_property_modified(obs_properties_get(props,"mode"),preview);
      controls=controls&&!obs_property_visible(group);
      obs_data_release(preview);
    }
    obs_properties_destroy(props);
    if(!controls){std::cerr<<"TIMELINE_OPTICS_PROPERTIES=0\n";return 10;}
    auto *defaults=obs_source_get_settings(f);
    bool off=obs_data_get_int(defaults,"timeline_signal")==0;
    obs_data_release(defaults);if(!off)return 23;
    obs_data_set_int(s,"audio_depth",0);update();
    const auto manual_base=draw(light);
    obs_data_set_string(s,"audio_source","");obs_data_set_int(s,"audio_depth",0);
    obs_data_set_int(s,"timeline_signal",1);obs_data_set_int(s,"timeline_depth",100);update();
    const auto base=draw(light);
    if(base!=manual_base)return 24;
    if(!load(argv[3],argv[2]))return 11;
    auto *peer=obs_get_module("timeline");
    auto setMode=peer?reinterpret_cast<void(*)(int)>(os_dlsym(obs_get_module_lib(peer),"fixture_timeline_mode")):nullptr;
    if(!setMode)return 12;
    auto await=[&](const Frame &pixels,auto predicate,int count=12){
      for(int i=0;i<count;++i)if(predicate(draw(pixels)))return true;
      return false;
    };
    size_t star_delta=0;
    auto active=[&](const Frame &p){star_delta=std::max(star_delta,changed(base,p));return star_delta>20;};
    if(!await(light,active))return 13;
    for(int state:{1,2,3}){
      setMode(state);if(!await(light,[&](const Frame &p){return p==base;}))return 14;
      setMode(0);if(!await(light,[&](const Frame &p){return changed(base,p)>20;}))return 15;
    }
    // Existing HyperDSP route at full strength is not amplified beyond
    // the original optical parameter range by the second provider.
    fixture_state=1;obs_data_set_string(s,"audio_source",obs_source_get_uuid(a));
    obs_data_set_int(s,"audio_depth",100);obs_data_set_int(s,"timeline_signal",0);update();
    const auto full_audio=draw(light);
    if(changed(base,full_audio)<=20)return 25;
    obs_data_set_int(s,"timeline_signal",1);update();
    if(!await(light,[&](const Frame &p){return p==full_audio;}))return 26;
    setMode(1);if(!await(light,[&](const Frame &p){return p==full_audio;}))return 27;
    fixture_state=0;setMode(0);obs_data_set_int(s,"audio_depth",0);update();
    obs_data_set_int(s,"timeline_signal",3);update();
    if(!await(light,[&](const Frame &p){return changed(base,p)>20;}))return 16;
    obs_data_set_int(s,"timeline_depth",0);update();
    if(!await(light,[&](const Frame &p){return p==base;}))return 17;
    obs_data_set_int(s,"timeline_depth",100);obs_data_set_int(s,"timeline_signal",999);update();
    if(!await(light,[&](const Frame &p){return p==base;}))return 18;
    obs_data_set_int(s,"mode",MODE_HANDHELD);
    for(const char *key:{P_HAND_POS_AMP,P_HAND_ROT_AMP,P_HAND_ZOOM_AMP,P_HAND_BLUR_STATIC,P_HAND_FEATHER,P_HAND_INERTIA})
      obs_data_set_double(s,key,0);
    update();for(int i=0;i<8;++i)draw(grid);
    auto hand_base=draw(grid);
    obs_data_set_int(s,"timeline_signal",1);update();
    size_t hand_delta=0;
    if(!await(grid,[&](const Frame &p){hand_delta=std::max(hand_delta,changed(hand_base,p));return hand_delta>100;}))return 19;
    setMode(3);if(!await(grid,[&](const Frame &p){return changed(hand_base,p)<10;},24))return 20;
    obs_data_set_int(s,"mode",MODE_VIDICON);
    for(const char *key:{P_VID_DECAY,P_VID_RED_LAG,P_VID_BLUE_LAG,P_VID_NOISE,P_VID_BEAM_PULL,P_VID_LAG_NONLINEAR,P_VID_REGISTER,P_VID_REGISTER_DRIFT,P_VID_SCANLINES,P_VID_HALATION,P_VID_HUM})
      obs_data_set_double(s,key,0);
    obs_data_set_bool(s,P_VID_COMET,false);obs_data_set_bool(s,P_VID_SMEAR_ENABLE,false);
    obs_data_set_bool(s,P_VID_SOURCE_COLOR,true);obs_data_set_double(s,P_VID_BLEND,0);
    update();draw(light);const auto manual=energy(draw(dark));
    setMode(0);draw(light);draw(light);const auto trail=energy(draw(dark));
    setMode(3);if(trail<=manual+1000||!await(dark,[&](const Frame &p){return energy(p)==manual;}))return 21;
    auto *saved=obs_source_get_settings(f);
    bool preserved=obs_data_get_double(saved,P_SB_INTENSITY)==0&&obs_data_get_double(saved,P_HAND_POS_AMP)==0&&obs_data_get_double(saved,P_VID_DECAY)==0;
    obs_data_release(saved);
    std::cout<<"TIMELINE_OPTICS star_delta="<<star_delta<<" hand_delta="<<hand_delta<<" trail="<<trail<<" manual="<<manual<<" preserved="<<preserved<<std::endl;
    obs_set_output_source(0,nullptr);obs_set_output_source(1,nullptr);
    obs_source_filter_remove(source,f);obs_source_filter_remove(a,h);
    obs_source_release(f);obs_source_release(h);obs_source_release(source);obs_source_release(a);
    obs_data_release(s);obs_data_release(hs);obs_wait_for_destroy_queue();obs_shutdown();
    return preserved?0:22;
  }
  auto baseline=draw(light);
  bool star=false,hand=false,vid=false,negative=true,stale=false,invalid=true,band=true,disabled=false,recovered=false,zero=false,removed=false,broad=true;
  size_t star_delta=0,hand_delta=0;long trail_energy=0,manual_energy=0;
  if(!real) {
    fixture_state=1;auto on=draw(light);star_delta=changed(baseline,on);
    star=star_delta>20;
    fixture_state=2;negative=draw(light)==baseline;
    fixture_state=3;stale=draw(light)==baseline;
    fixture_state=5;invalid=draw(light)==baseline;
    fixture_state=1;obs_data_set_int(s,"audio_band",3);update();band=draw(light)==baseline;
    fixture_state=4;obs_data_set_int(s,"audio_band",0);update();broad=changed(baseline,draw(light))>20;
    obs_data_set_int(s,"audio_band",1);update();broad=broad&&draw(light)==baseline;
    fixture_state=1;recovered=changed(baseline,draw(light))>20;
    obs_source_set_enabled(h,false);disabled=draw(light)==baseline;
    obs_source_set_enabled(h,true);recovered=recovered&&changed(baseline,draw(light))>20;
    obs_source_filter_remove(a,h);removed=draw(light)==baseline;
    obs_source_filter_add(a,h);recovered=recovered&&changed(baseline,draw(light))>20;
    obs_data_set_int(s,"audio_depth",0);update();zero=draw(light)==baseline;
    obs_data_set_int(s,"audio_depth",100);obs_data_set_int(s,"mode",MODE_HANDHELD);
    for(const char *key:{P_HAND_POS_AMP,P_HAND_ROT_AMP,P_HAND_ZOOM_AMP,P_HAND_BLUR_STATIC,P_HAND_FEATHER,P_HAND_INERTIA})
      obs_data_set_double(s,key,0);
    fixture_state=0;update();auto hand_base=draw(grid);
    fixture_state=1;draw(grid);auto hand_on=draw(grid);
    hand_delta=changed(hand_base,hand_on);hand=hand_delta>100;
    fixture_state=0;for(int i=0;i<8;++i)draw(grid);
    hand=hand&&changed(hand_base,draw(grid))<10;
    obs_data_set_int(s,"mode",MODE_VIDICON);
    for(const char *key:{P_VID_DECAY,P_VID_RED_LAG,P_VID_BLUE_LAG,P_VID_NOISE,P_VID_BEAM_PULL,P_VID_LAG_NONLINEAR,P_VID_REGISTER,P_VID_REGISTER_DRIFT,P_VID_SCANLINES,P_VID_HALATION,P_VID_HUM})
      obs_data_set_double(s,key,0);
    obs_data_set_bool(s,P_VID_COMET,false);obs_data_set_bool(s,P_VID_SMEAR_ENABLE,false);
    obs_data_set_bool(s,P_VID_SOURCE_COLOR,true);obs_data_set_double(s,P_VID_BLEND,0);
    update();draw(light);auto manual_dark=draw(dark);manual_energy=energy(manual_dark);
    fixture_state=1;draw(light);auto trail=draw(dark);trail_energy=energy(trail);
    fixture_state=0;auto returned=draw(dark);
    vid=trail_energy>manual_energy+1000&&energy(returned)==manual_energy;
  } else {
    // Actual module test: deliver repeated low-frequency onsets, capture
    // Starburst output while the provider publishes a fresh contour.
    uint64_t samples=0;
    auto feed=[&](float amp) {
      std::array<float,480> l{},r{};
      for(unsigned k=0;k<480;++k)l[k]=r[k]=amp*std::sin(6.28318530718*80*(samples+k)/48000);
      obs_source_audio d{};d.data[0]=(uint8_t*)l.data();d.data[1]=(uint8_t*)r.data();
      d.frames=480;d.speakers=SPEAKERS_STEREO;d.format=AUDIO_FORMAT_FLOAT_PLANAR;
      d.samples_per_sec=48000;d.timestamp=os_gettime_ns();obs_source_output_audio(a,&d);samples+=480;
    };
    auto pulse=[&](const Frame &pixels) {
      for(int k=0;k<8;++k)feed(0);
      feed(.8f);feed(.8f);
      return draw(pixels);
    };
    for(int n=0;n<20&&!star;++n) {
      auto result=pulse(light);
      star_delta=std::max(star_delta,changed(baseline,result));star=star_delta>20;
    }
    for(int n=0;n<8;++n)draw(light);
    stale=draw(light)==baseline;
    obs_source_set_enabled(h,false);
    disabled=draw(light)==baseline;
    obs_source_set_enabled(h,true);
    for(int n=0;n<10&&!recovered;++n)recovered=changed(baseline,pulse(light))>20;
    obs_source_filter_remove(a,h);removed=draw(light)==baseline;
    obs_source_filter_add(a,h);
    obs_data_set_int(s,"audio_depth",0);update();zero=pulse(light)==baseline;
    obs_data_set_int(s,"audio_depth",100);obs_data_set_int(s,"mode",MODE_HANDHELD);
    for(const char *key:{P_HAND_POS_AMP,P_HAND_ROT_AMP,P_HAND_ZOOM_AMP,P_HAND_BLUR_STATIC,P_HAND_FEATHER,P_HAND_INERTIA})
      obs_data_set_double(s,key,0);
    update();for(int n=0;n<16;++n)draw(grid);
    auto hand_base=draw(grid);
    for(int n=0;n<20&&!hand;++n) {
      hand_delta=std::max(hand_delta,changed(hand_base,pulse(grid)));hand=hand_delta>100;
    }
    for(int n=0;n<24;++n)draw(grid);
    const auto settled_delta=changed(hand_base,draw(grid));
    std::cout<<"HANDHELD_SETTLED_DELTA="<<settled_delta<<std::endl;
    hand=hand&&settled_delta<10;
    obs_data_set_int(s,"mode",MODE_VIDICON);
    for(const char *key:{P_VID_DECAY,P_VID_RED_LAG,P_VID_BLUE_LAG,P_VID_NOISE,P_VID_BEAM_PULL,P_VID_LAG_NONLINEAR,P_VID_REGISTER,P_VID_REGISTER_DRIFT,P_VID_SCANLINES,P_VID_HALATION,P_VID_HUM})
      obs_data_set_double(s,key,0);
    obs_data_set_bool(s,P_VID_COMET,false);obs_data_set_bool(s,P_VID_SMEAR_ENABLE,false);
    obs_data_set_bool(s,P_VID_SOURCE_COLOR,true);obs_data_set_double(s,P_VID_BLEND,0);
    update();draw(light);manual_energy=energy(draw(dark));
    for(int n=0;n<20&&!vid;++n) {
      pulse(light);trail_energy=std::max(trail_energy,energy(pulse(dark)));
      vid=trail_energy>manual_energy+1000;
    }
    for(int n=0;n<8;++n)draw(dark);
    vid=vid&&energy(draw(dark))==manual_energy;
  }
  auto *saved=obs_source_get_settings(f);
  bool preserved=obs_data_get_double(saved,P_SB_INTENSITY)==0&&
                 obs_data_get_double(saved,P_HAND_POS_AMP)==0&&
                 obs_data_get_double(saved,P_VID_DECAY)==0;
  obs_data_release(saved);
  std::cout<<"AUDIO_OPTICS provider="<<(real?"HyperDSP":"fixture")<<" star_delta="<<star_delta
    <<" hand_delta="<<hand_delta<<" trail="<<trail_energy<<" manual="<<manual_energy
    <<" negative="<<(real?"not_injected":negative?"pass":"fail")<<" stale="<<stale
    <<" invalid="<<(real?"not_injected":invalid?"pass":"fail")
    <<" band="<<(real?"not_injected":band?"pass":"fail")
    <<" broad="<<(real?"not_injected":broad?"pass":"fail")<<" disabled="<<disabled<<" recovered="<<recovered<<" removed="<<removed
    <<" zero="<<zero<<" preserved="<<preserved<<" selectors="<<(source_list&&filter_list)
    <<" visibility="<<visibility<<" star="<<star<<" hand="<<hand<<" vid="<<vid<<std::endl;
  obs_set_output_source(0,nullptr);obs_set_output_source(1,nullptr);
  obs_source_filter_remove(source,f);obs_source_filter_remove(a,h);
  obs_source_release(f);obs_source_release(h);obs_source_release(source);obs_source_release(a);
  obs_data_release(s);obs_data_release(hs);obs_wait_for_destroy_queue();obs_shutdown();
  return star&&hand&&vid&&negative&&stale&&invalid&&band&&broad&&disabled&&recovered&&removed&&zero&&preserved&&source_list&&filter_list&&visibility?0:1;
}
