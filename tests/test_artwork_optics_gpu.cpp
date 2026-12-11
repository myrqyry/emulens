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
#include <QApplication>
#include <X11/Xlib.h>
#include <obs-nix-platform.h>
#include <util/platform.h>
#include "http_fixture.hpp"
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

} // namespace
int main(int argc,char **argv){
 if(argc!=5)return 2;
 XInitThreads();QApplication app(argc,argv);obs_set_nix_platform(OBS_NIX_PLATFORM_X11_EGL);
 if(!obs_startup("en-US",nullptr,nullptr))return 2;
 obs_audio_info ai{};ai.samples_per_sec=48000;ai.speakers=SPEAKERS_STEREO;
 if(!obs_reset_audio(&ai))return 3;
 obs_video_info v{};v.graphics_module="libobs-opengl";v.fps_num=60;v.fps_den=1;
 v.base_width=v.output_width=W;v.base_height=v.output_height=H;v.output_format=VIDEO_FORMAT_RGBA;v.scale_type=OBS_SCALE_DISABLE;
 if(obs_reset_video(&v)!=OBS_VIDEO_SUCCESS)return 3;
 obs_module_t *lens=nullptr,*providerModule=nullptr;
 if(obs_open_module(&lens,argv[1],argv[2])!=MODULE_SUCCESS||!obs_init_module(lens)||
    obs_open_module(&providerModule,argv[3],argv[4])!=MODULE_SUCCESS||!obs_init_module(providerModule))return 4;
 auto *props=obs_get_source_properties("emulens");
 bool available=props&&obs_properties_get(props,"artwork_palette_source");
 if(props)obs_properties_destroy(props);
 if(!available){std::cerr<<"PALETTE_ROUTE_PROPERTIES=0"<<std::endl;obs_shutdown();return 1;}
 jkps_test::HttpFixture http(jkps_test::example,jkps_test::artwork_png());
 auto *ps=obs_data_create();obs_data_set_int(ps,"tosu_port",http.port);obs_data_set_bool(ps,"tosu",true);obs_data_set_string(ps,"beatmap_artwork_mode","image");
 auto *provider=obs_source_create("jkps.key-overlay","Artwork provider",ps,nullptr);obs_data_release(ps);
 if(!provider)return 5;obs_source_inc_showing(provider);
 auto reader=reinterpret_cast<synapse_artwork_palette_reader_v1>(os_dlsym(obs_get_module_lib(providerModule),"jkps_artwork_palette_v1"));
 const std::string uuid=obs_source_get_uuid(provider);
 synapse_artwork_palette_v1 palette{};
 for(int i=0;i<100&&!(reader&&reader(uuid.c_str(),&palette,sizeof palette));++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(40));
 if(!synapse_artwork_palette_valid(&palette,os_gettime_ns()))return 6;
 obs_source_info info{};info.id="palette_optics_input";info.type=OBS_SOURCE_TYPE_INPUT;info.output_flags=OBS_SOURCE_VIDEO|OBS_SOURCE_CUSTOM_DRAW;
 info.get_name=name;info.create=create;info.destroy=destroy;info.get_width=width;info.get_height=height;info.video_render=render;info.video_get_color_space=colorSpace;
 obs_register_source(&info);
 auto *source=obs_source_create(info.id,"Optical test source",nullptr,nullptr);
 auto *s=obs_data_create();obs_data_set_int(s,"mode",MODE_STARBURST);
 auto *f=obs_source_create_private("emulens","Palette optics",s);
 if(!source||!f)return 7;
 auto *input=static_cast<Input*>(obs_obj_get_data(source));obs_source_filter_add(source,f);obs_set_output_source(0,source);
 bool ok=true;auto check=[&](const char*n,bool b){std::cout<<"OPTICS_PALETTE "<<n<<"="<<b<<std::endl;ok&=b;};
 props=obs_source_properties(f);
 auto *pick=obs_properties_get(props,"artwork_palette_source");auto *group=obs_properties_get(props,"group_artwork_palette");
 bool listed=false;for(size_t i=0;pick&&i<obs_property_list_item_count(pick);++i)listed|=uuid==obs_property_list_item_string(pick,i);
 check("native_picker",listed&&group&&obs_property_visible(group));
 auto *preview=obs_data_create();obs_data_set_int(preview,"mode",MODE_HANDHELD);obs_property_modified(obs_properties_get(props,"mode"),preview);
 check("contextual_visibility",group&&!obs_property_visible(group));obs_data_release(preview);obs_properties_destroy(props);
 auto set=[&](const char*id,int role,int amount){obs_data_set_string(s,"artwork_palette_source",id);obs_data_set_int(s,"artwork_palette_role",role);obs_data_set_int(s,"artwork_palette_strength",amount);obs_source_update(f,s);};
 auto draw=[&](const Frame& pixels){return capture(source,input,pixels);};
 auto settled=[&](const Frame& pixels){draw(pixels);draw(pixels);return draw(pixels);};
 auto error=[](const Frame& a,const Frame& b){
   if(a.size()!=W*H*4||b.size()!=a.size())return 1e9;
   double total=0;for(size_t i=0;i<a.size();++i)total+=std::abs(int(a[i])-int(b[i]));return total/a.size();
 };
 auto await=[&](const Frame& pixels,const Frame& expected){double best=1e9;for(int i=0;i<15;++i){auto actual=draw(pixels);auto e=error(actual,expected);best=std::min(best,e);if(e<=.05)return true;}std::cout<<"OPTICS_MISMATCH mean="<<best<<std::endl;return false;};
 constexpr uint32_t base=0xffffffffu;
 struct Mode{int mode;const char*key;const char*label;int kind;};
 for(auto m:{Mode{MODE_STARBURST,P_SB_COLOR,"starburst",1},Mode{MODE_LEAK,P_LEAK_COLOR,"light_leak",2},Mode{MODE_BLOOM,P_BLOOM_COLOR,"bloom",1}}){
   obs_data_set_int(s,"mode",m.mode);obs_data_set_int(s,m.key,base);
   obs_data_set_bool(s,P_SB_COLORIZE,true);obs_data_set_double(s,P_SB_INTENSITY,1.2);
   obs_data_set_double(s,P_SB_THRESHOLD,.25);obs_data_set_double(s,P_SB_PULSE_AMP,0);obs_data_set_double(s,P_SB_ROT_SPEED,0);
   obs_data_set_double(s,P_LEAK_SPEED,0);obs_data_set_double(s,P_LEAK_INTENSITY,1.2);obs_data_set_bool(s,P_LEAK_COLOR_ENABLE_SHIFT,false);
   obs_data_set_double(s,P_BLOOM_INTENSITY,1.4);obs_data_set_double(s,P_BLOOM_THRESHOLD,.2);obs_data_set_double(s,P_BLOOM_DUST_AMOUNT,0);obs_data_set_double(s,P_BLOOM_HAZE_AMOUNT,0);obs_data_set_double(s,P_BLOOM_GHOST_AMOUNT,0);obs_data_set_double(s,P_BLOOM_REFRACT_AMOUNT,0);
   auto pixels=fixture(m.kind);
   set("",0,100);auto baseline=settled(pixels);
   obs_data_set_int(s,m.key,palette.colors[0]);set("",0,100);auto expected=settled(pixels);
   obs_data_set_int(s,m.key,base);set(uuid.c_str(),0,100);
   bool match=await(pixels,expected);auto delta=changed(baseline,expected);
   check(m.label,delta>20&&match);std::cout<<"OPTICS_PIXELS "<<m.label<<" changed="<<delta<<std::endl;
   auto*saved=obs_source_get_settings(f);check("base_preserved",obs_data_get_int(saved,m.key)==base);obs_data_release(saved);
   set(uuid.c_str(),0,0);check("zero_depth",await(pixels,baseline));
   set(uuid.c_str(),0,100);check("restored_route",await(pixels,expected));
   // A removed or unavailable provider must restore the actual manual result.
   obs_source_set_enabled(provider,false);check("disabled_fallback",await(pixels,baseline));
   obs_source_set_enabled(provider,true);check("enabled_recover",await(pixels,expected));
 }
 obs_data_set_int(s,"mode",MODE_STARBURST);obs_data_set_int(s,P_SB_COLOR,base);
 set("",0,100);auto baseFrame=settled(fixture(1));
 uint32_t mixed=base&0xff000000u;
 for(unsigned shift=0;shift<24;shift+=8)mixed|=((((base>>shift)&255)+((palette.colors[4]>>shift)&255)+1)/2)<<shift;
 obs_data_set_int(s,P_SB_COLOR,mixed);set("",0,100);auto half=settled(fixture(1));
 obs_data_set_int(s,P_SB_COLOR,base);set(uuid.c_str(),4,50);
 check("highlight_half_strength",changed(baseFrame,half)>20&&await(fixture(1),half));
 check("single_fetch",http.art_requests==1);
 check("manual_alpha_preserved",emulens_artwork_mix(0x70332211u,0xff998877u,100)==0x70998877u);
 obs_source_set_name(provider,"Renamed artwork");check("rename",await(fixture(1),half));
 obs_source_dec_showing(provider);check("hidden_fallback",await(fixture(1),baseFrame));
 obs_source_inc_showing(provider);check("visible_recover",await(fixture(1),half));
 obs_source_remove(provider);check("removed_fallback",await(fixture(1),baseFrame));
 check("at_most_one_refetch_after_hide",http.art_requests<=2);
 obs_source_filter_remove(source,f);obs_set_output_source(0,nullptr);obs_source_release(f);obs_source_release(source);
 obs_source_dec_showing(provider);obs_source_release(provider);obs_wait_for_destroy_queue();obs_shutdown();return ok?0:1;
}
