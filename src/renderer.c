#include "renderer.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sokol_gfx.h"
#include "sokol_glue.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define R_MAX_VERTS 131072
#define ATLAS_W 4096
#define ATLAS_H 2048
#define FIRST_CHAR 32
#define LAST_CHAR 126
#define NUM_CHARS (LAST_CHAR - FIRST_CHAR + 1)

typedef struct RVtx {
  float x, y;
  float u, v;
  float r, g, b, a;
} RVtx;

typedef struct FontGlyph {
  int ax, ay;        /* atlas pixel coordinates of bitmap top-left */
  float w, h;        /* logical size of bitmap */
  float xoff, yoff;  /* logical offset from pen origin / baseline */
  float xadv;        /* logical advance */
  bool has_bitmap;
} FontGlyph;

typedef struct FontFace {
  FontGlyph glyphs[NUM_CHARS];
  float ascent;
  float descent;
  float line_h;
  float size;
} FontFace;

static const int s_font_sizes[FONT_COUNT] = {
  11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 22, 24, 28, 32, 40, 52,
  12, 13, 14, 15, 16, 17, 18, 20, 22, 24, 26, 28, 30, 32, 40, 56
};

static const bool s_font_bold[FONT_COUNT] = {
  false, false, false, false, false, false, false, false, false, false,
  false, false, false, false, false, false,
  true, true, true, true, true, true, true, true, true, true, true, true,
  true, true, true, true
};

static unsigned char s_atlas[ATLAS_W * ATLAS_H];
static FontFace s_fonts[FONT_COUNT];
static float s_kern[FONT_COUNT][NUM_CHARS][NUM_CHARS];
static float s_white_u = 0.0f;
static float s_white_v = 0.0f;
static bool s_fonts_ready = false;

static RVtx s_vtx[R_MAX_VERTS];
static int s_nv = 0;

static int s_fb_w = 0;
static int s_fb_h = 0;
static float s_logical_w = 1920.0f;
static float s_logical_h = 1080.0f;
static float s_scale = 1.0f;
static float s_time = 0.0f;
static float s_global_alpha = 1.0f;
static bool s_ready = false;

static sg_buffer s_vbuf;
static sg_image s_img;
static sg_view s_view;
static sg_sampler s_smp;
static sg_shader s_shd_main;
static sg_shader s_shd_bg;
static sg_pipeline s_pip_main;
static sg_pipeline s_pip_bg;

/* GPU SDF architectural blueprint state */
typedef struct FloorGpuMap {
  sg_image info_img;
  sg_view info_view;
  sg_image sdf_img;
  sg_view sdf_view;
  int w, h;
  bool uploaded;
} FloorGpuMap;

static FloorGpuMap s_floor_maps[R_MAP_MAX_FLOORS];
static sg_sampler s_smp_nearest;
static sg_shader s_shd_map;
static sg_pipeline s_pip_map;
static MapRenderParams s_map_params;

/* ------------------------------------------------------------------ */
/* Shaders                                                             */
/* ------------------------------------------------------------------ */

static const char *s_vs_main =
  "#version 330 core\n"
  "layout(location=0) in vec2 a_pos;\n"
  "layout(location=1) in vec2 a_uv;\n"
  "layout(location=2) in vec4 a_color;\n"
  "uniform vec4 u_xform;\n"
  "out vec2 v_uv;\n"
  "out vec4 v_color;\n"
  "void main() {\n"
  "  float x = a_pos.x * u_xform.x + u_xform.z;\n"
  "  float y = a_pos.y * u_xform.y + u_xform.w;\n"
  "  gl_Position = vec4(x, y, 0.0, 1.0);\n"
  "  v_uv = a_uv;\n"
  "  v_color = a_color;\n"
  "}\n";

static const char *s_fs_main =
  "#version 330 core\n"
  "uniform sampler2D u_tex;\n"
  "in vec2 v_uv;\n"
  "in vec4 v_color;\n"
  "out vec4 frag_color;\n"
  "void main() {\n"
  "  float cov = texture(u_tex, v_uv).r;\n"
  "  frag_color = vec4(v_color.rgb, v_color.a * cov);\n"
  "}\n";

static const char *s_vs_map =
  "#version 330 core\n"
  "uniform vec4 u_map_xform;\n"
  "uniform vec4 u_map_rect;\n"
  "out vec2 v_uv;\n"
  "void main() {\n"
  "  vec2 uv;\n"
  "  if (gl_VertexID == 0) uv = vec2(0.0, 0.0);\n"
  "  else if (gl_VertexID == 1) uv = vec2(1.0, 0.0);\n"
  "  else if (gl_VertexID == 2) uv = vec2(1.0, 1.0);\n"
  "  else if (gl_VertexID == 3) uv = vec2(0.0, 0.0);\n"
  "  else if (gl_VertexID == 4) uv = vec2(1.0, 1.0);\n"
  "  else uv = vec2(0.0, 1.0);\n"
  "  vec2 lp = u_map_rect.xy + uv * u_map_rect.zw;\n"
  "  float x = lp.x * u_map_xform.x + u_map_xform.z;\n"
  "  float y = lp.y * u_map_xform.y + u_map_xform.w;\n"
  "  gl_Position = vec4(x, y, 0.0, 1.0);\n"
  "  v_uv = uv;\n"
  "}\n";

static const char *s_fs_map =
  "#version 330 core\n"
  "uniform sampler2D u_info_tex;\n"
  "uniform sampler2D u_sdf_tex;\n"
  "uniform vec4 u_room[128];\n"
  "in vec2 v_uv;\n"
  "out vec4 frag_color;\n"
  "void main() {\n"
  "  vec4 info = texture(u_info_tex, v_uv);\n"
  "  int ra = int(info.r * 255.0 + 0.5);\n"
  "  int rb = int(info.g * 255.0 + 0.5);\n"
  "  int ro = int(info.b * 255.0 + 0.5);\n"
  "  float stair_a = info.a;\n"
  "  vec2 sdfs = texture(u_sdf_tex, v_uv).rg * 63.75;\n"
  "  float d_wall = sdfs.r;\n"
  "  float d_out  = sdfs.g;\n"
  "  vec4 sa = (ra > 0 && ra < 128) ? u_room[ra] : vec4(0.0);\n"
  "  vec4 sb = (rb > 0 && rb < 128) ? u_room[rb] : vec4(0.0);\n"
  "  vec4 so = (ro > 0 && ro < 128) ? u_room[ro] : vec4(0.0);\n"
  "  vec3 col = vec3(0.0);\n"
  "  float alpha = 0.0;\n"
  "  if (ra > 0 && sa.w < 0.5) {\n"
  "    float rev = smoothstep(0.0, 1.0, sa.x);\n"
  "    if (rev > 0.001) {\n"
  "      vec3 c_blue = vec3(20.0, 36.0, 44.0) / 255.0;\n"
  "      vec3 c_red  = vec3(57.0, 16.0, 15.0) / 255.0;\n"
  "      vec3 base = mix(c_blue, c_red, sa.y);\n"
  "      float ao = mix(0.56, 1.0, smoothstep(0.5, 13.5, d_wall));\n"
  "      col = base * ao;\n"
  "      vec3 c_stair = vec3(92.0, 92.0, 83.0) / 255.0;\n"
  "      col = mix(col, c_stair, stair_a);\n"
  "      alpha = rev;\n"
  "    } else if (sa.z > 0.5) {\n"
  "      col = vec3(6.0, 8.0, 9.0) / 255.0;\n"
  "      alpha = 0.94;\n"
  "    }\n"
  "  }\n"
  "  vec2 duv_dx = dFdx(v_uv) * vec2(1840.0, 1320.0);\n"
  "  vec2 duv_dy = dFdy(v_uv) * vec2(1840.0, 1320.0);\n"
  "  float px4_per_scr = max(length(duv_dx), length(duv_dy));\n"
  "  float half_w = max(0.92, 0.68 * px4_per_scr);\n"
  "  float aa = max(0.52 * px4_per_scr, 0.28);\n"
  "  if (ro > 0 && so.z > 0.5) {\n"
  "    float oa = 1.0 - smoothstep(half_w * 0.85 - aa, half_w * 0.85 + aa, d_out);\n"
  "    if (oa > 0.001) {\n"
  "      vec3 c_out = vec3(46.0, 46.0, 42.0) / 255.0;\n"
  "      col = mix(col, c_out, oa);\n"
  "      alpha = max(alpha, oa);\n"
  "    }\n"
  "  }\n"
  "  float w_rev = max(smoothstep(0.0, 1.0, sa.x), smoothstep(0.0, 1.0, sb.x));\n"
  "  float w_out = max(sa.z, sb.z);\n"
  "  if (w_rev > 0.001 || w_out > 0.5) {\n"
  "    float wa = 1.0 - smoothstep(half_w - aa, half_w + aa, d_wall);\n"
  "    if (wa > 0.001) {\n"
  "      if (w_rev > 0.001) {\n"
  "        vec3 c_wall = vec3(93.0, 92.0, 84.0) / 255.0;\n"
  "        float eff = wa * w_rev;\n"
  "        col = mix(col, c_wall, eff);\n"
  "        alpha = max(alpha, eff);\n"
  "      } else {\n"
  "        vec3 c_out = vec3(46.0, 46.0, 42.0) / 255.0;\n"
  "        col = mix(col, c_out, wa);\n"
  "        alpha = max(alpha, wa);\n"
  "      }\n"
  "    }\n"
  "  }\n"
  "  if (alpha <= 0.001) discard;\n"
  "  frag_color = vec4(col, alpha);\n"
  "}\n";

static const char *s_vs_bg =
  "#version 330 core\n"
  "void main() {\n"
  "  vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0,\n"
  "                (gl_VertexID == 2) ? 3.0 : -1.0);\n"
  "  gl_Position = vec4(p, 0.0, 1.0);\n"
  "}\n";

static const char *s_fs_bg =
  "#version 330 core\n"
  "uniform vec4 u_bg;\n" /* fb_w, fb_h, time, logical_h */
  "out vec4 frag_color;\n"
  "float hash21(vec2 p) {\n"
  "  p = fract(p * vec2(123.34, 456.21));\n"
  "  p += dot(p, p + 45.32);\n"
  "  return fract(p.x * p.y);\n"
  "}\n"
  "float vnoise(vec2 p) {\n"
  "  vec2 i = floor(p);\n"
  "  vec2 f = fract(p);\n"
  "  f = f * f * (3.0 - 2.0 * f);\n"
  "  float a = hash21(i);\n"
  "  float b = hash21(i + vec2(1.0, 0.0));\n"
  "  float c = hash21(i + vec2(0.0, 1.0));\n"
  "  float d = hash21(i + vec2(1.0, 1.0));\n"
  "  return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);\n"
  "}\n"
  "void main() {\n"
  "  float logical_h = u_bg.w;\n"
  "  float logical_w = u_bg.x / u_bg.y * logical_h;\n"
  "  vec2 lp = vec2(gl_FragCoord.x / u_bg.y * logical_h,\n"
  "                 (1.0 - gl_FragCoord.y / u_bg.y) * logical_h);\n"
  "  vec2 uv = lp / vec2(logical_w, logical_h);\n"
  "  vec2 c = (uv - vec2(0.5, 0.5)) * vec2(logical_w / logical_h, 1.0);\n"
  "  float r = length(c);\n"
  "  vec3 base = vec3(0.0157, 0.0157, 0.0196);\n"
  "  float glow = smoothstep(0.85, 0.05, r);\n"
  "  vec3 col = base + vec3(0.008, 0.010, 0.013) * glow;\n"
  "  col *= 1.0 - 0.42 * smoothstep(0.42, 1.02, r);\n"
  "  float grain = hash21(floor(gl_FragCoord.xy) + vec2(floor(u_bg.z * 20.0) * 17.0, 3.0)) - 0.5;\n"
  "  col += grain * 0.0075;\n"
  "  float n = vnoise(lp * 0.011 + vec2(u_bg.z * 0.12, 0.0));\n"
  "  col += (n - 0.5) * 0.010;\n"
  "  float edge = min(min(lp.x, logical_w - lp.x), min(lp.y, logical_h - lp.y));\n"
  "  float border = smoothstep(120.0, 0.0, edge);\n"
  "  if (border > 0.0) {\n"
  "    vec2 sp = vec2(lp.x / 9.0 + sin(lp.y * 0.011) * 0.9, lp.y / 380.0);\n"
  "    float lane = hash21(floor(sp) + 11.0);\n"
  "    float ridge = smoothstep(0.42, 0.5, abs(fract(sp.x) - 0.5));\n"
  "    float wav = vnoise(vec2(sp.x * 2.0, lp.y * 0.004));\n"
  "    float streak = smoothstep(0.56, 0.94, wav * 0.55 + lane * 0.55);\n"
  "    col += vec3(0.075, 0.080, 0.086) * streak * ridge * border * 0.55;\n"
  "    float spec = smoothstep(0.9972, 1.0, hash21(floor(lp / 1.6) + 3.7));\n"
  "    col += vec3(0.22, 0.22, 0.23) * spec * border * 0.55;\n"
  "    float smudge = vnoise(lp * 0.045 + 9.0) * border;\n"
  "    col += vec3(0.018, 0.019, 0.021) * smudge * 0.6;\n"
  "    float frameLine = 1.0 - smoothstep(0.0, 1.2, abs(edge - 13.0));\n"
  "    col += vec3(0.032, 0.033, 0.036) * frameLine;\n"
  "  }\n"
  "  frag_color = vec4(col, 1.0);\n"
  "}\n";

/* ------------------------------------------------------------------ */
/* Color helpers                                                       */
/* ------------------------------------------------------------------ */

IrColor ir_hex(uint32_t rgb, float a) {
  IrColor c;
  c.r = (float)((rgb >> 16) & 0xFF) / 255.0f;
  c.g = (float)((rgb >> 8) & 0xFF) / 255.0f;
  c.b = (float)(rgb & 0xFF) / 255.0f;
  c.a = a;
  return c;
}

IrColor ir_rgb(float r, float g, float b, float a) {
  IrColor c;
  c.r = r;
  c.g = g;
  c.b = b;
  c.a = a;
  return c;
}

IrColor ir_mix(IrColor a, IrColor b, float t) {
  IrColor c;
  c.r = a.r + (b.r - a.r) * t;
  c.g = a.g + (b.g - a.g) * t;
  c.b = a.b + (b.b - a.b) * t;
  c.a = a.a + (b.a - a.a) * t;
  return c;
}

IrColor ir_alpha(IrColor c, float mul) {
  c.a *= mul;
  return c;
}

/* ------------------------------------------------------------------ */
/* Vertex emission                                                     */
/* ------------------------------------------------------------------ */

static inline void emit_vtx(float x, float y, float u, float v, IrColor c) {
  if (s_nv >= R_MAX_VERTS) {
    return;
  }
  RVtx *o = &s_vtx[s_nv++];
  o->x = x;
  o->y = y;
  o->u = u;
  o->v = v;
  o->r = c.r;
  o->g = c.g;
  o->b = c.b;
  o->a = c.a * s_global_alpha;
}

static inline void emit_white(float x, float y, IrColor c) {
  emit_vtx(x, y, s_white_u, s_white_v, c);
}

void r_tri_col(float x0, float y0, IrColor c0, float x1, float y1, IrColor c1,
               float x2, float y2, IrColor c2) {
  emit_white(x0, y0, c0);
  emit_white(x1, y1, c1);
  emit_white(x2, y2, c2);
}

void r_tri(float x0, float y0, float x1, float y1, float x2, float y2, IrColor c) {
  r_tri_col(x0, y0, c, x1, y1, c, x2, y2, c);
}

void r_quad_col(float x0, float y0, IrColor c0, float x1, float y1, IrColor c1,
                float x2, float y2, IrColor c2, float x3, float y3, IrColor c3) {
  emit_white(x0, y0, c0);
  emit_white(x1, y1, c1);
  emit_white(x2, y2, c2);
  emit_white(x0, y0, c0);
  emit_white(x2, y2, c2);
  emit_white(x3, y3, c3);
}

void r_quad(float x0, float y0, float x1, float y1, float x2, float y2,
            float x3, float y3, IrColor c) {
  r_quad_col(x0, y0, c, x1, y1, c, x2, y2, c, x3, y3, c);
}

void r_rect(float x, float y, float w, float h, IrColor c) {
  if (w <= 0.0f || h <= 0.0f || c.a <= 0.0f) {
    return;
  }
  r_quad(x, y, x + w, y, x + w, y + h, x, y + h, c);
}

void r_rect_grad_v(float x, float y, float w, float h, IrColor top, IrColor bot) {
  if (w <= 0.0f || h <= 0.0f) {
    return;
  }
  r_quad_col(x, y, top, x + w, y, top, x + w, y + h, bot, x, y + h, bot);
}

void r_rect_grad_h(float x, float y, float w, float h, IrColor left, IrColor right) {
  if (w <= 0.0f || h <= 0.0f) {
    return;
  }
  r_quad_col(x, y, left, x + w, y, right, x + w, y + h, right, x, y + h, left);
}

void r_rect_outline(float x, float y, float w, float h, float t, IrColor c) {
  if (w <= 0.0f || h <= 0.0f || t <= 0.0f) {
    return;
  }
  r_rect(x, y, w, t, c);
  r_rect(x, y + h - t, w, t, c);
  r_rect(x, y + t, t, h - 2.0f * t, c);
  r_rect(x + w - t, y + t, t, h - 2.0f * t, c);
}

/* ------------------------------------------------------------------ */
/* Rounded rectangle                                                   */
/* ------------------------------------------------------------------ */

static int arc_segments(float radius_px) {
  int segs = (int)(radius_px * 0.45f) + 2;
  if (segs < 2) {
    segs = 2;
  }
  if (segs > 12) {
    segs = 12;
  }
  return segs;
}

void r_round_rect_ex(float x, float y, float w, float h,
                     float r_tl, float r_tr, float r_br, float r_bl,
                     IrColor top, IrColor bot) {
  if (w <= 0.0f || h <= 0.0f) {
    return;
  }
  float lim = (w < h ? w : h) * 0.5f;
  if (r_tl > lim) r_tl = lim;
  if (r_tr > lim) r_tr = lim;
  if (r_br > lim) r_br = lim;
  if (r_bl > lim) r_bl = lim;
  if (r_tl < 0.0f) r_tl = 0.0f;
  if (r_tr < 0.0f) r_tr = 0.0f;
  if (r_br < 0.0f) r_br = 0.0f;
  if (r_bl < 0.0f) r_bl = 0.0f;

  float px[64];
  float py[64];
  int n = 0;

  /* Clockwise in +Y-down space starting at the top-left arc's top point. */
  struct { float cx, cy, r, a0, a1; } corners[4];
  corners[0].cx = x + w - r_tr; corners[0].cy = y + r_tr; corners[0].r = r_tr;
  corners[0].a0 = -90.0f; corners[0].a1 = 0.0f;
  corners[1].cx = x + w - r_br; corners[1].cy = y + h - r_br; corners[1].r = r_br;
  corners[1].a0 = 0.0f; corners[1].a1 = 90.0f;
  corners[2].cx = x + r_bl; corners[2].cy = y + h - r_bl; corners[2].r = r_bl;
  corners[2].a0 = 90.0f; corners[2].a1 = 180.0f;
  corners[3].cx = x + r_tl; corners[3].cy = y + r_tl; corners[3].r = r_tl;
  corners[3].a0 = 180.0f; corners[3].a1 = 270.0f;

  for (int k = 0; k < 4; k++) {
    float r = corners[k].r;
    if (r <= 0.01f) {
      float rad = corners[k].a0 * (float)M_PI / 180.0f;
      px[n] = corners[k].cx + cosf(rad) * 0.0f;
      py[n] = corners[k].cy + sinf(rad) * 0.0f;
      n++;
    } else {
      int segs = arc_segments(r);
      for (int i = 0; i <= segs; i++) {
        float t = (float)i / (float)segs;
        float a = (corners[k].a0 + (corners[k].a1 - corners[k].a0) * t) *
                  (float)M_PI / 180.0f;
        px[n] = corners[k].cx + cosf(a) * r;
        py[n] = corners[k].cy + sinf(a) * r;
        n++;
        if (n >= 60) {
          break;
        }
      }
    }
  }
  if (n < 3) {
    return;
  }

  IrColor cm = ir_mix(top, bot, 0.5f);
  float cx = x + w * 0.5f;
  float cy = y + h * 0.5f;
  for (int i = 0; i < n; i++) {
    int j = (i + 1) % n;
    float ti = (py[i] - y) / h;
    float tj = (py[j] - y) / h;
    if (ti < 0.0f) ti = 0.0f;
    if (ti > 1.0f) ti = 1.0f;
    if (tj < 0.0f) tj = 0.0f;
    if (tj > 1.0f) tj = 1.0f;
    IrColor ci = ir_mix(top, bot, ti);
    IrColor cj = ir_mix(top, bot, tj);
    r_tri_col(cx, cy, cm, px[i], py[i], ci, px[j], py[j], cj);
  }
}

void r_round_rect(float x, float y, float w, float h, float r, IrColor c) {
  r_round_rect_ex(x, y, w, h, r, r, r, r, c, c);
}

void r_round_rect_grad(float x, float y, float w, float h, float r,
                       IrColor top, IrColor bot) {
  r_round_rect_ex(x, y, w, h, r, r, r, r, top, bot);
}

static int round_rect_loop(float x, float y, float w, float h,
                           float r_tl, float r_tr, float r_br, float r_bl,
                           int segs, float *px, float *py) {
  float lim = (w < h ? w : h) * 0.5f;
  if (r_tl > lim) r_tl = lim;
  if (r_tr > lim) r_tr = lim;
  if (r_br > lim) r_br = lim;
  if (r_bl > lim) r_bl = lim;
  struct { float cx, cy, r, a0, a1; } corners[4];
  corners[0].cx = x + w - r_tr; corners[0].cy = y + r_tr; corners[0].r = r_tr;
  corners[0].a0 = -90.0f; corners[0].a1 = 0.0f;
  corners[1].cx = x + w - r_br; corners[1].cy = y + h - r_br; corners[1].r = r_br;
  corners[1].a0 = 0.0f; corners[1].a1 = 90.0f;
  corners[2].cx = x + r_bl; corners[2].cy = y + h - r_bl; corners[2].r = r_bl;
  corners[2].a0 = 90.0f; corners[2].a1 = 180.0f;
  corners[3].cx = x + r_tl; corners[3].cy = y + r_tl; corners[3].r = r_tl;
  corners[3].a0 = 180.0f; corners[3].a1 = 270.0f;
  int n = 0;
  for (int k = 0; k < 4; k++) {
    for (int i = 0; i <= segs; i++) {
      float t = (float)i / (float)segs;
      float a = (corners[k].a0 + (corners[k].a1 - corners[k].a0) * t) *
                (float)M_PI / 180.0f;
      px[n] = corners[k].cx + cosf(a) * corners[k].r;
      py[n] = corners[k].cy + sinf(a) * corners[k].r;
      n++;
    }
  }
  return n;
}

void r_round_rect_outline(float x, float y, float w, float h, float r,
                          float t, IrColor c) {
  if (w <= 0.0f || h <= 0.0f || t <= 0.0f) {
    return;
  }
  int segs = arc_segments(r > 0.0f ? r : 4.0f);
  float ox[64], oy[64], ix[64], iy[64];
  int no = round_rect_loop(x, y, w, h, r, r, r, r, segs, ox, oy);
  float r2 = r - t;
  if (r2 < 0.0f) r2 = 0.0f;
  float iw = w - 2.0f * t;
  float ih = h - 2.0f * t;
  if (iw <= 0.0f || ih <= 0.0f || no > 64) {
    return;
  }
  int ni = round_rect_loop(x + t, y + t, iw, ih, r2, r2, r2, r2, segs, ix, iy);
  if (ni != no) {
    return;
  }
  for (int i = 0; i < no; i++) {
    int j = (i + 1) % no;
    r_quad_col(ox[i], oy[i], c, ox[j], oy[j], c, ix[j], iy[j], c, ix[i], iy[i], c);
  }
}

/* ------------------------------------------------------------------ */
/* Circles / arcs / lines                                              */
/* ------------------------------------------------------------------ */

void r_circle(float cx, float cy, float r, IrColor c) {
  if (r <= 0.0f || c.a <= 0.0f) {
    return;
  }
  int segs = (int)(r * 0.9f) + 12;
  if (segs < 14) segs = 14;
  if (segs > 96) segs = 96;
  float prev_x = cx + r;
  float prev_y = cy;
  for (int i = 1; i <= segs; i++) {
    float a = (float)i / (float)segs * 2.0f * (float)M_PI;
    float nx = cx + cosf(a) * r;
    float ny = cy + sinf(a) * r;
    r_tri(cx, cy, prev_x, prev_y, nx, ny, c);
    prev_x = nx;
    prev_y = ny;
  }
}

void r_ring(float cx, float cy, float r, float t, IrColor c) {
  if (r <= 0.0f || t <= 0.0f || c.a <= 0.0f) {
    return;
  }
  float ri = r - t;
  if (ri < 0.0f) ri = 0.0f;
  int segs = (int)(r * 1.0f) + 16;
  if (segs < 18) segs = 18;
  if (segs > 96) segs = 96;
  for (int i = 0; i < segs; i++) {
    float a0 = (float)i / (float)segs * 2.0f * (float)M_PI;
    float a1 = (float)(i + 1) / (float)segs * 2.0f * (float)M_PI;
    float ox0 = cx + cosf(a0) * r, oy0 = cy + sinf(a0) * r;
    float ox1 = cx + cosf(a1) * r, oy1 = cy + sinf(a1) * r;
    float ix0 = cx + cosf(a0) * ri, iy0 = cy + sinf(a0) * ri;
    float ix1 = cx + cosf(a1) * ri, iy1 = cy + sinf(a1) * ri;
    r_quad(ox0, oy0, ox1, oy1, ix1, iy1, ix0, iy0, c);
  }
}

void r_arc(float cx, float cy, float r, float a0, float a1, float t, IrColor c,
           bool cap_round) {
  float span = fabsf(a1 - a0);
  int segs = (int)(span * r * 0.35f) + 3;
  if (segs < 3) segs = 3;
  if (segs > 96) segs = 96;
  float pts[130 * 2];
  if (segs + 1 > 130) {
    segs = 129;
  }
  for (int i = 0; i <= segs; i++) {
    float a = a0 + (a1 - a0) * (float)i / (float)segs;
    pts[i * 2] = cx + cosf(a) * r;
    pts[i * 2 + 1] = cy + sinf(a) * r;
  }
  r_polyline(pts, segs + 1, t, c, false);
  if (cap_round) {
    r_circle(pts[0], pts[1], t * 0.5f, c);
    r_circle(pts[segs * 2], pts[segs * 2 + 1], t * 0.5f, c);
  }
}

void r_line(float x0, float y0, float x1, float y1, float t, IrColor c) {
  float dx = x1 - x0;
  float dy = y1 - y0;
  float len = sqrtf(dx * dx + dy * dy);
  if (len < 0.0001f || t <= 0.0f || c.a <= 0.0f) {
    return;
  }
  float nx = -dy / len * (t * 0.5f);
  float ny = dx / len * (t * 0.5f);
  r_quad(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, c);
}

void r_dashed_line(float x0, float y0, float x1, float y1, float dash,
                   float gap, float t, IrColor c) {
  float dx = x1 - x0;
  float dy = y1 - y0;
  float len = sqrtf(dx * dx + dy * dy);
  if (len < 0.0001f || dash <= 0.0f || gap < 0.0f) {
    return;
  }
  float ux = dx / len;
  float uy = dy / len;
  float pos = 0.0f;
  while (pos < len) {
    float end = pos + dash;
    if (end > len) end = len;
    r_line(x0 + ux * pos, y0 + uy * pos, x0 + ux * end, y0 + uy * end, t, c);
    pos += dash + gap;
  }
}

/* ------------------------------------------------------------------ */
/* Polygons                                                            */
/* ------------------------------------------------------------------ */

void r_poly_fan(const float *xy, int n, float cx, float cy, IrColor c) {
  if (n < 3) {
    return;
  }
  for (int i = 0; i < n; i++) {
    int j = (i + 1) % n;
    r_tri(cx, cy, xy[i * 2], xy[i * 2 + 1], xy[j * 2], xy[j * 2 + 1], c);
  }
}

void r_poly_fan_col(const float *xy, const IrColor *cols, int n,
                    float cx, float cy, IrColor center) {
  if (n < 3) {
    return;
  }
  for (int i = 0; i < n; i++) {
    int j = (i + 1) % n;
    r_tri_col(cx, cy, center, xy[i * 2], xy[i * 2 + 1], cols[i],
              xy[j * 2], xy[j * 2 + 1], cols[j]);
  }
}

static void polyline_impl(const float *xy, int n, float thickness,
                          const IrColor *cols, bool closed) {
  if (n < 2 || thickness <= 0.0f) {
    return;
  }
  int seg_count = closed ? n : n - 1;
  float half = thickness * 0.5f;
  float px[256], py[256], nx[256], ny[256];
  if (n > 256) {
    n = 256;
    seg_count = closed ? n : n - 1;
  }
  /* Segment directions */
  float dx[256], dy[256];
  for (int i = 0; i < seg_count; i++) {
    int j = (i + 1) % n;
    float vx = xy[j * 2] - xy[i * 2];
    float vy = xy[j * 2 + 1] - xy[i * 2 + 1];
    float len = sqrtf(vx * vx + vy * vy);
    if (len < 0.00001f) {
      dx[i] = 1.0f;
      dy[i] = 0.0f;
    } else {
      dx[i] = vx / len;
      dy[i] = vy / len;
    }
  }
  for (int i = 0; i < n; i++) {
    px[i] = xy[i * 2];
    py[i] = xy[i * 2 + 1];
    float nin_x, nin_y, nout_x, nout_y;
    if (closed) {
      int prev = (i - 1 + seg_count) % seg_count;
      nin_x = -dy[prev];
      nin_y = dx[prev];
      nout_x = -dy[i % seg_count];
      nout_y = dx[i % seg_count];
    } else {
      int seg_out = i < seg_count ? i : seg_count - 1;
      int seg_in = i > 0 ? i - 1 : 0;
      nin_x = -dy[seg_in];
      nin_y = dx[seg_in];
      nout_x = -dy[seg_out];
      nout_y = dx[seg_out];
    }
    float mx = nin_x + nout_x;
    float my = nin_y + nout_y;
    float ml = sqrtf(mx * mx + my * my);
    if (ml < 0.0001f) {
      mx = nout_x;
      my = nout_y;
      ml = 1.0f;
    }
    mx /= ml;
    my /= ml;
    float d = mx * nout_x + my * nout_y;
    if (d < 0.35f) d = 0.35f;
    float m = half / d;
    nx[i] = mx * m;
    ny[i] = my * m;
  }
  int i = 0;
  while (i < seg_count) {
    int j = (i + 1) % n;
    IrColor ci = cols[i];
    IrColor cj = cols[j];
    r_quad_col(px[i] - nx[i], py[i] - ny[i], ci,
               px[j] - nx[j], py[j] - ny[j], cj,
               px[j] + nx[j], py[j] + ny[j], cj,
               px[i] + nx[i], py[i] + ny[i], ci);
    i++;
  }
}

void r_polyline(const float *xy, int n, float thickness, IrColor c, bool closed) {
  IrColor cols[256];
  int count = n > 256 ? 256 : n;
  for (int i = 0; i < count; i++) {
    cols[i] = c;
  }
  polyline_impl(xy, n, thickness, cols, closed);
}

void r_polyline_grad(const float *xy, int n, float thickness,
                     IrColor c0, IrColor c1, bool closed) {
  IrColor cols[256];
  int count = n > 256 ? 256 : n;
  for (int i = 0; i < count; i++) {
    float t = count > 1 ? (float)i / (float)(count - 1) : 0.0f;
    cols[i] = ir_mix(c0, c1, t);
  }
  polyline_impl(xy, n, thickness, cols, closed);
}

void r_polyline_cols(const float *xy, int n, float thickness,
                     const IrColor *cols, bool closed) {
  if (!cols) {
    return;
  }
  polyline_impl(xy, n, thickness, cols, closed);
}

/* ------------------------------------------------------------------ */
/* Font atlas                                                          */
/* ------------------------------------------------------------------ */

static unsigned char *read_file_all(const char *path, size_t *out_size) {
  FILE *f = fopen(path, "rb");
  if (!f) {
    return NULL;
  }
  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    return NULL;
  }
  long sz = ftell(f);
  if (sz <= 0) {
    fclose(f);
    return NULL;
  }
  rewind(f);
  unsigned char *buf = (unsigned char *)malloc((size_t)sz);
  if (!buf) {
    fclose(f);
    return NULL;
  }
  size_t rd = fread(buf, 1, (size_t)sz, f);
  fclose(f);
  if (rd != (size_t)sz) {
    free(buf);
    return NULL;
  }
  *out_size = (size_t)sz;
  return buf;
}

static bool build_font_atlas(const char *reg_path, const char *bold_path) {
  memset(s_atlas, 0, sizeof(s_atlas));
  /* Solid white block used by untextured geometry. */
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      s_atlas[y * ATLAS_W + x] = 255;
    }
  }
  s_white_u = 2.0f / (float)ATLAS_W;
  s_white_v = 2.0f / (float)ATLAS_H;

  size_t reg_size = 0, bold_size = 0;
  unsigned char *reg_buf = read_file_all(reg_path, &reg_size);
  unsigned char *bold_buf = read_file_all(bold_path, &bold_size);
  if (!reg_buf || !bold_buf) {
    free(reg_buf);
    free(bold_buf);
    return false;
  }
  stbtt_fontinfo reg_font, bold_font;
  int reg_off = stbtt_GetFontOffsetForIndex(reg_buf, 0);
  int bold_off = stbtt_GetFontOffsetForIndex(bold_buf, 0);
  if (!stbtt_InitFont(&reg_font, reg_buf, reg_off) ||
      !stbtt_InitFont(&bold_font, bold_buf, bold_off)) {
    free(reg_buf);
    free(bold_buf);
    return false;
  }

  int shelf_x = 8;
  int shelf_y = 8;
  int shelf_h = 0;
  int overflow = 0;

  for (int fi = 0; fi < FONT_COUNT; fi++) {
    FontFace *face = &s_fonts[fi];
    stbtt_fontinfo *ttf = s_font_bold[fi] ? &bold_font : &reg_font;
    float px = (float)s_font_sizes[fi];
    float scale2 = stbtt_ScaleForPixelHeight(ttf, px * 2.0f);
    float scale = scale2 * 0.5f;
    face->size = px;
    int asc = 0, desc = 0, gap = 0;
    stbtt_GetFontVMetrics(ttf, &asc, &desc, &gap);
    face->ascent = (float)asc * scale;
    face->descent = (float)desc * scale;
    face->line_h = (float)(asc - desc + gap) * scale;

    for (int ci = 0; ci < NUM_CHARS; ci++) {
      int ch = FIRST_CHAR + ci;
      FontGlyph *gl = &face->glyphs[ci];
      memset(gl, 0, sizeof(*gl));
      int adv = 0, lsb = 0;
      stbtt_GetCodepointHMetrics(ttf, ch, &adv, &lsb);
      gl->xadv = (float)adv * scale;
      if (ch == ' ') {
        continue;
      }
      int gw = 0, gh = 0, gx = 0, gy = 0;
      unsigned char *bmp = stbtt_GetCodepointBitmap(ttf, 0, scale2, ch,
                                                    &gw, &gh, &gx, &gy);
      if (!bmp || gw <= 0 || gh <= 0) {
        if (bmp) stbtt_FreeBitmap(bmp, NULL);
        continue;
      }
      if (shelf_x + gw + 2 > ATLAS_W) {
        shelf_x = 2;
        shelf_y += shelf_h + 2;
        shelf_h = 0;
      }
      if (shelf_y + gh + 2 > ATLAS_H) {
        overflow++;
        stbtt_FreeBitmap(bmp, NULL);
        continue;
      }
      for (int row = 0; row < gh; row++) {
        memcpy(&s_atlas[(size_t)(shelf_y + row) * ATLAS_W + shelf_x],
               bmp + (size_t)row * gw, (size_t)gw);
      }
      gl->ax = shelf_x;
      gl->ay = shelf_y;
      gl->w = (float)gw * 0.5f;
      gl->h = (float)gh * 0.5f;
      gl->xoff = (float)gx * 0.5f;
      gl->yoff = (float)gy * 0.5f;
      gl->has_bitmap = true;
      shelf_x += gw + 2;
      if (gh > shelf_h) {
        shelf_h = gh;
      }
      stbtt_FreeBitmap(bmp, NULL);
    }

    for (int a = 0; a < NUM_CHARS; a++) {
      for (int b = 0; b < NUM_CHARS; b++) {
        float k = (float)stbtt_GetCodepointKernAdvance(ttf, FIRST_CHAR + a,
                                                       FIRST_CHAR + b) * scale;
        s_kern[fi][a][b] = k;
      }
    }
  }
  free(reg_buf);
  free(bold_buf);
  s_fonts_ready = (overflow == 0);
  return overflow == 0;
}

float r_text_width(FontId f, const char *text) {
  if (!s_fonts_ready || !text || f < 0 || f >= FONT_COUNT) {
    return 0.0f;
  }
  const FontFace *face = &s_fonts[f];
  float max_w = 0.0f;
  float line_w = 0.0f;
  int prev = -1;
  for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
    int ch = *p;
    if (ch == '\n') {
      if (line_w > max_w) max_w = line_w;
      line_w = 0.0f;
      prev = -1;
      continue;
    }
    if (ch < FIRST_CHAR || ch > LAST_CHAR) {
      ch = '?';
    }
    int ci = ch - FIRST_CHAR;
    if (prev >= 0) {
      line_w += s_kern[f][prev][ci];
    }
    line_w += face->glyphs[ci].xadv;
    prev = ci;
  }
  if (line_w > max_w) max_w = line_w;
  return max_w;
}

float r_font_ascent(FontId f) {
  if (f < 0 || f >= FONT_COUNT) return 0.0f;
  return s_fonts[f].ascent;
}

float r_font_line_height(FontId f) {
  if (f < 0 || f >= FONT_COUNT) return 0.0f;
  return s_fonts[f].line_h;
}

static float text_draw_impl_scaled(FontId f, float x, float y, float scale,
                                   IrColor c, IrAlign align, const char *text,
                                   bool shadow) {
  if (!s_fonts_ready || !text || f < 0 || f >= FONT_COUNT) {
    return 0.0f;
  }
  if (scale <= 0.001f) {
    scale = 1.0f;
  }
  const FontFace *face = &s_fonts[f];
  float total_w = r_text_width(f, text) * scale;
  float base_x = x;
  if (align == IR_ALIGN_CENTER) {
    base_x = x - total_w * 0.5f;
  } else if (align == IR_ALIGN_RIGHT) {
    base_x = x - total_w;
  }
  base_x = floorf(base_x + 0.5f);
  float line_y = floorf(y + 0.5f);

  for (int pass = 0; pass < 2; pass++) {
    if (pass == 0 && !shadow) {
      continue;
    }
    IrColor col = pass == 0 ? ir_rgb(0.0f, 0.0f, 0.0f, c.a * 0.82f) : c;
    float off = pass == 0 ? 1.0f : 0.0f;
    float pen_x = base_x;
    float cur_y = line_y;
    int prev = -1;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
      int ch = *p;
      if (ch == '\n') {
        cur_y += face->line_h * 1.12f * scale;
        pen_x = base_x;
        prev = -1;
        continue;
      }
      if (ch < FIRST_CHAR || ch > LAST_CHAR) {
        ch = '?';
      }
      int ci = ch - FIRST_CHAR;
      if (prev >= 0) {
        pen_x += s_kern[f][prev][ci] * scale;
      }
      const FontGlyph *gl = &face->glyphs[ci];
      if (gl->has_bitmap) {
        float gw = gl->w * scale;
        float gh = gl->h * scale;
        float gx = floorf(pen_x + gl->xoff * scale + 0.5f) + off;
        float gy =
            floorf(cur_y + face->ascent * scale + gl->yoff * scale + 0.5f) +
            off;
        float u0 = (float)gl->ax / (float)ATLAS_W;
        float v0 = (float)gl->ay / (float)ATLAS_H;
        float u1 = (float)(gl->ax + (int)(gl->w * 2.0f + 0.5f)) / (float)ATLAS_W;
        float v1 = (float)(gl->ay + (int)(gl->h * 2.0f + 0.5f)) / (float)ATLAS_H;
        emit_vtx(gx, gy, u0, v0, col);
        emit_vtx(gx + gw, gy, u1, v0, col);
        emit_vtx(gx + gw, gy + gh, u1, v1, col);
        emit_vtx(gx, gy, u0, v0, col);
        emit_vtx(gx + gw, gy + gh, u1, v1, col);
        emit_vtx(gx, gy + gh, u0, v1, col);
      }
      pen_x += gl->xadv * scale;
      prev = ci;
    }
  }
  return total_w;
}

static float text_draw_impl(FontId f, float x, float y, IrColor c,
                            IrAlign align, const char *text, bool shadow) {
  return text_draw_impl_scaled(f, x, y, 1.0f, c, align, text, shadow);
}

float r_text(FontId f, float x, float y, IrColor c, const char *text) {
  return text_draw_impl(f, x, y, c, IR_ALIGN_LEFT, text, false);
}

float r_text_align(FontId f, float x, float y, IrColor c, IrAlign align,
                   const char *text) {
  return text_draw_impl(f, x, y, c, align, text, false);
}

float r_text_scaled(FontId f, float x, float y, float scale, IrColor c,
                    const char *text) {
  return text_draw_impl_scaled(f, x, y, scale, c, IR_ALIGN_LEFT, text, false);
}

float r_text_align_scaled(FontId f, float x, float y, float scale, IrColor c,
                          IrAlign align, const char *text) {
  return text_draw_impl_scaled(f, x, y, scale, c, align, text, false);
}

float r_text_shadow(FontId f, float x, float y, IrColor c, IrAlign align,
                    const char *text) {
  return text_draw_impl(f, x, y, c, align, text, true);
}

/* ------------------------------------------------------------------ */
/* Sokol setup / frame                                                 */
/* ------------------------------------------------------------------ */

bool r_init(const char *font_reg_path, const char *font_bold_path) {
  if (!build_font_atlas(font_reg_path, font_bold_path)) {
    return false;
  }

  s_vbuf = sg_make_buffer(&(sg_buffer_desc){
    .size = (size_t)R_MAX_VERTS * sizeof(RVtx),
    .usage = {
      .vertex_buffer = true,
      .write_transient = true,
    },
    .label = "ir-vbuf",
  });

  s_img = sg_make_image(&(sg_image_desc){
    .width = ATLAS_W,
    .height = ATLAS_H,
    .pixel_format = SG_PIXELFORMAT_R8,
    .data = {
      .ptr = s_atlas,
      .size = (size_t)ATLAS_W * (size_t)ATLAS_H,
    },
    .label = "ir-font-atlas",
  });

  s_view = sg_make_view(&(sg_view_desc){
    .texture = { .image = s_img },
    .label = "ir-font-view",
  });

  s_smp = sg_make_sampler(&(sg_sampler_desc){
    .min_filter = SG_FILTER_LINEAR,
    .mag_filter = SG_FILTER_LINEAR,
    .mipmap_filter = SG_FILTER_NEAREST,
    .wrap_u = SG_WRAP_CLAMP_TO_EDGE,
    .wrap_v = SG_WRAP_CLAMP_TO_EDGE,
    .label = "ir-font-smp",
  });

  s_smp_nearest = sg_make_sampler(&(sg_sampler_desc){
    .min_filter = SG_FILTER_NEAREST,
    .mag_filter = SG_FILTER_NEAREST,
    .mipmap_filter = SG_FILTER_NEAREST,
    .wrap_u = SG_WRAP_CLAMP_TO_EDGE,
    .wrap_v = SG_WRAP_CLAMP_TO_EDGE,
    .label = "ir-map-nearest",
  });

  sg_shader_desc shd = {0};
  shd.vertex_func.source = s_vs_main;
  shd.fragment_func.source = s_fs_main;
  shd.attrs[0].base_type = SG_SHADERATTRBASETYPE_FLOAT;
  shd.attrs[0].glsl_name = "a_pos";
  shd.attrs[1].base_type = SG_SHADERATTRBASETYPE_FLOAT;
  shd.attrs[1].glsl_name = "a_uv";
  shd.attrs[2].base_type = SG_SHADERATTRBASETYPE_FLOAT;
  shd.attrs[2].glsl_name = "a_color";
  shd.uniform_blocks[0].stage = SG_SHADERSTAGE_VERTEX;
  shd.uniform_blocks[0].size = 16;
  shd.uniform_blocks[0].layout = SG_UNIFORMLAYOUT_NATIVE;
  shd.uniform_blocks[0].glsl_uniforms[0].type = SG_UNIFORMTYPE_FLOAT4;
  shd.uniform_blocks[0].glsl_uniforms[0].array_count = 1;
  shd.uniform_blocks[0].glsl_uniforms[0].glsl_name = "u_xform";
  shd.views[0].texture.stage = SG_SHADERSTAGE_FRAGMENT;
  shd.views[0].texture.image_type = SG_IMAGETYPE_2D;
  shd.views[0].texture.sample_type = SG_IMAGESAMPLETYPE_FLOAT;
  shd.views[0].texture.multisampled = false;
  shd.samplers[0].stage = SG_SHADERSTAGE_FRAGMENT;
  shd.samplers[0].sampler_type = SG_SAMPLERTYPE_FILTERING;
  shd.texture_sampler_pairs[0].stage = SG_SHADERSTAGE_FRAGMENT;
  shd.texture_sampler_pairs[0].view_slot = 0;
  shd.texture_sampler_pairs[0].sampler_slot = 0;
  shd.texture_sampler_pairs[0].glsl_name = "u_tex";
  shd.label = "ir-main-shader";
  s_shd_main = sg_make_shader(&shd);

  sg_shader_desc bgd = {0};
  bgd.vertex_func.source = s_vs_bg;
  bgd.fragment_func.source = s_fs_bg;
  bgd.uniform_blocks[0].stage = SG_SHADERSTAGE_FRAGMENT;
  bgd.uniform_blocks[0].size = 16;
  bgd.uniform_blocks[0].layout = SG_UNIFORMLAYOUT_NATIVE;
  bgd.uniform_blocks[0].glsl_uniforms[0].type = SG_UNIFORMTYPE_FLOAT4;
  bgd.uniform_blocks[0].glsl_uniforms[0].array_count = 1;
  bgd.uniform_blocks[0].glsl_uniforms[0].glsl_name = "u_bg";
  bgd.label = "ir-bg-shader";
  s_shd_bg = sg_make_shader(&bgd);

  sg_pipeline_desc pd = {0};
  pd.shader = s_shd_main;
  pd.layout.buffers[0].stride = sizeof(RVtx);
  pd.layout.attrs[0].buffer_index = 0;
  pd.layout.attrs[0].offset = 0;
  pd.layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT2;
  pd.layout.attrs[1].buffer_index = 0;
  pd.layout.attrs[1].offset = 8;
  pd.layout.attrs[1].format = SG_VERTEXFORMAT_FLOAT2;
  pd.layout.attrs[2].buffer_index = 0;
  pd.layout.attrs[2].offset = 16;
  pd.layout.attrs[2].format = SG_VERTEXFORMAT_FLOAT4;
  pd.primitive_type = SG_PRIMITIVETYPE_TRIANGLES;
  pd.index_type = SG_INDEXTYPE_NONE;
  pd.cull_mode = SG_CULLMODE_NONE;
  pd.colors[0].blend.enabled = true;
  pd.colors[0].blend.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA;
  pd.colors[0].blend.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
  pd.colors[0].blend.op_rgb = SG_BLENDOP_ADD;
  pd.colors[0].blend.src_factor_alpha = SG_BLENDFACTOR_ONE;
  pd.colors[0].blend.dst_factor_alpha = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
  pd.colors[0].blend.op_alpha = SG_BLENDOP_ADD;
  pd.label = "ir-main-pipeline";
  s_pip_main = sg_make_pipeline(&pd);

  sg_pipeline_desc bpd = {0};
  bpd.shader = s_shd_bg;
  bpd.primitive_type = SG_PRIMITIVETYPE_TRIANGLES;
  bpd.index_type = SG_INDEXTYPE_NONE;
  bpd.cull_mode = SG_CULLMODE_NONE;
  bpd.label = "ir-bg-pipeline";
  s_pip_bg = sg_make_pipeline(&bpd);

  sg_shader_desc md = {0};
  md.vertex_func.source = s_vs_map;
  md.fragment_func.source = s_fs_map;
  md.uniform_blocks[0].stage = SG_SHADERSTAGE_VERTEX;
  md.uniform_blocks[0].size = 32;
  md.uniform_blocks[0].layout = SG_UNIFORMLAYOUT_NATIVE;
  md.uniform_blocks[0].glsl_uniforms[0].type = SG_UNIFORMTYPE_FLOAT4;
  md.uniform_blocks[0].glsl_uniforms[0].array_count = 1;
  md.uniform_blocks[0].glsl_uniforms[0].glsl_name = "u_map_xform";
  md.uniform_blocks[0].glsl_uniforms[1].type = SG_UNIFORMTYPE_FLOAT4;
  md.uniform_blocks[0].glsl_uniforms[1].array_count = 1;
  md.uniform_blocks[0].glsl_uniforms[1].glsl_name = "u_map_rect";
  md.uniform_blocks[1].stage = SG_SHADERSTAGE_FRAGMENT;
  md.uniform_blocks[1].size = R_MAP_MAX_ROOMS * 16;
  md.uniform_blocks[1].layout = SG_UNIFORMLAYOUT_NATIVE;
  md.uniform_blocks[1].glsl_uniforms[0].type = SG_UNIFORMTYPE_FLOAT4;
  md.uniform_blocks[1].glsl_uniforms[0].array_count = R_MAP_MAX_ROOMS;
  md.uniform_blocks[1].glsl_uniforms[0].glsl_name = "u_room";
  md.views[0].texture.stage = SG_SHADERSTAGE_FRAGMENT;
  md.views[0].texture.image_type = SG_IMAGETYPE_2D;
  md.views[0].texture.sample_type = SG_IMAGESAMPLETYPE_FLOAT;
  md.views[0].texture.multisampled = false;
  md.views[1].texture.stage = SG_SHADERSTAGE_FRAGMENT;
  md.views[1].texture.image_type = SG_IMAGETYPE_2D;
  md.views[1].texture.sample_type = SG_IMAGESAMPLETYPE_FLOAT;
  md.views[1].texture.multisampled = false;
  md.samplers[0].stage = SG_SHADERSTAGE_FRAGMENT;
  md.samplers[0].sampler_type = SG_SAMPLERTYPE_NONFILTERING;
  md.samplers[1].stage = SG_SHADERSTAGE_FRAGMENT;
  md.samplers[1].sampler_type = SG_SAMPLERTYPE_FILTERING;
  md.texture_sampler_pairs[0].stage = SG_SHADERSTAGE_FRAGMENT;
  md.texture_sampler_pairs[0].view_slot = 0;
  md.texture_sampler_pairs[0].sampler_slot = 0;
  md.texture_sampler_pairs[0].glsl_name = "u_info_tex";
  md.texture_sampler_pairs[1].stage = SG_SHADERSTAGE_FRAGMENT;
  md.texture_sampler_pairs[1].view_slot = 1;
  md.texture_sampler_pairs[1].sampler_slot = 1;
  md.texture_sampler_pairs[1].glsl_name = "u_sdf_tex";
  md.label = "ir-map-shader";
  s_shd_map = sg_make_shader(&md);

  sg_pipeline_desc mpd = {0};
  mpd.shader = s_shd_map;
  mpd.primitive_type = SG_PRIMITIVETYPE_TRIANGLES;
  mpd.index_type = SG_INDEXTYPE_NONE;
  mpd.cull_mode = SG_CULLMODE_NONE;
  mpd.colors[0].blend.enabled = true;
  mpd.colors[0].blend.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA;
  mpd.colors[0].blend.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
  mpd.colors[0].blend.op_rgb = SG_BLENDOP_ADD;
  mpd.colors[0].blend.src_factor_alpha = SG_BLENDFACTOR_ONE;
  mpd.colors[0].blend.dst_factor_alpha = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
  mpd.colors[0].blend.op_alpha = SG_BLENDOP_ADD;
  mpd.label = "ir-map-pipeline";
  s_pip_map = sg_make_pipeline(&mpd);

  if (sg_query_pipeline_state(s_pip_main) != SG_RESOURCESTATE_VALID ||
      sg_query_pipeline_state(s_pip_bg) != SG_RESOURCESTATE_VALID ||
      sg_query_pipeline_state(s_pip_map) != SG_RESOURCESTATE_VALID) {
    return false;
  }
  s_ready = true;
  return true;
}

static void r_edt_1d(const float *f, float *d, int n, int *v, float *z) {
  int k = 0;
  v[0] = 0;
  z[0] = -1e20f;
  z[1] = 1e20f;
  for (int q = 1; q < n; q++) {
    float s;
    for (;;) {
      int r = v[k];
      s = ((f[q] + (float)(q * q)) - (f[r] + (float)(r * r))) /
          (float)(2 * q - 2 * r);
      if (s <= z[k]) {
        k--;
      } else {
        break;
      }
    }
    k++;
    v[k] = q;
    z[k] = s;
    z[k + 1] = 1e20f;
  }
  k = 0;
  for (int q = 0; q < n; q++) {
    while (z[k + 1] < (float)q) {
      k++;
    }
    int dx = q - v[k];
    d[q] = (float)(dx * dx) + f[v[k]];
  }
}

static void r_compute_edt_q4(const uint8_t *obs, uint8_t *out_q4,
                             int w, int h) {
  if (w <= 0 || h <= 0) {
    return;
  }
  size_t np = (size_t)w * (size_t)h;
  float *grid = (float *)malloc(np * sizeof(float));
  int maxn = (w > h) ? w : h;
  float *f = (float *)calloc((size_t)maxn, sizeof(float));
  float *d = (float *)malloc((size_t)maxn * sizeof(float));
  int *v = (int *)malloc((size_t)maxn * sizeof(int));
  float *z = (float *)malloc((size_t)(maxn + 1) * sizeof(float));
  if (!grid || !f || !d || !v || !z) {
    free(grid); free(f); free(d); free(v); free(z);
    return;
  }
  const float INF = 1e12f;
  for (int x = 0; x < w; x++) {
    for (int y = 0; y < h; y++) {
      f[y] = obs[(size_t)y * (size_t)w + (size_t)x] ? 0.0f : INF;
    }
    r_edt_1d(f, d, h, v, z);
    for (int y = 0; y < h; y++) {
      grid[(size_t)y * (size_t)w + (size_t)x] = d[y];
    }
  }
  for (int y = 0; y < h; y++) {
    float *row = &grid[(size_t)y * (size_t)w];
    r_edt_1d(row, d, w, v, z);
    uint8_t *dst = &out_q4[(size_t)y * (size_t)w];
    for (int x = 0; x < w; x++) {
      float dist = sqrtf(d[x]);
      int q = (int)(dist * 4.0f + 0.5f);
      if (q > 255) {
        q = 255;
      }
      dst[x] = (uint8_t)q;
    }
  }
  free(grid);
  free(f);
  free(d);
  free(v);
  free(z);
}

bool r_has_floor_blueprint(int floor) {
  if (floor < 0 || floor >= R_MAP_MAX_FLOORS) {
    return false;
  }
  return s_floor_maps[floor].uploaded;
}

bool r_upload_floor_blueprint(int floor, int w, int h,
                              const uint8_t *room_id, const uint8_t *flags) {
  if (!s_ready || floor < 0 || floor >= R_MAP_MAX_FLOORS ||
      !room_id || !flags || w <= 0 || h <= 0) {
    return false;
  }
  FloorGpuMap *fm = &s_floor_maps[floor];
  if (fm->uploaded) {
    return true;
  }
  size_t np = (size_t)w * (size_t)h;
  uint8_t *wall_mask = (uint8_t *)malloc(np);
  uint8_t *out_mask = (uint8_t *)malloc(np);
  uint8_t *wall_sdf = (uint8_t *)malloc(np);
  uint8_t *out_sdf = (uint8_t *)malloc(np);
  uint8_t *info_rgba = (uint8_t *)malloc(np * 4u);
  uint8_t *sdf_rg = (uint8_t *)malloc(np * 2u);
  if (!wall_mask || !out_mask || !wall_sdf || !out_sdf ||
      !info_rgba || !sdf_rg) {
    free(wall_mask); free(out_mask); free(wall_sdf);
    free(out_sdf); free(info_rgba); free(sdf_rg);
    return false;
  }
  bool has_out = false;
  for (size_t i = 0; i < np; i++) {
    wall_mask[i] = ((flags[i] & 3u) != 0) ? 1u : 0u;
    out_mask[i] = ((flags[i] & 4u) != 0) ? 1u : 0u;
    if (out_mask[i]) {
      has_out = true;
    }
  }
  r_compute_edt_q4(wall_mask, wall_sdf, w, h);
  if (has_out) {
    r_compute_edt_q4(out_mask, out_sdf, w, h);
  } else {
    memset(out_sdf, 255, np);
  }

  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      size_t idx = (size_t)y * (size_t)w + (size_t)x;
      uint8_t ra = room_id[idx];
      uint8_t rb = ra;
      uint8_t ro = 0;
      if (wall_sdf[idx] <= 18u) {
        int best_d2 = 999;
        uint8_t best_r = 0;
        for (int dy = -5; dy <= 5; dy++) {
          int ny = y + dy;
          if (ny < 0 || ny >= h) continue;
          const uint8_t *rrow = &room_id[(size_t)ny * (size_t)w];
          for (int dx = -5; dx <= 5; dx++) {
            int nx = x + dx;
            if (nx < 0 || nx >= w) continue;
            uint8_t nr = rrow[nx];
            if (nr == 0 || nr == ra) continue;
            /* Skip outline-only rooms (R28->29 Boiler, R39->40 Generator) for active wall reveal */
            if (nr == 29u || nr == 40u) continue;
            int d2 = dx * dx + dy * dy;
            if (d2 < best_d2) {
              best_d2 = d2;
              best_r = nr;
            }
          }
        }
        if (best_r > 0) {
          rb = best_r;
        }
      }
      if (out_sdf[idx] <= 18u) {
        for (int dy = -4; dy <= 4 && ro == 0; dy++) {
          int ny = y + dy;
          if (ny < 0 || ny >= h) continue;
          const uint8_t *rrow = &room_id[(size_t)ny * (size_t)w];
          for (int dx = -4; dx <= 4; dx++) {
            int nx = x + dx;
            if (nx < 0 || nx >= w) continue;
            uint8_t nr = rrow[nx];
            if (nr != 0) {
              ro = nr;
              break;
            }
          }
        }
      }
      uint8_t st_a = (uint8_t)(((flags[idx] >> 4) & 0x0Fu) * 17u);
      info_rgba[idx * 4u + 0] = ra;
      info_rgba[idx * 4u + 1] = rb;
      info_rgba[idx * 4u + 2] = ro;
      info_rgba[idx * 4u + 3] = st_a;
      sdf_rg[idx * 2u + 0] = wall_sdf[idx];
      sdf_rg[idx * 2u + 1] = out_sdf[idx];
    }
  }

  fm->info_img = sg_make_image(&(sg_image_desc){
    .width = w,
    .height = h,
    .pixel_format = SG_PIXELFORMAT_RGBA8,
    .data = { .ptr = info_rgba, .size = np * 4u },
    .label = "ir-map-info",
  });
  fm->info_view = sg_make_view(&(sg_view_desc){
    .texture = { .image = fm->info_img },
    .label = "ir-map-info-view",
  });
  fm->sdf_img = sg_make_image(&(sg_image_desc){
    .width = w,
    .height = h,
    .pixel_format = SG_PIXELFORMAT_RG8,
    .data = { .ptr = sdf_rg, .size = np * 2u },
    .label = "ir-map-sdf",
  });
  fm->sdf_view = sg_make_view(&(sg_view_desc){
    .texture = { .image = fm->sdf_img },
    .label = "ir-map-sdf-view",
  });
  fm->w = w;
  fm->h = h;
  fm->uploaded = true;

  free(wall_mask);
  free(out_mask);
  free(wall_sdf);
  free(out_sdf);
  free(info_rgba);
  free(sdf_rg);
  return true;
}

void r_map_invalidate_floors(void) {
  if (!s_ready) {
    s_map_params.enabled = false;
    return;
  }
  for (int i = 0; i < R_MAP_MAX_FLOORS; i++) {
    if (s_floor_maps[i].uploaded) {
      sg_destroy_view(s_floor_maps[i].info_view);
      sg_destroy_image(s_floor_maps[i].info_img);
      sg_destroy_view(s_floor_maps[i].sdf_view);
      sg_destroy_image(s_floor_maps[i].sdf_img);
      s_floor_maps[i].uploaded = false;
      s_floor_maps[i].w = 0;
      s_floor_maps[i].h = 0;
    }
  }
  s_map_params.enabled = false;
}

void r_set_map_params(const MapRenderParams *params) {
  if (params) {
    s_map_params = *params;
  } else {
    s_map_params.enabled = false;
  }
}

void r_shutdown(void) {
  if (!s_ready) {
    return;
  }
  for (int i = 0; i < R_MAP_MAX_FLOORS; i++) {
    if (s_floor_maps[i].uploaded) {
      sg_destroy_view(s_floor_maps[i].info_view);
      sg_destroy_image(s_floor_maps[i].info_img);
      sg_destroy_view(s_floor_maps[i].sdf_view);
      sg_destroy_image(s_floor_maps[i].sdf_img);
      s_floor_maps[i].uploaded = false;
    }
  }
  sg_destroy_pipeline(s_pip_map);
  sg_destroy_shader(s_shd_map);
  sg_destroy_sampler(s_smp_nearest);
  sg_destroy_pipeline(s_pip_main);
  sg_destroy_pipeline(s_pip_bg);
  sg_destroy_shader(s_shd_main);
  sg_destroy_shader(s_shd_bg);
  sg_destroy_sampler(s_smp);
  sg_destroy_view(s_view);
  sg_destroy_image(s_img);
  sg_destroy_buffer(s_vbuf);
  s_ready = false;
}

void r_begin_frame(int fb_w, int fb_h, float time, float logical_h) {
  s_fb_w = fb_w;
  s_fb_h = fb_h;
  s_logical_h = logical_h;
  if (fb_h <= 0) {
    s_logical_h = logical_h;
    s_logical_w = 1920.0f;
    s_scale = 1.0f;
  } else {
    s_scale = (float)fb_h / logical_h;
    s_logical_w = (float)fb_w / s_scale;
  }
  s_time = time;
  s_global_alpha = 1.0f;
  s_nv = 0;
  s_map_params.enabled = false;
}

void r_set_global_alpha(float alpha) {
  s_global_alpha = alpha < 0.0f ? 0.0f : (alpha > 1.0f ? 1.0f : alpha);
}

void r_end_frame(void) {
  if (!s_ready) {
    return;
  }
  if (s_nv > 0) {
    sg_write_buffer_transient(&(sg_write_buffer_desc){
      .src.data = {
        .ptr = s_vtx,
        .size = (size_t)s_nv * sizeof(RVtx),
      },
      .dst.buffer = s_vbuf,
    });
  }

  sg_pass pass = {0};
  pass.action.colors[0].load_action = SG_LOADACTION_CLEAR;
  pass.action.colors[0].store_action = SG_STOREACTION_STORE;
  pass.action.colors[0].clear_value = (sg_color){ 0.0157f, 0.0157f, 0.0196f, 1.0f };
  pass.swapchain = sglue_swapchain();

  sg_begin_pass(&pass);

  sg_apply_pipeline(s_pip_bg);
  float bg_data[4] = {
    (float)s_fb_w, (float)s_fb_h, s_time, s_logical_h
  };
  sg_apply_uniforms(0, &(sg_range){ .ptr = bg_data, .size = sizeof(bg_data) });
  sg_draw(0, 3, 1);

  if (s_map_params.enabled && s_map_params.floor >= 0 &&
      s_map_params.floor < R_MAP_MAX_FLOORS &&
      s_floor_maps[s_map_params.floor].uploaded) {
    const FloorGpuMap *fm = &s_floor_maps[s_map_params.floor];
    sg_apply_pipeline(s_pip_map);
    sg_apply_bindings(&(sg_bindings){
      .views[0] = fm->info_view,
      .views[1] = fm->sdf_view,
      .samplers[0] = s_smp_nearest,
      .samplers[1] = s_smp,
    });
    float map_vs_u[8] = {
      2.0f / s_logical_w, -2.0f / s_logical_h, -1.0f, 1.0f,
      s_map_params.map_ox, s_map_params.map_oy,
      s_map_params.map_w, s_map_params.map_h
    };
    sg_apply_uniforms(0, &(sg_range){ .ptr = map_vs_u, .size = sizeof(map_vs_u) });
    sg_apply_uniforms(1, &(sg_range){
      .ptr = s_map_params.room_state,
      .size = sizeof(s_map_params.room_state),
    });
    sg_draw(0, 6, 1);
  }

  if (s_nv > 0) {
    sg_apply_pipeline(s_pip_main);
    sg_apply_bindings(&(sg_bindings){
      .vertex_buffers[0] = s_vbuf,
      .views[0] = s_view,
      .samplers[0] = s_smp,
    });
    float xform[4] = {
      2.0f / s_logical_w, -2.0f / s_logical_h, -1.0f, 1.0f
    };
    sg_apply_uniforms(0, &(sg_range){ .ptr = xform, .size = sizeof(xform) });
    sg_draw(0, s_nv, 1);
  }

  sg_end_pass();
  sg_commit();
}

float r_logical_w(void) { return s_logical_w; }
float r_logical_h(void) { return s_logical_h; }
float r_fb_scale(void) { return s_scale; }
