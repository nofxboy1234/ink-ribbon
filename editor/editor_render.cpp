#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_imgui.h"

#include "imgui.h"

#include "editor_render.h"
#include "editor_ui.h"

/* ------------------------------------------------------------------ */
/* Shaders                                                             */
/* ------------------------------------------------------------------ */

static const char *kVsGrid =
  "#version 330 core\n"
  "void main() {\n"
  "  vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0,\n"
  "                (gl_VertexID == 2) ? 3.0 : -1.0);\n"
  "  gl_Position = vec4(p, 0.0, 1.0);\n"
  "}\n";

static const char *kFsGrid =
  "#version 330 core\n"
  "uniform vec4 u_cam;\n"  /* cam_x, cam_y, zoom, spacing */
  "uniform vec4 u_fb;\n"   /* fb_w, fb_h, canvas_cx, canvas_cy */
  "out vec4 frag_color;\n"
  "void main() {\n"
  "  vec2 sp = vec2(gl_FragCoord.x, u_fb.y - gl_FragCoord.y);\n"
  "  vec2 w = u_cam.xy + (sp - u_fb.zw) / u_cam.z;\n"
  "  float gs = u_cam.w;\n"
  "  float px = 1.0 / u_cam.z;\n"
  "  vec2 g = abs(fract(w / gs + 0.5) - 0.5) * gs;\n"
  "  float ds = gs * 0.5;\n"
  "  float ry = abs(fract(w.y / ds + 0.5) - 0.5) * ds;\n"
  "  float rx = abs(fract(w.x / ds + 0.5) - 0.5) * ds;\n"
  "  float r = max(0.55 * px, 0.45);\n"
  "  float dv = 1.0 - smoothstep(r * 0.4, r * 1.5, length(vec2(g.x, ry)));\n"
  "  float dh = 1.0 - smoothstep(r * 0.4, r * 1.5, length(vec2(g.y, rx)));\n"
  "  float dots = max(dv, dh);\n"
  "  float ms = gs * 4.0;\n"
  "  float mx = abs(fract(w.x / ms + 0.5) - 0.5) * ms;\n"
  "  float my = abs(fract(w.y / ms + 0.5) - 0.5) * ms;\n"
  "  float cross_a = max((1.0 - smoothstep(0.0, px * 1.1, my)) *\n"
  "                      (1.0 - smoothstep(4.0 * px, 5.5 * px, abs(mx))),\n"
  "                      (1.0 - smoothstep(0.0, px * 1.1, mx)) *\n"
  "                      (1.0 - smoothstep(4.0 * px, 5.5 * px, abs(my))));\n"
  "  vec3 c = vec3(46.0, 53.0, 56.0) / 255.0;\n"
  "  float a = dots * 0.18 + cross_a * 0.11;\n"
  "  frag_color = vec4(c, a);\n"
  "}\n";

static const char *kVsRef =
  "#version 330 core\n"
  "uniform vec4 u_view;\n"
  "uniform vec4 u_rect;\n"
  "out vec2 v_uv;\n"
  "void main() {\n"
  "  vec2 uv;\n"
  "  if (gl_VertexID == 0) uv = vec2(0.0, 0.0);\n"
  "  else if (gl_VertexID == 1) uv = vec2(1.0, 0.0);\n"
  "  else if (gl_VertexID == 2) uv = vec2(1.0, 1.0);\n"
  "  else if (gl_VertexID == 3) uv = vec2(0.0, 0.0);\n"
  "  else if (gl_VertexID == 4) uv = vec2(1.0, 1.0);\n"
  "  else uv = vec2(0.0, 1.0);\n"
  "  vec2 w = u_rect.xy + uv * u_rect.zw;\n"
  "  float x = w.x * u_view.x + u_view.z;\n"
  "  float y = w.y * u_view.y + u_view.w;\n"
  "  gl_Position = vec4(x, y, 0.0, 1.0);\n"
  "  v_uv = uv;\n"
  "}\n";

static const char *kFsRef =
  "#version 330 core\n"
  "uniform sampler2D u_tex;\n"
  "uniform vec4 u_tint;\n"
  "in vec2 v_uv;\n"
  "out vec4 frag_color;\n"
  "void main() {\n"
  "  vec4 c = texture(u_tex, v_uv);\n"
  "  frag_color = vec4(c.rgb * u_tint.rgb, c.a * u_tint.w);\n"
  "}\n";

static const char *kVsFill =
  "#version 330 core\n"
  "uniform vec4 u_view;\n"
  "layout(location = 0) in vec2 a_pos;\n"
  "void main() {\n"
  "  float x = a_pos.x * u_view.x + u_view.z;\n"
  "  float y = a_pos.y * u_view.y + u_view.w;\n"
  "  gl_Position = vec4(x, y, 0.0, 1.0);\n"
  "}\n";

static const char *kFsFill =
  "#version 330 core\n"
  "uniform vec4 u_color;\n"
  "out vec4 frag_color;\n"
  "void main() {\n"
  "  frag_color = u_color;\n"
  "}\n";

static const char *kVsShadow =
  "#version 330 core\n"
  "uniform vec4 u_view;\n"
  "layout(location = 0) in vec2 a_pos;\n"
  "layout(location = 1) in vec2 a_seg0;\n"
  "layout(location = 2) in vec2 a_seg1;\n"
  "out vec2 v_pos;\n"
  "out vec2 v_seg0;\n"
  "out vec2 v_seg1;\n"
  "void main() {\n"
  "  float x = a_pos.x * u_view.x + u_view.z;\n"
  "  float y = a_pos.y * u_view.y + u_view.w;\n"
  "  gl_Position = vec4(x, y, 0.0, 1.0);\n"
  "  v_pos = a_pos;\n"
  "  v_seg0 = a_seg0;\n"
  "  v_seg1 = a_seg1;\n"
  "}\n";

static const char *kFsShadow =
  "#version 330 core\n"
  "in vec2 v_pos;\n"
  "in vec2 v_seg0;\n"
  "in vec2 v_seg1;\n"
  "out vec4 frag_color;\n"
  "float dist_to_segment(vec2 p, vec2 a, vec2 b) {\n"
  "  vec2 pa = p - a;\n"
  "  vec2 ba = b - a;\n"
  "  float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-6), 0.0, 1.0);\n"
  "  return length(pa - ba * h);\n"
  "}\n"
  "void main() {\n"
  "  float d = dist_to_segment(v_pos, v_seg0, v_seg1);\n"
  "  float sh = 1.0 - smoothstep(0.5, 13.5, d);\n"
  "  float a = 0.44 * sh;\n"
  "  if (a < 0.002) discard;\n"
  "  frag_color = vec4(0.0, 0.0, 0.0, a);\n"
  "}\n";

/* ------------------------------------------------------------------ */
/* Sokol resources                                                     */
/* ------------------------------------------------------------------ */

struct EdGpuVtx {
  float x, y;
  float ax, ay;
  float bx, by;
};

static sg_shader s_shd_ed_grid = { 0 };
static sg_shader s_shd_ed_ref = { 0 };
static sg_shader s_shd_ed_fill = { 0 };
static sg_shader s_shd_ed_shadow = { 0 };
static sg_pipeline s_pip_grid = { 0 };
static sg_pipeline s_pip_ref = { 0 };
static sg_pipeline s_pip_ref_add = { 0 };
static sg_pipeline s_pip_fill = { 0 };
static sg_pipeline s_pip_shadow_room = { 0 };
static sg_pipeline s_pip_shadow_any = { 0 };
static sg_sampler s_smp_linear = { 0 };
static sg_sampler s_smp_nearest = { 0 };
static sg_buffer s_vbuf_fill = { 0 };
static sg_buffer s_vbuf_shadow = { 0 };
static bool s_ready = false;

#define ED_MAX_FILL_VERTS 65536
#define ED_MAX_SHADOW_VERTS 98304

struct EdRefTex {
  sg_image img = { 0 };
  sg_view view = { 0 };
  int w = 0;
  int h = 0;
  bool failed = false;
};

static std::unordered_map<std::string, EdRefTex> s_tex_cache;

static void set_shader_attr(sg_shader_desc &d, int idx, const char *name) {
  d.attrs[idx].base_type = SG_SHADERATTRBASETYPE_FLOAT;
  d.attrs[idx].glsl_name = name;
}

static void set_uniform4(sg_glsl_shader_uniform &u, const char *name,
                         int array_count = 1) {
  u.type = SG_UNIFORMTYPE_FLOAT4;
  u.array_count = array_count;
  u.glsl_name = name;
}

static void make_color_blend(sg_pipeline_desc &pd) {
  pd.colors[0].blend.enabled = true;
  pd.colors[0].blend.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA;
  pd.colors[0].blend.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
  pd.colors[0].blend.op_rgb = SG_BLENDOP_ADD;
  pd.colors[0].blend.src_factor_alpha = SG_BLENDFACTOR_ONE;
  pd.colors[0].blend.dst_factor_alpha = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
  pd.colors[0].blend.op_alpha = SG_BLENDOP_ADD;
}

static void make_additive_blend(sg_pipeline_desc &pd) {
  pd.colors[0].blend.enabled = true;
  pd.colors[0].blend.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA;
  pd.colors[0].blend.dst_factor_rgb = SG_BLENDFACTOR_ONE;
  pd.colors[0].blend.op_rgb = SG_BLENDOP_ADD;
  pd.colors[0].blend.src_factor_alpha = SG_BLENDFACTOR_ONE;
  pd.colors[0].blend.dst_factor_alpha = SG_BLENDFACTOR_ONE;
  pd.colors[0].blend.op_alpha = SG_BLENDOP_ADD;
}

static sg_pipeline make_simple_pipeline(sg_shader shd, const char *label,
                                        bool blend, bool additive = false) {
  sg_pipeline_desc pd = {};
  pd.shader = shd;
  pd.primitive_type = SG_PRIMITIVETYPE_TRIANGLES;
  pd.index_type = SG_INDEXTYPE_NONE;
  pd.cull_mode = SG_CULLMODE_NONE;
  pd.depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL;
  pd.depth.compare = SG_COMPAREFUNC_ALWAYS;
  pd.depth.write_enabled = false;
  if (blend) {
    if (additive) make_additive_blend(pd);
    else make_color_blend(pd);
  }
  pd.label = label;
  return sg_make_pipeline(&pd);
}

bool ed_render_init(void) {
  /* Grid shader */
  sg_shader_desc sd = {};
  sd.vertex_func.source = kVsGrid;
  sd.fragment_func.source = kFsGrid;
  sd.uniform_blocks[0].stage = SG_SHADERSTAGE_FRAGMENT;
  sd.uniform_blocks[0].size = 32;
  sd.uniform_blocks[0].layout = SG_UNIFORMLAYOUT_NATIVE;
  set_uniform4(sd.uniform_blocks[0].glsl_uniforms[0], "u_cam");
  set_uniform4(sd.uniform_blocks[0].glsl_uniforms[1], "u_fb");
  sd.label = "ed-grid-shader";
  s_shd_ed_grid = sg_make_shader(&sd);

  /* Reference image shader */
  sd = {};
  sd.vertex_func.source = kVsRef;
  sd.fragment_func.source = kFsRef;
  sd.uniform_blocks[0].stage = SG_SHADERSTAGE_VERTEX;
  sd.uniform_blocks[0].size = 32;
  sd.uniform_blocks[0].layout = SG_UNIFORMLAYOUT_NATIVE;
  set_uniform4(sd.uniform_blocks[0].glsl_uniforms[0], "u_view");
  set_uniform4(sd.uniform_blocks[0].glsl_uniforms[1], "u_rect");
  sd.uniform_blocks[1].stage = SG_SHADERSTAGE_FRAGMENT;
  sd.uniform_blocks[1].size = 16;
  sd.uniform_blocks[1].layout = SG_UNIFORMLAYOUT_NATIVE;
  set_uniform4(sd.uniform_blocks[1].glsl_uniforms[0], "u_tint");
  sd.views[0].texture.stage = SG_SHADERSTAGE_FRAGMENT;
  sd.views[0].texture.image_type = SG_IMAGETYPE_2D;
  sd.views[0].texture.sample_type = SG_IMAGESAMPLETYPE_FLOAT;
  sd.views[0].texture.multisampled = false;
  sd.samplers[0].stage = SG_SHADERSTAGE_FRAGMENT;
  sd.samplers[0].sampler_type = SG_SAMPLERTYPE_FILTERING;
  sd.texture_sampler_pairs[0].stage = SG_SHADERSTAGE_FRAGMENT;
  sd.texture_sampler_pairs[0].view_slot = 0;
  sd.texture_sampler_pairs[0].sampler_slot = 0;
  sd.texture_sampler_pairs[0].glsl_name = "u_tex";
  sd.label = "ed-ref-shader";
  s_shd_ed_ref = sg_make_shader(&sd);

  /* Room fill shader */
  sd = {};
  sd.vertex_func.source = kVsFill;
  sd.fragment_func.source = kFsFill;
  set_shader_attr(sd, 0, "a_pos");
  sd.uniform_blocks[0].stage = SG_SHADERSTAGE_VERTEX;
  sd.uniform_blocks[0].size = 16;
  sd.uniform_blocks[0].layout = SG_UNIFORMLAYOUT_NATIVE;
  set_uniform4(sd.uniform_blocks[0].glsl_uniforms[0], "u_view");
  sd.uniform_blocks[1].stage = SG_SHADERSTAGE_FRAGMENT;
  sd.uniform_blocks[1].size = 16;
  sd.uniform_blocks[1].layout = SG_UNIFORMLAYOUT_NATIVE;
  set_uniform4(sd.uniform_blocks[1].glsl_uniforms[0], "u_color");
  sd.label = "ed-fill-shader";
  s_shd_ed_fill = sg_make_shader(&sd);

  /* Capsule wall shadow shader */
  sd = {};
  sd.vertex_func.source = kVsShadow;
  sd.fragment_func.source = kFsShadow;
  set_shader_attr(sd, 0, "a_pos");
  set_shader_attr(sd, 1, "a_seg0");
  set_shader_attr(sd, 2, "a_seg1");
  sd.uniform_blocks[0].stage = SG_SHADERSTAGE_VERTEX;
  sd.uniform_blocks[0].size = 16;
  sd.uniform_blocks[0].layout = SG_UNIFORMLAYOUT_NATIVE;
  set_uniform4(sd.uniform_blocks[0].glsl_uniforms[0], "u_view");
  sd.label = "ed-shadow-shader";
  s_shd_ed_shadow = sg_make_shader(&sd);

  s_pip_grid = make_simple_pipeline(s_shd_ed_grid, "ed-grid-pipeline", true);
  s_pip_ref = make_simple_pipeline(s_shd_ed_ref, "ed-ref-pipeline", true);
  s_pip_ref_add =
      make_simple_pipeline(s_shd_ed_ref, "ed-ref-add-pipeline", true, true);

  /* Fill pipeline: writes color and REPLACE stencil with unique room id. */
  {
    sg_pipeline_desc pd = {};
    pd.shader = s_shd_ed_fill;
    pd.layout.buffers[0].stride = (int)sizeof(EdGpuVtx);
    pd.layout.attrs[0].buffer_index = 0;
    pd.layout.attrs[0].offset = 0;
    pd.layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT2;
    pd.primitive_type = SG_PRIMITIVETYPE_TRIANGLES;
    pd.index_type = SG_INDEXTYPE_NONE;
    pd.cull_mode = SG_CULLMODE_NONE;
    pd.depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL;
    pd.depth.compare = SG_COMPAREFUNC_ALWAYS;
    pd.depth.write_enabled = false;
    make_color_blend(pd);
    pd.stencil.enabled = true;
    pd.stencil.front.compare = SG_COMPAREFUNC_ALWAYS;
    pd.stencil.front.fail_op = SG_STENCILOP_KEEP;
    pd.stencil.front.depth_fail_op = SG_STENCILOP_KEEP;
    pd.stencil.front.pass_op = SG_STENCILOP_REPLACE;
    pd.stencil.back = pd.stencil.front;
    pd.stencil.read_mask = 0x00;
    pd.stencil.write_mask = 0xFF;
    pd.stencil.ref = 0;
    pd.label = "ed-fill-pipeline";
    s_pip_fill = sg_make_pipeline(&pd);
  }

  /* Shadow pipelines (clipped to one room, or any room interior). */
  {
    sg_pipeline_desc pd = {};
    pd.shader = s_shd_ed_shadow;
    pd.layout.buffers[0].stride = (int)sizeof(EdGpuVtx);
    pd.layout.attrs[0].buffer_index = 0;
    pd.layout.attrs[0].offset = 0;
    pd.layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT2;
    pd.layout.attrs[1].buffer_index = 0;
    pd.layout.attrs[1].offset = 8;
    pd.layout.attrs[1].format = SG_VERTEXFORMAT_FLOAT2;
    pd.layout.attrs[2].buffer_index = 0;
    pd.layout.attrs[2].offset = 16;
    pd.layout.attrs[2].format = SG_VERTEXFORMAT_FLOAT2;
    pd.primitive_type = SG_PRIMITIVETYPE_TRIANGLES;
    pd.index_type = SG_INDEXTYPE_NONE;
    pd.cull_mode = SG_CULLMODE_NONE;
    pd.depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL;
    pd.depth.compare = SG_COMPAREFUNC_ALWAYS;
    pd.depth.write_enabled = false;
    make_color_blend(pd);
    pd.stencil.enabled = true;
    pd.stencil.front.compare = SG_COMPAREFUNC_EQUAL;
    pd.stencil.front.fail_op = SG_STENCILOP_KEEP;
    pd.stencil.front.depth_fail_op = SG_STENCILOP_KEEP;
    pd.stencil.front.pass_op = SG_STENCILOP_KEEP;
    pd.stencil.back = pd.stencil.front;
    pd.stencil.read_mask = 0xFF;
    pd.stencil.write_mask = 0x00;
    pd.stencil.ref = 1;
    pd.label = "ed-shadow-room-pipeline";
    s_pip_shadow_room = sg_make_pipeline(&pd);

    pd.stencil.front.compare = SG_COMPAREFUNC_NOT_EQUAL;
    pd.stencil.back = pd.stencil.front;
    pd.stencil.ref = 0;
    pd.label = "ed-shadow-any-pipeline";
    s_pip_shadow_any = sg_make_pipeline(&pd);
  }

  sg_sampler_desc smp = {};
  smp.min_filter = SG_FILTER_LINEAR;
  smp.mag_filter = SG_FILTER_LINEAR;
  smp.mipmap_filter = SG_FILTER_NEAREST;
  smp.wrap_u = SG_WRAP_CLAMP_TO_EDGE;
  smp.wrap_v = SG_WRAP_CLAMP_TO_EDGE;
  smp.label = "ed-linear-smp";
  s_smp_linear = sg_make_sampler(&smp);
  smp.min_filter = SG_FILTER_NEAREST;
  smp.mag_filter = SG_FILTER_NEAREST;
  smp.label = "ed-nearest-smp";
  s_smp_nearest = sg_make_sampler(&smp);

  sg_buffer_desc bd = {};
  bd.size = (size_t)ED_MAX_FILL_VERTS * sizeof(EdGpuVtx);
  bd.usage.vertex_buffer = true;
  bd.usage.write_transient = true;
  bd.label = "ed-fill-vbuf";
  s_vbuf_fill = sg_make_buffer(&bd);
  bd.size = (size_t)ED_MAX_SHADOW_VERTS * sizeof(EdGpuVtx);
  bd.label = "ed-shadow-vbuf";
  s_vbuf_shadow = sg_make_buffer(&bd);

  s_ready = true;
  return true;
}

void ed_render_shutdown(void) {
  for (auto &kv : s_tex_cache) {
    EdRefTex &t = kv.second;
    if (t.view.id != 0) sg_destroy_view(t.view);
    if (t.img.id != 0) sg_destroy_image(t.img);
  }
  s_tex_cache.clear();
  if (!s_ready) return;
  sg_destroy_buffer(s_vbuf_shadow);
  sg_destroy_buffer(s_vbuf_fill);
  sg_destroy_sampler(s_smp_nearest);
  sg_destroy_sampler(s_smp_linear);
  sg_destroy_pipeline(s_pip_shadow_any);
  sg_destroy_pipeline(s_pip_shadow_room);
  sg_destroy_pipeline(s_pip_fill);
  sg_destroy_pipeline(s_pip_ref_add);
  sg_destroy_pipeline(s_pip_ref);
  sg_destroy_pipeline(s_pip_grid);
  sg_destroy_shader(s_shd_ed_shadow);
  sg_destroy_shader(s_shd_ed_fill);
  sg_destroy_shader(s_shd_ed_ref);
  sg_destroy_shader(s_shd_ed_grid);
  s_ready = false;
}

static EdRefTex *get_ref_texture(const std::string &path) {
  if (path.empty()) return nullptr;
  auto it = s_tex_cache.find(path);
  if (it != s_tex_cache.end()) {
    return it->second.failed ? nullptr : &it->second;
  }
  EdRefTex t;
  int w = 0, h = 0, comp = 0;
  unsigned char *pix = stbi_load(path.c_str(), &w, &h, &comp, 4);
  if (!pix || w <= 0 || h <= 0) {
    if (pix) stbi_image_free(pix);
    t.failed = true;
    auto res = s_tex_cache.emplace(path, t);
    return res.first->second.failed ? nullptr : &res.first->second;
  }
  sg_image_desc id = {};
  id.width = w;
  id.height = h;
  id.pixel_format = SG_PIXELFORMAT_RGBA8;
  id.data.ptr = pix;
  id.data.size = (size_t)w * (size_t)h * 4u;
  id.label = "ed-ref-image";
  t.img = sg_make_image(&id);
  sg_view_desc vd = {};
  vd.texture.image = t.img;
  vd.label = "ed-ref-image-view";
  t.view = sg_make_view(&vd);
  t.w = w;
  t.h = h;
  t.failed = false;
  stbi_image_free(pix);
  auto res = s_tex_cache.emplace(path, t);
  return &res.first->second;
}

bool ed_render_ref_status(const std::string &path, int *out_w, int *out_h) {
  if (out_w) *out_w = 0;
  if (out_h) *out_h = 0;
  if (path.empty()) return false;
  EdRefTex *t = get_ref_texture(path);
  if (!t) return false;
  if (out_w) *out_w = t->w;
  if (out_h) *out_h = t->h;
  return true;
}

void ed_render_reload_ref(const std::string &path) {
  if (path.empty()) return;
  auto it = s_tex_cache.find(path);
  if (it == s_tex_cache.end()) return;
  EdRefTex &t = it->second;
  if (t.view.id != 0) sg_destroy_view(t.view);
  if (t.img.id != 0) sg_destroy_image(t.img);
  s_tex_cache.erase(it);
}

/* ------------------------------------------------------------------ */
/* Room triangulation (ear clipping with hole bridging)                */
/* ------------------------------------------------------------------ */

static float cross2(const Vec2 &a, const Vec2 &b, const Vec2 &c) {
  return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

static float poly_signed_area(const std::vector<Vec2> &p) {
  double a = 0.0;
  for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
    a += (double)p[j].x * (double)p[i].y -
         (double)p[i].x * (double)p[j].y;
  }
  return (float)(a * 0.5);
}

static bool pt_in_tri_inclusive(const Vec2 &p, const Vec2 &a, const Vec2 &b,
                                const Vec2 &c) {
  float d1 = cross2(a, b, p);
  float d2 = cross2(b, c, p);
  float d3 = cross2(c, a, p);
  const float eps = -1e-4f;
  bool neg = d1 < eps || d2 < eps || d3 < eps;
  bool pos = d1 > -eps || d2 > -eps || d3 > -eps;
  return !(neg && pos);
}

static bool seg_proper_intersect(const Vec2 &a, const Vec2 &b, const Vec2 &c,
                                 const Vec2 &d) {
  float c1 = cross2(a, b, c);
  float c2 = cross2(a, b, d);
  float c3 = cross2(c, d, a);
  float c4 = cross2(c, d, b);
  const float eps = 1e-4f;
  if (((c1 > eps && c2 < -eps) || (c1 < -eps && c2 > eps)) &&
      ((c3 > eps && c4 < -eps) || (c3 < -eps && c4 > eps))) {
    return true;
  }
  return false;
}

static bool segments_overlap_collinear(const Vec2 &a, const Vec2 &b,
                                       const Vec2 &c, const Vec2 &d) {
  auto on_seg = [](const Vec2 &p, const Vec2 &q, const Vec2 &r) {
    return std::fabs(cross2(p, q, r)) < 1e-3f &&
           std::min(p.x, q.x) - 1e-3f <= r.x &&
           r.x <= std::max(p.x, q.x) + 1e-3f &&
           std::min(p.y, q.y) - 1e-3f <= r.y &&
           r.y <= std::max(p.y, q.y) + 1e-3f;
  };
  return on_seg(a, b, c) || on_seg(a, b, d) || on_seg(c, d, a) ||
         on_seg(c, d, b);
}

static bool point_in_poly_strict(const std::vector<Vec2> &poly, float x,
                                 float y) {
  return ed_point_in_poly(poly, x, y);
}

static void ear_clip(const std::vector<Vec2> &poly,
                     std::vector<Vec2> &tris) {
  int n = (int)poly.size();
  if (n < 3) return;
  std::vector<int> idx((size_t)n);
  for (int i = 0; i < n; i++) idx[(size_t)i] = i;
  int guard = 0;
  while (idx.size() > 3 && guard++ < 20000) {
    bool clipped = false;
    int m = (int)idx.size();
    for (int k = 0; k < m; k++) {
      int ia = idx[(size_t)((k + m - 1) % m)];
      int ib = idx[(size_t)k];
      int ic = idx[(size_t)((k + 1) % m)];
      const Vec2 &a = poly[(size_t)ia];
      const Vec2 &b = poly[(size_t)ib];
      const Vec2 &c = poly[(size_t)ic];
      if (cross2(a, b, c) <= 1e-4f) continue;
      bool contains = false;
      for (int j = 0; j < m; j++) {
        int ij = idx[(size_t)j];
        if (ij == ia || ij == ib || ij == ic) continue;
        const Vec2 &p = poly[(size_t)ij];
        if ((p.x == a.x && p.y == a.y) || (p.x == b.x && p.y == b.y) ||
            (p.x == c.x && p.y == c.y)) {
          continue;
        }
        if (pt_in_tri_inclusive(p, a, b, c)) {
          contains = true;
          break;
        }
      }
      if (contains) continue;
      tris.push_back(a);
      tris.push_back(b);
      tris.push_back(c);
      idx.erase(idx.begin() + k);
      clipped = true;
      break;
    }
    if (!clipped) {
      /* Remove a degenerate/collinear vertex to make progress. */
      int remove_k = -1;
      float best_abs = 1e30f;
      for (int k = 0; k < m; k++) {
        int ia = idx[(size_t)((k + m - 1) % m)];
        int ib = idx[(size_t)k];
        int ic = idx[(size_t)((k + 1) % m)];
        float cr = std::fabs(cross2(poly[(size_t)ia], poly[(size_t)ib],
                                    poly[(size_t)ic]));
        if (cr < best_abs) {
          best_abs = cr;
          remove_k = k;
        }
      }
      if (remove_k < 0) break;
      idx.erase(idx.begin() + remove_k);
    }
  }
  if (idx.size() == 3) {
    const Vec2 &a = poly[(size_t)idx[0]];
    const Vec2 &b = poly[(size_t)idx[1]];
    const Vec2 &c = poly[(size_t)idx[2]];
    if (std::fabs(cross2(a, b, c)) > 1e-4f) {
      tris.push_back(a);
      tris.push_back(b);
      tris.push_back(c);
    }
  }
}

static void triangulate_room(const EdRoom &room, std::vector<Vec2> &tris) {
  if (room.poly.size() < 2) return;
  std::vector<Vec2> outer;
  ed_room_flatten_poly(room, outer);
  if (outer.size() < 3) return;
  if (poly_signed_area(outer) < 0.0f) {
    std::reverse(outer.begin(), outer.end());
  }
  std::vector<std::vector<Vec2>> holes;
  for (const auto &h : room.holes) {
    if (h.size() < 3) continue;
    std::vector<Vec2> hh = h;
    if (poly_signed_area(hh) > 0.0f) {
      std::reverse(hh.begin(), hh.end());
    }
    holes.push_back(std::move(hh));
  }

  std::vector<Vec2> poly = outer;
  if (!holes.empty()) {
    /* Order holes by largest x (rightmost) to keep bridges short & stable. */
    std::vector<int> hole_order;
    for (int i = 0; i < (int)holes.size(); i++) hole_order.push_back(i);
    std::sort(hole_order.begin(), hole_order.end(), [&](int a, int b) {
      float ax = -1e30f, bx = -1e30f;
      for (const auto &p : holes[(size_t)a]) ax = std::max(ax, p.x);
      for (const auto &p : holes[(size_t)b]) bx = std::max(bx, p.x);
      return ax > bx;
    });
    for (int hi_idx : hole_order) {
      const std::vector<Vec2> &hole = holes[(size_t)hi_idx];
      int hn = (int)hole.size();
      int best_hi = -1, best_oj = -1;
      float best_d = 1e30f;
      for (int hi = 0; hi < hn; hi++) {
        const Vec2 &hp = hole[(size_t)hi];
        for (int oj = 0; oj < (int)poly.size(); oj++) {
          const Vec2 &op = poly[(size_t)oj];
          float dx = hp.x - op.x, dy = hp.y - op.y;
          float d2 = dx * dx + dy * dy;
          if (d2 >= best_d) continue;
          /* Check visibility. */
          bool blocked = false;
          /* Against current poly edges. */
          for (int e = 0; e < (int)poly.size() && !blocked; e++) {
            int e2 = (e + 1) % (int)poly.size();
            if (e == oj || e2 == oj) continue;
            if (seg_proper_intersect(op, hp, poly[(size_t)e],
                                     poly[(size_t)e2])) {
              blocked = true;
            }
          }
          /* Against hole edges. */
          for (int e = 0; e < hn && !blocked; e++) {
            int e2 = (e + 1) % hn;
            if (e == hi || e2 == hi) continue;
            if (seg_proper_intersect(op, hp, hole[(size_t)e],
                                     hole[(size_t)e2])) {
              blocked = true;
            }
          }
          /* Against remaining holes (all holes not yet merged). */
          for (int oh = 0; oh < (int)holes.size() && !blocked; oh++) {
            if (oh == hi_idx) continue;
            const auto &hh = holes[(size_t)oh];
            int m = (int)hh.size();
            for (int e = 0; e < m && !blocked; e++) {
              int e2 = (e + 1) % m;
              if (seg_proper_intersect(op, hp, hh[(size_t)e],
                                       hh[(size_t)e2])) {
                blocked = true;
              }
            }
          }
          if (blocked) continue;
          Vec2 mid{ (op.x + hp.x) * 0.5f, (op.y + hp.y) * 0.5f };
          if (!point_in_poly_strict(outer, mid.x, mid.y)) continue;
          bool in_hole = false;
          for (const auto &hh : holes) {
            for (size_t k = 0; k < hh.size(); k++) {
              const Vec2 &a = hh[k];
              const Vec2 &b = hh[(k + 1) % hh.size()];
              if (segments_overlap_collinear(op, hp, a, b)) {
                /* A bridge along a hole edge is acceptable only if same hole
                 * and shares endpoint; keep it simple and skip. */
                if (&hh == &hole) {
                  in_hole = false;
                }
              }
            }
            if (point_in_poly_strict(hh, mid.x, mid.y)) {
              in_hole = true;
              break;
            }
          }
          if (in_hole) continue;
          best_d = d2;
          best_hi = hi;
          best_oj = oj;
        }
      }
      if (best_hi < 0 || best_oj < 0) {
        /* Could not bridge this hole: leave it out rather than corrupting. */
        continue;
      }
      std::vector<Vec2> merged;
      merged.reserve(poly.size() + (size_t)hn + 2);
      for (int k = 0; k <= best_oj; k++) merged.push_back(poly[(size_t)k]);
      for (int k = 0; k < hn; k++) {
        merged.push_back(hole[(size_t)((best_hi + k) % hn)]);
      }
      merged.push_back(hole[(size_t)best_hi]);
      merged.push_back(poly[(size_t)best_oj]);
      for (int k = best_oj + 1; k < (int)poly.size(); k++) {
        merged.push_back(poly[(size_t)k]);
      }
      poly.swap(merged);
    }
  }

  ear_clip(poly, tris);
  if (tris.empty()) {
    /* Fallback: triangle fan around poly[0]. */
    for (size_t i = 1; i + 1 < poly.size(); i++) {
      tris.push_back(poly[0]);
      tris.push_back(poly[i]);
      tris.push_back(poly[i + 1]);
    }
  }
}

/* ------------------------------------------------------------------ */
/* GPU frame                                                           */
/* ------------------------------------------------------------------ */

static void add_shadow_quad(std::vector<EdGpuVtx> &out, const Vec2 &a,
                            const Vec2 &b) {
  float dx = b.x - a.x, dy = b.y - a.y;
  if (dx * dx + dy * dy < 1e-4f) return;
  if (out.size() + 6 > ED_MAX_SHADOW_VERTS) return;
  const float pad = 15.0f;
  float x0 = std::min(a.x, b.x) - pad;
  float y0 = std::min(a.y, b.y) - pad;
  float x1 = std::max(a.x, b.x) + pad;
  float y1 = std::max(a.y, b.y) + pad;
  EdGpuVtx v0 = { x0, y0, a.x, a.y, b.x, b.y };
  EdGpuVtx v1 = { x1, y0, a.x, a.y, b.x, b.y };
  EdGpuVtx v2 = { x1, y1, a.x, a.y, b.x, b.y };
  EdGpuVtx v3 = { x0, y1, a.x, a.y, b.x, b.y };
  out.push_back(v0); out.push_back(v1); out.push_back(v2);
  out.push_back(v0); out.push_back(v2); out.push_back(v3);
}

static void add_loop_shadows(std::vector<EdGpuVtx> &out,
                             const std::vector<Vec2> &loop) {
  if (loop.size() < 2) return;
  for (size_t i = 0; i < loop.size(); i++) {
    const Vec2 &a = loop[i];
    const Vec2 &b = loop[(i + 1) % loop.size()];
    add_shadow_quad(out, a, b);
  }
}

static int effective_room_color_mode(const EdApp &app, const EdRoom &room) {
  int mode = app.room_color_preview;
  if (mode == 0) mode = room.color_mode;
  if (mode == 0) mode = app.proj.room_has_items(room) ? 2 : 1;
  return mode;
}

void ed_render_gpu_frame(EdApp &app, int fb_w, int fb_h) {
  if (!s_ready || fb_w <= 0 || fb_h <= 0) return;
  const EdFloor *floor = ed_floor_by_index(app.proj, app.cur_floor);
  EdRefTex *ref_tex = nullptr;
  if (floor && floor->ref_visible && !floor->ref_path.empty()) {
    ref_tex = get_ref_texture(floor->ref_path);
  }
  const EdFloor *onion_ref_fl = nullptr;
  EdRefTex *onion_ref_tex = nullptr;
  if (!app.preview_mode && app.onion_enabled && app.onion_show_ref) {
    onion_ref_fl = ed_floor_by_index(app.proj, app.onion_floor);
    if (onion_ref_fl && app.onion_floor != app.cur_floor &&
        !onion_ref_fl->ref_path.empty()) {
      onion_ref_tex = get_ref_texture(onion_ref_fl->ref_path);
    }
  }

  /* CPU geometry for GPU fill/shadow layers. */
  std::vector<EdGpuVtx> fill_verts;
  std::vector<EdGpuVtx> shadow_verts;
  fill_verts.reserve(8192);
  shadow_verts.reserve(16384);
  struct RoomBatch {
    int fill_first;
    int fill_count;
    int shadow_first;
    int shadow_count;
    uint8_t sid;
    float color[4];
  };
  std::vector<RoomBatch> batches;
  std::vector<Vec2> tris;
  int sid = 1;
  if (floor) {
    for (const auto &r : app.proj.rooms) {
      if (r.floor != app.cur_floor) continue;
      if (r.poly.size() < 2) continue;
      tris.clear();
      triangulate_room(r, tris);
      if (tris.empty()) continue;
      RoomBatch b = {};
      b.sid = (uint8_t)((sid++ - 1) % 254 + 1);
      b.fill_first = (int)fill_verts.size();
      for (const auto &t : tris) {
        if ((int)fill_verts.size() >= ED_MAX_FILL_VERTS) break;
        fill_verts.push_back(EdGpuVtx{ t.x, t.y, 0, 0, 0, 0 });
      }
      b.fill_count = (int)fill_verts.size() - b.fill_first;
      if (b.fill_count <= 0) continue;
      int mode = effective_room_color_mode(app, r);
      if (r.outline_only) {
        b.color[0] = 6.0f / 255.0f;
        b.color[1] = 8.0f / 255.0f;
        b.color[2] = 9.0f / 255.0f;
        b.color[3] = 0.94f;
      } else if (mode == 2) {
        b.color[0] = 57.0f / 255.0f;
        b.color[1] = 16.0f / 255.0f;
        b.color[2] = 15.0f / 255.0f;
        b.color[3] = 1.0f;
      } else {
        b.color[0] = 20.0f / 255.0f;
        b.color[1] = 36.0f / 255.0f;
        b.color[2] = 44.0f / 255.0f;
        b.color[3] = 1.0f;
      }
      b.shadow_first = (int)shadow_verts.size();
      if (r.auto_walls) {
        std::vector<Vec2> flat;
        ed_room_flatten_poly(r, flat);
        add_loop_shadows(shadow_verts, flat);
        for (const auto &h : r.holes) add_loop_shadows(shadow_verts, h);
      }
      b.shadow_count = (int)shadow_verts.size() - b.shadow_first;
      batches.push_back(b);
    }
  }

  int wall_shadow_first = (int)shadow_verts.size();
  if (floor) {
    for (const auto &w : app.proj.walls) {
      if (w.floor != app.cur_floor || !w.cast_shadow ||
          w.kind == EWALL_OPEN) {
        continue;
      }
      Vec2 p0{ w.x0, w.y0 };
      Vec2 p1{ w.x1, w.y1 };
      if (w.kind == EWALL_ARC) {
        Vec2 c{ w.cx, w.cy };
        Vec2 prev = p0;
        const int segs = 20;
        for (int i = 1; i <= segs; i++) {
          float t = (float)i / (float)segs;
          float u = 1.0f - t;
          Vec2 p{ u * u * p0.x + 2.0f * u * t * c.x + t * t * p1.x,
                  u * u * p0.y + 2.0f * u * t * c.y + t * t * p1.y };
          add_shadow_quad(shadow_verts, prev, p);
          prev = p;
        }
      } else {
        add_shadow_quad(shadow_verts, p0, p1);
      }
    }
  }
  int wall_shadow_count = (int)shadow_verts.size() - wall_shadow_first;

  if (!fill_verts.empty()) {
    sg_write_buffer_desc wb = {};
    wb.src.data.ptr = fill_verts.data();
    wb.src.data.size = fill_verts.size() * sizeof(EdGpuVtx);
    wb.dst.buffer = s_vbuf_fill;
    sg_write_buffer_transient(&wb);
  }
  if (!shadow_verts.empty()) {
    sg_write_buffer_desc wb = {};
    wb.src.data.ptr = shadow_verts.data();
    wb.src.data.size = shadow_verts.size() * sizeof(EdGpuVtx);
    wb.dst.buffer = s_vbuf_shadow;
    sg_write_buffer_transient(&wb);
  }

  /* View transform: 4K world -> clip space. */
  float canvas_cx = app.canvas.x + app.canvas.w * 0.5f;
  float canvas_cy = app.canvas.y + app.canvas.h * 0.5f;
  float view[4] = {
    2.0f * app.zoom / (float)fb_w,
    -2.0f * app.zoom / (float)fb_h,
    2.0f * (canvas_cx - app.cam_x * app.zoom) / (float)fb_w - 1.0f,
    1.0f - 2.0f * (canvas_cy - app.cam_y * app.zoom) / (float)fb_h,
  };

  sg_pass pass = {};
  pass.action.colors[0].load_action = SG_LOADACTION_CLEAR;
  pass.action.colors[0].store_action = SG_STOREACTION_STORE;
  pass.action.colors[0].clear_value.r = 4.0f / 255.0f;
  pass.action.colors[0].clear_value.g = 4.0f / 255.0f;
  pass.action.colors[0].clear_value.b = 5.0f / 255.0f;
  pass.action.colors[0].clear_value.a = 1.0f;
  pass.action.depth.load_action = SG_LOADACTION_CLEAR;
  pass.action.depth.store_action = SG_STOREACTION_DONTCARE;
  pass.action.depth.clear_value = 1.0f;
  pass.action.stencil.load_action = SG_LOADACTION_CLEAR;
  pass.action.stencil.store_action = SG_STOREACTION_DONTCARE;
  pass.action.stencil.clear_value = 0;
  pass.swapchain = sglue_swapchain();
  sg_begin_pass(&pass);

  /* Dotted coordinate grid */
  if (app.show_grid) {
    float spacing = 64.0f;
    while (spacing * app.zoom < 14.0f && spacing < 1024.0f) spacing *= 2.0f;
    while (spacing * app.zoom > 110.0f && spacing > 8.0f) spacing *= 0.5f;
    float grid_u[8] = { app.cam_x, app.cam_y, app.zoom, spacing,
                        (float)fb_w, (float)fb_h, canvas_cx, canvas_cy };
    sg_apply_pipeline(s_pip_grid);
    sg_range gr = { grid_u, sizeof(grid_u) };
    sg_apply_uniforms(0, &gr);
    sg_draw(0, 3, 1);
  }

  /* Reference image quad */
  if (ref_tex && floor) {
    float rw = (float)ref_tex->w * floor->ref_scale;
    float rh = (float)ref_tex->h * floor->ref_scale;
    float ref_u[8] = {
      view[0], view[1], view[2], view[3],
      floor->ref_x, floor->ref_y, rw, rh,
    };
    float tint[4] = { 1.0f, 1.0f, 1.0f, floor->ref_opacity };
    sg_apply_pipeline(s_pip_ref);
    sg_bindings bnd = {};
    bnd.views[0] = ref_tex->view;
    bnd.samplers[0] = s_smp_linear;
    sg_apply_bindings(&bnd);
    sg_range ru = { ref_u, sizeof(ref_u) };
    sg_range tu = { tint, sizeof(tint) };
    sg_apply_uniforms(0, &ru);
    sg_apply_uniforms(1, &tu);
    sg_draw(0, 6, 1);
  }

  /* Onion skin reference image quad (cyan additive tint) */
  if (onion_ref_tex && onion_ref_fl) {
    float ow = (float)onion_ref_tex->w * onion_ref_fl->ref_scale;
    float oh = (float)onion_ref_tex->h * onion_ref_fl->ref_scale;
    float onion_u[8] = {
      view[0], view[1], view[2], view[3],
      onion_ref_fl->ref_x, onion_ref_fl->ref_y, ow, oh,
    };
    float oa = app.onion_opacity * 0.75f;
    if (oa < 0.08f) oa = 0.08f;
    if (oa > 0.85f) oa = 0.85f;
    float onion_tint[4] = { 0.35f, 0.90f, 1.0f, oa };
    sg_apply_pipeline(s_pip_ref_add);
    sg_bindings bnd = {};
    bnd.views[0] = onion_ref_tex->view;
    bnd.samplers[0] = s_smp_linear;
    sg_apply_bindings(&bnd);
    sg_range ru = { onion_u, sizeof(onion_u) };
    sg_range tu = { onion_tint, sizeof(onion_tint) };
    sg_apply_uniforms(0, &ru);
    sg_apply_uniforms(1, &tu);
    sg_draw(0, 6, 1);
  }

  /* Room fills (stencil = room id) */
  if (!fill_verts.empty()) {
    sg_apply_pipeline(s_pip_fill);
    sg_bindings bnd = {};
    bnd.vertex_buffers[0] = s_vbuf_fill;
    sg_apply_bindings(&bnd);
    sg_range vr = { view, sizeof(view) };
    sg_apply_uniforms(0, &vr);
    for (const auto &b : batches) {
      sg_apply_stencil_ref(b.sid);
      sg_range cr = { b.color, sizeof(b.color) };
      sg_apply_uniforms(1, &cr);
      sg_draw(b.fill_first, b.fill_count, 1);
    }
  }

  /* Per-room stencil-clipped capsule wall shadows */
  if (!shadow_verts.empty()) {
    sg_apply_pipeline(s_pip_shadow_room);
    sg_bindings bnd = {};
    bnd.vertex_buffers[0] = s_vbuf_shadow;
    sg_apply_bindings(&bnd);
    sg_range vr = { view, sizeof(view) };
    sg_apply_uniforms(0, &vr);
    for (const auto &b : batches) {
      if (b.shadow_count <= 0) continue;
      sg_apply_stencil_ref(b.sid);
      sg_draw(b.shadow_first, b.shadow_count, 1);
    }
    if (wall_shadow_count > 0) {
      sg_apply_pipeline(s_pip_shadow_any);
      sg_bindings bnd2 = {};
      bnd2.vertex_buffers[0] = s_vbuf_shadow;
      sg_apply_bindings(&bnd2);
      sg_apply_uniforms(0, &vr);
      sg_apply_stencil_ref(0);
      sg_draw(wall_shadow_first, wall_shadow_count, 1);
    }
  }

  /* Dear ImGui windows + map draw list */
  simgui_draw();

  sg_end_pass();
  sg_commit();
}

/* ------------------------------------------------------------------ */
/* ImGui draw-list map renderer                                        */
/* ------------------------------------------------------------------ */

static ImU32 col_hex(uint32_t rgb, float a = 1.0f) {
  int ia = (int)(a * 255.0f + 0.5f);
  if (ia < 0) ia = 0;
  if (ia > 255) ia = 255;
  return IM_COL32((int)((rgb >> 16) & 255), (int)((rgb >> 8) & 255),
                  (int)(rgb & 255), ia);
}

static ImU32 col_rgba(int r, int g, int b, int a) {
  return IM_COL32(r, g, b, a);
}

struct MapDraw {
  const EdApp *app;
  ImDrawList *dl;
  float ox;
  float oy;
  float zoom;
  float canvas_l;
  float canvas_t;
  float canvas_r;
  float canvas_b;
};

static MapDraw make_mapdraw(const EdApp &app) {
  MapDraw m;
  m.app = &app;
  m.dl = ImGui::GetBackgroundDrawList();
  m.ox = app.canvas.x + app.canvas.w * 0.5f - app.cam_x * app.zoom;
  m.oy = app.canvas.y + app.canvas.h * 0.5f - app.cam_y * app.zoom;
  m.zoom = app.zoom;
  m.canvas_l = app.canvas.x;
  m.canvas_t = app.canvas.y;
  m.canvas_r = app.canvas.x + app.canvas.w;
  m.canvas_b = app.canvas.y + app.canvas.h;
  return m;
}

static ImVec2 ms(const MapDraw &m, float wx, float wy) {
  return ImVec2(m.ox + wx * m.zoom, m.oy + wy * m.zoom);
}

static float clampf_local(float v, float a, float b) {
  return v < a ? a : (v > b ? b : v);
}

static ImU32 item_color(uint32_t rgb, float alpha) { return col_hex(rgb, alpha); }

static void draw_polyline_points(ImDrawList *dl, const std::vector<ImVec2> &pts,
                                 ImU32 col, float th, bool closed) {
  if (pts.size() < 2) return;
  dl->AddPolyline(pts.data(), (int)pts.size(), col,
                  closed ? ImDrawFlags_Closed : 0, th);
}

static void draw_room_polyline(const MapDraw &m, const std::vector<Vec2> &poly,
                               ImU32 col, float th) {
  if (poly.size() < 2) return;
  std::vector<ImVec2> pts;
  pts.reserve(poly.size());
  for (const auto &p : poly) pts.push_back(ms(m, p.x, p.y));
  draw_polyline_points(m.dl, pts, col, th, true);
}

/* ------------------------------------------------------------------ */
/* Map icons                                                           */
/* ------------------------------------------------------------------ */

static void draw_circle_s(ImDrawList *dl, float cx, float cy, float r, ImU32 col) {
  if (r > 0.2f) dl->AddCircleFilled(ImVec2(cx, cy), r, col, 16);
}

static void draw_line_s(ImDrawList *dl, float x0, float y0, float x1, float y1,
                        float th, ImU32 col) {
  dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), col, th);
}

static void draw_dashed_line_s(ImDrawList *dl, ImVec2 a, ImVec2 b, ImU32 col,
                               float th, float dash, float gap) {
  float dx = b.x - a.x;
  float dy = b.y - a.y;
  float len = std::sqrt(dx * dx + dy * dy);
  if (len < 1.0f || dash <= 0.0f) return;
  float ux = dx / len;
  float uy = dy / len;
  float stride = dash + gap;
  for (float d = 0.0f; d < len; d += stride) {
    float e = std::min(d + dash, len);
    dl->AddLine(ImVec2(a.x + ux * d, a.y + uy * d),
                ImVec2(a.x + ux * e, a.y + uy * e), col, th);
  }
}

static void draw_guide_marker_s(ImDrawList *dl, ImVec2 p) {
  const float r = 4.5f;
  ImU32 c = col_hex(0x40e0ff, 0.95f);
  ImU32 fill = col_hex(0x40e0ff, 0.28f);
  ImVec2 pts[4] = {
    ImVec2(p.x, p.y - r), ImVec2(p.x + r, p.y),
    ImVec2(p.x, p.y + r), ImVec2(p.x - r, p.y)
  };
  dl->AddConvexPolyFilled(pts, 4, fill);
  dl->AddPolyline(pts, 4, c, ImDrawFlags_Closed, 1.5f);
  dl->AddLine(ImVec2(p.x - r * 1.55f, p.y),
              ImVec2(p.x + r * 1.55f, p.y), c, 1.0f);
  dl->AddLine(ImVec2(p.x, p.y - r * 1.55f),
              ImVec2(p.x, p.y + r * 1.55f), c, 1.0f);
}

static void draw_item_shape_icon(ImDrawList *dl, int item_id, float cx, float cy,
                                 float size, float alpha) {
  const ItemDef *d = item_def((ItemId)item_id);
  if (!d) return;
  ItemShape shape = d->shape;
  float sx = size * 0.5f;
  float sy = size * 0.5f;
  if (shape == SHAPE_HANDGUN) {
    sx = size * 0.52f;
    sy = size * 0.52f;
  } else if (shape == SHAPE_DIAMOND) {
    sx = size * 0.5f * 1.05f;
  } else if (shape == SHAPE_TRIANGLE) {
    sy = size * 0.5f * 0.96f;
  }
  ImU32 dark = col_rgba(7, 8, 9, (int)(0.95f * alpha * 255.0f));
  ImU32 main_c = item_color(d->color, alpha);
  ImU32 hi = col_rgba(255, 255, 255, (int)(0.15f * alpha * 255.0f));

  if (shape == SHAPE_CROSS) {
    float t = sx * 0.34f;
    ImVec2 p0(cx - sx - 1.5f, cy - t - 1.5f);
    ImVec2 p1(cx + sx + 1.5f, cy + t + 1.5f);
    dl->AddRectFilled(p0, p1, dark);
    ImVec2 q0(cx - t - 1.5f, cy - sy - 1.5f);
    ImVec2 q1(cx + t + 1.5f, cy + sy + 1.5f);
    dl->AddRectFilled(q0, q1, dark);
    if (d->color2 != 0) {
      dl->AddRectFilled(ImVec2(cx - sx, cy - t), ImVec2(cx, cy + t), main_c);
      dl->AddRectFilled(ImVec2(cx, cy - t), ImVec2(cx + sx, cy + t),
                        item_color(d->color2, alpha));
      dl->AddRectFilled(ImVec2(cx - t, cy - sy), ImVec2(cx + t, cy + sy),
                        item_color(d->color2, alpha));
    } else {
      dl->AddRectFilled(ImVec2(cx - sx, cy - t), ImVec2(cx + sx, cy + t),
                        main_c);
      dl->AddRectFilled(ImVec2(cx - t, cy - sy), ImVec2(cx + t, cy + sy),
                        main_c);
    }
    dl->AddRectFilled(ImVec2(cx - sx * 0.5f, cy - t * 0.45f),
                      ImVec2(cx + sx * 0.5f, cy + t * 0.45f), hi);
    return;
  }

  static const float handgun_poly[] = {
    -1.0f, -0.54f, 0.42f, -0.54f, 1.0f, 0.0f, 0.42f, 0.54f, -1.0f, 0.54f
  };
  static const float diamond_poly[] = {
    0.0f, -1.0f, 0.72f, 0.0f, 0.0f, 1.0f, -0.72f, 0.0f
  };
  static const float tri_poly[] = { 0.0f, -1.0f, 0.90f, 0.78f, -0.90f, 0.78f };
  static const float hex_poly[] = {
    0.0f, -1.0f, 0.866f, -0.5f, 0.866f, 0.5f,
    0.0f, 1.0f, -0.866f, 0.5f, -0.866f, -0.5f
  };
  static const float trap_poly[] = {
    -0.66f, -1.0f, 0.66f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f
  };
  static const float square_poly[] = {
    -0.82f, -0.82f, 0.82f, -0.82f, 0.82f, 0.82f, -0.82f, 0.82f
  };
  const float *base = square_poly;
  int n = 4;
  switch (shape) {
    case SHAPE_HANDGUN: base = handgun_poly; n = 5; break;
    case SHAPE_DIAMOND: base = diamond_poly; n = 4; break;
    case SHAPE_TRIANGLE: base = tri_poly; n = 3; break;
    case SHAPE_HEXAGON: base = hex_poly; n = 6; break;
    case SHAPE_TRAPEZOID: base = trap_poly; n = 4; break;
    case SHAPE_SQUARE: base = square_poly; n = 4; break;
    default: break;
  }
  ImVec2 pts[8];
  for (int i = 0; i < n; i++) {
    pts[i] = ImVec2(cx + base[i * 2] * sx * 1.16f,
                    cy + base[i * 2 + 1] * sy * 1.16f);
  }
  dl->AddConvexPolyFilled(pts, n, dark);
  for (int i = 0; i < n; i++) {
    pts[i] = ImVec2(cx + base[i * 2] * sx, cy + base[i * 2 + 1] * sy);
  }
  dl->AddConvexPolyFilled(pts, n, main_c);
  for (int i = 0; i < n; i++) {
    pts[i] = ImVec2(cx + base[i * 2] * sx * 0.52f,
                    cy + base[i * 2 + 1] * sy * 0.52f);
  }
  dl->AddConvexPolyFilled(pts, n, hi);
}

static void draw_icon_item_box(ImDrawList *dl, float cx, float cy, float s,
                               ImU32 col, ImU32 bg) {
  float th = clampf_local(s * 0.075f, 1.3f, 2.2f);
  // Draw lid arc manually for reliable flags.
  {
    ImVec2 pts[10];
    for (int i = 0; i < 10; i++) {
      float t = 3.14159265f + (float)i * 3.14159265f / 9.0f;
      pts[i] = ImVec2(cx + cosf(t) * 0.20f * s, cy - 0.26f * s +
                      sinf(t) * 0.20f * s);
    }
    dl->AddPolyline(pts, 10, col, 0, th);
  }
  dl->AddRectFilled(ImVec2(cx - 0.43f * s, cy - 0.25f * s),
                    ImVec2(cx + 0.43f * s, cy + 0.0f * s), bg);
  dl->AddRect(ImVec2(cx - 0.46f * s, cy - 0.28f * s),
              ImVec2(cx + 0.46f * s, cy + 0.02f * s), col, 0.07f * s, 0, th);
  dl->AddRect(ImVec2(cx - 0.42f * s, cy + 0.02f * s),
              ImVec2(cx + 0.42f * s, cy + 0.46f * s), col, 0.06f * s, 0, th);
  draw_line_s(dl, cx - 0.27f * s, cy - 0.26f * s, cx - 0.27f * s,
              cy + 0.44f * s, th * 0.7f, col);
  draw_line_s(dl, cx + 0.27f * s, cy - 0.26f * s, cx + 0.27f * s,
              cy + 0.44f * s, th * 0.7f, col);
  dl->AddRectFilled(ImVec2(cx - 0.10f * s, cy - 0.07f * s),
                    ImVec2(cx + 0.10f * s, cy + 0.13f * s), col);
  dl->AddRectFilled(ImVec2(cx - 0.052f * s, cy - 0.025f * s),
                    ImVec2(cx + 0.052f * s, cy + 0.085f * s), bg);
}

static void draw_icon_typewriter(ImDrawList *dl, float cx, float cy, float s,
                                 ImU32 col, ImU32 bg) {
  float th = clampf_local(s * 0.06f, 1.2f, 2.0f);
  dl->AddRectFilled(ImVec2(cx - 0.20f * s, cy - 0.48f * s),
                    ImVec2(cx + 0.20f * s, cy - 0.06f * s), bg, 0.03f * s);
  dl->AddRect(ImVec2(cx - 0.20f * s, cy - 0.48f * s),
              ImVec2(cx + 0.20f * s, cy - 0.06f * s), col, 0.03f * s, 0, th);
  for (int k = 0; k < 3; k++) {
    float y = cy - 0.39f * s + (float)k * 0.095f * s;
    draw_line_s(dl, cx - 0.11f * s, y, cx + 0.11f * s, y, th * 0.7f, col);
  }
  dl->AddRectFilled(ImVec2(cx - 0.48f * s, cy - 0.11f * s),
                    ImVec2(cx + 0.48f * s, cy + 0.03f * s), col, 0.05f * s);
  dl->AddRectFilled(ImVec2(cx - 0.38f * s, cy + 0.02f * s),
                    ImVec2(cx + 0.38f * s, cy + 0.44f * s), col, 0.08f * s);
  dl->AddRectFilled(ImVec2(cx - 0.32f * s, cy + 0.08f * s),
                    ImVec2(cx + 0.32f * s, cy + 0.38f * s), bg, 0.045f * s);
  for (int row = 0; row < 2; row++) {
    for (int k = 0; k < 4; k++) {
      draw_circle_s(dl, cx - 0.20f * s + (float)k * 0.135f * s,
                    cy + 0.17f * s + (float)row * 0.11f * s, 0.032f * s, col);
    }
  }
  dl->AddCircle(ImVec2(cx + 0.47f * s, cy - 0.02f * s), 0.085f * s, col, 12,
                th);
}

static void draw_suit_spade_s(ImDrawList *dl, float cx, float cy, float s,
                              ImU32 col) {
  dl->AddTriangleFilled(ImVec2(cx, cy - 1.10f * s),
                        ImVec2(cx + 0.82f * s, cy + 0.14f * s),
                        ImVec2(cx - 0.82f * s, cy + 0.14f * s), col);
  draw_circle_s(dl, cx - 0.46f * s, cy + 0.10f * s, 0.46f * s, col);
  draw_circle_s(dl, cx + 0.46f * s, cy + 0.10f * s, 0.46f * s, col);
  dl->AddTriangleFilled(ImVec2(cx - 0.22f * s, cy + 0.28f * s),
                        ImVec2(cx + 0.22f * s, cy + 0.28f * s),
                        ImVec2(cx, cy + 0.98f * s), col);
}

static void draw_suit_heart_s(ImDrawList *dl, float cx, float cy, float s,
                              ImU32 col) {
  draw_circle_s(dl, cx - 0.42f * s, cy - 0.22f * s, 0.46f * s, col);
  draw_circle_s(dl, cx + 0.42f * s, cy - 0.22f * s, 0.46f * s, col);
  dl->AddTriangleFilled(ImVec2(cx - 0.86f * s, cy - 0.06f * s),
                        ImVec2(cx + 0.86f * s, cy - 0.06f * s),
                        ImVec2(cx, cy + 0.98f * s), col);
}

static void draw_suit_club_s(ImDrawList *dl, float cx, float cy, float s,
                             ImU32 col) {
  draw_circle_s(dl, cx, cy - 0.56f * s, 0.40f * s, col);
  draw_circle_s(dl, cx - 0.48f * s, cy + 0.12f * s, 0.40f * s, col);
  draw_circle_s(dl, cx + 0.48f * s, cy + 0.12f * s, 0.40f * s, col);
  dl->AddTriangleFilled(ImVec2(cx - 0.22f * s, cy + 0.26f * s),
                        ImVec2(cx + 0.22f * s, cy + 0.26f * s),
                        ImVec2(cx, cy + 0.98f * s), col);
}

static void draw_suit_diamond_s(ImDrawList *dl, float cx, float cy, float s,
                                ImU32 col) {
  ImVec2 pts[4] = {
    ImVec2(cx, cy - 1.08f * s), ImVec2(cx + 0.78f * s, cy),
    ImVec2(cx, cy + 1.08f * s), ImVec2(cx - 0.78f * s, cy)
  };
  dl->AddConvexPolyFilled(pts, 4, col);
}

static void draw_hazard_strip_s(ImDrawList *dl, float cx, float cy, float len,
                                float th, bool horizontal, float alpha) {
  ImU32 dark = col_rgba(11, 8, 8, (int)(0.95f * alpha * 255.0f));
  ImU32 red = col_rgba(201, 52, 52, (int)(0.95f * alpha * 255.0f));
  ImU32 border = col_rgba(53, 20, 20, (int)(0.92f * alpha * 255.0f));
  float half = len * 0.5f;
  if (horizontal) {
    dl->AddRectFilled(ImVec2(cx - half - 2.0f, cy - th * 0.5f - 1.0f),
                      ImVec2(cx + half + 2.0f, cy + th * 0.5f + 1.0f), dark);
    float step = th * 0.92f;
    for (float sx = -half - th; sx < half + th; sx += step) {
      float ax = sx, ay = cy + th * 0.5f;
      float bx = sx + th * 0.68f, by = cy - th * 0.5f;
      if (ax < -half) {
        float t = (-half - ax) / (bx - ax);
        ay = ay + (by - ay) * t;
        ax = -half;
      }
      if (bx > half) {
        float t = (half - ax) / (bx - ax);
        by = ay + (by - ay) * t;
        bx = half;
      }
      if (bx > ax + 0.1f) {
        draw_line_s(dl, cx + ax, ay, cx + bx, by,
                    clampf_local(th * 0.34f, 1.6f, 4.5f), red);
      }
    }
    dl->AddRect(ImVec2(cx - half - 2.0f, cy - th * 0.5f - 1.0f),
                ImVec2(cx + half + 2.0f, cy + th * 0.5f + 1.0f), border, 0, 0,
                1.0f);
  } else {
    dl->AddRectFilled(ImVec2(cx - th * 0.5f - 1.0f, cy - half - 2.0f),
                      ImVec2(cx + th * 0.5f + 1.0f, cy + half + 2.0f), dark);
    float step = th * 0.92f;
    for (float sy = -half - th; sy < half + th; sy += step) {
      float ax = cx + th * 0.5f, ay = sy;
      float bx = cx - th * 0.5f, by = sy + th * 0.68f;
      if (ay < -half) {
        float t = (-half - ay) / (by - ay);
        ax = ax + (bx - ax) * t;
        ay = -half;
      }
      if (by > half) {
        float t = (half - ay) / (by - ay);
        bx = ax + (bx - ax) * t;
        by = half;
      }
      if (by > ay + 0.1f) {
        draw_line_s(dl, ax, cy + ay, bx, cy + by,
                    clampf_local(th * 0.34f, 1.6f, 4.5f), red);
      }
    }
    dl->AddRect(ImVec2(cx - th * 0.5f - 1.0f, cy - half - 2.0f),
                ImVec2(cx + th * 0.5f + 1.0f, cy + half + 2.0f), border, 0, 0,
                1.0f);
  }
}

static void draw_door_map(const MapDraw &m, const EdDoor &d) {
  if (d.width <= 0.1f) return;
  float len = d.width * m.zoom;
  float th = clampf_local((d.thickness > 0.5f ? d.thickness : 8.0f) * m.zoom,
                          2.0f, 64.0f);
  ImVec2 c = ms(m, d.x, d.y);
  float cx = c.x, cy = c.y;
  if (d.mark == 8 /* DMARK_HAZARD */) {
    draw_hazard_strip_s(m.dl, cx, cy, len, th, d.horizontal, 1.0f);
    return;
  }
  float w = d.horizontal ? len : th;
  float h = d.horizontal ? th : len;
  float x = cx - w * 0.5f, y = cy - h * 0.5f;
  ImU32 border = col_rgba(10, 11, 13, 242);
  m.dl->AddRectFilled(ImVec2(x - 1.2f, y - 1.2f),
                      ImVec2(x + w + 1.2f, y + h + 1.2f), border);
  ImU32 fill;
  if (d.init_state == 0) fill = col_hex(0xecece0);
  else if (d.init_state == 1) fill = col_hex(0x721a1a);
  else fill = col_hex(0x1d327b);
  m.dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), fill);
  if (d.mark == 6 /* DMARK_SHUTTER */) {
    m.dl->AddRectFilled(ImVec2(x + 1.4f, y + 1.4f),
                        ImVec2(x + w - 1.4f, y + h - 1.4f),
                        col_rgba(98, 103, 104, 200));
    if (d.horizontal) {
      for (float tx = x + 5.0f; tx < x + w - 3.0f; tx += 6.0f) {
        m.dl->AddRectFilled(ImVec2(tx, y + 1.8f),
                            ImVec2(tx + 1.6f, y + h - 1.8f),
                            col_rgba(28, 31, 32, 205));
      }
    } else {
      for (float ty = y + 5.0f; ty < y + h - 3.0f; ty += 5.0f) {
        m.dl->AddRectFilled(ImVec2(x + 1.8f, ty),
                            ImVec2(x + w - 1.8f, ty + 1.6f),
                            col_rgba(28, 31, 32, 205));
      }
    }
    m.dl->AddRect(ImVec2(x - 1.2f, y - 1.2f),
                  ImVec2(x + w + 1.2f, y + h + 1.2f), col_rgba(36, 40, 42, 242),
                  0, 0, 2.2f);
  }
  if (d.mark == 9 /* DMARK_ELEC */ && d.init_state != 2) {
    int lines = 4;
    float span = len * 0.96f;
    float step = span / (float)(lines * 2);
    for (int i = -lines; i < lines + 1; i++) {
      float off = (float)i * step;
      if (d.horizontal) {
        draw_line_s(m.dl, cx + off - th * 0.75f, cy + th * 1.5f,
                    cx + off + th * 0.75f, cy - th * 1.5f,
                    1.4f, col_rgba(201, 52, 52, 240));
      } else {
        draw_line_s(m.dl, cx + th * 1.5f, cy + off - th * 0.75f,
                    cx - th * 1.5f, cy + off + th * 0.75f,
                    1.4f, col_rgba(201, 52, 52, 240));
      }
    }
  }
  if (d.mark == 7 /* DMARK_ONEWAY_BAR */) {
    // subtle one-way bar stripe across the door
    if (d.horizontal) {
      draw_line_s(m.dl, cx - w * 0.32f, cy, cx + w * 0.32f, cy,
                  clampf_local(h * 0.3f, 1.0f, 2.0f), col_rgba(14, 15, 18, 200));
    } else {
      draw_line_s(m.dl, cx, cy - h * 0.32f, cx, cy + h * 0.32f,
                  clampf_local(w * 0.3f, 1.0f, 2.0f), col_rgba(14, 15, 18, 200));
    }
  }
  if (d.mark == 5 /* DMARK_VAULT */) {
    float s = clampf_local(5.5f * m.zoom, 4.0f, 10.0f);
    ImU32 vc = col_hex(0xd0d0d2, 0.96f);
    draw_line_s(m.dl, cx - s * 1.1f, cy, cx + s * 0.5f, cy, 1.8f, vc);
    m.dl->AddTriangleFilled(ImVec2(cx + s * 1.25f, cy),
                            ImVec2(cx + s * 0.25f, cy - s * 0.65f),
                            ImVec2(cx + s * 0.25f, cy + s * 0.65f), vc);
  }
  if (d.mark >= 1 && d.mark <= 4) {
    float s = clampf_local(6.0f * m.zoom, 3.5f, 9.0f);
    ImU32 shadow = col_rgba(6, 7, 8, 235);
    ImU32 sc;
    switch (d.mark) {
      case 1: sc = col_hex(0x52c4eb); break;
      case 2: sc = col_hex(0xe84852); break;
      case 3: sc = col_hex(0x4ec968); break;
      default: sc = col_hex(0xe068b8); break;
    }
    // Draw small glyph slightly above the bar if bar is thin.
    float gy = cy;
    if (d.horizontal) gy = cy - h * 0.5f - s * 0.15f;
    if (d.mark == 1) {
      draw_suit_spade_s(m.dl, cx, gy, s * 1.15f, shadow);
      draw_suit_spade_s(m.dl, cx, gy, s, sc);
    } else if (d.mark == 2) {
      draw_suit_heart_s(m.dl, cx, gy, s * 1.15f, shadow);
      draw_suit_heart_s(m.dl, cx, gy, s, sc);
    } else if (d.mark == 3) {
      draw_suit_club_s(m.dl, cx, gy, s * 1.15f, shadow);
      draw_suit_club_s(m.dl, cx, gy, s, sc);
    } else {
      draw_suit_diamond_s(m.dl, cx, gy, s * 1.15f, shadow);
      draw_suit_diamond_s(m.dl, cx, gy, s, sc);
    }
  }
}

static void draw_window_map(const MapDraw &m, const EdWindow &w) {
  float len = clampf_local(24.0f * m.zoom, 7.0f, 70.0f);
  float thick = clampf_local(7.0f * m.zoom, 3.0f, 16.0f);
  float ww = w.horizontal ? len : thick;
  float hh = w.horizontal ? thick : len;
  ImVec2 c = ms(m, w.x, w.y);
  float x = c.x - ww * 0.5f, y = c.y - hh * 0.5f;
  ImU32 dark = col_rgba(8, 9, 10, 230);
  m.dl->AddRectFilled(ImVec2(x - 1.4f, y - 1.4f),
                      ImVec2(x + ww + 1.4f, y + hh + 1.4f), dark);
  if (w.boarded) {
    ImU32 wood = col_hex(0xb88c3a);
    ImU32 wood_hi = col_hex(0xd4a84e);
    ImU32 wood_dk = col_rgba(42, 30, 10, 240);
    m.dl->AddRectFilled(ImVec2(x, y), ImVec2(x + ww, y + hh), wood);
    float plank = clampf_local(std::min(ww, hh) * 0.34f, 2.0f, 5.0f);
    draw_line_s(m.dl, x + 1.5f, y + 1.5f, x + ww - 1.5f, y + hh - 1.5f,
                plank + 1.8f, wood_dk);
    draw_line_s(m.dl, x + ww - 1.5f, y + 1.5f, x + 1.5f, y + hh - 1.5f,
                plank + 1.8f, wood_dk);
    draw_line_s(m.dl, x + 1.5f, y + 1.5f, x + ww - 1.5f, y + hh - 1.5f,
                plank, wood_hi);
    draw_line_s(m.dl, x + ww - 1.5f, y + 1.5f, x + 1.5f, y + hh - 1.5f,
                plank, wood_hi);
    m.dl->AddRect(ImVec2(x, y), ImVec2(x + ww, y + hh), wood_hi, 0, 0, 1.4f);
  } else {
    m.dl->AddRectFilled(ImVec2(x, y), ImVec2(x + ww, y + hh),
                        col_rgba(11, 13, 14, 240));
    ImU32 frame_c = col_rgba(200, 202, 200, 240);
    m.dl->AddRect(ImVec2(x, y), ImVec2(x + ww, y + hh), frame_c, 0, 0,
                  clampf_local(1.6f * m.zoom, 1.2f, 2.4f));
    if (w.horizontal) {
      m.dl->AddRectFilled(ImVec2(c.x - 1.0f, y + 2.0f),
                          ImVec2(c.x + 1.0f, y + hh - 2.0f), frame_c);
    } else {
      m.dl->AddRectFilled(ImVec2(x + 2.0f, c.y - 1.0f),
                          ImVec2(x + ww - 2.0f, c.y + 1.0f), frame_c);
    }
  }
}

static void draw_stairs_map(const MapDraw &m, const EdStair &s) {
  ImVec2 p0 = ms(m, s.x0, s.y0);
  ImVec2 p1 = ms(m, s.x1, s.y1);
  float x0 = std::min(p0.x, p1.x), x1 = std::max(p0.x, p1.x);
  float y0 = std::min(p0.y, p1.y), y1 = std::max(p0.y, p1.y);
  float th = clampf_local(1.9f * m.zoom, 1.0f, 3.2f);
  uint32_t base = 0x5c5c53;
  auto draw_tread = [&](float along) {
    float fade;
    if (s.fade_dir > 0) fade = 1.0f - along * 0.88f;
    else if (s.fade_dir < 0) fade = 0.12f + along * 0.88f;
    else fade = 0.72f - along * 0.34f;
    fade = clampf_local(fade, 0.10f, 1.0f);
    if (s.vertical_run) {
      float y = y0 + along * (y1 - y0);
      draw_line_s(m.dl, x0, y, x1, y, th, col_hex(base, fade));
    } else {
      float x = x0 + along * (x1 - x0);
      draw_line_s(m.dl, x, y0, x, y1, th, col_hex(base, fade));
    }
  };
  if (s.is_landing) {
    m.dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1),
                        col_rgba(92, 92, 83, 60));
  } else if (s.step_size > 0.5f) {
    float span_px = s.vertical_run ? std::fabs(s.y1 - s.y0)
                                   : std::fabs(s.x1 - s.x0);
    int drawn = 0;
    if (span_px > 0.5f) {
      for (int i = 0; i < 256; i++) {
        float pos = ((float)i + 0.5f) * s.step_size;
        if (pos >= span_px + s.step_size * 0.25f) break;
        draw_tread(pos / span_px);
        drawn++;
      }
    }
    if (drawn == 0) draw_tread(0.5f);
  } else {
    int steps = s.step_count > 0 ? s.step_count : 12;
    for (int i = 0; i < steps; i++) {
      draw_tread(((float)i + 0.5f) / (float)steps);
    }
  }
  ImU32 rail = col_hex(base, 0.86f);
  float rth = clampf_local(2.2f * m.zoom, 1.25f, 3.0f);
  if (s.rail_l) draw_line_s(m.dl, x0, y0, x0, y1, rth, rail);
  if (s.rail_r) draw_line_s(m.dl, x1, y0, x1, y1, rth, rail);
  if (s.rail_t) draw_line_s(m.dl, x0, y0, x1, y0, rth, rail);
  if (s.rail_b) draw_line_s(m.dl, x0, y1, x1, y1, rth, rail);
}

static void draw_portal_map(const MapDraw &m, const EdPortal &p) {
  ImVec2 c = ms(m, p.x, p.y);
  float cx = c.x, cy = c.y;
  ImU32 dark = col_rgba(7, 8, 10, 235);
  ImU32 white = col_rgba(244, 244, 240, 245);
  if (p.kind == 0 /* ladder */) {
    float s = clampf_local(18.0f * m.zoom, 8.0f, 34.0f);
    float half_w = s * 0.42f;
    float top = cy - s * 0.72f, bot = cy + s * 0.72f;
    float th = clampf_local(1.7f * m.zoom, 1.2f, 2.8f);
    for (int side = -1; side <= 1; side += 2) {
      float rx = cx + (float)side * half_w;
      draw_line_s(m.dl, rx, top, rx, bot, th + 2.0f, dark);
      draw_line_s(m.dl, rx, top, rx, bot, th, white);
    }
    for (int k = 0; k < 4; k++) {
      float t = (float)(k + 1) / 5.0f;
      float ry = top + (bot - top) * t;
      draw_line_s(m.dl, cx - half_w, ry, cx + half_w, ry, th + 1.8f, dark);
      draw_line_s(m.dl, cx - half_w, ry, cx + half_w, ry, th, white);
    }
  } else if (p.kind == 1 /* elevator */) {
    float ww = std::max(8.0f, p.w * m.zoom);
    float hh = std::max(8.0f, p.h * m.zoom);
    float x0 = cx - ww * 0.5f, y0 = cy - hh * 0.5f;
    float x1 = cx + ww * 0.5f, y1 = cy + hh * 0.5f;
    m.dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1),
                        col_rgba(8, 12, 15, 185));
    float th = clampf_local(2.6f * m.zoom, 1.6f, 4.0f);
    ImU32 edge = col_rgba(224, 224, 212, 245);
    m.dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), edge, 0, 0, th);
    m.dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), edge, th * 0.85f);
    m.dl->AddLine(ImVec2(x1, y0), ImVec2(x0, y1), edge, th * 0.85f);
    // inner square accent
    float inset = std::min(ww, hh) * 0.12f;
    m.dl->AddRect(ImVec2(x0 + inset, y0 + inset),
                  ImVec2(x1 - inset, y1 - inset),
                  col_rgba(224, 224, 212, 150), 0, 0, th * 0.45f);
  } else {
    float r = clampf_local(14.0f * m.zoom, 7.0f, 26.0f);
    draw_circle_s(m.dl, cx, cy, r, col_rgba(6, 6, 8, 235));
    m.dl->AddCircle(ImVec2(cx, cy), r, white, 24, clampf_local(2.0f * m.zoom, 1.3f, 2.6f));
    float cth = clampf_local(1.8f * m.zoom, 1.2f, 2.4f);
    for (int k = 0; k < 3; k++) {
      float yy = cy - r * 0.34f + (float)k * r * 0.30f;
      float half = r * (0.48f - (float)k * 0.10f);
      draw_line_s(m.dl, cx - half, yy, cx + half, yy, cth, white);
    }
    draw_line_s(m.dl, cx - r * 0.28f, cy + r * 0.46f, cx, cy + r * 0.66f,
                cth, white);
    draw_line_s(m.dl, cx + r * 0.28f, cy + r * 0.46f, cx, cy + r * 0.66f,
                cth, white);
  }
}

static void draw_facility_map(const MapDraw &m, const EdFacility &f) {
  ImVec2 c = ms(m, f.x, f.y);
  float s = clampf_local(30.0f * m.zoom, 12.0f, 38.0f);
  ImU32 dark = col_rgba(7, 8, 10, 175);
  ImU32 ring = col_rgba(240, 240, 238, 66);
  draw_circle_s(m.dl, c.x, c.y, s * 0.70f, dark);
  m.dl->AddCircleFilled(ImVec2(c.x, c.y), s * 0.64f, col_rgba(244, 244, 240, 14),
                        24);
  m.dl->AddCircle(ImVec2(c.x, c.y), s * 0.66f, ring, 24, 1.2f);
  ImU32 col = col_rgba(244, 244, 240, 245);
  ImU32 bg = col_rgba(11, 11, 13, 230);
  if (f.type == 0) {
    draw_icon_item_box(m.dl, c.x, c.y, s * 0.86f, col, bg);
  } else {
    draw_icon_typewriter(m.dl, c.x, c.y, s * 0.86f, col, bg);
  }
}

static void draw_container_map(const MapDraw &m, const EdContainer &c) {
  ImVec2 p = ms(m, c.x, c.y);
  float ww = std::max(4.0f, c.w * m.zoom);
  float hh = std::max(4.0f, c.h * m.zoom);
  float x = p.x - ww * 0.5f, y = p.y - hh * 0.5f;
  bool locked = c.required_item != ITEM_NONE;
  ImU32 fill = c.initially_open ? col_rgba(22, 24, 26, 240)
                                : col_rgba(44, 48, 52, 245);
  ImU32 edge = c.initially_open ? col_rgba(82, 86, 90, 220)
                                : (locked ? col_rgba(184, 88, 72, 245)
                                          : col_rgba(140, 146, 152, 245));
  m.dl->AddRectFilled(ImVec2(x, y), ImVec2(x + ww, y + hh), fill);
  m.dl->AddRect(ImVec2(x, y), ImVec2(x + ww, y + hh), edge, 0, 0,
                clampf_local(1.5f * m.zoom, 1.0f, 2.2f));
  if (c.initially_open) return;
  // Kind glyph hints inside the box.
  ImU32 gc = edge;
  if (c.kind == 0 /* locker: split doors + handles */) {
    draw_line_s(m.dl, p.x, y + 1.5f, p.x, y + hh - 1.5f, 1.0f, gc);
    draw_line_s(m.dl, p.x - ww * 0.15f, p.y, p.x - ww * 0.06f, p.y, 1.2f, gc);
    draw_line_s(m.dl, p.x + ww * 0.06f, p.y, p.x + ww * 0.15f, p.y, 1.2f, gc);
  } else if (c.kind == 1 /* body locker: drawers */) {
    draw_line_s(m.dl, x + 1.5f, p.y, x + ww - 1.5f, p.y, 1.0f, gc);
    draw_line_s(m.dl, p.x - ww * 0.16f, p.y - hh * 0.24f,
                p.x + ww * 0.16f, p.y - hh * 0.24f, 1.1f, gc);
    draw_line_s(m.dl, p.x - ww * 0.16f, p.y + hh * 0.24f,
                p.x + ww * 0.16f, p.y + hh * 0.24f, 1.1f, gc);
  } else if (c.kind == 2 /* cabinet: 2x2 panels */) {
    draw_line_s(m.dl, p.x, y + 1.2f, p.x, y + hh - 1.2f, 0.9f, gc);
    draw_line_s(m.dl, x + 1.2f, p.y, x + ww - 1.2f, p.y, 0.9f, gc);
  } else if (c.kind == 3 /* trunk: lid line + latch */) {
    draw_line_s(m.dl, x + 1.2f, y + hh * 0.38f, x + ww - 1.2f,
                y + hh * 0.38f, 1.0f, gc);
    draw_circle_s(m.dl, p.x, y + hh * 0.38f, clampf_local(ww * 0.10f, 1.0f, 2.2f),
                  gc);
  } else if (c.kind == 4 /* bag: curved strap */ ) {
    draw_line_s(m.dl, x + ww * 0.2f, y + hh * 0.3f, x + ww * 0.8f,
                y + hh * 0.3f, 1.0f, gc);
    draw_line_s(m.dl, p.x, y + hh * 0.3f, p.x, y + hh * 0.7f, 1.0f, gc);
  } else {
    draw_line_s(m.dl, x + 1.0f, y + hh * 0.33f, x + ww - 1.0f,
                y + hh * 0.33f, 0.9f, gc);
    draw_line_s(m.dl, x + 1.0f, y + hh * 0.66f, x + ww - 1.0f,
                y + hh * 0.66f, 0.9f, gc);
  }
  float lw = clampf_local(ww * 0.34f, 2.0f, 9.0f);
  if (lw < 2.0f) lw = 2.0f;
  m.dl->AddRectFilled(ImVec2(p.x - lw * 0.5f, y + hh - 3.0f),
                      ImVec2(p.x + lw * 0.5f, y + hh - 1.5f), gc);
}

static void draw_puzzle_map(const MapDraw &m, const EdPuzzle &p) {
  ImVec2 c = ms(m, p.x, p.y);
  float r = clampf_local(11.0f * m.zoom, 5.0f, 20.0f);
  ImVec2 pts[4] = {
    ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y),
    ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y)
  };
  m.dl->AddConvexPolyFilled(pts, 4, col_rgba(6, 6, 8, 238));
  m.dl->AddPolyline(pts, 4, col_rgba(242, 242, 238, 245),
                    ImDrawFlags_Closed, clampf_local(1.8f * m.zoom, 1.2f, 2.6f));
  float bt = clampf_local(r * 0.18f, 1.2f, 2.6f);
  draw_line_s(m.dl, c.x, c.y - r * 0.52f, c.x, c.y + r * 0.16f, bt,
              col_rgba(244, 244, 240, 255));
  draw_circle_s(m.dl, c.x, c.y + r * 0.42f, clampf_local(r * 0.16f, 1.0f, 2.4f),
                col_rgba(244, 244, 240, 255));
}

static void draw_file_map(const MapDraw &m, const EdFile &f) {
  ImVec2 c = ms(m, f.x, f.y);
  float s = clampf_local(14.0f * m.zoom, 7.0f, 24.0f);
  float w = s * 0.72f, h = s * 0.94f;
  float x = c.x - w * 0.5f, y = c.y - h * 0.5f;
  ImU32 dark = col_rgba(7, 8, 9, 235);
  ImU32 paper = col_rgba(232, 230, 216, 245);
  ImU32 cut = col_rgba(150, 148, 136, 230);
  m.dl->AddRectFilled(ImVec2(x - 1.3f, y - 1.3f),
                      ImVec2(x + w + 1.3f, y + h + 1.3f), dark);
  m.dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), paper);
  m.dl->AddTriangleFilled(ImVec2(x + w * 0.62f, y),
                          ImVec2(x + w, y),
                          ImVec2(x + w, y + h * 0.28f), cut);
  float lt = clampf_local(s * 0.075f, 0.8f, 1.8f);
  for (int i = 0; i < 3; i++) {
    float yy = y + h * (0.42f + (float)i * 0.16f);
    draw_line_s(m.dl, x + w * 0.18f, yy, x + w * 0.80f, yy, lt,
                col_rgba(50, 50, 46, 220));
  }
}

static void draw_player_arrow_map(const MapDraw &m, const EdPlayerStart &ps) {
  float cx = m.ox + ps.x * m.zoom;
  float cy = m.oy + ps.y * m.zoom;
  float ang = ps.angle;
  float s = clampf_local(18.0f * m.zoom, 8.0f, 28.0f);
  float c = cosf(ang), sn = sinf(ang);
  auto rot = [&](float lx, float ly) -> ImVec2 {
    return ImVec2(cx + lx * c - ly * sn, cy + lx * sn + ly * c);
  };
  ImVec2 bl = rot(-s * 0.85f, -s * 0.78f);
  ImVec2 notch = rot(-s * 0.35f, 0.0f);
  ImVec2 br = rot(-s * 0.85f, s * 0.78f);
  ImVec2 t1 = rot(-s * 1.4f, 0.0f);
  // dark shadow / outline
  float os = 1.22f;
  ImVec2 otip = rot(s * 1.25f * os, 0.0f);
  ImVec2 obl = rot(-s * 0.85f * os, -s * 0.78f * os);
  ImVec2 onot = rot(-s * 0.35f * os, 0.0f);
  ImVec2 obr = rot(-s * 0.85f * os, s * 0.78f * os);
  ImU32 dark = col_rgba(18, 14, 7, 255);
  m.dl->AddTriangleFilled(otip, obl, onot, dark);
  m.dl->AddTriangleFilled(otip, onot, obr, dark);
  m.dl->AddTriangleFilled(otip, bl, notch, col_hex(0xf8df8c));
  m.dl->AddTriangleFilled(otip, notch, br, col_hex(0xcca644));
  // tail accent
  m.dl->AddLine(notch, t1, col_hex(0xcca644), clampf_local(2.0f * m.zoom, 1.2f, 3.0f));
}

/* ------------------------------------------------------------------ */
/* Overlay helpers                                                     */
/* ------------------------------------------------------------------ */

static ImU32 link_color(int kind, float a) {
  switch (kind) {
    case ELINK_UNLOCKS: return col_hex(0xf2c14e, a);
    case ELINK_CONTAINS: return col_hex(0x6fd67a, a);
    case ELINK_SOLVES: return col_hex(0xb98cff, a);
    case ELINK_TRIGGERS: return col_hex(0x4fd7e0, a);
    case ELINK_CONNECTS: return col_hex(0xff9640, a);
    case ELINK_COMBINES: return col_hex(0xff7cc2, a);
    case ELINK_REVEALS: return col_hex(0x38e89c, a);
    default: return col_hex(0xffffff, a);
  }
}

static void draw_arrow_head(ImDrawList *dl, const ImVec2 &a, const ImVec2 &b,
                            ImU32 col, float size) {
  float dx = b.x - a.x, dy = b.y - a.y;
  float len = sqrtf(dx * dx + dy * dy);
  if (len < 0.001f) return;
  dx /= len; dy /= len;
  float px = -dy, py = dx;
  ImVec2 p1(b.x - dx * size + px * size * 0.55f,
            b.y - dy * size + py * size * 0.55f);
  ImVec2 p2(b.x - dx * size - px * size * 0.55f,
            b.y - dy * size - py * size * 0.55f);
  dl->AddTriangleFilled(b, p1, p2, col);
}

static void draw_quad_bezier(ImDrawList *dl, const ImVec2 &a, const ImVec2 &b,
                             const ImVec2 &c, ImU32 col, float th,
                             bool dashed) {
  auto eval = [&](float t) -> ImVec2 {
    float u = 1.0f - t;
    return ImVec2(u * u * a.x + 2.0f * u * t * b.x + t * t * c.x,
                  u * u * a.y + 2.0f * u * t * b.y + t * t * c.y);
  };
  if (!dashed) {
    dl->AddBezierQuadratic(a, b, c, col, th, 20);
    return;
  }
  const int segs = 24;
  float dash = 0.55f;
  for (int i = 0; i < segs; i++) {
    float t0 = (float)i / (float)segs;
    float t1 = (float)(i + 1) / (float)segs;
    float fm = fmodf((float)i * 0.5f, 1.0f);
    if (fm > dash) continue;
    dl->AddLine(eval(t0), eval(t1), col, th);
  }
}

static void draw_pill(ImDrawList *dl, ImVec2 pos, const std::string &text,
                      ImU32 bg, ImU32 fg) {
  ImGuiIO &io = ImGui::GetIO();
  float fs = 13.0f;
  ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(fs, FLT_MAX, 0.0f, text.c_str());
  float pad_x = 5.0f, pad_y = 2.0f;
  ImVec2 p0(pos.x - ts.x * 0.5f - pad_x, pos.y - ts.y * 0.5f - pad_y);
  ImVec2 p1(pos.x + ts.x * 0.5f + pad_x, pos.y + ts.y * 0.5f + pad_y);
  dl->AddRectFilled(p0, p1, bg, 4.0f);
  dl->AddRect(p0, p1, fg, 4.0f, 0, 1.0f);
  dl->AddText(ImGui::GetFont(), fs,
              ImVec2(pos.x - ts.x * 0.5f, pos.y - ts.y * 0.5f), fg, text.c_str());
  (void)io;
}

static void draw_link_arrows(const MapDraw &m) {
  const EdApp &app = *m.app;
  if (!app.show_links) return;
  ImDrawList *dl = m.dl;
  uint32_t primary = app.selection.empty() ? 0 : app.selection.back();
  for (const auto &l : app.proj.links) {
    int f_from = -1, f_to = -1;
    if (!app.proj.find_obj_floor(l.from_uid, &f_from)) continue;
    if (!app.proj.find_obj_floor(l.to_uid, &f_to)) continue;
    Vec2 p_from, p_to;
    if (!app.proj.find_obj_pos(l.from_uid, &p_from)) continue;
    if (!app.proj.find_obj_pos(l.to_uid, &p_to)) continue;
    bool from_here = (f_from == app.cur_floor);
    bool to_here = (f_to == app.cur_floor);
    if (!from_here && !to_here) continue;
    bool selected = (primary != 0 &&
                     (l.from_uid == primary || l.to_uid == primary));
    float alpha = selected ? 1.0f : 0.72f;
    ImU32 col = link_color(l.kind, alpha);
    float th = selected ? 2.4f : 1.6f;

    if (from_here && to_here) {
      ImVec2 a = ms(m, p_from.x, p_from.y);
      ImVec2 b = ms(m, p_to.x, p_to.y);
      float dx = b.x - a.x, dy = b.y - a.y;
      float dist = sqrtf(dx * dx + dy * dy);
      if (dist < 1.0f) continue;
      float nx = -dy / dist, ny = dx / dist;
      float bend = clampf_local(dist * 0.16f, 8.0f, 46.0f);
      if (l.from_uid > l.to_uid) bend = -bend;
      ImVec2 mid((a.x + b.x) * 0.5f + nx * bend,
                 (a.y + b.y) * 0.5f + ny * bend);
      bool dashed = (l.kind == ELINK_CONNECTS);
      draw_quad_bezier(dl, a, mid, b, col, th, dashed);
      // arrow head tangent at end
      ImVec2 tan(b.x - mid.x, b.y - mid.y);
      draw_arrow_head(dl, mid, b, col, 8.0f + (selected ? 2.0f : 0.0f));
      (void)tan;
      if (l.kind == ELINK_CONNECTS) {
        const EdFloor *df = ed_floor_by_index(app.proj, f_to);
        std::string txt = std::string("-> ") + (df ? df->name : std::to_string(f_to));
        draw_pill(dl, ImVec2((a.x + 2.0f * mid.x + b.x) * 0.25f,
                             (a.y + 2.0f * mid.y + b.y) * 0.25f),
                  txt, col_rgba(24, 16, 8, 230), col);
      }
    } else if (from_here && !to_here) {
      ImVec2 a = ms(m, p_from.x, p_from.y);
      const EdFloor *df = ed_floor_by_index(app.proj, f_to);
      std::string txt = std::string("-> ") + (df ? df->name : std::to_string(f_to));
      ImVec2 b(a.x + 64.0f, a.y - 46.0f);
      ImVec2 mid((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f - 16.0f);
      draw_quad_bezier(dl, a, mid, b, col, th, true);
      draw_arrow_head(dl, mid, b, col, 8.0f);
      draw_pill(dl, b, txt, col_rgba(24, 16, 8, 230), col);
    } else {
      // target on current floor, source elsewhere
      ImVec2 b = ms(m, p_to.x, p_to.y);
      const EdFloor *sf = ed_floor_by_index(app.proj, f_from);
      std::string txt = (sf ? sf->name : std::to_string(f_from)) + " ->";
      ImVec2 a(b.x - 64.0f, b.y - 46.0f);
      ImVec2 mid((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f - 16.0f);
      draw_quad_bezier(dl, a, mid, b, col, th, true);
      draw_arrow_head(dl, mid, b, col, 8.0f);
      draw_pill(dl, a, txt, col_rgba(24, 16, 8, 230), col);
    }
  }
}

static void draw_room_label_map(const MapDraw &m, const EdRoom &r) {
  const EdApp &app = *m.app;
  if (r.label.empty() || !app.label_font) return;
  float base_sz = (r.label_size > 0.5f) ? r.label_size : 15.0f;
  float fs = clampf_local(base_sz * app.zoom * 1.15f, 8.0f, 96.0f);
  ImVec2 c = ms(m, r.label_x, r.label_y);
  std::vector<std::string> lines;
  {
    const std::string &src = r.label;
    size_t start = 0;
    while (start <= src.size()) {
      size_t nl = src.find('\n', start);
      if (nl == std::string::npos) {
        lines.push_back(src.substr(start));
        break;
      }
      lines.push_back(src.substr(start, nl - start));
      start = nl + 1;
      if (lines.size() > 8) break;
    }
  }
  if (lines.empty()) return;
  float line_h = fs * 1.06f;
  float top = c.y - line_h * (float)lines.size() * 0.5f;
  ImU32 shadow = col_rgba(8, 8, 10, 220);
  ImU32 mainc = col_hex(0xf5f5df, 1.0f);
  for (size_t i = 0; i < lines.size(); i++) {
    const std::string &ln = lines[i];
    if (ln.empty()) continue;
    ImVec2 sz = app.label_font->CalcTextSizeA(fs, FLT_MAX, 0.0f, ln.c_str());
    float x = c.x - sz.x * 0.5f;
    float y = top + (float)i * line_h;
    const float off = 1.15f;
    m.dl->AddText(app.label_font, fs, ImVec2(x - off, y), shadow, ln.c_str());
    m.dl->AddText(app.label_font, fs, ImVec2(x + off, y), shadow, ln.c_str());
    m.dl->AddText(app.label_font, fs, ImVec2(x, y - off), shadow, ln.c_str());
    m.dl->AddText(app.label_font, fs, ImVec2(x, y + off), shadow, ln.c_str());
    m.dl->AddText(app.label_font, fs, ImVec2(x, y), mainc, ln.c_str());
  }
}

static void draw_onion_floor(const MapDraw &m, const EdApp &app) {
  if (app.preview_mode || !app.onion_enabled) return;
  int of = app.onion_floor;
  if (of < 0 || of >= (int)app.proj.floors.size() || of == app.cur_floor) {
    return;
  }
  ImDrawList *dl = m.dl;
  float a = clampf_local(app.onion_opacity, 0.05f, 1.0f);
  const ImU32 room_fill = col_hex(0x38b8e0, 0.08f * a);
  const ImU32 room_edge = col_hex(0x48d8ff, 0.80f * a);
  const ImU32 wall_edge = col_hex(0x48d8ff, 0.85f * a);
  const ImU32 stair_edge = col_hex(0xffb84d, 0.90f * a);
  const ImU32 portal_edge = col_hex(0xffb84d, 0.92f * a);
  const ImU32 door_edge = col_hex(0xc890ff, 0.85f * a);
  const ImU32 soft_edge = col_hex(0xbfe9ff, 0.55f * a);

  /* Rooms: subtle tinted fill + crisp perimeter and hole outlines. */
  for (const auto &r : app.proj.rooms) {
    if (r.floor != of) continue;
    if (r.poly.size() >= 2 && !r.outline_only) {
      std::vector<Vec2> tris;
      triangulate_room(r, tris);
      for (size_t i = 0; i + 2 < tris.size(); i += 3) {
        dl->AddTriangleFilled(ms(m, tris[i].x, tris[i].y),
                              ms(m, tris[i + 1].x, tris[i + 1].y),
                              ms(m, tris[i + 2].x, tris[i + 2].y),
                              room_fill);
      }
    }
    std::vector<Vec2> flat;
    ed_room_flatten_poly(r, flat);
    draw_room_polyline(m, flat, room_edge, 1.5f);
    for (const auto &h : r.holes) {
      draw_room_polyline(m, h, room_edge, 1.5f);
    }
  }

  /* Standalone walls. */
  for (const auto &w : app.proj.walls) {
    if (w.floor != of || w.kind == EWALL_OPEN) continue;
    if (w.kind == EWALL_ARC) {
      ImVec2 p0 = ms(m, w.x0, w.y0);
      ImVec2 pc = ms(m, w.cx, w.cy);
      ImVec2 p1 = ms(m, w.x1, w.y1);
      dl->AddBezierQuadratic(p0, pc, p1, wall_edge, 1.5f, 28);
    } else {
      dl->AddLine(ms(m, w.x0, w.y0), ms(m, w.x1, w.y1), wall_edge, 1.5f);
    }
  }

  /* Stairs & landings: amber rails, treads and landing tint. */
  for (const auto &s : app.proj.stairs) {
    if (s.floor != of) continue;
    ImVec2 p0 = ms(m, s.x0, s.y0);
    ImVec2 p1 = ms(m, s.x1, s.y1);
    float x0 = std::min(p0.x, p1.x), x1 = std::max(p0.x, p1.x);
    float y0 = std::min(p0.y, p1.y), y1 = std::max(p0.y, p1.y);
    if (s.is_landing) {
      dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1),
                        col_hex(0xffb84d, 0.16f * a));
    } else {
      float tth = clampf_local(1.3f * m.zoom, 1.0f, 2.6f);
      auto draw_tread = [&](float along) {
        if (s.vertical_run) {
          float y = y0 + along * (y1 - y0);
          draw_line_s(dl, x0, y, x1, y, tth, stair_edge);
        } else {
          float x = x0 + along * (x1 - x0);
          draw_line_s(dl, x, y0, x, y1, tth, stair_edge);
        }
      };
      if (s.step_size > 0.5f) {
        float span = s.vertical_run ? std::fabs(s.y1 - s.y0)
                                    : std::fabs(s.x1 - s.x0);
        int drawn = 0;
        if (span > 0.5f) {
          for (int i = 0; i < 256; i++) {
            float pos = ((float)i + 0.5f) * s.step_size;
            if (pos >= span + s.step_size * 0.25f) break;
            draw_tread(pos / span);
            drawn++;
          }
        }
        if (drawn == 0) draw_tread(0.5f);
      } else {
        int steps = s.step_count > 0 ? s.step_count : 12;
        for (int i = 0; i < steps; i++) {
          draw_tread(((float)i + 0.5f) / (float)steps);
        }
      }
    }
    dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), stair_edge, 0.0f, 0, 1.5f);
    float rth = clampf_local(2.2f * m.zoom, 1.25f, 3.0f);
    if (s.rail_l) draw_line_s(dl, x0, y0, x0, y1, rth, stair_edge);
    if (s.rail_r) draw_line_s(dl, x1, y0, x1, y1, rth, stair_edge);
    if (s.rail_t) draw_line_s(dl, x0, y0, x1, y0, rth, stair_edge);
    if (s.rail_b) draw_line_s(dl, x0, y1, x1, y1, rth, stair_edge);
  }

  /* Portals: ladders, elevator shafts, secret passages. */
  for (const auto &p : app.proj.portals) {
    if (p.floor != of) continue;
    ImVec2 c = ms(m, p.x, p.y);
    float cx = c.x, cy = c.y;
    if (p.kind == 1) {
      float ww = std::max(8.0f, p.w * m.zoom);
      float hh = std::max(8.0f, p.h * m.zoom);
      float x0 = cx - ww * 0.5f, y0 = cy - hh * 0.5f;
      float x1 = cx + ww * 0.5f, y1 = cy + hh * 0.5f;
      dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1),
                        col_hex(0xffb84d, 0.10f * a));
      dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), portal_edge, 0.0f, 0,
                  1.8f);
      dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), portal_edge, 1.3f);
      dl->AddLine(ImVec2(x1, y0), ImVec2(x0, y1), portal_edge, 1.3f);
      float ch = clampf_local(4.5f * m.zoom, 3.5f, 8.0f);
      draw_line_s(dl, cx - ch, cy, cx + ch, cy, 1.4f, portal_edge);
      draw_line_s(dl, cx, cy - ch, cx, cy + ch, 1.4f, portal_edge);
      draw_circle_s(dl, cx, cy, clampf_local(2.2f * m.zoom, 2.0f, 4.0f),
                    portal_edge);
    } else if (p.kind == 0) {
      float s = clampf_local(18.0f * m.zoom, 8.0f, 34.0f);
      float half_w = s * 0.42f;
      float top = cy - s * 0.72f, bot = cy + s * 0.72f;
      float th = clampf_local(1.7f * m.zoom, 1.2f, 2.8f);
      for (int side = -1; side <= 1; side += 2) {
        float rx = cx + (float)side * half_w;
        draw_line_s(dl, rx, top, rx, bot, th, portal_edge);
      }
      for (int k = 0; k < 4; k++) {
        float t = (float)(k + 1) / 5.0f;
        float ry = top + (bot - top) * t;
        draw_line_s(dl, cx - half_w, ry, cx + half_w, ry, th, portal_edge);
      }
      draw_circle_s(dl, cx, cy, clampf_local(2.2f * m.zoom, 2.0f, 4.0f),
                    portal_edge);
    } else {
      float r = clampf_local(14.0f * m.zoom, 7.0f, 26.0f);
      dl->AddCircle(ImVec2(cx, cy), r, portal_edge, 24, 1.8f);
      draw_circle_s(dl, cx, cy, clampf_local(2.2f * m.zoom, 2.0f, 4.0f),
                    portal_edge);
    }
  }

  /* Doors & windows: soft violet bars. */
  for (const auto &d : app.proj.doors) {
    if (d.floor != of || d.width <= 0.1f) continue;
    float len = std::max(4.0f, d.width * m.zoom);
    float th = clampf_local(
        (d.thickness > 0.5f ? d.thickness : 8.0f) * m.zoom, 2.0f, 64.0f);
    float ww = d.horizontal ? len : th;
    float hh = d.horizontal ? th : len;
    ImVec2 c = ms(m, d.x, d.y);
    float x = c.x - ww * 0.5f, y = c.y - hh * 0.5f;
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + ww, y + hh),
                      col_hex(0xc890ff, 0.22f * a));
    dl->AddRect(ImVec2(x, y), ImVec2(x + ww, y + hh), door_edge, 0.0f, 0,
                1.5f);
  }
  for (const auto &w : app.proj.windows) {
    if (w.floor != of) continue;
    float len = clampf_local(24.0f * m.zoom, 7.0f, 70.0f);
    float th = clampf_local(7.0f * m.zoom, 3.0f, 16.0f);
    float ww = w.horizontal ? len : th;
    float hh = w.horizontal ? th : len;
    ImVec2 c = ms(m, w.x, w.y);
    float x = c.x - ww * 0.5f, y = c.y - hh * 0.5f;
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + ww, y + hh),
                      col_hex(0xc890ff, 0.22f * a));
    dl->AddRect(ImVec2(x, y), ImVec2(x + ww, y + hh), door_edge, 0.0f, 0,
                1.4f);
  }

  /* Containers, facilities, items, puzzles and files: subtle markers. */
  for (const auto &c : app.proj.containers) {
    if (c.floor != of) continue;
    ImVec2 p = ms(m, c.x, c.y);
    float ww = std::max(4.0f, c.w * m.zoom);
    float hh = std::max(4.0f, c.h * m.zoom);
    dl->AddRect(ImVec2(p.x - ww * 0.5f, p.y - hh * 0.5f),
                ImVec2(p.x + ww * 0.5f, p.y + hh * 0.5f), soft_edge, 0.0f, 0,
                1.2f);
  }
  for (const auto &f : app.proj.facilities) {
    if (f.floor != of) continue;
    ImVec2 c = ms(m, f.x, f.y);
    float r = clampf_local(15.0f * m.zoom, 7.0f, 22.0f);
    dl->AddCircle(c, r, soft_edge, 20, 1.2f);
    draw_circle_s(dl, c.x, c.y, 1.8f, soft_edge);
  }
  for (const auto &it : app.proj.items) {
    if (it.floor != of) continue;
    ImVec2 c = ms(m, it.x, it.y);
    float r = clampf_local(9.0f * m.zoom, 4.0f, 15.0f);
    ImVec2 pts[4] = { ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y),
                      ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y) };
    dl->AddPolyline(pts, 4, soft_edge, ImDrawFlags_Closed, 1.2f);
  }
  for (const auto &p : app.proj.puzzles) {
    if (p.floor != of) continue;
    ImVec2 c = ms(m, p.x, p.y);
    float r = clampf_local(11.0f * m.zoom, 5.0f, 18.0f);
    ImVec2 pts[4] = { ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y),
                      ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y) };
    dl->AddPolyline(pts, 4, soft_edge, ImDrawFlags_Closed, 1.2f);
    draw_circle_s(dl, c.x, c.y, 1.6f, soft_edge);
  }
  for (const auto &f : app.proj.files) {
    if (f.floor != of) continue;
    ImVec2 c = ms(m, f.x, f.y);
    float s = clampf_local(14.0f * m.zoom, 7.0f, 24.0f);
    float w = s * 0.72f, h = s * 0.94f;
    dl->AddRect(ImVec2(c.x - w * 0.5f, c.y - h * 0.5f),
                ImVec2(c.x + w * 0.5f, c.y + h * 0.5f), soft_edge, 0.0f, 0,
                1.2f);
  }

  /* Compact floor badge in the canvas top-left corner. */
  const EdFloor *onion_fl = ed_floor_by_index(app.proj, of);
  std::string flname = onion_fl ? onion_fl->name : std::to_string(of);
  if (flname == "UG Lower") flname = "UG Low";
  else if (flname == "UG Middle") flname = "UG Mid";
  else if (flname == "UG Upper") flname = "UG Up";
  std::string badge = std::string("Onion: ") + flname +
                      (app.onion_snap ? " (Snap ON)" : " (Snap OFF)");
  float fs = 13.0f;
  ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(fs, FLT_MAX, 0.0f,
                                               badge.c_str());
  float bw = ts.x + 12.0f;
  float bh = ts.y + 6.0f;
  draw_pill(dl, ImVec2(m.canvas_l + 12.0f + bw * 0.5f,
                       m.canvas_t + 12.0f + bh * 0.5f),
            badge, col_rgba(8, 22, 28, 224), col_hex(0x48d8ff, 0.92f));
}

static void draw_handle_square(ImDrawList *dl, ImVec2 p, ImU32 col) {
  const float r = 4.0f;
  dl->AddRectFilled(ImVec2(p.x - r, p.y - r), ImVec2(p.x + r, p.y + r),
                    col_rgba(12, 14, 16, 230));
  dl->AddRect(ImVec2(p.x - r, p.y - r), ImVec2(p.x + r, p.y + r), col, 0.0f,
              0, 1.6f);
}

static void draw_handle_diamond(ImDrawList *dl, ImVec2 p, float r,
                                ImU32 fill, ImU32 line, float th) {
  ImVec2 pts[4] = {
    ImVec2(p.x, p.y - r), ImVec2(p.x + r, p.y),
    ImVec2(p.x, p.y + r), ImVec2(p.x - r, p.y)
  };
  if (fill != 0) dl->AddConvexPolyFilled(pts, 4, fill);
  if (line != 0) dl->AddPolyline(pts, 4, line, ImDrawFlags_Closed, th);
}

static void draw_handles_and_selection(const MapDraw &m) {
  const EdApp &app = *m.app;
  if (app.preview_mode) return;
  ImDrawList *dl = m.dl;
  for (uint32_t uid : app.selection) {
    if (uid == ED_UID_PLAYER_START) {
      if (app.proj.player_start.floor != app.cur_floor) continue;
      ImVec2 p = ms(m, app.proj.player_start.x, app.proj.player_start.y);
      dl->AddCircle(p, 16.0f, col_rgba(90, 214, 255, 230), 20, 2.0f);
      float ang = app.proj.player_start.angle;
      ImVec2 tip = ImVec2(p.x + cosf(ang) * 28.0f,
                          p.y + sinf(ang) * 28.0f);
      dl->AddLine(p, tip, col_rgba(90, 214, 255, 230), 2.0f);
      draw_circle_s(dl, tip.x, tip.y, 4.5f, col_rgba(90, 214, 255, 255));
      continue;
    }
    int kind = app.proj.find_obj_kind(uid);
    ImU32 hl = col_rgba(88, 216, 255, 245);
    if (kind == OBJ_ROOM) {
      for (const auto &r : app.proj.rooms) {
        if (r.uid != uid) continue;
        std::vector<Vec2> flat;
        ed_room_flatten_poly(r, flat);
        draw_room_polyline(m, flat, hl, 2.4f);
        for (const auto &h : r.holes) draw_room_polyline(m, h, hl, 1.6f);
        break;
      }
    } else if (kind == OBJ_WALL) {
      for (const auto &w : app.proj.walls) {
        if (w.uid != uid) continue;
        if (w.kind == EWALL_ARC) {
          ImVec2 p0 = ms(m, w.x0, w.y0), p1 = ms(m, w.cx, w.cy),
                 p2 = ms(m, w.x1, w.y1);
          dl->AddBezierQuadratic(p0, p1, p2, hl, 2.6f, 20);
        } else {
          draw_line_s(dl, ms(m, w.x0, w.y0).x, ms(m, w.x0, w.y0).y,
                      ms(m, w.x1, w.y1).x, ms(m, w.x1, w.y1).y, 2.6f, hl);
        }
        break;
      }
    } else if (kind == OBJ_DOOR) {
      for (const auto &d : app.proj.doors) {
        if (d.uid != uid) continue;
        ImVec2 c = ms(m, d.x, d.y);
        float l = std::max(8.0f, d.width * m.zoom) * 0.5f + 4.0f;
        float th = clampf_local(
            (d.thickness > 0.5f ? d.thickness : 8.0f) * m.zoom, 2.0f, 64.0f);
        float t = th * 0.5f + 4.0f;
        if (d.horizontal) dl->AddRect(ImVec2(c.x - l, c.y - t), ImVec2(c.x + l, c.y + t), hl, 2.0f, 0, 1.8f);
        else dl->AddRect(ImVec2(c.x - t, c.y - l), ImVec2(c.x + t, c.y + l), hl, 2.0f, 0, 1.8f);
        break;
      }
    } else if (kind == OBJ_WINDOW) {
      for (const auto &w : app.proj.windows) {
        if (w.uid != uid) continue;
        ImVec2 c = ms(m, w.x, w.y);
        dl->AddCircle(c, 10.0f, hl, 16, 1.8f);
        break;
      }
    } else if (kind == OBJ_STAIR) {
      for (const auto &s : app.proj.stairs) {
        if (s.uid != uid) continue;
        ImVec2 a = ms(m, s.x0, s.y0), b = ms(m, s.x1, s.y1);
        dl->AddRect(ImVec2(std::min(a.x, b.x), std::min(a.y, b.y)),
                    ImVec2(std::max(a.x, b.x), std::max(a.y, b.y)), hl, 0, 0, 2.0f);
        break;
      }
    } else if (kind == OBJ_PORTAL) {
      for (const auto &p : app.proj.portals) {
        if (p.uid != uid) continue;
        if (p.kind == 1) {
          ImVec2 c = ms(m, p.x, p.y);
          float w = std::max(8.0f, p.w * m.zoom), h = std::max(8.0f, p.h * m.zoom);
          dl->AddRect(ImVec2(c.x - w * 0.5f, c.y - h * 0.5f),
                      ImVec2(c.x + w * 0.5f, c.y + h * 0.5f), hl, 0, 0, 2.0f);
        } else {
          ImVec2 c = ms(m, p.x, p.y);
          dl->AddCircle(c, 14.0f, hl, 18, 1.8f);
        }
        break;
      }
    } else if (kind == OBJ_CONTAINER) {
      for (const auto &c : app.proj.containers) {
        if (c.uid != uid) continue;
        ImVec2 p = ms(m, c.x, c.y);
        float w = std::max(4.0f, c.w * m.zoom), h = std::max(4.0f, c.h * m.zoom);
        dl->AddRect(ImVec2(p.x - w * 0.5f, p.y - h * 0.5f),
                    ImVec2(p.x + w * 0.5f, p.y + h * 0.5f), hl, 0, 0, 1.8f);
        break;
      }
    } else if (kind == OBJ_FACILITY) {
      for (const auto &f : app.proj.facilities) {
        if (f.uid != uid) continue;
        ImVec2 c = ms(m, f.x, f.y);
        dl->AddCircle(c, 15.0f, hl, 20, 1.8f);
        break;
      }
    } else if (kind == OBJ_PUZZLE) {
      for (const auto &p : app.proj.puzzles) {
        if (p.uid != uid) continue;
        ImVec2 c = ms(m, p.x, p.y);
        dl->AddCircle(c, 13.0f, hl, 18, 1.8f);
        break;
      }
    } else if (kind == OBJ_ITEM) {
      for (const auto &it : app.proj.items) {
        if (it.uid != uid) continue;
        ImVec2 c = ms(m, it.x, it.y);
        dl->AddCircle(c, 11.0f, hl, 16, 1.8f);
        break;
      }
    } else if (kind == OBJ_FILE) {
      for (const auto &f : app.proj.files) {
        if (f.uid != uid) continue;
        ImVec2 c = ms(m, f.x, f.y);
        dl->AddCircle(c, 11.0f, hl, 16, 1.8f);
        break;
      }
    }
  }

  /* Handles for primary selection */
  if (app.selection.empty()) return;
  uint32_t uid = app.selection.back();
  if (uid == ED_UID_PLAYER_START) return;
  int kind = app.proj.find_obj_kind(uid);
  ImU32 hc = col_rgba(96, 224, 255, 255);
  if (kind == OBJ_ROOM) {
    for (const auto &r : app.proj.rooms) {
      if (r.uid != uid) continue;
      for (const auto &p : r.poly) draw_handle_square(dl, ms(m, p.x, p.y), hc);
      size_t n = r.poly.size();
      for (size_t i = 0; i < n; i++) {
        const Vec2 &a = r.poly[i];
        const Vec2 &b = r.poly[(i + 1) % n];
        bool active = i < r.poly_curves.size() && r.poly_curves[i].active;
        if (active) {
          ImVec2 pa = ms(m, a.x, a.y);
          ImVec2 pb = ms(m, b.x, b.y);
          ImVec2 pc = ms(m, r.poly_curves[i].cx, r.poly_curves[i].cy);
          ImU32 tan = col_rgba(255, 190, 70, 135);
          draw_dashed_line_s(dl, pa, pc, tan, 1.0f, 5.0f, 4.0f);
          draw_dashed_line_s(dl, pc, pb, tan, 1.0f, 5.0f, 4.0f);
          draw_handle_diamond(dl, pc, 5.2f, col_rgba(40, 28, 8, 235),
                              col_rgba(255, 190, 70, 255), 1.8f);
        } else {
          ImVec2 pm = ms(m, (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
          draw_handle_diamond(dl, pm, 3.6f, 0, col_rgba(190, 214, 218, 150),
                              1.2f);
        }
      }
      break;
    }
  } else if (kind == OBJ_WALL) {
    for (const auto &w : app.proj.walls) {
      if (w.uid != uid) continue;
      draw_handle_square(dl, ms(m, w.x0, w.y0), hc);
      draw_handle_square(dl, ms(m, w.x1, w.y1), hc);
      if (w.kind == EWALL_ARC) {
        ImVec2 c = ms(m, w.cx, w.cy);
        dl->AddCircle(c, 4.5f, col_rgba(255, 200, 80, 255), 12, 1.8f);
      }
      break;
    }
  } else if (kind == OBJ_STAIR) {
    for (const auto &s : app.proj.stairs) {
      if (s.uid != uid) continue;
      draw_handle_square(dl, ms(m, s.x0, s.y0), hc);
      draw_handle_square(dl, ms(m, s.x1, s.y0), hc);
      draw_handle_square(dl, ms(m, s.x1, s.y1), hc);
      draw_handle_square(dl, ms(m, s.x0, s.y1), hc);
      break;
    }
  } else if (kind == OBJ_PORTAL) {
    for (const auto &p : app.proj.portals) {
      if (p.uid != uid) continue;
      if (p.kind == 1) {
        ImVec2 c = ms(m, p.x, p.y);
        float w = std::max(8.0f, p.w * m.zoom) * 0.5f;
        float h = std::max(8.0f, p.h * m.zoom) * 0.5f;
        draw_handle_square(dl, ImVec2(c.x - w, c.y - h), hc);
        draw_handle_square(dl, ImVec2(c.x + w, c.y - h), hc);
        draw_handle_square(dl, ImVec2(c.x + w, c.y + h), hc);
        draw_handle_square(dl, ImVec2(c.x - w, c.y + h), hc);
      }
      break;
    }
  } else if (kind == OBJ_CONTAINER) {
    for (const auto &c : app.proj.containers) {
      if (c.uid != uid) continue;
      ImVec2 p = ms(m, c.x, c.y);
      float w = std::max(4.0f, c.w * m.zoom) * 0.5f;
      float h = std::max(4.0f, c.h * m.zoom) * 0.5f;
      draw_handle_square(dl, ImVec2(p.x - w, p.y - h), hc);
      draw_handle_square(dl, ImVec2(p.x + w, p.y - h), hc);
      draw_handle_square(dl, ImVec2(p.x + w, p.y + h), hc);
      draw_handle_square(dl, ImVec2(p.x - w, p.y + h), hc);
      break;
    }
  }
}

static void draw_ghosts(const MapDraw &m) {
  const EdApp &app = *m.app;
  if (app.preview_mode) return;
  ImDrawList *dl = m.dl;
  bool multi_point = app.tool == TOOL_ROOM_POLY;
  bool wall_poly = app.tool == TOOL_WALL && app.wall_kind != EWALL_ARC;
  bool wall_arc = app.tool == TOOL_WALL && app.wall_kind == EWALL_ARC;

  if (app.draft_has_rect && (app.tool == TOOL_ROOM_RECT || app.tool == TOOL_STAIR)) {
    ImVec2 a = ms(m, app.draft_rect_a.x, app.draft_rect_a.y);
    ImVec2 b = ms(m, app.draft_rect_b.x, app.draft_rect_b.y);
    float x0 = std::min(a.x, b.x), y0 = std::min(a.y, b.y);
    float x1 = std::max(a.x, b.x), y1 = std::max(a.y, b.y);
    if (app.tool == TOOL_ROOM_RECT) {
      dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1),
                        col_rgba(60, 150, 190, 60));
      dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1),
                  col_rgba(120, 214, 255, 235), 0, 0, 2.0f);
    } else {
      dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1),
                        col_rgba(92, 92, 83, 70));
      dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1),
                  col_rgba(232, 232, 220, 230), 0, 0, 1.8f);
      auto ghost_tread = [&](float along) {
        float fade;
        if (app.stair_fade_dir > 0) fade = 1.0f - along * 0.88f;
        else if (app.stair_fade_dir < 0) fade = 0.12f + along * 0.88f;
        else fade = 0.72f - along * 0.34f;
        fade = clampf_local(fade, 0.10f, 1.0f);
        int alpha = (int)(clampf_local(0.42f + 0.58f * fade, 0.0f, 1.0f) *
                          155.0f);
        if (app.stair_vertical) {
          float y = y0 + (y1 - y0) * along;
          draw_line_s(dl, x0, y, x1, y, 1.0f, col_rgba(210, 210, 200, alpha));
        } else {
          float x = x0 + (x1 - x0) * along;
          draw_line_s(dl, x, y0, x, y1, 1.0f, col_rgba(210, 210, 200, alpha));
        }
      };
      if (app.stair_step_size > 0.5f) {
        float span_px = app.stair_vertical
                            ? std::fabs(app.draft_rect_b.y - app.draft_rect_a.y)
                            : std::fabs(app.draft_rect_b.x - app.draft_rect_a.x);
        int drawn = 0;
        if (span_px > 0.5f) {
          for (int i = 0; i < 256; i++) {
            float pos = ((float)i + 0.5f) * app.stair_step_size;
            if (pos >= span_px + app.stair_step_size * 0.25f) break;
            ghost_tread(pos / span_px);
            drawn++;
          }
        }
        if (drawn == 0) ghost_tread(0.5f);
      } else {
        int steps = app.stair_steps > 0 ? app.stair_steps : 12;
        for (int i = 1; i < steps; i++) {
          ghost_tread((float)i / (float)steps);
        }
      }
      if (app.stair_auto_join) {
        float sx0 = std::min(app.draft_rect_a.x, app.draft_rect_b.x);
        float sx1 = std::max(app.draft_rect_a.x, app.draft_rect_b.x);
        float sy0 = std::min(app.draft_rect_a.y, app.draft_rect_b.y);
        float sy1 = std::max(app.draft_rect_a.y, app.draft_rect_b.y);
        for (const auto &os : app.proj.stairs) {
          if (os.floor != app.cur_floor || os.is_landing) continue;
          if (os.vertical_run == app.stair_vertical) continue;
          float ox0 = std::min(os.x0, os.x1);
          float ox1 = std::max(os.x0, os.x1);
          float oy0 = std::min(os.y0, os.y1);
          float oy1 = std::max(os.y0, os.y1);
          float ix0 = std::max(sx0, ox0);
          float ix1 = std::min(sx1, ox1);
          float iy0 = std::max(sy0, oy0);
          float iy1 = std::min(sy1, oy1);
          if (ix1 - ix0 < 4.0f || iy1 - iy0 < 4.0f) continue;
          ImVec2 qa = ms(m, ix0, iy0);
          ImVec2 qb = ms(m, ix1, iy1);
          dl->AddRectFilled(qa, qb, col_rgba(255, 205, 70, 85));
          dl->AddRect(qa, qb, col_rgba(110, 235, 255, 255), 0.0f, 0, 2.0f);
          draw_pill(dl, ImVec2((qa.x + qb.x) * 0.5f, (qa.y + qb.y) * 0.5f),
                    "Landing", col_rgba(20, 36, 42, 232),
                    col_rgba(130, 238, 255, 255));
        }
      }
    }
  }

  if (multi_point && (!app.draft_pts.empty() || app.cursor_in_canvas)) {
    ImU32 col = col_rgba(120, 214, 255, 230);
    ImU32 curve_col = col_rgba(255, 196, 72, 240);
    if (!app.draft_pts.empty()) {
      for (size_t i = 0; i + 1 < app.draft_pts.size(); i++) {
        Vec2 p0 = app.draft_pts[i];
        Vec2 p1 = app.draft_pts[i + 1];
        bool curved =
            i < app.draft_curves.size() && app.draft_curves[i].active;
        if (curved) {
          ImVec2 a = ms(m, p0.x, p0.y);
          ImVec2 c = ms(m, app.draft_curves[i].cx, app.draft_curves[i].cy);
          ImVec2 b = ms(m, p1.x, p1.y);
          dl->AddBezierQuadratic(a, c, b, curve_col, 2.2f, 24);
          dl->AddLine(a, c, col_rgba(255, 210, 110, 105), 1.0f);
          dl->AddLine(c, b, col_rgba(255, 210, 110, 105), 1.0f);
          draw_handle_diamond(dl, c, 4.2f, col_rgba(40, 28, 8, 225),
                              curve_col, 1.5f);
        } else {
          dl->AddLine(ms(m, p0.x, p0.y), ms(m, p1.x, p1.y), col, 2.0f);
        }
      }
      ImVec2 last = ms(m, app.draft_pts.back().x, app.draft_pts.back().y);
      if (app.draft_awaiting_ctrl) {
        ImVec2 endp = ms(m, app.draft_curve_end.x, app.draft_curve_end.y);
        ImVec2 ctrl = ms(m, app.snap_pos.x, app.snap_pos.y);
        dl->AddBezierQuadratic(last, ctrl, endp, curve_col, 2.2f, 24);
        dl->AddLine(last, ctrl, col_rgba(255, 210, 110, 150), 1.1f);
        dl->AddLine(ctrl, endp, col_rgba(255, 210, 110, 150), 1.1f);
        dl->AddCircle(ctrl, 4.5f, col_rgba(255, 200, 80, 255), 12, 1.8f);
        dl->AddCircle(endp, 5.0f, col_rgba(120, 255, 150, 225), 12, 1.5f);
      } else if (app.cursor_in_canvas) {
        ImVec2 cur = ms(m, app.snap_pos.x, app.snap_pos.y);
        dl->AddLine(last, cur, col, 2.0f);
      }
      if (app.draft_pts.size() >= 2 && app.cursor_in_canvas &&
          !app.draft_awaiting_ctrl) {
        ImVec2 first = ms(m, app.draft_pts[0].x, app.draft_pts[0].y);
        dl->AddLine(last, first, col_rgba(120, 214, 255, 105), 1.2f);
      }
      ImVec2 first = ms(m, app.draft_pts[0].x, app.draft_pts[0].y);
      if (app.draft_pts.size() >= 2) {
        dl->AddCircle(first, 6.0f, col_rgba(120, 255, 150, 235), 14, 2.0f);
      }
      dl->AddCircleFilled(first, 4.0f, col_rgba(120, 214, 255, 245));
    }
  }

  if (wall_poly && (!app.draft_pts.empty() || app.cursor_in_canvas)) {
    std::vector<ImVec2> pts;
    for (const auto &p : app.draft_pts) pts.push_back(ms(m, p.x, p.y));
    if (app.cursor_in_canvas) pts.push_back(ms(m, app.snap_pos.x, app.snap_pos.y));
    if (app.wall_kind == EWALL_OPEN) {
      ImU32 col = IM_COL32(72, 210, 224, 215);
      float th = std::max(1.25f, 1.8f * app.zoom);
      for (size_t i = 0; i + 1 < pts.size(); i++) {
        draw_dashed_line_s(dl, pts[i], pts[i + 1], col, th, 8.0f, 6.0f);
      }
      for (const auto &p : app.draft_pts) {
        ImVec2 s = ms(m, p.x, p.y);
        draw_circle_s(dl, s.x, s.y, 2.5f, col);
      }
    } else {
      ImU32 col = col_rgba(242, 226, 170, 235);
      draw_polyline_points(dl, pts, col, std::max(1.6f, 2.0f * app.zoom), false);
      for (const auto &p : app.draft_pts) {
        ImVec2 s = ms(m, p.x, p.y);
        dl->AddCircleFilled(s, 3.2f, col);
      }
    }
  }

  if (wall_arc) {
    ImU32 col = col_rgba(242, 226, 170, 235);
    if (app.draft_pts.size() == 1 && app.cursor_in_canvas) {
      dl->AddLine(ms(m, app.draft_pts[0].x, app.draft_pts[0].y),
                  ms(m, app.snap_pos.x, app.snap_pos.y), col, 2.0f);
    } else if (app.draft_pts.size() >= 2) {
      ImVec2 p0 = ms(m, app.draft_pts[0].x, app.draft_pts[0].y);
      ImVec2 p2 = ms(m, app.draft_pts[1].x, app.draft_pts[1].y);
      ImVec2 p1 = app.cursor_in_canvas
                      ? ms(m, app.snap_pos.x, app.snap_pos.y)
                      : ms(m, (app.draft_pts[0].x + app.draft_pts[1].x) * 0.5f,
                           (app.draft_pts[0].y + app.draft_pts[1].y) * 0.5f);
      dl->AddBezierQuadratic(p0, p1, p2, col, 2.2f, 24);
      dl->AddLine(p0, p1, col_rgba(255, 210, 110, 130), 1.0f);
      dl->AddLine(p1, p2, col_rgba(255, 210, 110, 130), 1.0f);
      dl->AddCircle(p1, 4.0f, col_rgba(255, 200, 80, 255), 12, 1.6f);
    }
  }

  if (app.tool == TOOL_DOOR && app.door_ghost_valid) {
    ImVec2 c = ms(m, app.door_ghost_pos.x, app.door_ghost_pos.y);
    float len = std::max(8.0f, app.door_width * app.zoom);
    float th = clampf_local(
        (app.door_thickness > 0.5f ? app.door_thickness : 8.0f) * app.zoom,
        2.0f, 64.0f);
    ImU32 gcol = col_rgba(236, 236, 224, 170);
    if (app.door_init_state == 1) gcol = col_rgba(190, 70, 70, 200);
    else if (app.door_init_state == 2) gcol = col_rgba(70, 100, 190, 200);
    if (app.door_ghost_horizontal) {
      dl->AddRectFilled(ImVec2(c.x - len * 0.5f, c.y - th * 0.5f),
                        ImVec2(c.x + len * 0.5f, c.y + th * 0.5f), gcol);
    } else {
      dl->AddRectFilled(ImVec2(c.x - th * 0.5f, c.y - len * 0.5f),
                        ImVec2(c.x + th * 0.5f, c.y + len * 0.5f), gcol);
    }
  }

  if (app.tool == TOOL_PLAYER_START && app.cursor_in_canvas) {
    ImVec2 c = ms(m, app.snap_pos.x, app.snap_pos.y);
    dl->AddCircle(c, 11.0f, col_rgba(242, 210, 80, 210), 20, 1.8f);
    dl->AddLine(c, ImVec2(c.x + 26.0f, c.y), col_rgba(242, 210, 80, 230), 2.0f);
  }

  if (app.tool == TOOL_ITEM && app.cursor_in_canvas) {
    ImVec2 c = ms(m, app.snap_pos.x, app.snap_pos.y);
    float sz = clampf_local(18.0f * app.zoom, 6.0f, 28.0f);
    draw_item_shape_icon(dl, app.item_sel, c.x, c.y, sz, 0.72f);
  }

  if (app.tool == TOOL_CONTAINER && app.cursor_in_canvas) {
    ImVec2 c = ms(m, app.snap_pos.x, app.snap_pos.y);
    dl->AddRect(ImVec2(c.x - 5.0f, c.y - 5.0f), ImVec2(c.x + 5.0f, c.y + 5.0f),
                col_rgba(180, 190, 200, 190), 0, 0, 1.4f);
  }

  if (app.tool == TOOL_PUZZLE && app.cursor_in_canvas) {
    ImVec2 c = ms(m, app.snap_pos.x, app.snap_pos.y);
    float r = clampf_local(11.0f * app.zoom, 5.0f, 18.0f);
    ImVec2 pts[4] = { ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y),
                      ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y) };
    dl->AddPolyline(pts, 4, col_rgba(242, 226, 120, 220),
                    ImDrawFlags_Closed, 1.6f);
  }

  if (app.tool == TOOL_PORTAL && app.cursor_in_canvas) {
    ImVec2 c = ms(m, app.snap_pos.x, app.snap_pos.y);
    dl->AddCircle(c, 12.0f, col_rgba(232, 232, 224, 210), 16, 1.5f);
  }

  if (app.tool == TOOL_FACILITY && app.cursor_in_canvas) {
    ImVec2 c = ms(m, app.snap_pos.x, app.snap_pos.y);
    dl->AddCircle(c, 11.0f, col_rgba(232, 232, 224, 210), 18, 1.5f);
  }

  if (app.link_drag_active) {
    Vec2 from;
    if (app.proj.find_obj_pos(app.link_drag_from, &from)) {
      ImVec2 a = ms(m, from.x, from.y);
      ImVec2 b = ms(m, app.link_drag_to.x, app.link_drag_to.y);
      ImU32 col = link_color(app.link_kind, 0.95f);
      float dx = b.x - a.x, dy = b.y - a.y;
      float dist = sqrtf(dx * dx + dy * dy);
      ImVec2 mid(a.x + dx * 0.5f - dy / std::max(dist, 1.0f) * 22.0f,
                 a.y + dy * 0.5f + dx / std::max(dist, 1.0f) * 22.0f);
      draw_quad_bezier(dl, a, mid, b, col, 2.0f, false);
      draw_arrow_head(dl, mid, b, col, 9.0f);
    }
  }

  if (app.marquee_active) {
    ImVec2 a = ms(m, app.marquee_a.x, app.marquee_a.y);
    ImVec2 b = ms(m, app.marquee_b.x, app.marquee_b.y);
    float x0 = std::min(a.x, b.x);
    float y0 = std::min(a.y, b.y);
    float x1 = std::max(a.x, b.x);
    float y1 = std::max(a.y, b.y);
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1),
                      col_rgba(80, 160, 220, 40));
    dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1),
                col_rgba(110, 200, 255, 200), 0, 0, 1.4f);
  }

  if (!app.preview_mode && app.cursor_in_canvas) {
    const ImU32 guide_soft = col_hex(0x40e0ff, 0.16f);
    const ImU32 guide_main = col_hex(0x40e0ff, 200.0f / 255.0f);
    const ImU32 guide_hot = col_hex(0x40e0ff, 0.96f);
    if (app.guide_x_active) {
      ImVec2 ref = ms(m, app.guide_x_ref.x, app.guide_x_ref.y);
      ImVec2 snap = ms(m, app.snap_pos.x, app.snap_pos.y);
      float gx = ms(m, app.guide_x, 0.0f).x;
      draw_dashed_line_s(dl, ImVec2(gx, m.canvas_t),
                         ImVec2(gx, m.canvas_b), guide_soft, 1.0f, 8.0f, 6.0f);
      float y0 = std::min(ref.y, snap.y) - 48.0f;
      float y1 = std::max(ref.y, snap.y) + 48.0f;
      draw_dashed_line_s(dl, ImVec2(gx, y0), ImVec2(gx, y1), guide_main,
                         1.25f, 6.0f, 4.0f);
      if (std::fabs(ref.y - snap.y) > 0.5f) {
        dl->AddLine(ImVec2(gx, std::min(ref.y, snap.y)),
                    ImVec2(gx, std::max(ref.y, snap.y)), guide_hot, 1.35f);
      }
      draw_guide_marker_s(dl, ref);
    }
    if (app.guide_y_active) {
      ImVec2 ref = ms(m, app.guide_y_ref.x, app.guide_y_ref.y);
      ImVec2 snap = ms(m, app.snap_pos.x, app.snap_pos.y);
      float gy = ms(m, 0.0f, app.guide_y).y;
      draw_dashed_line_s(dl, ImVec2(m.canvas_l, gy),
                         ImVec2(m.canvas_r, gy), guide_soft, 1.0f, 8.0f, 6.0f);
      float x0 = std::min(ref.x, snap.x) - 48.0f;
      float x1 = std::max(ref.x, snap.x) + 48.0f;
      draw_dashed_line_s(dl, ImVec2(x0, gy), ImVec2(x1, gy), guide_main,
                         1.25f, 6.0f, 4.0f);
      if (std::fabs(ref.x - snap.x) > 0.5f) {
        dl->AddLine(ImVec2(std::min(ref.x, snap.x), gy),
                    ImVec2(std::max(ref.x, snap.x), gy), guide_hot, 1.35f);
      }
      draw_guide_marker_s(dl, ref);
    }
  }

  if (app.snap_kind != 0 && app.cursor_in_canvas) {
    ImVec2 c = ms(m, app.snap_pos.x, app.snap_pos.y);
    ImU32 sc;
    if (app.snap_kind == 2) sc = col_rgba(92, 255, 138, 245);
    else if (app.snap_kind == 3) sc = col_rgba(255, 216, 88, 245);
    else sc = col_rgba(92, 216, 255, 235);
    dl->AddCircle(c, 8.0f, sc, 18, 1.8f);
    if (app.snap_kind == 3) {
      dl->AddLine(ImVec2(c.x - 12.0f, c.y), ImVec2(c.x + 12.0f, c.y), sc,
                  1.2f);
      dl->AddLine(ImVec2(c.x, c.y - 12.0f), ImVec2(c.x, c.y + 12.0f), sc,
                  1.2f);
    }
    draw_circle_s(dl, c.x, c.y, 1.7f, sc);
  }
}

static void draw_ref_align_overlay(const MapDraw &m, const EdApp &app) {
  if (!app.ref_align_active) return;
  ImDrawList *dl = m.dl;
  const ImU32 cyan = col_hex(0x48d8ff, 0.96f);
  const ImU32 amber = col_hex(0xffb84d, 0.96f);
  if (app.ref_align_step >= 1) {
    ImVec2 p0 = ms(m, app.ref_align_p0.x, app.ref_align_p0.y);
    dl->AddCircleFilled(p0, 6.5f, col_rgba(8, 22, 28, 180));
    dl->AddCircle(p0, 7.5f, cyan, 20, 2.0f);
    dl->AddLine(ImVec2(p0.x - 12.0f, p0.y), ImVec2(p0.x + 12.0f, p0.y),
                amber, 1.4f);
    dl->AddLine(ImVec2(p0.x, p0.y - 12.0f), ImVec2(p0.x, p0.y + 12.0f),
                amber, 1.4f);
    if (app.cursor_in_canvas) {
      ImVec2 cur = ms(m, app.cursor_world_x, app.cursor_world_y);
      draw_dashed_line_s(dl, p0, cur, col_hex(0xffd166, 0.95f), 1.8f,
                         8.0f, 5.0f);
      dl->AddCircle(cur, 5.0f, amber, 16, 1.6f);
      draw_circle_s(dl, cur.x, cur.y, 1.6f, amber);
    }
  } else if (app.cursor_in_canvas) {
    ImVec2 cur = ms(m, app.cursor_world_x, app.cursor_world_y);
    dl->AddLine(ImVec2(cur.x - 14.0f, cur.y), ImVec2(cur.x + 14.0f, cur.y),
                cyan, 1.2f);
    dl->AddLine(ImVec2(cur.x, cur.y - 14.0f), ImVec2(cur.x, cur.y + 14.0f),
                cyan, 1.2f);
    dl->AddCircle(cur, 4.5f, cyan, 16, 1.4f);
  }
  const char *hint =
      app.ref_align_step == 0
          ? "Ref Align 1/2: Click a stairwell point on the CURRENT floor"
          : "Ref Align 2/2: Click matching point on ONION SKIN floor (Right-click/Esc cancels)";
  float cx = (m.canvas_l + m.canvas_r) * 0.5f;
  float cy = m.canvas_t + 18.0f;
  draw_pill(dl, ImVec2(cx, cy), std::string(hint),
            col_rgba(8, 22, 28, 236), cyan);
}

/* ------------------------------------------------------------------ */
/* Progressive map section overlay                                     */
/* ------------------------------------------------------------------ */

static ImU32 section_accent_color(const EdRoom &r, float a) {
  if (r.initially_revealed) return col_hex(0x38e89c, a);
  if (r.reveal_section.empty()) {
    if (r.initially_outlined) return col_hex(0x98a8b8, a);
    static const uint32_t kStageCols[6] = {
      0x5cc8ff, 0xf2c14e, 0xff8a5b, 0xc38cff, 0x72e0b0, 0xf272a8
    };
    int idx = r.reveal_order >= 0 ? (r.reveal_order % 6) : 0;
    return col_hex(kStageCols[idx], a);
  }
  uint32_t h = 2166136261u;
  for (unsigned char ch : r.reveal_section) {
    h ^= (uint32_t)ch;
    h *= 16777619u;
  }
  static const uint32_t kSecCols[8] = {
    0x48d8ff, 0xf2c14e, 0xff7e5f, 0xc48cff,
    0x5ee68a, 0xff7cc2, 0x7aa2ff, 0xe8d45c
  };
  return col_hex(kSecCols[h % 8u], a);
}

static void draw_reveal_sections_overlay(const MapDraw &m) {
  const EdApp &app = *m.app;
  if (app.preview_mode || !app.show_reveal_sections) return;
  ImDrawList *dl = m.dl;
  ImFont *font = ImGui::GetFont();
  float fsz = 12.0f;

  for (const auto &r : app.proj.rooms) {
    if (r.floor != app.cur_floor || r.poly.size() < 2) continue;
    std::vector<Vec2> flat;
    ed_room_flatten_poly(r, flat);
    if (flat.size() < 3) continue;

    bool stage_hidden = (app.reveal_preview_stage >= 0) &&
                        !r.initially_revealed &&
                        (r.reveal_order > app.reveal_preview_stage);
    ImU32 accent = section_accent_color(r, stage_hidden ? 0.32f : 0.92f);

    if (stage_hidden) {
      /* Dim rooms not yet loaded at the current preview stage. */
      float minx = flat[0].x, maxx = flat[0].x;
      float miny = flat[0].y, maxy = flat[0].y;
      for (const auto &pt : flat) {
        if (pt.x < minx) minx = pt.x;
        if (pt.x > maxx) maxx = pt.x;
        if (pt.y < miny) miny = pt.y;
        if (pt.y > maxy) maxy = pt.y;
      }
      ImVec2 p0 = ms(m, minx, miny);
      ImVec2 p1 = ms(m, maxx, maxy);
      dl->AddRectFilled(p0, p1, col_rgba(4, 5, 7, 170));
    }

    draw_room_polyline(m, flat, accent, stage_hidden ? 1.2f : 2.2f);

    /* Compute badge anchor cleanly near label/centroid. */
    Vec2 anchor{ r.label_x, r.label_y };
    if (std::fabs(anchor.x) < 1.0f && std::fabs(anchor.y) < 1.0f) {
      float sx = 0.0f, sy = 0.0f;
      for (const auto &pt : flat) { sx += pt.x; sy += pt.y; }
      anchor.x = sx / (float)flat.size();
      anchor.y = sy / (float)flat.size();
    }
    ImVec2 c = ms(m, anchor.x, anchor.y);
    c.y -= 16.0f;
    char badge[96];
    if (r.initially_revealed) {
      if (!r.reveal_section.empty()) {
        snprintf(badge, sizeof(badge), "START | %s", r.reveal_section.c_str());
      } else {
        snprintf(badge, sizeof(badge), "START");
      }
    } else if (!r.reveal_section.empty()) {
      snprintf(badge, sizeof(badge), "S%d: %s", r.reveal_order,
               r.reveal_section.c_str());
    } else if (r.initially_outlined) {
      snprintf(badge, sizeof(badge), "OUTLINE (S%d)", r.reveal_order);
    } else {
      snprintf(badge, sizeof(badge), "S%d", r.reveal_order);
    }
    ImVec2 ts = font->CalcTextSizeA(fsz, FLT_MAX, 0.0f, badge);
    ImVec2 b0(c.x - ts.x * 0.5f - 5.0f, c.y - ts.y * 0.5f - 2.0f);
    ImVec2 b1(c.x + ts.x * 0.5f + 5.0f, c.y + ts.y * 0.5f + 2.0f);
    dl->AddRectFilled(b0, b1, col_rgba(8, 12, 16, stage_hidden ? 150 : 225), 3.0f);
    dl->AddRect(b0, b1, accent, 3.0f, 0, 1.1f);
    dl->AddText(font, fsz, ImVec2(b0.x + 5.0f, b0.y + 2.0f), accent, badge);
  }

  /* Canvas pill indicator */
  char pill[96];
  if (app.reveal_preview_stage >= 0) {
    snprintf(pill, sizeof(pill), "Sections [M] - Preview Stage <= %d",
             app.reveal_preview_stage);
  } else {
    snprintf(pill, sizeof(pill), "Sections [M] - Showing All Stages");
  }
  ImVec2 ts = font->CalcTextSizeA(13.0f, FLT_MAX, 0.0f, pill);
  float py = m.canvas_t + (app.onion_enabled ? 38.0f : 12.0f);
  ImVec2 p0(m.canvas_l + 12.0f, py);
  ImVec2 p1(p0.x + ts.x + 14.0f, p0.y + ts.y + 6.0f);
  dl->AddRectFilled(p0, p1, col_rgba(10, 26, 20, 225), 3.0f);
  dl->AddRect(p0, p1, col_hex(0x38e89c, 0.85f), 3.0f, 0, 1.2f);
  dl->AddText(font, 13.0f, ImVec2(p0.x + 7.0f, p0.y + 3.0f),
              col_hex(0x88ffca, 0.98f), pill);
}

/* ------------------------------------------------------------------ */
/* Public draw-list builder                                            */
/* ------------------------------------------------------------------ */

void ed_render_build_drawlist(EdApp &app) {
  if (!s_ready) return;
  const EdFloor *floor = ed_floor_by_index(app.proj, app.cur_floor);
  MapDraw m = make_mapdraw(app);
  ImDrawList *dl = m.dl;
  dl->PushClipRect(ImVec2(m.canvas_l, m.canvas_t),
                   ImVec2(m.canvas_r, m.canvas_b), false);

  if (!app.onion_on_top) draw_onion_floor(m, app);

  /* Room auto-walls + explicit walls */
  ImU32 wall_col = col_hex(0x5d5c54);
  float wall_th = std::max(1.25f, 2.0f * app.zoom);
  for (const auto &r : app.proj.rooms) {
    if (r.floor != app.cur_floor || !r.auto_walls) continue;
    std::vector<Vec2> flat;
    ed_room_flatten_poly(r, flat);
    draw_room_polyline(m, flat, wall_col, wall_th);
    for (const auto &h : r.holes) draw_room_polyline(m, h, wall_col, wall_th);
  }
  for (const auto &w : app.proj.walls) {
    if (w.floor != app.cur_floor) continue;
    if (w.kind == EWALL_OPEN) {
      if (app.preview_mode) continue;
      ImVec2 p0 = ms(m, w.x0, w.y0), p1 = ms(m, w.x1, w.y1);
      ImU32 open_col = IM_COL32(72, 210, 224, 215);
      float open_th = std::max(1.25f, 1.8f * app.zoom);
      draw_dashed_line_s(dl, p0, p1, open_col, open_th, 8.0f, 6.0f);
      draw_circle_s(dl, p0.x, p0.y, 2.5f, open_col);
      draw_circle_s(dl, p1.x, p1.y, 2.5f, open_col);
      continue;
    }
    ImU32 col;
    float wth;
    if (w.kind == EWALL_OUTLINE) {
      col = col_hex(0x2e2e2a);
      wth = std::max(1.25f, 2.0f * app.zoom);
    } else if (w.kind == EWALL_DECOR) {
      col = col_hex(0x484740);
      wth = std::max(1.1f, 1.5f * app.zoom);
    } else {
      col = wall_col;
      wth = std::max(1.25f, 2.0f * app.zoom);
    }
    if (w.kind == EWALL_ARC) {
      ImVec2 p0 = ms(m, w.x0, w.y0), p1 = ms(m, w.cx, w.cy),
             p2 = ms(m, w.x1, w.y1);
      dl->AddBezierQuadratic(p0, p1, p2, col, wth, 28);
    } else {
      ImVec2 p0 = ms(m, w.x0, w.y0), p1 = ms(m, w.x1, w.y1);
      dl->AddLine(p0, p1, col, wth);
      // round-ish joint caps for smooth endpoints
      float cr = wth * 0.5f;
      draw_circle_s(dl, p0.x, p0.y, cr, col);
      draw_circle_s(dl, p1.x, p1.y, cr, col);
    }
  }

  /* Stairs */
  for (const auto &s : app.proj.stairs) {
    if (s.floor == app.cur_floor) draw_stairs_map(m, s);
  }

  /* Doors */
  for (const auto &d : app.proj.doors) {
    if (d.floor == app.cur_floor) draw_door_map(m, d);
  }

  /* Windows */
  for (const auto &w : app.proj.windows) {
    if (w.floor == app.cur_floor) draw_window_map(m, w);
  }

  /* Portals */
  for (const auto &p : app.proj.portals) {
    if (p.floor == app.cur_floor) draw_portal_map(m, p);
  }

  /* Containers */
  for (const auto &c : app.proj.containers) {
    if (c.floor == app.cur_floor) draw_container_map(m, c);
  }

  /* Items */
  for (const auto &it : app.proj.items) {
    if (it.floor != app.cur_floor) continue;
    ImVec2 c = ms(m, it.x, it.y);
    float sz = clampf_local(18.0f * app.zoom, 5.0f, 34.0f);
    draw_item_shape_icon(dl, it.item_id, c.x, c.y, sz, 1.0f);
  }

  /* Facilities */
  for (const auto &f : app.proj.facilities) {
    if (f.floor == app.cur_floor) draw_facility_map(m, f);
  }

  /* Puzzles */
  for (const auto &p : app.proj.puzzles) {
    if (p.floor == app.cur_floor) draw_puzzle_map(m, p);
  }

  /* Files */
  for (const auto &f : app.proj.files) {
    if (f.floor == app.cur_floor) draw_file_map(m, f);
  }

  /* Room labels */
  if (app.show_room_labels) {
    for (const auto &r : app.proj.rooms) {
      if (r.floor == app.cur_floor) draw_room_label_map(m, r);
    }
  }

  if (app.onion_on_top) draw_onion_floor(m, app);
  if (!app.preview_mode && app.show_reveal_sections) {
    draw_reveal_sections_overlay(m);
  }

  /* Player start (editor gizmo; hidden in clean preview) */
  if (!app.preview_mode && app.proj.player_start.floor == app.cur_floor) {
    draw_player_arrow_map(m, app.proj.player_start);
  }

  if (!app.preview_mode) {
    draw_link_arrows(m);
    draw_ghosts(m);
    draw_handles_and_selection(m);
    draw_ref_align_overlay(m, app);
  }
  (void)floor;

  dl->PopClipRect();
}
