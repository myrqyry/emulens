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
// Inspect actual allocated GPU texture backing, not the lightweight wrappers.
size_t fullSizeTargets(obs_source_t *filter) {
  auto *f = static_cast<lens_data *>(obs_obj_get_data(filter));
  obs_enter_graphics();
  gs_texrender_t *targets[] = {
      f->texrenders[0], f->texrenders[1], f->vidicon_history[0],
      f->vidicon_history[1], f->output_texrender, f->blur_h_buffer,
      f->blur_v_buffer, f->bloom_anam_h, f->bloom_anam_v, f->input_texrender};
  size_t n = 0;
  for (auto *target : targets) {
    auto *texture = target ? gs_texrender_get_texture(target) : nullptr;
    if (texture && gs_texture_get_width(texture) == W &&
        gs_texture_get_height(texture) == H)
      ++n;
  }
  obs_leave_graphics();
  return n;
}
long long logicalTextureBytes(obs_source_t *filter) {
  calldata_t c{};
  long long bytes=-1;
  if(proc_handler_call(obs_source_get_proc_handler(filter),
                      "mqr_texture_memory_v1",&c))
    calldata_get_int(&c,"owned_color_bytes",&bytes);
  calldata_free(&c);
  return bytes;
}
size_t changed(const Frame &a, const Frame &b, int xmin = 0, int xmax = W,
               int ymin = 0, int ymax = H) {
  if (a.size() != W * H * 4 || b.size() != a.size())
    return 0;
  size_t n = 0;
  for (int y = ymin; y < ymax; ++y)
    for (int x = xmin; x < xmax; ++x) {
      auto i = (y * W + x) * 4;
      if (std::abs(int(a[i]) - int(b[i])) +
              std::abs(int(a[i + 1]) - int(b[i + 1])) +
              std::abs(int(a[i + 2]) - int(b[i + 2])) >
          3)
        ++n;
    }
  return n;
}
long energy(const Frame &f) {
  long n = 0;
  if (f.size() != W * H * 4)
    return -1;
  for (int y = 0; y < int(H); ++y)
    for (int x = 0; x < int(W); ++x) {
      auto i = (y * W + x) * 4;
      if ((x - 64) * (x - 64) + (y - 64) * (y - 64) >= 100)
        n += f[i] + f[i + 1] + f[i + 2];
    }
  return n;
}
} // namespace
int main(int argc, char **argv) {
  if (argc != 4 || !obs_startup("en-US", nullptr, nullptr))
    return 2;
  obs_video_info v{};
  v.graphics_module = "libobs-opengl";
  v.fps_num = 30;
  v.fps_den = 1;
  v.base_width = v.output_width = W;
  v.base_height = v.output_height = H;
  v.output_format = VIDEO_FORMAT_RGBA;
  v.colorspace = VIDEO_CS_DEFAULT;
  v.range = VIDEO_RANGE_DEFAULT;
  v.scale_type = OBS_SCALE_DISABLE;
  if (obs_reset_video(&v) != OBS_VIDEO_SUCCESS) {
    obs_shutdown();
    return 2;
  }
  obs_module_t *m = nullptr;
  bool ok = obs_open_module(&m, argv[2], argv[3]) == MODULE_SUCCESS && m &&
            obs_init_module(m);
  auto *props = ok ? obs_get_source_properties("emulens") : nullptr;
  auto *modes = props ? obs_properties_get(props, "mode") : nullptr;
  bool ids = false;
  if (modes && obs_property_list_item_count(modes) == 19) {
    ids = true;
    for (int i = 0; i < 19; ++i)
      ids = ids && obs_property_list_item_int(modes, i) == i;
  }
  ok = ok && ids && obs_properties_get(props, "diff_highlight_threshold") &&
       obs_properties_get(props, "dio_angle");
  if (props)
    obs_properties_destroy(props);
  if (!ok) {
    std::cerr
        << "FAIL: expected append-only 19-mode optical property surface\n";
    obs_shutdown();
    return 1;
  }
  obs_source_info info{};
  info.id = "recovery_test_input";
  info.type = OBS_SOURCE_TYPE_INPUT;
  info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW;
  info.get_name = name;
  info.create = create;
  info.destroy = destroy;
  info.get_width = width;
  info.get_height = height;
  info.video_render = render;
  info.video_get_color_space = colorSpace;
  obs_register_source(&info);
  auto *source = obs_source_create_private(info.id, "Fixture", nullptr);
  auto *filter = obs_source_create_private("emulens", "Optics", nullptr);
  if (!source || !filter) {
    if (source)
      obs_source_release(source);
    if (filter)
      obs_source_release(filter);
    obs_shutdown();
    return 2;
  }
  auto *input = static_cast<Input *>(obs_obj_get_data(source));
  const auto initialBytes=logicalTextureBytes(filter);
  ok=ok&&initialBytes==256*256;
  obs_source_filter_add(source, filter);
  obs_source_inc_showing(source);
  obs_source_inc_active(source);
  auto *s = obs_data_create();
  auto set = [&](const char *k, double val) { obs_data_set_double(s, k, val); };
  auto mode = [&](int n) { obs_data_set_int(s, "mode", n); };
  auto draw = [&](const Frame &f) {
    obs_source_update(filter, s);
    return capture(source, input, f);
  };
  auto light = fixture(1), dark = fixture(0), flat = fixture(2),
       grid = fixture(3);
  mode(17);
  set("diff_strength", 0);
  set("diff_contrast", 0);
  set("diff_radius", 8);
  set("diff_halation", 1);
  set("diff_highlight_threshold", .6);
  auto off = draw(light);
  const size_t diffusionTargets = fullSizeTargets(filter);
  const auto diffusionBytes=logicalTextureBytes(filter);
  set("diff_strength", 1);
  auto on = draw(light);
  set("diff_highlight_threshold", 1);
  auto high = draw(light);
  set("diff_highlight_threshold", .6);
  auto black = draw(dark), uniform = draw(flat);
  obs_data_set_int(s, "diff_type", 3);
  auto digital = draw(light);
  set("diff_halation", 0);
  auto digital_off = draw(light);
  auto digital_grid = draw(grid);
  set("diff_radius", 0);
  auto digital_zero = draw(grid);
  set("diff_radius", 8);
  std::cout << "DIGITAL_DETAIL changed=" << changed(grid, digital_grid)
            << " zero_radius=" << (digital_zero == grid) << "\n";
  ok = ok && changed(grid, digital_grid) > 1000 && digital_zero == grid;
  obs_data_set_int(s, "diff_type", 4);
  auto net = draw(grid);
  set("diff_net_angle", 45);
  auto rotated_net = draw(grid);
  std::cout << "DIFFUSION energy=" << energy(on)
            << " high_threshold=" << energy(high) << " off=" << energy(off)
            << " net_rotation_delta=" << changed(net, rotated_net)
            << " identity=" << (off == light) << " dark=" << (black == dark)
            << " flat=" << (uniform == flat)
            << " digital=" << (digital == digital_off) << "\n";
  ok = ok && off == light && black == dark && uniform == flat &&
       energy(on) > energy(high) + 100 && energy(high) > energy(off) &&
       digital == digital_off && changed(net, rotated_net) > 20;
  mode(18);
  obs_data_set_int(s, "dio_type", 1);
  set("dio_strength", 0);
  set("dio_blur", 8);
  set("dio_magnification", 0);
  set("dio_chroma", 0);
  set("dio_feather", .01);
  set("dio_position", .5);
  set("dio_angle", 0);
  auto *state = static_cast<lens_data *>(obs_obj_get_data(filter));
  obs_enter_graphics();
  const auto inputBefore = gs_texrender_get_texture(state->input_texrender);
  const auto outputBefore = gs_texrender_get_texture(state->texrenders[0]);
  const auto reusedBefore = state->mode_reused_targets;
  obs_leave_graphics();
  auto dio_off = draw(grid);
  obs_enter_graphics();
  const bool modeReuse = inputBefore && outputBefore &&
      inputBefore == gs_texrender_get_texture(state->input_texrender) &&
      outputBefore == gs_texrender_get_texture(state->texrenders[0]) &&
      state->mode_reused_targets == reusedBefore + 2 &&
      state->allocated_mode == 18;
  obs_leave_graphics();
  std::cout << "OPTICS_MODE_REUSE common_backing=2 PASS=" << modeReuse << "\n";
  ok = ok && modeReuse;
  calldata_t stats{};
  const bool called=proc_handler_call(obs_source_get_proc_handler(filter),
      "emulens_resource_stats_v1",&stats);
  long long reused=-1;
  const bool telemetry=called&&calldata_get_int(&stats,"reused_targets",&reused)&&
      reused>=0&&reused==reusedBefore+2;
  calldata_free(&stats);
  std::cout<<"EMULENS_RESOURCE_TELEMETRY reused_targets="<<reused<<" PASS="<<telemetry<<"\n";
  ok=ok&&telemetry;
  set("dio_strength", 1);
  auto split = draw(grid);
  set("dio_angle", 90);
  auto rotated = draw(grid);
  set("dio_angle", 0);
  obs_data_set_int(s, "dio_type", 2);
  set("dio_width", .3);
  auto strip = draw(grid);
  obs_data_set_int(s, "dio_type", 3);
  auto box = draw(grid);
  obs_data_set_int(s, "dio_type", 0);
  auto full = draw(grid);
  set("dio_blur", 0);
  set("dio_magnification", 0);
  set("dio_chroma", 0);
  auto identity = draw(grid);
  auto left = changed(grid, split, 0, 56),
       right = changed(grid, split, 72, 128),
       top = changed(grid, rotated, 0, W, 0, 56),
       bottom = changed(grid, rotated, 0, W, 72, 128);
  std::cout << "DIOPTER split_left=" << left << " right=" << right
            << " rotated_top=" << top << " bottom=" << bottom
            << " strip_center=" << changed(grid, strip, 0, W, 54, 74)
            << " box_center=" << changed(grid, box, 0, W, 54, 74)
            << " full=" << changed(grid, full)
            << " identity=" << (identity == grid)
            << " disabled=" << (dio_off == grid) << "\n";
  ok = ok && dio_off == grid && identity == grid && left == 0 && right > 500 &&
       std::min(top, bottom) == 0 && std::max(top, bottom) > 500 &&
       changed(grid, strip, 0, W, 54, 74) > 500 &&
       changed(grid, box, 0, W, 54, 74) == 0 && changed(grid, full) > 1000;
  // Actual Film Grit strategy and preset settings, not just a standalone
  // shader.
  mode(7);
  for (auto n : {"grit_dust", "grit_scratches", "grit_noise", "grit_flares",
                 "grit_instability", "grit_brightness", "grit_opacity"})
    set(n, 0);
  set("grit_contrast", 1);
  set("grit_saturation", 1);
  obs_data_set_int(s, "grit_blend_mode", 4);
  set("grit_halation_radius", 6);
  set("grit_halation_threshold", .6);
  set("grit_halation", 0);
  auto grit_off = draw(light);
  set("grit_halation", 1);
  auto grit_on = draw(light);
  std::cout << "GRIT_CHAIN off=" << (grit_off == light)
            << " changed=" << changed(grit_off, grit_on) << "\n";
  ok = ok && grit_off == light && changed(grit_off, grit_on) > 30;
  size_t alpha = 0;
  for (auto *f : {&on, &high, &black, &uniform, &net, &rotated_net, &split,
                  &rotated, &strip, &box, &full}) {
    ok = ok && f->size() == W * H * 4;
    for (size_t i = 3; i < f->size(); i += 4)
      alpha += (*f)[i] != 255;
  }
  ok = ok && alpha == 0;
  // HDR and SDR at the same geometry must not reuse a clamping RGBA8 target.
  // A zero-strength diffusion pass should preserve the known half-float
  // channels: 2.0, 0.5, 1.5, 1.0.
  Frame hdr(W * H * 8);
  const uint16_t sample[] = {0x4000, 0x3800, 0x3e00, 0x3c00};
  for (size_t i = 0; i < hdr.size(); i += sizeof(sample))
    std::memcpy(hdr.data() + i, sample, sizeof(sample));
  mode(17);
  set("diff_strength", 0);
  set("diff_contrast", 0);
  obs_source_update(filter, s);
  obs_source_set_enabled(filter, false);
  auto control = capture(source, input, hdr, GS_CS_709_SCRGB);
  obs_source_set_enabled(filter, true);
  auto filtered = capture(source, input, hdr, GS_CS_709_SCRGB);
  const auto hdrBytes=logicalTextureBytes(filter);
  auto sdrAgain = draw(grid);
  auto hdrAgain = capture(source, input, hdr, GS_CS_709_SCRGB);
  const enum gs_color_space preferred[] = {GS_CS_SRGB, GS_CS_709_SCRGB};
  const bool negotiation =
      obs_source_get_color_space(filter, 2, preferred) == GS_CS_709_SCRGB;
  Frame precise(W * H * 8);
  const uint16_t sdrSample[] = {0x3555, 0x3801, 0x3401, 0x3c00};
  for (size_t i = 0; i < precise.size(); i += sizeof(sdrSample))
    std::memcpy(precise.data() + i, sdrSample, sizeof(sdrSample));
  auto preciseSdr = capture(source, input, precise, GS_CS_SRGB_16F);
  const bool hdrIdentity = control == hdr && filtered == control &&
                           hdrAgain == control && sdrAgain == grid &&
                           negotiation && preciseSdr == precise;
  std::cout << "HDR_IDENTITY control=" << (control == hdr)
            << " filtered=" << (filtered == control)
            << " sdr_again=" << (sdrAgain == grid)
            << " hdr_again=" << (hdrAgain == control)
            << " negotiation=" << negotiation
            << " precise_sdr=" << (preciseSdr == precise) << "\n";
  ok = ok && hdrIdentity;
  // The default Vidicon history must be initialized, yet unused optical
  // scratch targets must not consume full-frame GPU storage.
  mode(0);
  auto vid = draw(light);
  const size_t vidiconTargets = fullSizeTargets(filter);
  const auto vidiconBytes=logicalTextureBytes(filter);
  mode(17);
  auto afterVidicon = draw(grid);
  const size_t returnedTargets = fullSizeTargets(filter);
  const auto returnedBytes=logicalTextureBytes(filter);
  const bool memoryOk=initialBytes==65536&&diffusionBytes==196608&&
      hdrBytes==327680&&vidiconBytes==327680&&returnedBytes==196608;
  std::cout<<"OPTICS_TEXTURE_BYTES initial="<<initialBytes<<" diffusion="<<diffusionBytes
           <<" hdr="<<hdrBytes<<" vidicon="<<vidiconBytes<<" returned="<<returnedBytes
           <<" PASS="<<memoryOk<<"\n";
  ok=ok&&memoryOk;
  const bool allocationOk = diffusionTargets == 2 && vidiconTargets == 4 &&
                            returnedTargets == 2 && afterVidicon == grid &&
                            vid.size() == grid.size();
  std::cout << "GPU_TARGETS diffusion=" << diffusionTargets
            << " vidicon=" << vidiconTargets
            << " returned=" << returnedTargets
            << " pass=" << allocationOk << "\n";
  ok = ok && allocationOk;
  mode(MODE_BLOOM);
  obs_data_set_bool(s,"bloom_anamorphic",false);
  auto bloom=draw(light);
  const auto bloomBytes=logicalTextureBytes(filter);
  mode(17);
  auto afterBloom=draw(grid);
  const auto afterBloomBytes=logicalTextureBytes(filter);
  const bool bloomMemory=bloom.size()==grid.size()&&bloomBytes==348672&&
      afterBloom==grid&&afterBloomBytes==196608;
  std::cout<<"OPTICS_PYRAMID_BYTES bloom="<<bloomBytes<<" returned="<<afterBloomBytes
           <<" PASS="<<bloomMemory<<"\n";
  ok=ok&&bloomMemory;
  obs_data_release(s);
  obs_source_dec_active(source);
  obs_source_dec_showing(source);
  obs_source_filter_remove(source, filter);
  obs_source_release(filter);
  obs_source_release(source);
  obs_shutdown();
  std::cout << "RECOVERED_OPTICS_GPU_PASS=" << ok << " alpha_errors=" << alpha
            << "\n";
  return ok ? 0 : 1;
}
