#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "renderer.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define GRID_X 1228.0f
#define GRID_Y 224.0f
#define SLOT_SZ 86.0f
#define SLOT_GAP 12.0f
#define DESC_X 1228.0f
#define DESC_Y 540.0f
#define DESC_W 420.0f
#define QUICK_CX 945.0f
#define QUICK_CY 432.0f
#define CURSOR_RADIUS 13.5f

#define FILE_WRAP_MAX 300
#define FILE_LINE_LEN 192
#define FILE_LINES_PER_PAGE 18
#define FILE_VIEW_W 1060.0f

#define HX(rgb) ir_hex((rgb), 1.0f)
#define HXA(rgb, a) ir_hex((rgb), (a))

/* ------------------------------------------------------------------ */
/* File text wrapping                                                  */
/* ------------------------------------------------------------------ */

static char s_wrap_lines[FILE_WRAP_MAX][FILE_LINE_LEN];

static int wrap_file_body(int file_id) {
  const FileDef *fd = file_def(file_id);
  if (!fd) {
    return 0;
  }
  const char *p = fd->body;
  int n = 0;
  char cur[FILE_LINE_LEN];
  int cur_len = 0;
  cur[0] = '\0';
  while (*p && n < FILE_WRAP_MAX) {
    if (*p == '\n') {
      cur[cur_len] = '\0';
      snprintf(s_wrap_lines[n], FILE_LINE_LEN, "%s", cur);
      n++;
      cur_len = 0;
      cur[0] = '\0';
      p++;
      continue;
    }
    const char *w0 = p;
    while (*p && *p != ' ' && *p != '\n') {
      p++;
    }
    int wl = (int)(p - w0);
    if (wl > FILE_LINE_LEN - 2) {
      wl = FILE_LINE_LEN - 2;
    }
    char word[FILE_LINE_LEN];
    memcpy(word, w0, (size_t)wl);
    word[wl] = '\0';
    int extra = (cur_len > 0 ? 1 : 0) + wl;
    if (cur_len + extra < FILE_LINE_LEN - 1) {
      if (cur_len > 0) {
        cur[cur_len++] = ' ';
      }
      memcpy(cur + cur_len, word, (size_t)wl);
      cur_len += wl;
      cur[cur_len] = '\0';
      if (r_text_width(F_REG_20, cur) > FILE_VIEW_W && cur_len > wl) {
        int cut = cur_len - wl - 1;
        if (cut < 0) cut = 0;
        cur[cut] = '\0';
        snprintf(s_wrap_lines[n], FILE_LINE_LEN, "%s", cur);
        n++;
        if (n >= FILE_WRAP_MAX) {
          break;
        }
        memcpy(cur, word, (size_t)wl);
        cur_len = wl;
        cur[wl] = '\0';
      }
    } else {
      if (cur_len > 0) {
        snprintf(s_wrap_lines[n], FILE_LINE_LEN, "%s", cur);
        n++;
        if (n >= FILE_WRAP_MAX) {
          break;
        }
      }
      memcpy(cur, word, (size_t)wl);
      cur_len = wl;
      cur[wl] = '\0';
    }
    if (*p == ' ') {
      p++;
    }
  }
  if (cur_len > 0 && n < FILE_WRAP_MAX) {
    snprintf(s_wrap_lines[n], FILE_LINE_LEN, "%s", cur);
    n++;
  }
  return n;
}

int ui_file_page_count(int file_id) {
  int n = wrap_file_body(file_id);
  int pages = (n + FILE_LINES_PER_PAGE - 1) / FILE_LINES_PER_PAGE;
  return pages < 1 ? 1 : pages;
}

/* ------------------------------------------------------------------ */
/* Item shapes                                                         */
/* ------------------------------------------------------------------ */

static void xform_poly(const float *in, int n, float cx, float cy, float sx,
                       float sy, float scale, float *out) {
  for (int i = 0; i < n; i++) {
    out[i * 2] = cx + in[i * 2] * sx * scale;
    out[i * 2 + 1] = cy + in[i * 2 + 1] * sy * scale;
  }
}

static void draw_radial_glow(float cx, float cy, float radius, uint32_t color,
                             float strength, int steps) {
  if (steps < 1) steps = 1;
  for (int i = steps - 1; i >= 0; i--) {
    float r = radius * (float)(i + 1) / (float)steps;
    r_circle(cx, cy, r, ir_hex(color, strength / (float)steps));
  }
}

static void draw_shape_impl(ItemShape shape, uint32_t color, uint32_t color2,
                            float cx, float cy, float size, float alpha) {
  static const float cross_poly[] = {
    -0.34f, -1.0f, 0.34f, -1.0f, 0.34f, -0.34f, 1.0f, -0.34f,
    1.0f, 0.34f, 0.34f, 0.34f, 0.34f, 1.0f, -0.34f, 1.0f,
    -0.34f, 0.34f, -1.0f, 0.34f, -1.0f, -0.34f, -0.34f, -0.34f
  };
  static const float handgun_poly[] = {
    -1.0f, -0.54f, 0.42f, -0.54f, 1.0f, 0.0f, 0.42f, 0.54f, -1.0f, 0.54f
  };
  static const float diamond_poly[] = {
    0.0f, -1.0f, 0.72f, 0.0f, 0.0f, 1.0f, -0.72f, 0.0f
  };
  static const float tri_poly[] = {
    0.0f, -1.0f, 0.90f, 0.78f, -0.90f, 0.78f
  };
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

  const float *base = cross_poly;
  int n = 12;
  float sx = size * 0.5f;
  float sy = size * 0.5f;
  switch (shape) {
    case SHAPE_CROSS:
      base = cross_poly; n = 12; break;
    case SHAPE_HANDGUN:
      base = handgun_poly; n = 5; sx = size * 0.54f; sy = size * 0.54f; break;
    case SHAPE_DIAMOND:
      base = diamond_poly; n = 4; break;
    case SHAPE_TRIANGLE:
      base = tri_poly; n = 3; break;
    case SHAPE_HEXAGON:
      base = hex_poly; n = 6; break;
    case SHAPE_TRAPEZOID:
      base = trap_poly; n = 4; break;
    case SHAPE_SQUARE:
      base = square_poly; n = 4; break;
    default:
      break;
  }
  if (shape == SHAPE_HANDGUN) {
    sx = size * 0.52f;
    sy = size * 0.52f;
  } else {
    sx = size * 0.5f * (shape == SHAPE_DIAMOND ? 1.05f : 1.0f);
    sy = size * 0.5f * (shape == SHAPE_TRIANGLE ? 0.96f : 1.0f);
  }

  float pts[24];
  /* Dark outline */
  xform_poly(base, n, cx, cy, sx, sy, 1.16f, pts);
  r_poly_fan(pts, n, cx, cy, ir_rgb(0.026f, 0.029f, 0.032f, 0.95f * alpha));
  /* Main fill */
  xform_poly(base, n, cx, cy, sx, sy, 1.0f, pts);
  if (shape == SHAPE_CROSS && color2 != 0) {
    IrColor cols[24];
    for (int i = 0; i < n; i++) {
      cols[i] = (pts[i * 2] < cx) ? ir_hex(color, alpha) : ir_hex(color2, alpha);
    }
    r_poly_fan_col(pts, cols, n, cx, cy, ir_hex(0x8b4bc9, alpha));
  } else {
    r_poly_fan(pts, n, cx, cy, ir_hex(color, alpha));
  }
  /* Inner highlight / bevel */
  xform_poly(base, n, cx, cy, sx, sy, 0.52f, pts);
  r_poly_fan(pts, n, cx, cy, ir_rgb(1.0f, 1.0f, 1.0f, 0.15f * alpha));
  /* Small specular notch near top-left for a refined bevel */
  if (n >= 4) {
    float hx[24];
    xform_poly(base, n, cx - sx * 0.10f, cy - sy * 0.12f, sx, sy, 0.30f, hx);
    r_poly_fan(hx, n, cx - sx * 0.10f, cy - sy * 0.12f,
               ir_rgb(1.0f, 1.0f, 1.0f, 0.10f * alpha));
  }
}

static void draw_item_shape(ItemId id, float cx, float cy, float size,
                            float alpha, bool glow) {
  const ItemDef *d = item_def(id);
  if (!d) {
    return;
  }
  if (glow) {
    draw_radial_glow(cx, cy, size * 1.05f, d->color, 0.20f * alpha, 6);
  }
  draw_shape_impl(d->shape, d->color, d->color2, cx, cy, size, alpha);
}

static void draw_check(float cx, float cy, float s, float alpha) {
  IrColor glow = ir_hex(0xc82828, 0.22f * alpha);
  r_line(cx - 7.0f * s, cy, cx - 2.0f * s, cy + 5.0f * s, 5.0f * s, glow);
  r_line(cx - 2.0f * s, cy + 5.0f * s, cx + 7.0f * s, cy - 5.5f * s, 5.0f * s, glow);
  IrColor col = ir_hex(0xc82828, alpha);
  r_circle(cx - 7.0f * s, cy, 1.6f * s, col);
  r_circle(cx - 2.0f * s, cy + 5.0f * s, 1.6f * s, col);
  r_circle(cx + 7.0f * s, cy - 5.5f * s, 1.6f * s, col);
  r_line(cx - 7.0f * s, cy, cx - 2.0f * s, cy + 5.0f * s, 2.6f * s, col);
  r_line(cx - 2.0f * s, cy + 5.0f * s, cx + 7.0f * s, cy - 5.5f * s, 2.6f * s, col);
}

/* ------------------------------------------------------------------ */
/* Vector icons                                                        */
/* ------------------------------------------------------------------ */

static void icon_tab_map(float cx, float cy, float s, IrColor col) {
  float pts[16] = {
    cx - 0.42f * s, cy - 0.28f * s,
    cx - 0.14f * s, cy - 0.36f * s,
    cx + 0.14f * s, cy - 0.26f * s,
    cx + 0.42f * s, cy - 0.34f * s,
    cx + 0.42f * s, cy + 0.30f * s,
    cx + 0.14f * s, cy + 0.38f * s,
    cx - 0.14f * s, cy + 0.28f * s,
    cx - 0.42f * s, cy + 0.36f * s
  };
  r_poly_fan(pts, 8, cx, cy, col);
  IrColor cut = HXA(0x0a0a0c, 0.85f * col.a);
  r_line(cx - 0.14f * s, cy - 0.30f * s, cx - 0.14f * s, cy + 0.31f * s, 1.8f, cut);
  r_line(cx + 0.14f * s, cy - 0.22f * s, cx + 0.14f * s, cy + 0.36f * s, 1.8f, cut);
  /* Location pin cutout */
  r_circle(cx, cy - 0.03f * s, 0.17f * s, cut);
  r_tri(cx - 0.135f * s, cy + 0.02f * s, cx + 0.135f * s, cy + 0.02f * s,
        cx, cy + 0.22f * s, cut);
  r_circle(cx, cy - 0.03f * s, 0.065f * s, col);
}

static void icon_tab_person(float cx, float cy, float s, IrColor col) {
  r_circle(cx, cy - 0.25f * s, 0.17f * s, col);
  r_round_rect(cx - 0.30f * s, cy + 0.0f * s, 0.60f * s, 0.40f * s,
               0.18f * s, col);
}

static void icon_tab_files(float cx, float cy, float s, IrColor col) {
  IrColor back = ir_alpha(col, 0.52f);
  r_round_rect(cx - 0.16f * s, cy - 0.34f * s, 0.48f * s, 0.62f * s,
               0.035f * s, back);
  r_round_rect(cx - 0.34f * s, cy - 0.36f * s, 0.50f * s, 0.68f * s,
               0.035f * s, col);
  IrColor cut = HXA(0x0a0a0c, 0.9f * col.a);
  r_tri(cx + 0.16f * s, cy - 0.36f * s, cx - 0.02f * s, cy - 0.36f * s,
        cx + 0.16f * s, cy - 0.18f * s, cut);
  r_tri(cx - 0.02f * s, cy - 0.36f * s, cx + 0.16f * s, cy - 0.18f * s,
        cx - 0.02f * s, cy - 0.18f * s, back);
  r_rect(cx - 0.24f * s, cy - 0.10f * s, 0.30f * s, 0.055f * s, cut);
  r_rect(cx - 0.24f * s, cy + 0.04f * s, 0.30f * s, 0.055f * s, cut);
  r_rect(cx - 0.24f * s, cy + 0.18f * s, 0.20f * s, 0.055f * s, cut);
}

static void icon_doc(float cx, float cy, float s, IrColor col) {
  r_round_rect_outline(cx - 0.34f * s, cy - 0.44f * s, 0.68f * s, 0.88f * s,
                       2.0f, 1.4f, col);
  r_rect(cx - 0.19f * s, cy - 0.20f * s, 0.38f * s, 1.6f, col);
  r_rect(cx - 0.19f * s, cy - 0.02f * s, 0.38f * s, 1.6f, col);
  r_rect(cx - 0.19f * s, cy + 0.16f * s, 0.26f * s, 1.6f, col);
}

static void icon_item_box(float cx, float cy, float s, IrColor col,
                          IrColor bg) {
  r_arc(cx, cy - 0.26f * s, 0.20f * s, (float)M_PI, 2.0f * (float)M_PI,
        2.3f, col, false);
  r_round_rect(cx - 0.43f * s, cy - 0.25f * s, 0.86f * s, 0.25f * s,
               0.05f * s, bg);
  r_round_rect_outline(cx - 0.46f * s, cy - 0.28f * s, 0.92f * s, 0.30f * s,
                       0.07f * s, 2.2f, col);
  r_round_rect_outline(cx - 0.42f * s, cy + 0.02f * s, 0.84f * s, 0.44f * s,
                       0.06f * s, 2.2f, col);
  r_line(cx - 0.27f * s, cy - 0.26f * s, cx - 0.27f * s, cy + 0.44f * s,
         1.5f, ir_alpha(col, 0.8f * col.a));
  r_line(cx + 0.27f * s, cy - 0.26f * s, cx + 0.27f * s, cy + 0.44f * s,
         1.5f, ir_alpha(col, 0.8f * col.a));
  r_round_rect(cx - 0.10f * s, cy - 0.07f * s, 0.20f * s, 0.20f * s,
               0.03f * s, col);
  r_round_rect(cx - 0.052f * s, cy - 0.025f * s, 0.104f * s, 0.11f * s,
               0.02f * s, bg);
}

static void icon_typewriter(float cx, float cy, float s, IrColor col,
                            IrColor bg) {
  /* Paper sheet */
  r_round_rect(cx - 0.20f * s, cy - 0.48f * s, 0.40f * s, 0.42f * s,
               0.03f * s, bg);
  r_round_rect_outline(cx - 0.20f * s, cy - 0.48f * s, 0.40f * s, 0.42f * s,
                       0.03f * s, 1.9f, col);
  for (int k = 0; k < 3; k++) {
    r_rect(cx - 0.11f * s, cy - 0.39f * s + (float)k * 0.095f * s,
           0.22f * s, 1.5f, ir_alpha(col, 0.8f * col.a));
  }
  /* Carriage bar */
  r_round_rect(cx - 0.48f * s, cy - 0.11f * s, 0.96f * s, 0.14f * s,
               0.05f * s, col);
  /* Body */
  r_round_rect(cx - 0.38f * s, cy + 0.02f * s, 0.76f * s, 0.42f * s,
               0.08f * s, col);
  r_round_rect(cx - 0.32f * s, cy + 0.08f * s, 0.64f * s, 0.30f * s,
               0.045f * s, bg);
  for (int row = 0; row < 2; row++) {
    for (int k = 0; k < 4; k++) {
      r_circle(cx - 0.20f * s + (float)k * 0.135f * s,
               cy + 0.17f * s + (float)row * 0.11f * s,
               0.032f * s, col);
    }
  }
  /* Side knob */
  r_ring(cx + 0.47f * s, cy - 0.02f * s, 0.085f * s, 0.045f * s, col);
}

static void icon_warning(float cx, float cy, float s, IrColor col) {
  float pts[6] = {
    cx, cy - 0.46f * s,
    cx + 0.50f * s, cy + 0.42f * s,
    cx - 0.50f * s, cy + 0.42f * s
  };
  r_polyline(pts, 3, 0.066f * s, col, true);
  r_line(cx, cy - 0.15f * s, cx, cy + 0.12f * s, 0.072f * s, col);
  r_circle(cx, cy + 0.272f * s, 0.045f * s, col);
}

static void icon_shield(float cx, float cy, float s, IrColor col,
                        IrColor cut) {
  float pts[14] = {
    cx - 0.34f * s, cy - 0.42f * s,
    cx + 0.34f * s, cy - 0.42f * s,
    cx + 0.34f * s, cy - 0.02f * s,
    cx + 0.24f * s, cy + 0.24f * s,
    cx, cy + 0.44f * s,
    cx - 0.24f * s, cy + 0.24f * s,
    cx - 0.34f * s, cy - 0.02f * s
  };
  r_poly_fan(pts, 7, cx, cy, col);
  r_line(cx, cy - 0.24f * s, cx, cy + 0.28f * s, 0.085f * s, cut);
  r_line(cx - 0.16f * s, cy + 0.02f * s, cx + 0.16f * s, cy + 0.02f * s,
         0.085f * s, cut);
}

static void icon_dpad(float cx, float cy, float s, IrColor col, IrColor bg) {
  r_line(cx, cy - 0.30f * s, cx, cy + 0.30f * s, 0.14f * s, col);
  r_line(cx - 0.30f * s, cy, cx + 0.30f * s, cy, 0.14f * s, col);
  r_circle(cx, cy, 0.12f * s, bg);
  r_circle(cx, cy, 0.055f * s, col);
  r_tri(cx, cy - 0.43f * s, cx - 0.10f * s, cy - 0.28f * s,
        cx + 0.10f * s, cy - 0.28f * s, col);
  r_tri(cx, cy + 0.43f * s, cx - 0.10f * s, cy + 0.28f * s,
        cx + 0.10f * s, cy + 0.28f * s, col);
  r_tri(cx - 0.43f * s, cy, cx - 0.28f * s, cy - 0.10f * s,
        cx - 0.28f * s, cy + 0.10f * s, col);
  r_tri(cx + 0.43f * s, cy, cx + 0.28f * s, cy - 0.10f * s,
        cx + 0.28f * s, cy + 0.10f * s, col);
}

static void icon_keyhole(float cx, float cy, float s, IrColor col) {
  r_ring(cx, cy - 0.14f * s, 0.24f * s, 0.085f * s, col);
  float pts[8] = {
    cx - 0.09f * s, cy + 0.02f * s,
    cx + 0.09f * s, cy + 0.02f * s,
    cx + 0.18f * s, cy + 0.42f * s,
    cx - 0.18f * s, cy + 0.42f * s
  };
  r_poly_fan(pts, 4, cx, cy + 0.22f * s, col);
}

/* ------------------------------------------------------------------ */
/* Keycaps, hints, rule helpers                                        */
/* ------------------------------------------------------------------ */

typedef struct UiHint {
  const char *key;
  const char *label;
} UiHint;

static float keycap_w(FontId f, const char *label, float h) {
  float tw = r_text_width(f, label);
  float w = tw + h * 0.80f;
  if (w < h * 1.15f) w = h * 1.15f;
  return w;
}

static float draw_keycap_w(float x, float y_center, const char *label,
                           FontId font, float h, float min_w, float alpha) {
  float w = keycap_w(font, label, h);
  if (w < min_w) w = min_w;
  float top = y_center - h * 0.5f;
  r_round_rect(x, top + 2.0f, w, h, h * 0.22f, ir_rgb(0.0f, 0.0f, 0.0f, 0.40f * alpha));
  r_round_rect_grad(x, top, w, h, h * 0.22f,
                    ir_hex(0x2b2b2e, 0.96f * alpha),
                    ir_hex(0x121214, 0.96f * alpha));
  r_round_rect_outline(x, top, w, h, h * 0.22f, 1.3f,
                       ir_hex(0xd0d0ca, 0.72f * alpha));
  float ty = y_center - r_font_line_height(font) * 0.5f - 0.5f;
  r_text_align(font, x + w * 0.5f, ty, ir_hex(0xf0f0ec, alpha),
               IR_ALIGN_CENTER, label);
  return w;
}

static float draw_keycap(float x, float y_center, const char *label,
                         FontId font, float h, float alpha) {
  return draw_keycap_w(x, y_center, label, font, h, 0.0f, alpha);
}

static void draw_hints_right(const UiHint *hints, int n, float right_x,
                             float yc, float alpha) {
  const float hcap = 24.0f;
  const FontId kf = F_SEMI_13;
  const FontId lf = F_REG_17;
  float widths[8];
  float total = 0.0f;
  for (int i = 0; i < n && i < 8; i++) {
    widths[i] = keycap_w(kf, hints[i].key, hcap) + 7.0f +
                r_text_width(lf, hints[i].label);
    total += widths[i];
    if (i < n - 1) total += 22.0f;
  }
  float x = right_x - total;
  for (int i = 0; i < n && i < 8; i++) {
    float kw = draw_keycap(x, yc, hints[i].key, kf, hcap, alpha);
    x += kw + 7.0f;
    r_text(lf, x, yc - r_font_line_height(lf) * 0.5f,
           ir_hex(0xcfcfcc, alpha), hints[i].label);
    x += r_text_width(lf, hints[i].label) + 22.0f;
  }
}

static void draw_hints_centered(const UiHint *hints, int n, float cx,
                                float yc, float hcap, FontId kf, FontId lf,
                                float gap, float alpha) {
  float widths[12];
  float total = 0.0f;
  for (int i = 0; i < n && i < 12; i++) {
    widths[i] = keycap_w(kf, hints[i].key, hcap) + 7.0f +
                r_text_width(lf, hints[i].label);
    total += widths[i];
    if (i < n - 1) total += gap;
  }
  float x = cx - total * 0.5f;
  for (int i = 0; i < n && i < 12; i++) {
    float kw = draw_keycap(x, yc, hints[i].key, kf, hcap, alpha);
    x += kw + 7.0f;
    r_text(lf, x, yc - r_font_line_height(lf) * 0.5f,
           ir_hex(0xd6d6d4, alpha), hints[i].label);
    x += r_text_width(lf, hints[i].label) + gap;
  }
}

static void draw_fade_rule(float y, float x0, float x1, float alpha) {
  float mid = x0 + (x1 - x0) * 0.5f;
  r_rect_grad_h(x0, y, mid - x0, 1.2f,
                ir_rgb(1.0f, 1.0f, 1.0f, 0.0f),
                ir_rgb(1.0f, 1.0f, 1.0f, 0.20f * alpha));
  r_rect_grad_h(mid, y, x1 - mid, 1.2f,
                ir_rgb(1.0f, 1.0f, 1.0f, 0.20f * alpha),
                ir_rgb(1.0f, 1.0f, 1.0f, 0.0f));
}

/* ------------------------------------------------------------------ */
/* Font selection                                                      */
/* ------------------------------------------------------------------ */

static FontId label_font_for_zoom(float z) {
  if (z < 1.75f) return F_REG_20;
  if (z < 2.35f) return F_REG_24;
  if (z < 3.20f) return F_REG_28;
  return F_REG_32;
}

/* ------------------------------------------------------------------ */
/* Health monitor (ECG)                                                */
/* ------------------------------------------------------------------ */

static float ecg_wave(float ph) {
  float v = 0.0f;
  float d;
  d = (ph - 0.14f) / 0.032f; v += 0.10f * expf(-d * d);
  d = (ph - 0.270f) / 0.012f; v -= 0.13f * expf(-d * d);
  d = (ph - 0.300f) / 0.014f; v += 1.00f * expf(-d * d);
  d = (ph - 0.335f) / 0.016f; v -= 0.29f * expf(-d * d);
  d = (ph - 0.470f) / 0.048f; v += 0.21f * expf(-d * d);
  return v;
}

static void draw_ecg(const Game *g, float x, float y, float w, float h) {
  /* Frame + background */
  r_rect(x - 3.0f, y - 3.0f, w + 6.0f, h + 6.0f, ir_hex(0x000000, 0.45f));
  r_rect_grad_v(x, y, w, h, ir_hex(0x071b0e, 0.82f), ir_hex(0x041209, 0.82f));
  /* Grid */
  for (int i = 0; i <= 19; i++) {
    float gx = x + (float)i * w / 19.0f;
    r_rect(gx, y, 1.0f, h, ir_hex(0x0e2c19, 0.85f));
  }
  for (int i = 0; i <= 10; i++) {
    float gy = y + (float)i * h / 10.0f;
    r_rect(x, gy, w, 1.0f, ir_hex(0x0e2c19, 0.85f));
  }
  r_rect_outline(x, y, w, h, 1.4f, ir_hex(0x123a22, 0.9f));

  const int n = 150;
  float pts[150 * 2];
  IrColor cols[150];
  float base_y = y + 92.0f;
  float amp = 50.0f;
  for (int i = 0; i < n; i++) {
    float u = (float)i / (float)(n - 1);
    double p = (double)g->time * 0.62 - (1.0 - (double)u) * 1.55;
    float ph = (float)(p - floor(p));
    float v = ecg_wave(ph);
    pts[i * 2] = x + 12.0f + u * (w - 24.0f);
    pts[i * 2 + 1] = base_y - v * amp;
    float trail = 0.18f + 0.82f * ir_smoothstep(0.10f, 1.0f, u);
    float inten = 0.55f + 0.45f * ir_minf(1.0f, fabsf(v) * 1.4f);
    cols[i] = ir_hex(0x1ec85a, trail * inten);
  }
  /* Phosphor glow passes */
  for (int pass = 0; pass < 3; pass++) {
    IrColor glow_cols[150];
    float mul = (pass == 0) ? 0.07f : ((pass == 1) ? 0.22f : 1.0f);
    float th = (pass == 0) ? 8.0f : ((pass == 1) ? 4.0f : 1.7f);
    for (int i = 0; i < n; i++) {
      glow_cols[i] = ir_alpha(cols[i], mul);
    }
    r_polyline_cols(pts, n, th, glow_cols, false);
  }

  /* "FINE" label with faint glow */
  float fy = y + h - 42.0f;
  r_text_align(F_SEMI_20, x + 19.0f, fy + 1.0f, ir_hex(0x1b8a42, 0.28f), IR_ALIGN_LEFT, "FINE");
  r_text_align(F_SEMI_20, x + 17.0f, fy + 1.0f, ir_hex(0x1b8a42, 0.28f), IR_ALIGN_LEFT, "FINE");
  r_text_align(F_SEMI_20, x + 18.0f, fy, ir_hex(0x1b8a42, 0.95f), IR_ALIGN_LEFT, "FINE");
  /* tiny heartbeat tick left of the label */
  r_circle(x + 8.0f, fy + 12.0f, 2.2f, ir_hex(0x1b8a42, 0.9f));
}

/* ------------------------------------------------------------------ */
/* Slots                                                               */
/* ------------------------------------------------------------------ */

typedef enum SlotState {
  SLOT_NORMAL = 0,
  SLOT_SELECTED,
  SLOT_SOURCE,
  SLOT_COMBINE_VALID,
  SLOT_COMBINE_INVALID,
  SLOT_TARGET,
  SLOT_LOCKED
} SlotState;

static void draw_slot(const Game *g, float x, float y, const ItemStack *st,
                      SlotState state, bool show_e, float alpha) {
  const float sz = SLOT_SZ;
  float pulse = 0.5f + 0.5f * sinf(g->time * 6.0f);
  r_round_rect_grad(x, y, sz, sz, 3.0f, ir_hex(0x19191b, 0.94f * alpha),
                    ir_hex(0x0c0c0e, 0.94f * alpha));
  r_rect(x + 3.0f, y + 1.5f, sz - 6.0f, 1.0f, ir_hex(0xffffff, 0.05f * alpha));
  IrColor border = ir_hex(0x4b4b4f, 0.95f * alpha);
  float bth = 1.5f;
  if (state == SLOT_SELECTED) {
    for (int k = 3; k >= 1; k--) {
      float e = (float)k * 2.2f;
      r_round_rect_outline(x - e, y - e, sz + 2.0f * e, sz + 2.0f * e,
                           3.0f + e * 0.5f, 1.4f,
                           ir_hex(0xe8e8e0, 0.055f * (float)k * alpha));
    }
    border = ir_hex(0xe8e8e0, 0.98f * alpha);
    bth = 2.6f;
  } else if (state == SLOT_SOURCE) {
    r_round_rect_outline(x - 5.0f, y - 5.0f, sz + 10.0f, sz + 10.0f, 5.0f,
                         1.3f, ir_hex(0xf4da84, 0.24f * alpha));
    border = ir_hex(0xf4da84, 0.95f * alpha);
    bth = 2.4f;
  } else if (state == SLOT_COMBINE_VALID) {
    for (int k = 3; k >= 1; k--) {
      float e = (float)k * 2.2f;
      r_round_rect_outline(x - e, y - e, sz + 2.0f * e, sz + 2.0f * e,
                           3.0f + e * 0.5f, 1.4f,
                           ir_hex(0x7ad47a, (0.05f + 0.05f * pulse) * (float)k * alpha));
    }
    border = ir_hex(0x7ad47a, (0.70f + 0.30f * pulse) * alpha);
    bth = 2.6f;
  } else if (state == SLOT_COMBINE_INVALID) {
    border = ir_hex(0x353538, 0.8f * alpha);
  } else if (state == SLOT_TARGET) {
    for (int k = 3; k >= 1; k--) {
      float e = (float)k * 2.2f;
      r_round_rect_outline(x - e, y - e, sz + 2.0f * e, sz + 2.0f * e,
                           3.0f + e * 0.5f, 1.4f,
                           ir_hex(0xf4da84, 0.06f * (float)k * alpha));
    }
    border = ir_hex(0xf4da84, (0.72f + 0.28f * pulse) * alpha);
    bth = 2.6f;
  } else if (state == SLOT_LOCKED) {
    border = ir_hex(0x2b2b2e, 0.75f * alpha);
    bth = 1.2f;
  }
  r_round_rect_outline(x, y, sz, sz, 3.0f, bth, border);

  if (!st || st->id == ITEM_NONE) {
    float m = 14.0f;
    IrColor xc = ir_hex(state == SLOT_LOCKED ? 0x232326 : 0x3d3d40, alpha);
    r_line(x + m, y + m, x + sz - m, y + sz - m, 1.5f, xc);
    r_line(x + sz - m, y + m, x + m, y + sz - m, 1.5f, xc);
    return;
  }
  const ItemDef *d = item_def(st->id);
  if (!d) {
    return;
  }
  float ca = (state == SLOT_COMBINE_INVALID) ? alpha * 0.32f : alpha;
  draw_item_shape(st->id, x + sz * 0.5f, y + sz * 0.5f, 46.0f, ca, false);
  if (show_e && st->equipped) {
    r_text(F_SEMI_14, x + 9.0f, y + 5.0f, ir_hex(0xf4f4f0, alpha), "E");
  }
  if (d->show_count) {
    char cnt[16];
    snprintf(cnt, sizeof(cnt), "%d", st->count);
    IrColor cc;
    if (st->count == 0) {
      cc = ir_hex(0xd03a3a, alpha);
    } else if (d->weapon) {
      cc = ir_hex(0x7ad47a, alpha);
    } else {
      cc = ir_hex(0xe2e2e0, alpha);
    }
    r_text_align(F_SEMI_15, x + sz - 8.0f, y + sz - 22.0f, cc,
                 IR_ALIGN_RIGHT, cnt);
  }
  if (st->used) {
    draw_check(x + sz - 15.0f, y + sz - 15.0f, 1.0f, alpha);
  }
}

/* ------------------------------------------------------------------ */
/* Shared panels / description / modal / toast / FPS                   */
/* ------------------------------------------------------------------ */

static void draw_item_desc(const Game *g, const ItemStack *st, float x,
                           float y, float w, float alpha, bool highlight) {
  if (highlight) {
    float pulse = ir_clampf(g->examine_t / 1.8f, 0.0f, 1.0f);
    for (int k = 3; k >= 1; k--) {
      float e = (float)k * 2.4f;
      r_round_rect_outline(x - 14.0f - e, y - 10.0f - e, w + 28.0f + 2.0f * e,
                           212.0f + 2.0f * e, 4.0f + e * 0.4f, 1.4f,
                           ir_hex(0xe8e8e0, 0.05f * pulse * (float)k * alpha));
    }
    r_round_rect(x - 14.0f, y - 10.0f, w + 28.0f, 212.0f, 4.0f,
                 ir_hex(0xe8e8e0, 0.045f * pulse * alpha));
    r_round_rect_outline(x - 14.0f, y - 10.0f, w + 28.0f, 212.0f, 4.0f, 2.0f,
                         ir_hex(0xe8e8e0, 0.62f * pulse * alpha));
  }
  r_rect_grad_h(x, y, w, 1.0f, ir_rgb(1.0f, 1.0f, 1.0f, 0.22f * alpha),
                ir_rgb(1.0f, 1.0f, 1.0f, 0.06f * alpha));
  if (st && st->id != ITEM_NONE) {
    const ItemDef *d = item_def(st->id);
    if (d) {
      r_text(F_SEMI_24, x, y + 14.0f, ir_hex(0xf2f2ee, alpha), d->name);
      r_text(F_REG_16, x, y + 49.0f, ir_hex(0x8e908f, alpha), d->category);
      r_rect_grad_h(x, y + 78.0f, w, 1.0f,
                    ir_rgb(1.0f, 1.0f, 1.0f, 0.24f * alpha),
                    ir_rgb(1.0f, 1.0f, 1.0f, 0.05f * alpha));
      const char *p = d->desc;
      float ly = y + 92.0f;
      char line[128];
      int len = 0;
      while (*p) {
        if (*p == '\n') {
          line[len] = '\0';
          if (len > 0) {
            r_text(F_REG_20, x, ly, ir_hex(0xe2e2e0, alpha), line);
          }
          ly += 27.0f;
          len = 0;
          p++;
        } else {
          if (len < 127) line[len++] = *p;
          p++;
        }
      }
      if (len > 0) {
        line[len] = '\0';
        r_text(F_REG_20, x, ly, ir_hex(0xe2e2e0, alpha), line);
      }
    }
  } else {
    r_text(F_REG_20, x, y + 24.0f, ir_hex(0x77797a, alpha), "No item selected.");
  }
}

static void draw_confirm_modal(const Game *g, float lw, float lh,
                               const char *line1, const char *line2,
                               int choice) {
  (void)g;
  /* Full-screen dark veil, no card box: triangle, two lines, stacked Yes/No. */
  r_rect(0.0f, 0.0f, lw, lh, ir_rgb(0.0f, 0.0f, 0.0f, 0.84f));
  float cx = lw * 0.5f;
  float cy = lh * 0.5f;
  IrColor text_col = HX(0xd0d0ce);
  icon_warning(cx, cy - 113.0f, 78.0f, HX(0xd0d0ce));
  r_text_align(F_REG_22, cx, cy - 54.0f, text_col, IR_ALIGN_CENTER, line1);
  r_text_align(F_REG_22, cx, cy - 16.0f, text_col, IR_ALIGN_CENTER, line2);
  const char *labels[2] = { "Yes", "No" };
  const float bw = 390.0f;
  const float bh = 46.0f;
  for (int k = 0; k < 2; k++) {
    float by = cy + 44.0f + (float)k * (bh + 12.0f);
    float bx = cx - bw * 0.5f;
    bool sel = (choice == k);
    if (sel) {
      for (int j = 3; j >= 1; j--) {
        float e = (float)j * 2.4f;
        r_round_rect_outline(bx - e, by - e, bw + 2.0f * e, bh + 2.0f * e,
                             3.0f + e * 0.4f, 1.4f,
                             ir_hex(0xe6e6e0, 0.045f * (float)j));
      }
      r_round_rect_grad(bx, by, bw, bh, 3.0f, ir_hex(0x2a2a2a, 1.0f),
                        ir_hex(0x222222, 1.0f));
      /* Subtle dark-to-light-to-dark vertical highlight */
      r_rect_grad_v(bx + 5.0f, by + 2.5f, bw - 10.0f, bh * 0.46f,
                    ir_hex(0x3a3a3a, 0.72f), ir_hex(0x3a3a3a, 0.0f));
      r_rect_grad_v(bx + 5.0f, by + bh * 0.52f, bw - 10.0f, bh * 0.40f,
                    ir_hex(0x1c1c1c, 0.0f), ir_hex(0x1c1c1c, 0.45f));
      r_round_rect_outline(bx, by, bw, bh, 3.0f, 2.0f,
                           ir_hex(0xe6e6e0, 1.0f));
    }
    r_text_align(F_SEMI_24, cx,
                 by + (bh - r_font_line_height(F_SEMI_24)) * 0.5f - 1.0f,
                 sel ? ir_hex(0xf6f6f2, 1.0f) : ir_hex(0x9c9c9a, 1.0f),
                 IR_ALIGN_CENTER, labels[k]);
  }
}

static void draw_toast(const Game *g, float lw, float lh) {
  if (g->toast_t <= 0.0f || g->toast[0] == '\0') {
    return;
  }
  (void)lh;
  float age = TOAST_DURATION - g->toast_t;
  float fade_in = ir_clampf(age / 0.16f, 0.0f, 1.0f);
  float fade_out = ir_clampf(g->toast_t / 0.35f, 0.0f, 1.0f);
  float a = fade_in * fade_out;
  float tw = r_text_width(F_REG_18, g->toast);
  float bw = tw + 52.0f;
  if (bw < 200.0f) bw = 200.0f;
  float bh = 36.0f;
  float bx = lw * 0.5f - bw * 0.5f;
  /* Clean top-of-screen notification just below the main divider rule. */
  float by = 228.0f + (1.0f - fade_in) * 4.0f;
  r_round_rect(bx, by, bw, bh, 4.0f, ir_hex(0x0b0b0d, 0.92f * a));
  r_round_rect_outline(bx, by, bw, bh, 4.0f, 1.3f, ir_hex(0xc8c8c4, 0.55f * a));
  r_text_align(F_REG_18, lw * 0.5f,
               by + (bh - r_font_line_height(F_REG_18)) * 0.5f,
               ir_hex(0xf0f0ec, a), IR_ALIGN_CENTER, g->toast);
}

static void draw_fps(float lw, float fps) {
  char buf[32];
  int n = (int)(fps + 0.5f);
  if (n < 0) n = 0;
  if (n > 999) n = 999;
  snprintf(buf, sizeof(buf), "%d FPS", n);
  r_text_align(F_REG_18, lw - 28.0f, 22.0f, ir_hex(0x32dc64, 0.90f),
               IR_ALIGN_RIGHT, buf);
}

/* ------------------------------------------------------------------ */
/* Navigation bar                                                      */
/* ------------------------------------------------------------------ */

static int build_objective_sublines(const Game *g, char lines[3][64],
                                    bool done[3]) {
  int n = 0;
  const char *obj = game_objective_text(g);
  if (strcmp(obj, "Activate the Goddess Statue") == 0 &&
      g->medallions_placed != 7) {
    static const ItemId ids[3] = {
      ITEM_LION_MEDALLION, ITEM_UNICORN_MEDALLION, ITEM_MAIDEN_MEDALLION
    };
    static const char *names[3] = {
      "Lion Medallion", "Unicorn Medallion", "Maiden Medallion"
    };
    for (int k = 0; k < 3; k++) {
      snprintf(lines[n], 64, "%s", names[k]);
      done[n] = (g->medallions_placed & (1 << k)) != 0 ||
                game_find_item_slot(g, ids[k]) >= 0;
      n++;
    }
  } else if (strcmp(obj, "Find the Power Panel Parts") == 0) {
    int carried = 0;
    int slot = game_find_item_slot(g, ITEM_POWER_PART);
    if (slot >= 0) {
      carried = g->inv[slot].count;
    }
    int total = g->elec_parts_placed + carried;
    for (int k = 0; k < 2; k++) {
      snprintf(lines[n], 64, "Electronic Part %d / 2", k + 1);
      done[n] = total > k;
      n++;
    }
  }
  return n;
}

static void draw_objective_check(float x, float y, bool done, float alpha) {
  IrColor border = done ? ir_hex(0xd8d8d4, 0.85f * alpha)
                        : ir_hex(0x6e7072, 0.85f * alpha);
  r_rect_outline(x, y, 12.0f, 12.0f, 1.3f, border);
  if (done) {
    r_rect(x + 2.5f, y + 2.5f, 7.0f, 7.0f, ir_hex(0xf4f4f0, 0.72f * alpha));
    r_line(x + 3.0f, y + 6.5f, x + 5.6f, y + 9.5f, 1.8f,
           ir_hex(0x0b0b0d, 0.95f * alpha));
    r_line(x + 5.6f, y + 9.5f, x + 10.0f, y + 3.2f, 1.8f,
           ir_hex(0x0b0b0d, 0.95f * alpha));
  }
}

static void draw_navbar(const Game *g, float lw, int title_mode) {
  /* RE2R hierarchy: area title sits left-aligned just above the main rule;
   * the objective sits below it with its own subtle fading underline. */
  if (title_mode == 1) {
    bool any_ug = false;
    for (int f = FLOOR_UG_LOWER; f <= FLOOR_UG_UPPER; f++) {
      if (g->floor_discovered[f]) {
        any_ug = true;
        break;
      }
    }
    bool rpd_active = floor_area(g->view_floor) == AREA_RPD;
    IrColor on_col = HX(0xf4f4f0);
    IrColor off_col = HX(0x707476);
    if (!any_ug) {
      r_text(F_REG_24, 66.0f, 176.0f, on_col, "Police Station");
    } else {
      float x = 66.0f;
      float kw = keycap_w(F_SEMI_13, "[", 22.0f);
      draw_keycap(32.0f, 190.0f, "[", F_SEMI_13, 22.0f, 0.62f);
      (void)kw;
      float w1 = r_text_width(F_REG_24, "Police Station");
      r_text(F_REG_24, x, 176.0f, rpd_active ? on_col : off_col,
             "Police Station");
      if (rpd_active) {
        r_rect(x, 207.0f, w1, 2.0f, ir_hex(0xf4f4f0, 0.82f));
      }
      x += w1 + 30.0f;
      float w2 = r_text_width(F_REG_24, "Underground Facility");
      r_text(F_REG_24, x, 176.0f, rpd_active ? off_col : on_col,
             "Underground Facility");
      if (!rpd_active) {
        r_rect(x, 207.0f, w2, 2.0f, ir_hex(0xf4f4f0, 0.82f));
      }
      x += w2 + 14.0f;
      draw_keycap(x, 190.0f, "]", F_SEMI_13, 22.0f, 0.62f);
    }
  } else if (title_mode != 0) {
    const char *title = "Police Station";
    if (title_mode == 2) title = "Item Box";
    if (title_mode == 3) title = "Use Item";
    r_text(F_REG_24, 66.0f, 176.0f, HX(0xe8e8e6), title);
  }
  draw_fade_rule(214.0f, 26.0f, lw - 26.0f, 1.0f);
  char obj_line[128];
  snprintf(obj_line, sizeof(obj_line), "> %s", game_objective_text(g));
  r_text(F_REG_24, 66.0f, 226.0f, HX(0xe8e8e6), obj_line);
  char sub_lines[3][64];
  bool sub_done[3] = { false, false, false };
  int nsub = 0;
  if (title_mode == 1) {
    nsub = build_objective_sublines(g, sub_lines, sub_done);
  }
  for (int i = 0; i < nsub; i++) {
    float sy = 262.0f + (float)i * 26.0f;
    draw_objective_check(74.0f, sy + 4.0f, sub_done[i], 0.96f);
    r_text(F_REG_18, 95.0f, sy, sub_done[i] ? HX(0xe8e8e6)
                                             : HXA(0x9a9c9c, 0.9f),
           sub_lines[i]);
  }
  float rule_y = 258.0f + (float)nsub * 26.0f;
  r_rect_grad_h(26.0f, rule_y, 394.0f, 1.2f,
                ir_rgb(1.0f, 1.0f, 1.0f, 0.20f),
                ir_rgb(1.0f, 1.0f, 1.0f, 0.0f));

  if (g->screen == SCR_MAP || g->screen == SCR_ITEMS ||
      g->screen == SCR_FILES) {
    float cx = lw * 0.738f;
    float y = 116.0f;
    float qw = keycap_w(F_SEMI_18, "Q", 30.0f);
    if (qw < 36.0f) qw = 36.0f;
    draw_keycap_w(cx - 146.0f - qw * 0.5f, y, "Q", F_SEMI_18, 30.0f, 36.0f,
                  0.92f);
    float ew = keycap_w(F_SEMI_18, "E", 30.0f);
    if (ew < 36.0f) ew = 36.0f;
    draw_keycap_w(cx + 146.0f - ew * 0.5f, y, "E", F_SEMI_18, 30.0f, 36.0f,
                  0.92f);
    IrColor on = HX(0xf4f4f0);
    IrColor off = HXA(0x9a9a98, 0.70f);
    int active = g->active_tab;
    icon_tab_map(cx - 72.0f, y, 38.0f, active == 0 ? on : off);
    icon_tab_person(cx, y, 38.0f, active == 1 ? on : off);
    icon_tab_files(cx + 72.0f, y, 38.0f, active == 2 ? on : off);
    float dot_x = cx + (float)(active - 1) * 72.0f;
    r_circle(dot_x, 150.0f, 5.4f, HXA(0xf4f4f0, 0.16f));
    r_circle(dot_x, 150.0f, 3.2f, HX(0xf4f4f0));
  }
}

/* ------------------------------------------------------------------ */
/* Map rendering                                                       */
/* ------------------------------------------------------------------ */

typedef struct MapView {
  float z;
  float ox, oy;
  float lw, lh;
} MapView;

static float mv_sx(const MapView *m, float wx) {
  return m->ox + wx * m->z;
}

static float mv_sy(const MapView *m, float wy) {
  return m->oy + wy * m->z;
}

static void room_colors(const Room *r, IrColor *center, IrColor *edge,
                        float *out_a) {
  float a = ir_smoothstep(0.0f, 1.0f, r->reveal);
  IrColor cb = ir_hex(0x1c323f, a);
  IrColor cr = ir_hex(0x431214, a);
  IrColor eb = ir_hex(0x111f28, a);
  IrColor er = ir_hex(0x2a0a0b, a);
  *center = ir_mix(cb, cr, r->search_mix);
  *edge = ir_mix(eb, er, r->search_mix);
  *out_a = a;
}

static float room_outline_fade(const Room *r) {
  if (!r->outlined) {
    return 0.0f;
  }
  float rv = r->revealed ? ir_smoothstep(0.0f, 1.0f, r->reveal) : 0.0f;
  return 1.0f - rv;
}

static void draw_map_grid(const Game *g, const MapView *m) {
  const float spacing = MAP_GRID_SPACING;
  float wx0 = (0.0f - m->ox) / m->z;
  float wx1 = (m->lw - m->ox) / m->z;
  float wy0 = (0.0f - m->oy) / m->z;
  float wy1 = (m->lh - m->oy) / m->z;
  int ix0 = (int)floorf((wx0 - g->grid_off_x) / spacing);
  int ix1 = (int)ceilf((wx1 - g->grid_off_x) / spacing);
  int iy0 = (int)floorf((wy0 - g->grid_off_y) / spacing);
  int iy1 = (int)ceilf((wy1 - g->grid_off_y) / spacing);
  IrColor gc = HX(0x141618);
  IrColor pc = HX(0x2c3034);
  for (int ix = ix0; ix <= ix1; ix++) {
    float wx = (float)ix * spacing + g->grid_off_x;
    float sx = mv_sx(m, wx);
    if (sx < -4.0f || sx > m->lw + 4.0f) continue;
    for (float yy = -2.0f; yy < m->lh + 2.0f; yy += 11.0f) {
      r_rect(sx, yy, 1.0f, 3.0f, gc);
    }
  }
  for (int iy = iy0; iy <= iy1; iy++) {
    float wy = (float)iy * spacing + g->grid_off_y;
    float sy = mv_sy(m, wy);
    if (sy < -4.0f || sy > m->lh + 4.0f) continue;
    for (float xx = -2.0f; xx < m->lw + 2.0f; xx += 11.0f) {
      r_rect(xx, sy, 3.0f, 1.0f, gc);
    }
  }
  for (int ix = ix0; ix <= ix1; ix++) {
    float wx = (float)ix * spacing + g->grid_off_x;
    float sx = mv_sx(m, wx);
    if (sx < -6.0f || sx > m->lw + 6.0f) continue;
    for (int iy = iy0; iy <= iy1; iy++) {
      float wy = (float)iy * spacing + g->grid_off_y;
      float sy = mv_sy(m, wy);
      if (sy < -6.0f || sy > m->lh + 6.0f) continue;
      r_rect(sx - 4.5f, sy - 0.5f, 9.0f, 1.0f, pc);
      r_rect(sx - 0.5f, sy - 4.5f, 1.0f, 9.0f, pc);
    }
  }
}

static void draw_room_fill(const Room *r, const MapView *m, IrColor center) {
  if (!r->revealed || r->reveal <= 0.001f) {
    return;
  }
  for (int k = 0; k < r->nrects; k++) {
    float x0 = mv_sx(m, r->rects[k].x0);
    float y0 = mv_sy(m, r->rects[k].y0);
    float x1 = mv_sx(m, r->rects[k].x1);
    float y1 = mv_sy(m, r->rects[k].y1);
    float w = x1 - x0, h = y1 - y0;
    if (x1 < -40.0f || x0 > m->lw + 40.0f || y1 < -40.0f || y0 > m->lh + 40.0f) {
      continue;
    }
    float rtl = 0.0f, rtr = 0.0f, rbr = 0.0f, rbl = 0.0f;
    if (r->id == 2 && k == 1) {
      rbl = rbr = 7.0f * m->z;
    } else if (r->id == 3 && k == 2) {
      rbr = 6.0f * m->z;
    }
    if (rtl > 0.0f || rtr > 0.0f || rbr > 0.0f || rbl > 0.0f) {
      r_round_rect_ex(x0, y0, w, h, rtl, rtr, rbr, rbl, center, center);
    } else {
      r_rect(x0, y0, w, h, center);
    }
  }
  if (r->id == 32) {
    r_quad_col(mv_sx(m, 276.0f), mv_sy(m, 78.0f), center,
               mv_sx(m, 346.0f), mv_sy(m, 78.0f), center,
               mv_sx(m, 320.0f), mv_sy(m, 92.0f), center,
               mv_sx(m, 302.0f), mv_sy(m, 92.0f), center);
  }
}

static void draw_room_outline_fill(const Room *r, const MapView *m,
                                   float alpha) {
  if (alpha <= 0.001f) {
    return;
  }
  for (int k = 0; k < r->nrects; k++) {
    float x0 = mv_sx(m, r->rects[k].x0);
    float y0 = mv_sy(m, r->rects[k].y0);
    float x1 = mv_sx(m, r->rects[k].x1);
    float y1 = mv_sy(m, r->rects[k].y1);
    if (x1 < -40.0f || x0 > m->lw + 40.0f || y1 < -40.0f ||
        y0 > m->lh + 40.0f) {
      continue;
    }
    r_rect(x0, y0, x1 - x0, y1 - y0, ir_hex(0x060709, 0.97f * alpha));
  }
  if (r->id == 32) {
    IrColor oc = ir_hex(0x060709, 0.97f * alpha);
    r_quad_col(mv_sx(m, 276.0f), mv_sy(m, 78.0f), oc,
               mv_sx(m, 346.0f), mv_sy(m, 78.0f), oc,
               mv_sx(m, 320.0f), mv_sy(m, 92.0f), oc,
               mv_sx(m, 302.0f), mv_sy(m, 92.0f), oc);
  }
}

static void draw_arc_bevel(float cx, float cy, float rad, float depth,
                           float a0, float a1, IrColor edge) {
  if (depth <= 0.01f || rad <= 0.01f) {
    return;
  }
  if (depth > rad) {
    depth = rad;
  }
  int segs = (int)(fabsf(a1 - a0) * rad * 0.20f) + 4;
  if (segs < 4) segs = 4;
  if (segs > 48) segs = 48;
  float ri = rad - depth;
  IrColor co = ir_rgb(edge.r, edge.g, edge.b, 0.92f * edge.a);
  IrColor ci = ir_rgb(edge.r, edge.g, edge.b, 0.0f);
  for (int i = 0; i < segs; i++) {
    float t0 = (float)i / (float)segs;
    float t1 = (float)(i + 1) / (float)segs;
    float ang0 = a0 + (a1 - a0) * t0;
    float ang1 = a0 + (a1 - a0) * t1;
    float c0 = cosf(ang0), s0 = sinf(ang0);
    float c1 = cosf(ang1), s1 = sinf(ang1);
    float ox0 = cx + c0 * rad, oy0 = cy + s0 * rad;
    float ox1 = cx + c1 * rad, oy1 = cy + s1 * rad;
    float ix0 = cx + c0 * ri, iy0 = cy + s0 * ri;
    float ix1 = cx + c1 * ri, iy1 = cy + s1 * ri;
    r_quad_col(ox0, oy0, co, ox1, oy1, co, ix1, iy1, ci, ix0, iy0, ci);
  }
}

static float room_bevel_depth(const Room *r, const MapView *m) {
  float D = 9.0f * m->z;
  /* Never let the linear edge strips overrun a rounded corner; the corner
   * fan below uses the same clamped depth so the gradients meet cleanly. */
  if (r->narcs > 0) {
    float r_bevel = 1e9f;
    for (int i = 0; i < r->narcs; i++) {
      r_bevel = ir_minf(r_bevel, r->arcs[i].r * m->z);
    }
    if (D > r_bevel) {
      D = r_bevel;
    }
  }
  if (D > 70.0f) D = 70.0f;
  return D;
}

static void draw_room_bevel(const Room *r, const MapView *m, IrColor edge) {
  if (!r->revealed || r->reveal <= 0.001f) {
    return;
  }
  float D = room_bevel_depth(r, m);
  IrColor c_edge = ir_rgb(edge.r, edge.g, edge.b, 0.92f * edge.a);
  IrColor c_in = ir_rgb(edge.r, edge.g, edge.b, 0.0f);
  for (int i = 0; i < r->nrender; i++) {
    const WallSeg *w = &r->render_walls[i];
    bool horiz = fabsf(w->y0 - w->y1) < 0.001f;
    if (horiz) {
      float ax = ir_minf(w->x0, w->x1), bx = ir_maxf(w->x0, w->x1);
      float sx0 = mv_sx(m, ax), sx1 = mv_sx(m, bx), sy = mv_sy(m, w->y0);
      if (sx1 < 0.0f || sx0 > m->lw) continue;
      if (w->inward > 0) {
        r_rect_grad_v(sx0, sy, sx1 - sx0, D, c_edge, c_in);
      } else {
        r_rect_grad_v(sx0, sy - D, sx1 - sx0, D, c_in, c_edge);
      }
    } else {
      float ay = ir_minf(w->y0, w->y1), by = ir_maxf(w->y0, w->y1);
      float sy0 = mv_sy(m, ay), sy1 = mv_sy(m, by), sx = mv_sx(m, w->x0);
      if (sy1 < 0.0f || sy0 > m->lh) continue;
      if (w->inward > 0) {
        r_rect_grad_h(sx, sy0, D, sy1 - sy0, c_edge, c_in);
      } else {
        r_rect_grad_h(sx - D, sy0, D, sy1 - sy0, c_in, c_edge);
      }
    }
  }
  for (int i = 0; i < r->narcs; i++) {
    const ArcSeg *arc = &r->arcs[i];
    float cx = mv_sx(m, arc->cx);
    float cy = mv_sy(m, arc->cy);
    float rad = arc->r * m->z;
    draw_arc_bevel(cx, cy, rad, D, arc->a0, arc->a1, edge);
  }
}

static bool room_contains_world(const Room *r, float x, float y) {
  for (int k = 0; k < r->nrects; k++) {
    const Rect *rc = &r->rects[k];
    if (x >= rc->x0 - 0.001f && x <= rc->x1 + 0.001f &&
        y >= rc->y0 - 0.001f && y <= rc->y1 + 0.001f) {
      return true;
    }
  }
  return false;
}

static bool revealed_contains_world(const Game *g, float x, float y) {
  const World *w = &g->world;
  FloorId vf = g->view_floor;
  for (int i = 0; i < ROOM_COUNT; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor != vf || !r->revealed || r->reveal <= 0.001f) {
      continue;
    }
    if (room_contains_world(r, x, y)) {
      return true;
    }
  }
  return false;
}

static float clip_fan_radius(const Game *g, float vx, float vy, float ang,
                             float rmax) {
  float dx = cosf(ang), dy = sinf(ang);
  if (revealed_contains_world(g, vx + dx * rmax, vy + dy * rmax)) {
    return rmax;
  }
  if (!revealed_contains_world(g, vx + dx * 0.02f, vy + dy * 0.02f)) {
    return 0.0f;
  }
  float lo = 0.0f, hi = rmax;
  for (int i = 0; i < 10; i++) {
    float mid = (lo + hi) * 0.5f;
    if (revealed_contains_world(g, vx + dx * mid, vy + dy * mid)) {
      lo = mid;
    } else {
      hi = mid;
    }
  }
  return lo;
}

static void draw_radial_fan(const Game *g, const MapView *m,
                            float vx, float vy, float a0, float a1,
                            float radius_px, IrColor edge) {
  if (radius_px <= 0.01f || edge.a <= 0.001f) {
    return;
  }
  int segs = (int)(fabsf(a1 - a0) / ((float)M_PI * 0.5f) * 10.0f);
  if (segs < 4) segs = 4;
  float rmax = radius_px / m->z;
  float cx = mv_sx(m, vx), cy = mv_sy(m, vy);
  IrColor co = ir_rgb(edge.r, edge.g, edge.b, 0.92f * edge.a);
  IrColor ci = ir_rgb(edge.r, edge.g, edge.b, 0.0f);
  float prev_ang = a0;
  float prev_r = clip_fan_radius(g, vx, vy, prev_ang, rmax);
  for (int i = 1; i <= segs; i++) {
    float ang = a0 + (a1 - a0) * (float)i / (float)segs;
    float rr = clip_fan_radius(g, vx, vy, ang, rmax);
    if (prev_r > 0.002f && rr > 0.002f) {
      float x1 = cx + cosf(prev_ang) * prev_r * m->z;
      float y1 = cy + sinf(prev_ang) * prev_r * m->z;
      float x2 = cx + cosf(ang) * rr * m->z;
      float y2 = cy + sinf(ang) * rr * m->z;
      r_tri_col(cx, cy, co, x1, y1, ci, x2, y2, ci);
    }
    prev_ang = ang;
    prev_r = rr;
  }
}

static bool wall_continues_from(const Room *r, const WallSeg *skip,
                                float ex, float ey, bool horizontal,
                                float dir) {
  for (int i = 0; i < r->nrender; i++) {
    const WallSeg *w = &r->render_walls[i];
    if (w == skip) continue;
    if (horizontal) {
      if (fabsf(w->y0 - w->y1) > 0.001f || fabsf(w->y0 - ey) > 0.001f) {
        continue;
      }
      float lo = ir_minf(w->x0, w->x1), hi = ir_maxf(w->x0, w->x1);
      if (ex >= lo - 0.001f && ex <= hi + 0.001f) {
        if ((dir > 0.0f && hi > ex + 0.01f) ||
            (dir < 0.0f && lo < ex - 0.01f)) {
          return true;
        }
      }
    } else {
      if (fabsf(w->x0 - w->x1) > 0.001f || fabsf(w->x0 - ex) > 0.001f) {
        continue;
      }
      float lo = ir_minf(w->y0, w->y1), hi = ir_maxf(w->y0, w->y1);
      if (ey >= lo - 0.001f && ey <= hi + 0.001f) {
        if ((dir > 0.0f && hi > ey + 0.01f) ||
            (dir < 0.0f && lo < ey - 0.01f)) {
          return true;
        }
      }
    }
  }
  return false;
}

static bool wall_point_attached(const Room *r, float px, float py) {
  for (int i = 0; i < r->nrender; i++) {
    const WallSeg *w = &r->render_walls[i];
    bool horiz = fabsf(w->y0 - w->y1) < 0.001f;
    if (horiz) {
      if (fabsf(py - w->y0) < 0.01f &&
          px >= ir_minf(w->x0, w->x1) - 0.001f &&
          px <= ir_maxf(w->x0, w->x1) + 0.001f) {
        return true;
      }
    } else {
      if (fabsf(px - w->x0) < 0.01f &&
          py >= ir_minf(w->y0, w->y1) - 0.001f &&
          py <= ir_maxf(w->y0, w->y1) + 0.001f) {
        return true;
      }
    }
  }
  return false;
}

static bool room_arc_endpoint_near(const Room *r, float px, float py) {
  for (int i = 0; i < r->narcs; i++) {
    const ArcSeg *a = &r->arcs[i];
    float x0 = a->cx + cosf(a->a0) * a->r;
    float y0 = a->cy + sinf(a->a0) * a->r;
    float x1 = a->cx + cosf(a->a1) * a->r;
    float y1 = a->cy + sinf(a->a1) * a->r;
    if ((fabsf(px - x0) < 0.05f && fabsf(py - y0) < 0.05f) ||
        (fabsf(px - x1) < 0.05f && fabsf(py - y1) < 0.05f)) {
      return true;
    }
  }
  return false;
}

typedef struct TipFan {
  float vx, vy;
  int sx, sy;
  IrColor edge;
  float depth;
} TipFan;

static void draw_wall_tip_fans(const Game *g, const MapView *m) {
  TipFan fans[256];
  int nf = 0;
  const World *w = &g->world;
  FloorId vf = g->view_floor;
  for (int ri = 0; ri < ROOM_COUNT; ri++) {
    const Room *r = &w->rooms[ri];
    if (r->floor != vf || !r->revealed || r->reveal <= 0.001f) continue;
    IrColor center, edge;
    float ra;
    room_colors(r, &center, &edge, &ra);
    float depth = room_bevel_depth(r, m);
    for (int wi = 0; wi < r->nrender; wi++) {
      const WallSeg *seg = &r->render_walls[wi];
      bool horiz = fabsf(seg->y0 - seg->y1) < 0.001f;
      if (horiz && fabsf(seg->x0 - seg->x1) < 0.001f) continue;
      for (int e = 0; e < 2; e++) {
        float ex = e == 0 ? seg->x0 : seg->x1;
        float ey = e == 0 ? seg->y0 : seg->y1;
        float ox = e == 0 ? seg->x1 : seg->x0;
        float oy = e == 0 ? seg->y1 : seg->y0;
        if (room_arc_endpoint_near(r, ex, ey)) continue;
        int sx, sy;
        if (horiz) {
          sx = (ex > ox) ? 1 : -1;
          sy = seg->inward;
        } else {
          sx = seg->inward;
          sy = (ey > oy) ? 1 : -1;
        }
        if (wall_continues_from(r, seg, ex, ey, horiz,
                                horiz ? (float)sx : (float)sy)) {
          continue;
        }
        if (!room_contains_world(r, ex + (float)sx * 0.35f,
                                 ey + (float)sy * 0.35f)) {
          continue;
        }
        bool dup = false;
        for (int k = 0; k < nf; k++) {
          if (fabsf(fans[k].vx - ex) < 0.01f &&
              fabsf(fans[k].vy - ey) < 0.01f &&
              fans[k].sx == sx && fans[k].sy == sy) {
            dup = true;
            break;
          }
        }
        if (dup || nf >= 256) continue;
        fans[nf].vx = ex;
        fans[nf].vy = ey;
        fans[nf].sx = sx;
        fans[nf].sy = sy;
        fans[nf].edge = edge;
        fans[nf].depth = depth;
        nf++;
      }
    }
  }
  for (int i = 0; i < nf; i++) {
    float center_ang = atan2f((float)fans[i].sy, (float)fans[i].sx);
    float a0 = center_ang - (float)M_PI * 0.25f;
    float a1 = center_ang + (float)M_PI * 0.25f;
    draw_radial_fan(g, m, fans[i].vx, fans[i].vy, a0, a1,
                    fans[i].depth, fans[i].edge);
  }
}

static void draw_extra_wall_bevels(const Game *g, const MapView *m) {
  const World *w = &g->world;
  FloorId vf = g->view_floor;
  for (int i = 0; i < EXTRA_WALL_COUNT; i++) {
    const ExtraWall *ew = &w->extra_walls[i];
    if (ew->floor != vf) continue;
    bool hidden = false;
    const WallSeg *ws = &ew->seg;
    bool vertical = fabsf(ws->x0 - ws->x1) < 0.001f;
    bool horiz = fabsf(ws->y0 - ws->y1) < 0.001f;
    float a0 = vertical ? ir_minf(ws->y0, ws->y1)
                        : ir_minf(ws->x0, ws->x1);
    float a1 = vertical ? ir_maxf(ws->y0, ws->y1)
                        : ir_maxf(ws->x0, ws->x1);
    for (int di = 0; di < DOOR_COUNT; di++) {
      const Door *d = &w->doors[di];
      if (d->floor != ew->floor || d->mark != DMARK_HAZARD ||
          d->state != DOOR_UNLOCKED || !d->has_gap) {
        continue;
      }
      for (int gi = 0; gi < d->ngaps; gi++) {
        Gap gp = d->gaps[gi];
        bool match = false;
        if (horiz && gp.horiz && fabsf(ws->y0 - gp.pos) < 0.01f &&
            a0 < gp.a1 - 0.01f && a1 > gp.a0 + 0.01f) {
          match = true;
        } else if (vertical && !gp.horiz &&
                   fabsf(ws->x0 - gp.pos) < 0.01f &&
                   a0 < gp.a1 - 0.01f && a1 > gp.a0 + 0.01f) {
          match = true;
        }
        if (match) {
          hidden = true;
          break;
        }
      }
      if (hidden) {
        break;
      }
    }
    if (hidden) continue;
    const Room *r = &w->rooms[ew->room_id];
    if (!r->revealed || r->reveal <= 0.001f) continue;
    IrColor center, edge;
    float ra;
    room_colors(r, &center, &edge, &ra);
    float D = room_bevel_depth(r, m);
    IrColor c_edge = ir_rgb(edge.r, edge.g, edge.b, 0.92f * edge.a);
    IrColor c_in = ir_rgb(edge.r, edge.g, edge.b, 0.0f);
    if (vertical) {
      float sx = mv_sx(m, ws->x0);
      float sy0 = mv_sy(m, ir_minf(ws->y0, ws->y1));
      float sy1 = mv_sy(m, ir_maxf(ws->y0, ws->y1));
      if (D > 0.01f && sy1 > sy0) {
        if (ws->inward <= 0) {
          r_rect_grad_h(sx - D, sy0, D, sy1 - sy0, c_in, c_edge);
        }
        if (ws->inward >= 0) {
          r_rect_grad_h(sx, sy0, D, sy1 - sy0, c_edge, c_in);
        }
      }
    } else if (horiz) {
      float sy = mv_sy(m, ws->y0);
      float sx0 = mv_sx(m, ir_minf(ws->x0, ws->x1));
      float sx1 = mv_sx(m, ir_maxf(ws->x0, ws->x1));
      if (D > 0.01f && sx1 > sx0) {
        if (ws->inward <= 0) {
          r_rect_grad_v(sx0, sy - D, sx1 - sx0, D, c_in, c_edge);
        }
        if (ws->inward >= 0) {
          r_rect_grad_v(sx0, sy, sx1 - sx0, D, c_edge, c_in);
        }
      }
    } else {
      float sx0 = mv_sx(m, ws->x0), sy0 = mv_sy(m, ws->y0);
      float sx1 = mv_sx(m, ws->x1), sy1 = mv_sy(m, ws->y1);
      float dx = sx1 - sx0, dy = sy1 - sy0;
      float len = sqrtf(dx * dx + dy * dy);
      if (len > 0.001f && D > 0.01f) {
        float nx = dy / len, ny = -dx / len;
        if (ny > 0.0f) {
          nx = -nx;
          ny = -ny;
        }
        if (ws->inward <= 0) {
          float ox0 = sx0 + nx * D, oy0 = sy0 + ny * D;
          float ox1 = sx1 + nx * D, oy1 = sy1 + ny * D;
          r_quad_col(sx0, sy0, c_edge, sx1, sy1, c_edge,
                     ox1, oy1, c_in, ox0, oy0, c_in);
        }
        if (ws->inward >= 0) {
          float ox0 = sx0 - nx * D, oy0 = sy0 - ny * D;
          float ox1 = sx1 - nx * D, oy1 = sy1 - ny * D;
          r_quad_col(sx0, sy0, c_edge, sx1, sy1, c_edge,
                     ox1, oy1, c_in, ox0, oy0, c_in);
        }
      }
      continue;
    }
    for (int e = 0; e < 2; e++) {
      float ex = e == 0 ? ws->x0 : ws->x1;
      float ey = e == 0 ? ws->y0 : ws->y1;
      float ox = e == 0 ? ws->x1 : ws->x0;
      float oy = e == 0 ? ws->y1 : ws->y0;
      if (wall_point_attached(r, ex, ey)) continue;
      if (!room_contains_world(r, ex, ey)) continue;
      float a0, a1;
      if (vertical) {
        if (ey > oy) {
          a0 = 0.0f;
          a1 = (float)M_PI;
        } else {
          a0 = (float)M_PI;
          a1 = 2.0f * (float)M_PI;
        }
      } else {
        if (ex > ox) {
          a0 = -(float)M_PI * 0.5f;
          a1 = (float)M_PI * 0.5f;
        } else {
          a0 = (float)M_PI * 0.5f;
          a1 = (float)M_PI * 1.5f;
        }
      }
      draw_radial_fan(g, m, ex, ey, a0, a1, D, edge);
    }
  }
}

static void draw_wall_drop(float x0, float y0, float x1, float y1, float th,
                           IrColor drop) {
  r_line(x0, y0 + 0.8f, x1, y1 + 0.8f, th + 1.0f, drop);
}

static void draw_wall_main(float x0, float y0, float x1, float y1, float th,
                           IrColor main, bool caps) {
  r_line(x0, y0, x1, y1, th, main);
  if (caps) {
    r_rect(x0 - th * 0.5f, y0 - th * 0.5f, th, th, main);
    r_rect(x1 - th * 0.5f, y1 - th * 0.5f, th, th, main);
  }
}

static void draw_wall_segment(float x0, float y0, float x1, float y1, float th,
                              IrColor main, IrColor drop, bool main_pass) {
  if (main_pass) {
    draw_wall_main(x0, y0, x1, y1, th, main, true);
  } else {
    draw_wall_drop(x0, y0, x1, y1, th, drop);
  }
}

static void draw_room_walls(const Game *g, const Room *r, const MapView *m,
                            bool main_pass) {
  float normal_a = r->revealed
                       ? ir_smoothstep(0.0f, 1.0f, r->reveal) : 0.0f;
  float outline_a = r->outlined ? 0.85f * room_outline_fade(r) : 0.0f;
  if (normal_a <= 0.001f && outline_a <= 0.001f) {
    return;
  }
  float th = ir_clampf(0.68f * m->z, 1.3f, 2.6f);
  for (int pass = 0; pass < 2; pass++) {
    float a = pass == 0 ? outline_a : normal_a;
    if (a <= 0.001f) {
      continue;
    }
    IrColor main = ir_hex(0x555654, a);
    IrColor drop = ir_hex(0x0b0d0e, 0.55f * a);
    for (int i = 0; i < r->nrender; i++) {
      const WallSeg *w = &r->render_walls[i];
      float ax = ir_minf(w->x0, w->x1), bx = ir_maxf(w->x0, w->x1);
      float ay = ir_minf(w->y0, w->y1), by = ir_maxf(w->y0, w->y1);
      bool vert = fabsf(bx - ax) < 0.001f;
      bool split = false;
      for (int di = 0; di < DOOR_COUNT; di++) {
        const Door *d = &g->world.doors[di];
        if (d->floor != r->floor ||
            (d->mark != DMARK_SHUTTER && d->mark != DMARK_HAZARD) ||
            d->state != DOOR_UNLOCKED || !d->has_gap) {
          continue;
        }
        Gap gp = d->gaps[0];
        if (vert && !gp.horiz && fabsf(ax - gp.pos) < 0.01f) {
          if (gp.a1 <= ay || gp.a0 >= by) {
            continue;
          }
          if (gp.a0 > ay) {
            draw_wall_segment(mv_sx(m, ax), mv_sy(m, ay), mv_sx(m, ax),
                              mv_sy(m, ir_minf(by, gp.a0)), th, main, drop,
                              main_pass);
          }
          if (gp.a1 < by) {
            draw_wall_segment(mv_sx(m, ax), mv_sy(m, ir_maxf(ay, gp.a1)),
                              mv_sx(m, ax), mv_sy(m, by), th, main, drop,
                              main_pass);
          }
          split = true;
          break;
        }
        if (!vert && gp.horiz && fabsf(ay - gp.pos) < 0.01f) {
          if (gp.a1 <= ax || gp.a0 >= bx) {
            continue;
          }
          if (gp.a0 > ax) {
            draw_wall_segment(mv_sx(m, ax), mv_sy(m, ay),
                              mv_sx(m, ir_minf(bx, gp.a0)), mv_sy(m, ay),
                              th, main, drop, main_pass);
          }
          if (gp.a1 < bx) {
            draw_wall_segment(mv_sx(m, ir_maxf(ax, gp.a1)), mv_sy(m, ay),
                              mv_sx(m, bx), mv_sy(m, ay), th, main, drop,
                              main_pass);
          }
          split = true;
          break;
        }
      }
      if (split) {
        continue;
      }
      draw_wall_segment(mv_sx(m, ax), mv_sy(m, ay), mv_sx(m, bx),
                        mv_sy(m, by), th, main, drop, main_pass);
    }
    for (int i = 0; i < r->narcs; i++) {
      const ArcSeg *arc = &r->arcs[i];
      float cx = mv_sx(m, arc->cx);
      float cy = mv_sy(m, arc->cy);
      float rad = arc->r * m->z;
      if (main_pass) {
        r_arc(cx, cy, rad, arc->a0, arc->a1, th, main, true);
      } else {
        r_arc(cx, cy + 0.8f, rad, arc->a0, arc->a1, th + 1.0f, drop, true);
      }
    }
  }
}

static void draw_extra_walls(const Game *g, const World *w, const MapView *m,
                             bool main_pass) {
  for (int i = 0; i < EXTRA_WALL_COUNT; i++) {
    const ExtraWall *ew = &w->extra_walls[i];
    if (ew->floor != g->view_floor) continue;
    const Room *r = &w->rooms[ew->room_id];
    if (!r->revealed || r->reveal <= 0.001f) continue;
    float alpha = ir_smoothstep(0.0f, 1.0f, r->reveal);
    float wth = ir_clampf(0.68f * m->z, 1.3f, 2.6f);
    IrColor main = ir_hex(0x555654, alpha);
    IrColor drop = ir_hex(0x0b0d0e, 0.55f * alpha);
    float ax = ir_minf(ew->seg.x0, ew->seg.x1);
    float bx = ir_maxf(ew->seg.x0, ew->seg.x1);
    float ay = ir_minf(ew->seg.y0, ew->seg.y1);
    float by = ir_maxf(ew->seg.y0, ew->seg.y1);
    bool vert = fabsf(bx - ax) < 0.001f;
    bool split = false;
    for (int di = 0; di < DOOR_COUNT; di++) {
      const Door *d = &g->world.doors[di];
      if (d->floor != ew->floor ||
          (d->mark != DMARK_SHUTTER && d->mark != DMARK_HAZARD) ||
          d->state != DOOR_UNLOCKED || !d->has_gap) {
        continue;
      }
      Gap gp = d->gaps[0];
      if (vert && !gp.horiz && fabsf(ax - gp.pos) < 0.01f) {
        if (gp.a1 <= ay || gp.a0 >= by) {
          continue;
        }
        if (gp.a0 > ay) {
          draw_wall_segment(mv_sx(m, ax), mv_sy(m, ay), mv_sx(m, ax),
                            mv_sy(m, ir_minf(by, gp.a0)), wth, main, drop,
                            main_pass);
        }
        if (gp.a1 < by) {
          draw_wall_segment(mv_sx(m, ax), mv_sy(m, ir_maxf(ay, gp.a1)),
                            mv_sx(m, ax), mv_sy(m, by), wth, main, drop,
                            main_pass);
        }
        split = true;
        break;
      }
      if (!vert && gp.horiz && fabsf(ay - gp.pos) < 0.01f) {
        if (gp.a1 <= ax || gp.a0 >= bx) {
          continue;
        }
        if (gp.a0 > ax) {
          draw_wall_segment(mv_sx(m, ax), mv_sy(m, ay),
                            mv_sx(m, ir_minf(bx, gp.a0)), mv_sy(m, ay),
                            wth, main, drop, main_pass);
        }
        if (gp.a1 < bx) {
          draw_wall_segment(mv_sx(m, ir_maxf(ax, gp.a1)), mv_sy(m, ay),
                            mv_sx(m, bx), mv_sy(m, ay), wth, main, drop,
                            main_pass);
        }
        split = true;
        break;
      }
    }
    if (!split) {
      draw_wall_segment(mv_sx(m, ew->seg.x0), mv_sy(m, ew->seg.y0),
                        mv_sx(m, ew->seg.x1), mv_sy(m, ew->seg.y1), wth, main,
                        drop, main_pass);
    }
  }
}

static void draw_map_edge_fades(const Game *g, const MapView *m) {
  const FloorId vf = g->view_floor;
  const World *w = &g->world;
  const uint32_t dark = 0x040405;
  if (vf == FLOOR_B1) {
    const Room *r9 = &w->rooms[9];
    if (r9->revealed && r9->reveal > 0.001f) {
      float a = ir_smoothstep(0.0f, 1.0f, r9->reveal);
      float y0 = mv_sy(m, 320.0f) - 4.0f;
      float y1 = mv_sy(m, 340.0f) + 4.0f;
      float lx0 = mv_sx(m, 212.0f), lx1 = mv_sx(m, 226.0f);
      r_rect_grad_h(lx0, y0, lx1 - lx0, y1 - y0,
                    ir_hex(dark, 0.95f * a), ir_hex(dark, 0.0f));
      float rx0 = mv_sx(m, 391.0f), rx1 = mv_sx(m, 405.0f);
      r_rect_grad_h(rx0, y0, rx1 - rx0, y1 - y0,
                    ir_hex(dark, 0.0f), ir_hex(dark, 0.95f * a));
    }
    const Room *r11 = &w->rooms[11];
    if (r11->revealed && r11->reveal > 0.001f) {
      float a = ir_smoothstep(0.0f, 1.0f, r11->reveal);
      float y0 = mv_sy(m, 22.0f) - 4.0f;
      float y1 = mv_sy(m, 38.0f) + 4.0f;
      float x0 = mv_sx(m, 614.0f), x1 = mv_sx(m, 626.0f);
      r_rect_grad_h(x0, y0, x1 - x0, y1 - y0,
                    ir_hex(dark, 0.0f), ir_hex(dark, 0.95f * a));
    }
  }
}

static void draw_stair_graphic(const StairGraphic *st, const MapView *m,
                               float alpha) {
  if (alpha <= 0.01f) {
    return;
  }
  float sy0 = mv_sy(m, st->y0);
  float sy1 = mv_sy(m, st->y1);
  float th = ir_clampf(1.45f * m->z, 1.4f, 7.0f);
  if (st->vertical_run) {
    float sx0 = mv_sx(m, st->x0) + 1.5f;
    float sx1 = mv_sx(m, st->x1) - 1.5f;
    if (sx1 <= sx0) {
      return;
    }
    for (int i = 1; i <= st->lines; i++) {
      float t = (float)i / (float)(st->lines + 1);
      float fade = 1.0f;
      if (st->fade_dir > 0) {
        fade = 1.0f - ir_smoothstep(0.42f, 1.0f, t);
      } else if (st->fade_dir < 0) {
        fade = 1.0f - ir_smoothstep(0.42f, 1.0f, 1.0f - t);
      } else {
        fade = 1.0f - 0.68f * ir_smoothstep(0.68f, 1.0f, t);
      }
      float a = 0.95f * fade * alpha;
      if (a <= 0.01f) {
        continue;
      }
      float wy = st->y0 + (st->y1 - st->y0) * t;
      float py = mv_sy(m, wy);
      r_rect(sx0, py - th * 0.5f, sx1 - sx0, th, ir_hex(0x7c807c, a));
    }
    return;
  }
  /* No background slab: the room fill shows directly between the treads. */
  float top = sy0 + 1.5f;
  float bottom = sy1 - 1.5f;
  if (bottom <= top) {
    return;
  }
  for (int i = 1; i <= st->lines; i++) {
    float t = (float)i / (float)(st->lines + 1);
    float wx = st->x0 + (st->x1 - st->x0) * t;
    float fade = 1.0f;
    if (st->fade_dir > 0) {
      fade = 1.0f - ir_smoothstep(0.42f, 1.0f, t);
    } else if (st->fade_dir < 0) {
      fade = 1.0f - ir_smoothstep(0.42f, 1.0f, 1.0f - t);
    } else {
      /* Break Room basement: solid west/mid, gentle fade on far east steps. */
      fade = 1.0f - 0.68f * ir_smoothstep(0.68f, 1.0f, t);
    }
    float a = 0.95f * fade * alpha;
    if (a <= 0.01f) {
      continue;
    }
    float px = mv_sx(m, wx);
    r_rect(px - th * 0.5f, top, th, bottom - top, ir_hex(0x7c807c, a));
  }
  if (st->handrail) {
    /* RE2R L-shaped rail: left vertical from top wall, bottom to x1 + 3. */
    float rx = mv_sx(m, st->x0 - 6.0f);
    float ry0 = mv_sy(m, st->y0);
    float ry1 = mv_sy(m, st->y1);
    float rx1 = mv_sx(m, st->x1 + 3.0f);
    float rail_w = ir_clampf(0.55f * m->z, 1.6f, 3.2f);
    IrColor rail = ir_hex(0x8d928e, 0.88f * alpha);
    r_line(rx, ry0, rx, ry1, rail_w, rail);
    r_line(rx, ry1, rx1, ry1, rail_w, rail);
    r_rect(rx - rail_w * 0.5f, ry1 - rail_w * 0.5f, rail_w, rail_w, rail);
  }
}

static void draw_fire_escape_stairs(const MapView *m, float alpha) {
  if (alpha <= 0.01f) {
    return;
  }
  float bar_w = ir_clampf(1.45f * m->z, 1.4f, 7.0f);
  float rail_w = ir_clampf(0.55f * m->z, 1.6f, 3.2f);
  /* Upper horizontal run: x 598..631, y 218..233 (fade right -> left). */
  float hx0 = mv_sx(m, 598.0f), hx1 = mv_sx(m, 631.0f);
  float hy0 = mv_sy(m, 218.0f), hy1 = mv_sy(m, 233.0f);
  IrColor rail_l = ir_hex(0x7c807c, 0.05f * 0.80f * alpha);
  IrColor rail_r = ir_hex(0x7c807c, 0.92f * 0.80f * alpha);
  r_rect_grad_h(hx0, hy0 - rail_w * 0.5f, hx1 - hx0, rail_w, rail_l, rail_r);
  r_rect_grad_h(hx0, hy1 - rail_w * 0.5f, hx1 - hx0, rail_w, rail_l, rail_r);
  for (int i = 0; i < 15; i++) {
    float t = (float)i / 14.0f;
    float wx = 598.0f + (631.0f - 598.0f) * t;
    float a = (0.05f + 0.87f * t) * alpha;
    float px = mv_sx(m, wx);
    r_rect(px - bar_w * 0.5f, hy0, bar_w, hy1 - hy0, ir_hex(0x7c807c, a));
  }
  /* Crisp open landing: x 631..645, y 218..233. */
  float lx = mv_sx(m, 631.0f), ly = mv_sy(m, 218.0f);
  float lw = mv_sx(m, 645.0f) - lx, lh = mv_sy(m, 233.0f) - ly;
  r_rect_outline(lx, ly, lw, lh, rail_w, ir_hex(0x8a8f8b, 0.86f * alpha));
  /* Lower vertical run: x 631..645, y 233..248. */
  float vx0 = mv_sx(m, 631.0f), vx1 = mv_sx(m, 645.0f);
  float vy0 = mv_sy(m, 233.0f), vy1 = mv_sy(m, 248.0f);
  IrColor rail = ir_hex(0x8a8f8b, 0.86f * alpha);
  r_rect(vx0 - rail_w * 0.5f, vy0, rail_w, vy1 - vy0, rail);
  r_rect(vx1 - rail_w * 0.5f, vy0, rail_w, vy1 - vy0, rail);
  for (int i = 0; i < 7; i++) {
    float wy = 235.0f + (float)i * 2.0f;
    float py = mv_sy(m, wy);
    r_rect(vx0, py - bar_w * 0.5f, vx1 - vx0, bar_w,
           ir_hex(0x7c807c, 0.86f * alpha));
  }
}

static void draw_suit_spade(float cx, float cy, float s, IrColor col);
static void draw_suit_heart(float cx, float cy, float s, IrColor col);
static void draw_suit_club(float cx, float cy, float s, IrColor col);
static void draw_suit_diamond(float cx, float cy, float s, IrColor col);
static float room_door_alpha(const Room *r);
static void draw_hazard_strip(float x0, float x1, float y, float th, float a);
static void draw_hazard_strip_vertical(float x, float y0, float y1, float th,
                                       float a);

static void draw_map_door(const Game *g, const MapView *m, const Door *d) {
  if (d->width <= 0.1f) {
    return;
  }
  if (d->floor != g->view_floor) {
    return;
  }
  if ((d->mark == DMARK_SHUTTER || d->mark == DMARK_HAZARD) &&
      d->state == DOOR_UNLOCKED) {
    return;
  }
  float ra = room_door_alpha(&g->world.rooms[d->room_a]);
  float rb = 0.0f;
  if (d->room_b >= 0) {
    rb = room_door_alpha(&g->world.rooms[d->room_b]);
  }
  float a = ra > rb ? ra : rb;
  if (a <= 0.01f) {
    return;
  }
  float cx = mv_sx(m, d->x), cy = mv_sy(m, d->y);
  float len = d->width * m->z;
  bool gate = (d->id == 0 || d->id == 1);
  float th = gate ? ir_clampf(3.0f * m->z, 5.0f, 26.0f)
                  : ir_clampf(3.6f * m->z, 5.0f, 26.0f);
  if (d->mark == DMARK_HAZARD) {
    if (d->horizontal) {
      draw_hazard_strip(cx - len * 0.5f, cx + len * 0.5f, cy, th, a);
    } else {
      draw_hazard_strip_vertical(cx, cy - len * 0.5f, cy + len * 0.5f, th, a);
    }
    return;
  }
  float w = d->horizontal ? len : th;
  float h = d->horizontal ? th : len;
  float x = cx - w * 0.5f, y = cy - h * 0.5f;

  r_rect(x - 1.2f, y - 1.2f, w + 2.4f, h + 2.4f,
         ir_hex(0x0a0b0d, 0.95f * a));
  float edge = fmaxf(1.2f, th * 0.13f);
  if (d->mark == DMARK_ELEC && d->state != DOOR_UNLOCKED) {
    r_rect(x, y, w, h, ir_hex(0x8c1b1f, a));
    r_rect(x, y, w, edge, ir_hex(0xb2292e, 0.95f * a));
  } else if (d->state == DOOR_UNKNOWN) {
    r_rect(x, y, w, h, ir_hex(0xc8c8c8, a));
  } else if (d->state == DOOR_LOCKED) {
    r_rect(x, y, w, h, ir_hex(0x8c1b1f, a));
    r_rect(x, y, w, edge, ir_hex(0xb2292e, 0.95f * a));
  } else {
    r_rect(x, y, w, h, ir_hex(0x2a4496, a));
    r_rect(x, y, w, edge, ir_hex(0x3e5cc2, 0.95f * a));
  }

  if (d->mark == DMARK_SHUTTER) {
    r_rect(x + 1.4f, y + 1.4f, w - 2.8f, h - 2.8f,
           ir_hex(0x626768, 0.78f * a));
    if (d->horizontal) {
      for (float tx = x + 5.0f; tx < x + w - 3.0f; tx += 6.0f) {
        r_rect(tx, y + 1.8f, 1.6f, h - 3.6f, ir_hex(0x1c1f20, 0.80f * a));
      }
    } else {
      for (float ty = y + 5.0f; ty < y + h - 3.0f; ty += 5.0f) {
        r_rect(x + 1.8f, ty, w - 3.6f, 1.6f, ir_hex(0x1c1f20, 0.80f * a));
      }
    }
    r_rect_outline(x - 1.2f, y - 1.2f, w + 2.4f, h + 2.4f, 2.2f,
                   ir_hex(0x24282a, 0.95f * a));
  }
  if (d->mark == DMARK_ELEC) {
    bool unlocked = d->state == DOOR_UNLOCKED;
    float frame = ir_clampf(0.9f * m->z, 1.3f, 2.8f);
    r_rect_outline(x - 1.2f, y - 1.2f, w + 2.4f, h + 2.4f, frame,
                   ir_hex(unlocked ? 0x1d3f8a : 0x3a1214, 0.95f * a));
    float inset = frame * 1.4f;
    r_rect_outline(x + inset, y + inset, w - 2.0f * inset, h - 2.0f * inset,
                   ir_clampf(frame * 0.55f, 0.8f, 1.6f),
                   ir_hex(unlocked ? 0x8fb8ef : 0x7a3638, 0.72f * a));
    float dot_r = ir_clampf(1.35f * m->z, 2.2f, 5.2f);
    r_circle(cx, cy, dot_r + 1.2f, ir_hex(0x0a0b0d, 0.75f * a));
    r_circle(cx, cy, dot_r,
             ir_hex(unlocked ? 0x9fd0ff : 0xff4a3a, 0.98f * a));
  }

  float s = ir_clampf(10.5f * sqrtf(m->z / 3.6f), 8.0f, 14.5f);
  if (d->state != DOOR_UNLOCKED) {
    IrColor sh = ir_hex(0x060708, 0.92f * a);
    if (d->mark == DMARK_SPADE) {
      draw_suit_spade(cx, cy, s * 1.24f, sh);
      draw_suit_spade(cx, cy, s, ir_hex(0x52c4eb, a));
    } else if (d->mark == DMARK_HEART) {
      draw_suit_heart(cx, cy, s * 1.24f, sh);
      draw_suit_heart(cx, cy, s, ir_hex(0xe84852, a));
    } else if (d->mark == DMARK_CLUB) {
      draw_suit_club(cx, cy, s * 1.24f, sh);
      draw_suit_club(cx, cy, s, ir_hex(0x4ec968, a));
    } else if (d->mark == DMARK_DIAMOND) {
      draw_suit_diamond(cx, cy, s * 1.24f, sh);
      draw_suit_diamond(cx, cy, s, ir_hex(0xe068b8, a));
    }
  }
  if (d->mark == DMARK_VAULT) {
    IrColor ac = ir_hex(0xd0d0d2, 0.96f * a);
    float as = ir_minf(th * 0.38f, len * 0.24f);
    if (as < 2.8f) as = 2.8f;
    r_line(cx - as * 1.25f, cy, cx + as * 0.55f, cy, 2.0f, ac);
    r_tri(cx + as * 1.35f, cy, cx + as * 0.25f, cy - as * 0.72f,
          cx + as * 0.25f, cy + as * 0.72f, ac);
  }
}

static void draw_room_label_alpha(const Room *r, const MapView *m, float a) {
  if (!r->label || a <= 0.001f) {
    return;
  }
  FontId f = label_font_for_zoom(m->z);
  float cx = mv_sx(m, r->label_x);
  float cy = mv_sy(m, r->label_y);
  char copy[64];
  snprintf(copy, sizeof(copy), "%s", r->label);
  char *lines[3];
  int n = 0;
  lines[n++] = copy;
  for (char *p = copy; *p && n < 3; p++) {
    if (*p == '\n') {
      *p = '\0';
      lines[n++] = p + 1;
    }
  }
  float line_h = r_font_line_height(f) * 0.86f;
  float total = (float)(n - 1) * line_h;
  IrColor outline = ir_hex(0x08080a, 0.85f * a);
  IrColor main = ir_hex(0xf0f0ee, a);
  const float off = 1.2f;
  for (int i = 0; i < n; i++) {
    float ty = cy - total * 0.5f + (float)i * line_h -
               r_font_line_height(f) * 0.5f;
    r_text_align(f, cx - off, ty, outline, IR_ALIGN_CENTER, lines[i]);
    r_text_align(f, cx + off, ty, outline, IR_ALIGN_CENTER, lines[i]);
    r_text_align(f, cx, ty - off, outline, IR_ALIGN_CENTER, lines[i]);
    r_text_align(f, cx, ty + off, outline, IR_ALIGN_CENTER, lines[i]);
    r_text_align(f, cx, ty, main, IR_ALIGN_CENTER, lines[i]);
  }
}

static void draw_room_label(const Room *r, const MapView *m) {
  if (!r->label) {
    return;
  }
  if (r->outlined) {
    float oa = 0.75f * room_outline_fade(r);
    draw_room_label_alpha(r, m, oa);
  }
  if (r->revealed) {
    draw_room_label_alpha(r, m, ir_smoothstep(0.0f, 1.0f, r->reveal));
  }
}

static void draw_facility_map(const Facility *fac, const Game *g,
                              const MapView *m, float a) {
  float cx = mv_sx(m, fac->x);
  float cy = mv_sy(m, fac->y);
  float s = 36.0f * ir_clampf(sqrtf(m->z / 3.6f), 0.60f, 1.15f);
  float pulse = 0.5f + 0.5f * sinf(g->time * 2.4f + fac->x * 0.11f);
  r_circle(cx, cy, s * 0.70f, ir_hex(0x07080a, 0.58f * a));
  r_circle(cx, cy, s * 0.64f, ir_hex(0xf4f4f0, (0.035f + 0.025f * pulse) * a));
  r_ring(cx, cy, s * 0.66f, 1.2f, ir_hex(0xf0f0ee, 0.26f * a));
  if (fac->type == FAC_ITEMBOX) {
    icon_item_box(cx, cy, s * 0.86f, ir_hex(0xf4f4f0, 0.96f * a),
                  ir_hex(0x0b0b0d, 0.9f * a));
  } else {
    icon_typewriter(cx, cy, s * 0.86f, ir_hex(0xf4f4f0, 0.96f * a),
                    ir_hex(0x0b0b0d, 0.9f * a));
  }
}

static void draw_window_icon(const WindowSpot *win, const MapView *m,
                             float a) {
  if (a <= 0.01f) {
    return;
  }
  float cx = mv_sx(m, win->x);
  float cy = mv_sy(m, win->y);
  float w = ir_clampf(3.8f * m->z, 6.0f, 24.0f);
  float h = ir_clampf(9.6f * m->z, 15.0f, 58.0f);
  if (win->horizontal) {
    float tmp = w;
    w = h;
    h = tmp;
  }
  float x = cx - w * 0.5f;
  float y = cy - h * 0.5f;
  float frame = ir_clampf(0.68f * m->z, 1.5f, 3.2f);
  IrColor drop = ir_hex(0x08090a, 0.9f * a);
  r_rect(x - 1.4f, y - 1.4f, w + 2.8f, h + 2.8f, drop);
  if (win->boarded) {
    r_rect(x, y, w, h, ir_hex(0xb88c3a, a));
    r_rect_outline(x, y, w, h, frame, ir_hex(0xd4a84e, a));
    float plank = ir_clampf(fminf(w, h) * 0.34f, 2.2f, 6.5f);
    float inset = frame * 0.4f;
    IrColor p_dark = ir_hex(0x2a1e0a, 0.95f * a);
    IrColor p_wood = ir_hex(0xc89c44, a);
    r_line(x + inset, y + inset, x + w - inset, y + h - inset,
           plank + 2.2f, p_dark);
    r_line(x + w - inset, y + inset, x + inset, y + h - inset,
           plank + 2.2f, p_dark);
    r_line(x + inset, y + inset, x + w - inset, y + h - inset,
           plank, p_wood);
    r_line(x + w - inset, y + inset, x + inset, y + h - inset,
           plank, p_wood);
    r_rect_outline(x, y, w, h, frame, ir_hex(0xd4a84e, a));
  } else {
    r_rect(x, y, w, h, ir_hex(0x0b0d0e, 0.95f * a));
    r_rect_outline(x, y, w, h, frame, ir_hex(0xc8cac8, a));
    if (win->horizontal) {
      r_rect(cx - frame * 0.5f, y + frame * 0.55f, frame,
             h - 2.0f * frame * 0.55f, ir_hex(0xc8cac8, a));
    } else {
      r_rect(x + frame * 0.55f, cy - frame * 0.5f,
             w - 2.0f * frame * 0.55f, frame, ir_hex(0xc8cac8, a));
    }
    if (w > frame * 3.0f && h > frame * 3.0f) {
      r_rect_outline(x + frame, y + frame, w - 2.0f * frame,
                     h - 2.0f * frame,
                     ir_clampf(frame * 0.25f, 0.8f, 1.2f),
                     ir_hex(0xa8acab, 0.65f * a));
    }
  }
}

static void draw_portal_icon(const PortalSpot *pt, const Game *g,
                             const MapView *m, float a) {
  if (a <= 0.01f) {
    return;
  }
  if (pt->lock_flag == 1 && g->medallions_placed != 7) {
    return;
  }
  float cx = mv_sx(m, pt->x);
  float cy = mv_sy(m, pt->y);
  float s = ir_clampf(4.4f * m->z, 13.0f, 30.0f);
  IrColor dark = ir_hex(0x07080a, 0.92f * a);
  IrColor white = ir_hex(0xf4f4f0, 0.96f * a);
  if (pt->kind == PORTAL_LADDER) {
    float half_w = s * 0.42f;
    float top = cy - s * 0.72f;
    float bot = cy + s * 0.72f;
    float th = ir_clampf(0.58f * m->z, 1.4f, 3.2f);
    for (int side = -1; side <= 1; side += 2) {
      float rx = cx + (float)side * half_w;
      r_line(rx, top, rx, bot, th + 2.4f, dark);
      r_line(rx, top, rx, bot, th, white);
    }
    for (int k = 0; k < 4; k++) {
      float t = (float)(k + 1) / 5.0f;
      float ry = top + (bot - top) * t;
      r_line(cx - half_w, ry, cx + half_w, ry, th + 2.2f, dark);
      r_line(cx - half_w, ry, cx + half_w, ry, th, white);
    }
  } else if (pt->kind == PORTAL_ELEVATOR) {
    float sz = s * 1.18f;
    float x = cx - sz * 0.5f;
    float y = cy - sz * 0.5f;
    float frame = ir_clampf(0.62f * m->z, 1.5f, 3.0f);
    r_rect(x - 1.6f, y - 1.6f, sz + 3.2f, sz + 3.2f,
           ir_hex(0x07080a, 0.90f * a));
    r_rect(x, y, sz, sz, ir_hex(0x15181a, 0.94f * a));
    r_rect_outline(x, y, sz, sz, frame, ir_hex(0x6c7072, 0.98f * a));
    float inset = sz * 0.17f;
    float cth = ir_clampf(0.50f * m->z, 1.2f, 2.6f);
    IrColor cross = ir_hex(0x9ea2a4, 0.90f * a);
    r_line(x + inset, y + inset, x + sz - inset, y + sz - inset, cth,
           cross);
    r_line(x + sz - inset, y + inset, x + inset, y + sz - inset, cth,
           cross);
  } else {
    float r = s * 0.74f;
    r_circle(cx, cy, r, ir_hex(0x060608, 0.92f * a));
    r_ring(cx, cy, r, ir_clampf(0.55f * m->z, 1.4f, 2.8f), white);
    float cth = ir_clampf(0.55f * m->z, 1.4f, 2.8f);
    for (int k = 0; k < 3; k++) {
      float yy = cy - r * 0.34f + (float)k * r * 0.30f;
      float half = r * (0.48f - (float)k * 0.10f);
      r_line(cx - half, yy, cx + half, yy, cth, white);
    }
    r_line(cx - r * 0.28f, cy + r * 0.46f, cx, cy + r * 0.66f, cth, white);
    r_line(cx + r * 0.28f, cy + r * 0.46f, cx, cy + r * 0.66f, cth, white);
  }
}

static void draw_hazard_strip(float x0, float x1, float y, float th, float a) {
  if (x1 <= x0 + 1.0f || a <= 0.01f) {
    return;
  }
  r_rect(x0 - 2.0f, y - th * 0.5f - 1.0f, x1 - x0 + 4.0f, th + 2.0f,
         ir_hex(0x0b0808, 0.95f * a));
  float slant = th * 0.68f;
  float step = th * 0.92f;
  for (float sx = x0 - th; sx < x1 + th; sx += step) {
    float ax = sx, ay = y + th * 0.5f;
    float bx = sx + slant, by = y - th * 0.5f;
    if (ax < x0) {
      float t = (x0 - ax) / (bx - ax);
      ay = ay + (by - ay) * t;
      ax = x0;
    }
    if (bx > x1) {
      float t = (x1 - ax) / (bx - ax);
      by = ay + (by - ay) * t;
      bx = x1;
    }
    if (bx > ax + 0.1f) {
      r_line(ax, ay, bx, by, ir_clampf(th * 0.34f, 1.8f, 4.5f),
             ir_hex(0xc93434, 0.95f * a));
    }
  }
  r_rect_outline(x0 - 2.0f, y - th * 0.5f - 1.0f, x1 - x0 + 4.0f, th + 2.0f,
                 1.0f, ir_hex(0x351414, 0.92f * a));
}

static void draw_hazard_strip_vertical(float x, float y0, float y1, float th,
                                       float a) {
  if (y1 <= y0 + 1.0f || a <= 0.01f) {
    return;
  }
  r_rect(x - th * 0.5f - 1.0f, y0 - 2.0f, th + 2.0f, y1 - y0 + 4.0f,
         ir_hex(0x0b0808, 0.95f * a));
  float slant = th * 0.68f;
  float step = th * 0.92f;
  for (float sy = y0 - th; sy < y1 + th; sy += step) {
    float ax = x + th * 0.5f, ay = sy;
    float bx = x - th * 0.5f, by = sy + slant;
    if (ay < y0) {
      float t = (y0 - ay) / (by - ay);
      ax = ax + (bx - ax) * t;
      ay = y0;
    }
    if (by > y1) {
      float t = (y1 - ay) / (by - ay);
      bx = ax + (bx - ax) * t;
      by = y1;
    }
    if (by > ay + 0.1f) {
      r_line(ax, ay, bx, by, ir_clampf(th * 0.34f, 1.8f, 4.5f),
             ir_hex(0xc93434, 0.95f * a));
    }
  }
  r_rect_outline(x - th * 0.5f - 1.0f, y0 - 2.0f, th + 2.0f, y1 - y0 + 4.0f,
                 1.0f, ir_hex(0x351414, 0.92f * a));
}

static void draw_puzzle_icon(const PuzzleSpot *p, const Game *g,
                             const MapView *m, float a) {
  (void)g;
  if (p->solved || a <= 0.01f) {
    return;
  }
  float cx = mv_sx(m, p->x);
  float cy = mv_sy(m, p->y);
  const float r = 11.0f;
  float pts[8] = {
    cx, cy - r,
    cx + r, cy,
    cx, cy + r,
    cx - r, cy
  };
  r_poly_fan(pts, 4, cx, cy, ir_hex(0x060608, 0.93f * a));
  r_polyline(pts, 4, 1.8f, ir_hex(0xf2f2ee, 0.96f * a), true);
  r_rect(cx - 1.4f, cy - r * 0.52f, 2.8f, r * 0.68f,
         ir_hex(0xf4f4f0, a));
  r_circle(cx, cy + r * 0.42f, 1.7f, ir_hex(0xf4f4f0, a));
}

static void draw_suit_spade(float cx, float cy, float s, IrColor col) {
  r_tri(cx, cy - s * 1.10f, cx + s * 0.82f, cy + s * 0.14f,
        cx - s * 0.82f, cy + s * 0.14f, col);
  r_circle(cx - s * 0.46f, cy + s * 0.10f, s * 0.46f, col);
  r_circle(cx + s * 0.46f, cy + s * 0.10f, s * 0.46f, col);
  r_tri(cx - s * 0.22f, cy + s * 0.28f, cx + s * 0.22f, cy + s * 0.28f,
        cx, cy + s * 0.98f, col);
}

static void draw_suit_heart(float cx, float cy, float s, IrColor col) {
  r_circle(cx - s * 0.42f, cy - s * 0.22f, s * 0.46f, col);
  r_circle(cx + s * 0.42f, cy - s * 0.22f, s * 0.46f, col);
  r_tri(cx - s * 0.86f, cy - s * 0.06f, cx + s * 0.86f, cy - s * 0.06f,
        cx, cy + s * 0.98f, col);
}

static void draw_suit_club(float cx, float cy, float s, IrColor col) {
  r_circle(cx, cy - s * 0.56f, s * 0.40f, col);
  r_circle(cx - s * 0.48f, cy + s * 0.12f, s * 0.40f, col);
  r_circle(cx + s * 0.48f, cy + s * 0.12f, s * 0.40f, col);
  r_tri(cx - s * 0.22f, cy + s * 0.26f, cx + s * 0.22f, cy + s * 0.26f,
        cx, cy + s * 0.98f, col);
}

static void draw_suit_diamond(float cx, float cy, float s, IrColor col) {
  float pts[8] = {
    cx, cy - s * 1.08f,
    cx + s * 0.78f, cy,
    cx, cy + s * 1.08f,
    cx - s * 0.78f, cy
  };
  r_poly_fan(pts, 4, cx, cy, col);
}

static float room_door_alpha(const Room *r) {
  if (r->revealed) {
    float s = ir_smoothstep(0.0f, 1.0f, r->reveal);
    return r->outlined ? 0.75f + 0.25f * s : s;
  }
  if (r->outlined) {
    return 0.75f;
  }
  return 0.0f;
}

static void rot_pt(float lx, float ly, float ang, float cx, float cy, float s,
                   float *ox, float *oy) {
  float c = cosf(ang), sn = sinf(ang);
  *ox = cx + (lx * c - ly * sn) * s;
  *oy = cy + (lx * sn + ly * c) * s;
}

static void draw_arrow_chevron(float cx, float cy, float ang, float s,
                               float scale, IrColor upper, IrColor lower) {
  float tx, ty, wux, wuy, nx, ny, wlx, wly;
  rot_pt(15.0f * scale, 0.0f, ang, cx, cy, s, &tx, &ty);
  rot_pt(-10.0f * scale, -9.0f * scale, ang, cx, cy, s, &wux, &wuy);
  rot_pt(-4.0f * scale, 0.0f, ang, cx, cy, s, &nx, &ny);
  rot_pt(-10.0f * scale, 9.0f * scale, ang, cx, cy, s, &wlx, &wly);
  r_tri(tx, ty, wux, wuy, nx, ny, upper);
  r_tri(tx, ty, nx, ny, wlx, wly, lower);
}

static void draw_player_arrow(const Game *g, const MapView *m) {
  float cx = mv_sx(m, g->px), cy = mv_sy(m, g->py);
  float s = ir_clampf(1.14f + (m->z - 3.6f) * 0.14f, 0.95f, 1.55f);
  /* Tiny dark drop shadow (no glow halo) */
  IrColor shadow = ir_hex(0x000000, 0.36f);
  draw_arrow_chevron(cx + 0.9f * s, cy + 1.6f * s, g->facing, s, 1.22f,
                     shadow, shadow);
  /* Razor-sharp dark backing dart */
  IrColor outline = ir_hex(0x120e07, 1.0f);
  draw_arrow_chevron(cx, cy, g->facing, s, 1.22f, outline, outline);
  /* Two-tone split-wing swept-back chevron */
  draw_arrow_chevron(cx, cy, g->facing, s, 1.0f,
                     ir_hex(0xf8df8c, 1.0f), ir_hex(0xcca644, 1.0f));
}

static void draw_floor_box(float x, float y, float w, float h,
                           const char *label, bool active, float pulse) {
  if (active) {
    if (pulse > 0.0f) {
      r_round_rect(x - 5.0f, y - 5.0f, w + 10.0f, h + 10.0f, 2.0f,
                   ir_hex(0xffffff, 0.10f * pulse));
    }
    r_rect(x, y, w, h, HX(0x101010));
    r_rect_outline(x, y, w, h, 1.5f, HX(0xd0d0d0));
    if (pulse > 0.0f) {
      r_rect_outline(x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, 1.0f,
                     ir_hex(0xffffff, 0.35f * pulse));
    }
    r_text_align(F_SEMI_22, x + w * 0.5f,
                 y + (h - r_font_line_height(F_SEMI_22)) * 0.5f - 1.0f,
                 HX(0xf0f0ee), IR_ALIGN_CENTER, label);
  } else {
    r_rect(x, y, w, h, HXA(0x090909, 0.55f));
    r_rect_outline(x, y, w, h, 1.0f, HXA(0x444444, 0.8f));
    r_text_align(F_SEMI_22, x + w * 0.5f,
                 y + (h - r_font_line_height(F_SEMI_22)) * 0.5f - 1.0f,
                 HX(0x707070), IR_ALIGN_CENTER, label);
  }
}

static const char *floor_name_ui(FloorId f) {
  switch (f) {
    case FLOOR_B1: return "B1";
    case FLOOR_1F: return "1F";
    case FLOOR_2F: return "2F";
    case FLOOR_3F: return "3F";
    case FLOOR_UG_LOWER: return "Lower";
    case FLOOR_UG_MIDDLE: return "Middle";
    case FLOOR_UG_UPPER: return "Upper";
    default: return "?";
  }
}

static void draw_buff_badge(float x, float y) {
  const float s = 44.0f;
  r_round_rect(x - 4.0f, y - 4.0f, s + 8.0f, s + 8.0f, 5.0f,
               ir_hex(0x2e7d32, 0.16f));
  r_round_rect(x, y, s, s, 3.0f, HX(0x2e7d32));
  r_round_rect_outline(x, y, s, s, 3.0f, 2.0f, HXA(0x6fbf73, 0.95f));
  icon_shield(x + s * 0.5f, y + s * 0.5f, s * 0.78f, HX(0xc8e6c9),
              HX(0x2e7d32));
}

static void draw_re2r_popup(float cx, float cy, const char *label,
                            const char *hint, float lw, float alpha) {
  if (alpha <= 0.005f) {
    return;
  }
  const FontId lf = F_REG_24;
  const float bh = 38.0f;
  float tw = r_text_width(lf, label);
  float bw = fmaxf(254.0f, tw + 54.0f);
  float bx = cx + 33.0f;
  bool on_right = true;
  if (bx + bw > lw - 24.0f) {
    bx = cx - 33.0f - bw;
    on_right = false;
  }
  float by = cy - 41.0f;
  /* Crisp diagonal connector from the circle outer edge at -34 degrees to
   * the vertical centre of the box's near edge. */
  float sx = cx + (on_right ? 1.0f : -1.0f) * CURSOR_RADIUS * 0.829f;
  float sy = cy - CURSOR_RADIUS * 0.559f;
  float ex = on_right ? bx : (bx + bw);
  float ey = by + bh * 0.50f;
  r_line(sx, sy, ex, ey, 1.8f, ir_hex(0xa5a5a5, 0.72f * alpha));
  /* Sharp RE2R label bar. */
  r_rect(bx, by, bw, bh, ir_rgb(0.039f, 0.031f, 0.031f, 0.74f * alpha));
  r_rect_outline(bx, by, bw, bh, 1.4f, ir_hex(0x969696, 0.65f * alpha));
  r_text(lf, bx + 10.0f, by + (bh - r_font_line_height(lf)) * 0.5f,
         ir_hex(0xe8e8e6, 0.96f * alpha), label);
  if (hint && hint[0]) {
    const FontId hf = F_REG_22;
    r_text_align(hf, bx + bw - 10.0f,
                 by + (bh - r_font_line_height(hf)) * 0.5f,
                 ir_hex(0xb8b8b6, 0.82f * alpha), IR_ALIGN_RIGHT, hint);
  }
}

static void draw_callout(const Game *g, const MapView *m) {
  if (g->near_kind == NEAR_NONE || g->view_floor != g->player_floor) {
    return;
  }
  float tx = mv_sx(m, g->near_wx);
  float ty = mv_sy(m, g->near_wy);
  float ox = ir_clampf(tx, 26.0f, m->lw - 26.0f);
  float oy = ty - 36.0f;
  if (oy < 28.0f) {
    oy = ty + 36.0f;
  }
  oy = ir_clampf(oy, 28.0f, m->lh - 48.0f);
  const float r = 14.0f;

  /* Soft backing shadow and black circular fill. */
  r_circle(ox, oy + 1.5f, r + 2.5f, ir_rgb(0.0f, 0.0f, 0.0f, 0.55f));
  r_circle(ox, oy, r, ir_hex(0x060608, 0.92f));
  r_ring(ox, oy, r, 1.8f, ir_hex(0xe8e8e6, 0.94f));

  /* Crisp white X with round endcaps. */
  const float arm = r * 0.43f;
  const float xt = 2.3f;
  IrColor xc = ir_hex(0xf4f4f0, 0.98f);
  r_line(ox - arm, oy - arm, ox + arm, oy + arm, xt, xc);
  r_line(ox - arm, oy + arm, ox + arm, oy - arm, xt, xc);
  r_circle(ox - arm, oy - arm, 1.15f, xc);
  r_circle(ox + arm, oy + arm, 1.15f, xc);
  r_circle(ox - arm, oy + arm, 1.15f, xc);
  r_circle(ox + arm, oy - arm, 1.15f, xc);

  /* Small downward chevron beneath the circle. */
  float ch_y0 = oy + r + 4.5f;
  float ch_tip = oy + r + 9.5f;
  IrColor sh = ir_rgb(0.0f, 0.0f, 0.0f, 0.55f);
  r_line(ox - 5.0f, ch_y0 + 1.0f, ox, ch_tip + 1.0f, 2.0f, sh);
  r_line(ox + 5.0f, ch_y0 + 1.0f, ox, ch_tip + 1.0f, 2.0f, sh);
  IrColor ch = ir_hex(0xf0f0ec, 0.92f);
  r_line(ox - 5.0f, ch_y0, ox, ch_tip, 2.0f, ch);
  r_line(ox + 5.0f, ch_y0, ox, ch_tip, 2.0f, ch);
  r_circle(ox, ch_tip, 1.0f, ch);

  const char *name = NULL;
  if (g->near_kind == NEAR_ITEM && g->near_index >= 0 &&
      g->near_index < WORLD_ITEM_COUNT) {
    const ItemDef *d = item_def(g->world.items[g->near_index].item);
    if (d) {
      name = d->name;
    }
  } else if (g->near_kind == NEAR_FILE && g->near_index >= 0 &&
             g->near_index < WORLD_FILE_COUNT) {
    const FileDef *fd =
        file_def(g->world.world_files[g->near_index].file_id);
    if (fd) {
      name = fd->title;
    }
  } else if (g->near_kind == NEAR_CONTAINER && g->near_index >= 0 &&
             g->near_index < CONTAINER_COUNT) {
    name = g->world.containers[g->near_index].name;
  } else if (g->near_kind == NEAR_PORTAL && g->near_index >= 0 &&
             g->near_index < PORTAL_COUNT) {
    name = g->world.portals[g->near_index].label;
  } else if (g->near_kind == NEAR_DOOR && g->near_index == 62) {
    name = "Broken Walkway";
  }
  if (name) {
    const float bh = 26.0f;
    float bw = r_text_width(F_REG_18, name) + 20.0f;
    float bx = ox + r + 8.0f;
    if (bx + bw > m->lw - 20.0f) {
      bx = ox - r - 8.0f - bw;
    }
    float by = oy - bh * 0.5f;
    r_rect(bx, by, bw, bh, ir_rgb(0.039f, 0.031f, 0.031f, 0.84f));
    r_rect_outline(bx, by, bw, bh, 1.2f, ir_hex(0x969696, 0.62f));
    float ty = by + (bh - r_font_line_height(F_REG_18)) * 0.5f;
    r_text(F_REG_18, bx + 10.0f, ty, ir_hex(0xeeeeee, 0.96f), name);
  }
}

static void draw_map_prompt_bar(float lw) {
  static const UiHint hints[] = {
    { "WASD", "Move" },
    { "Shift", "Run" },
    { "Drag", "Pan" },
    { "F / Enter", "Interact" },
    { "Tab / I", "Items" },
    { "O", "Files" },
    { "Scroll", "Zoom" },
    { "R", "Reset View" },
    { "Esc", "Pause" }
  };
  draw_hints_centered(hints, 9, lw * 0.5f, 1046.0f, 30.0f, F_SEMI_16,
                      F_REG_24, 16.0f, 1.0f);
}

static void draw_map_hud(const Game *g, const MapView *m) {
  float lw = m->lw;
  draw_navbar(g, lw, 1);

  /* Floor selector (shown once multiple floors are discovered) */
  static const FloorId rpd_order[4] = {
    FLOOR_3F, FLOOR_2F, FLOOR_1F, FLOOR_B1
  };
  static const FloorId ug_order[3] = {
    FLOOR_UG_UPPER, FLOOR_UG_MIDDLE, FLOOR_UG_LOWER
  };
  AreaId view_area = floor_area(g->view_floor);
  const FloorId *floor_order = view_area == AREA_RPD ? rpd_order : ug_order;
  int norder = view_area == AREA_RPD ? 4 : 3;
  int nfloors = 0;
  for (int i = 0; i < norder; i++) {
    if (g->floor_discovered[floor_order[i]]) {
      nfloors++;
    }
  }
  if (nfloors > 1) {
    float bw = 54.0f, bh = 40.0f;
    float bx = lw - 108.0f;
    float ystart = 506.0f - (float)(nfloors - 2) * 48.0f;
    int idx = 0;
    for (int i = 0; i < norder; i++) {
      FloorId fl = floor_order[i];
      if (!g->floor_discovered[fl]) {
        continue;
      }
      float y = ystart + (float)idx * 48.0f;
      float pulse = (g->floor_flash_t > 0.0f && g->floor_flash_to == fl)
                        ? g->floor_flash_t : 0.0f;
      draw_floor_box(bx, y, bw, bh, floor_name_ui(fl), g->view_floor == fl,
                     pulse);
      idx++;
    }
    if (g->floor_flash_t > 0.0f) {
      char txt[32];
      snprintf(txt, sizeof(txt), "%s > %s", floor_name_ui(g->floor_flash_from),
               floor_name_ui(g->floor_flash_to));
      float a = ir_smoothstep(0.0f, 1.0f, g->floor_flash_t);
      r_text_shadow(F_SEMI_22, bx - 18.0f, ystart + 14.0f,
                    ir_hex(0xf4f4f0, a), IR_ALIGN_RIGHT, txt);
    }
  }

  /* Legend */
  const char *l1 = "Currently Searching";
  const char *l2 = "Search Completed";
  const float ls = 21.0f;
  float w1 = r_text_width(F_REG_22, l1);
  float w2 = r_text_width(F_REG_22, l2);
  float total = ls + 10.0f + w1 + 40.0f + ls + 10.0f + w2;
  float x = lw * 0.5f - total * 0.5f;
  float ly = 958.0f;
  float legend_lh = r_font_line_height(F_REG_22);
  float lty = ly + (ls - legend_lh) * 0.5f;
  r_round_rect(lw * 0.5f - total * 0.5f - 22.0f, ly - 7.5f, total + 44.0f, 36.0f, 4.0f,
               ir_rgb(0.016f, 0.016f, 0.020f, 0.58f));
  r_rect(x, ly, ls, ls, HX(0x6e1c21));
  r_rect_outline(x, ly, ls, ls, 1.0f, HXA(0xa64a4f, 0.9f));
  r_text(F_REG_22, x + 31.0f, lty, HX(0xb8b8b6), l1);
  x += ls + 10.0f + w1 + 40.0f;
  r_rect(x, ly, ls, ls, HX(0x254b60));
  r_rect_outline(x, ly, ls, ls, 1.0f, HXA(0x4f86a0, 0.9f));
  r_text(F_REG_22, x + 31.0f, lty, HX(0xb8b8b6), l2);

  /* Defense buff badge */
  if (g->buff_timer > 0.0f) {
    draw_buff_badge(lw - 86.0f, 902.0f);
  }
  draw_map_prompt_bar(lw);
}

static void draw_taper_quad(float cx, float cy, float dx, float dy,
                            float d0, float d1, float h0, float h1,
                            IrColor c0, IrColor c1) {
  float px = -dy, py = dx;
  float x0 = cx + dx * d0, y0 = cy + dy * d0;
  float x1 = cx + dx * d1, y1 = cy + dy * d1;
  r_quad_col(x0 + px * h0, y0 + py * h0, c0,
             x0 - px * h0, y0 - py * h0, c0,
             x1 - px * h1, y1 - py * h1, c1,
             x1 + px * h1, y1 + py * h1, c1);
}

static void draw_cursor_reticle(const Game *g, float lw, float lh) {
  if (g->cursor_alpha <= 0.005f) {
    return;
  }
  float cx = ir_clampf(g->cursor_x, 0.0f, lw);
  float cy = ir_clampf(g->cursor_y, 0.0f, lh);
  const float d0 = CURSOR_RADIUS + 0.5f;
  const float d1 = CURSOR_RADIUS + 440.0f;
  const float dirs[4][2] = { {1.0f, 0.0f}, {-1.0f, 0.0f},
                             {0.0f, -1.0f}, {0.0f, 1.0f} };
  for (int i = 0; i < 4; i++) {
    float dx = dirs[i][0], dy = dirs[i][1];
    for (int k = 0; k < 16; k++) {
      float t0 = (float)k / 16.0f;
      float t1 = (float)(k + 1) / 16.0f;
      float w0 = 0.45f + 2.15f * powf(1.0f - t0, 1.35f);
      float w1 = 0.45f + 2.15f * powf(1.0f - t1, 1.35f);
      float a0 = 0.62f * powf(1.0f - t0, 1.85f) * g->cursor_alpha;
      float a1 = 0.62f * powf(1.0f - t1, 1.85f) * g->cursor_alpha;
      float seg0 = d0 + (d1 - d0) * t0;
      float seg1 = d0 + (d1 - d0) * t1;
      draw_taper_quad(cx, cy, dx, dy, seg0, seg1, w0 * 0.5f, w1 * 0.5f,
                      ir_hex(0xb0b0b0, a0), ir_hex(0xb0b0b0, a1));
    }
  }
  r_ring(cx, cy, CURSOR_RADIUS, 2.0f,
         ir_hex(0xa5a5a5, 0.72f * g->cursor_alpha));
}

static const char *door_hover_label(const Door *d) {
  if (d->id == 62 && d->state != DOOR_UNLOCKED) return "Broken Walkway (2F Library)";
  if (d->mark == DMARK_SHUTTER) return "Shutter";
  if (d->mark == DMARK_VAULT) return "Vault Window";
  if (d->mark == DMARK_ONEWAY_BAR) return "Barred Door";
  if (d->mark == DMARK_SPADE) return "Spade Door";
  if (d->mark == DMARK_HEART) return "Heart Door";
  if (d->mark == DMARK_CLUB) return "Club Door";
  if (d->mark == DMARK_DIAMOND) return "Diamond Door";
  if (d->mark == DMARK_HAZARD) return "Hazard Gate";
  if (d->mark == DMARK_ELEC) return "Electronic Door";
  if (d->state == DOOR_UNKNOWN) return "Door";
  if (d->state == DOOR_UNLOCKED) return "Unlocked Door";
  if (d->required_item == ITEM_CUTTING_TOOL) return "Chained Door";
  return "Locked Door";
}

static void draw_hover_tooltip(const Game *g, const MapView *m) {
  if (g->screen != SCR_MAP || g->cursor_on_player ||
      g->cursor_alpha <= 0.005f) {
    return;
  }
  const World *w = &g->world;
  FloorId vf = g->view_floor;
  float best_d2 = 18.0f * 18.0f + 0.001f;
  const char *label = NULL;
  for (int i = 0; i < WORLD_ITEM_COUNT; i++) {
    const WorldItem *it = &w->items[i];
    if (it->collected || it->floor != vf) continue;
    if (it->container_id >= 0 && it->container_id < CONTAINER_COUNT &&
        !w->containers[it->container_id].opened) continue;
    const Room *r = &w->rooms[it->room_id];
    if (!r->revealed || r->reveal <= 0.45f) continue;
    float dx = g->cursor_x - mv_sx(m, it->x);
    float dy = g->cursor_y - mv_sy(m, it->y);
    float d2 = dx * dx + dy * dy;
    if (d2 < best_d2) {
      best_d2 = d2;
      const ItemDef *d = item_def(it->item);
      if (d) label = d->name;
    }
  }
  for (int i = 0; i < CONTAINER_COUNT; i++) {
    const Container *c = &w->containers[i];
    if (c->opened || c->floor != vf) continue;
    const Room *r = &w->rooms[c->room_id];
    if (!r->revealed || r->reveal <= 0.45f) continue;
    float x0 = mv_sx(m, c->x0), y0 = mv_sy(m, c->y0);
    float x1 = mv_sx(m, c->x1), y1 = mv_sy(m, c->y1);
    float qx = ir_clampf(g->cursor_x, x0, x1);
    float qy = ir_clampf(g->cursor_y, y0, y1);
    float dx = g->cursor_x - qx;
    float dy = g->cursor_y - qy;
    float d2 = dx * dx + dy * dy;
    if (d2 < best_d2) {
      best_d2 = d2;
      label = c->name;
    }
  }
  for (int i = 0; i < WORLD_FILE_COUNT; i++) {
    const WorldFile *wf = &w->world_files[i];
    if (wf->collected || wf->floor != vf) continue;
    const Room *r = &w->rooms[wf->room_id];
    if (!r->revealed || r->reveal <= 0.45f) continue;
    float dx = g->cursor_x - mv_sx(m, wf->x);
    float dy = g->cursor_y - mv_sy(m, wf->y);
    float d2 = dx * dx + dy * dy;
    if (d2 < best_d2) {
      best_d2 = d2;
      const FileDef *fd = file_def(wf->file_id);
      if (fd) label = fd->title;
    }
  }
  for (int i = 0; i < FACILITY_COUNT; i++) {
    const Facility *fac = &w->facilities[i];
    if (fac->floor != vf) continue;
    const Room *r = &w->rooms[fac->room_id];
    if (!r->revealed || r->reveal <= 0.45f) continue;
    float dx = g->cursor_x - mv_sx(m, fac->x);
    float dy = g->cursor_y - mv_sy(m, fac->y);
    float d2 = dx * dx + dy * dy;
    if (d2 < best_d2) {
      best_d2 = d2;
      label = fac->type == FAC_ITEMBOX ? "Item Box" : "Typewriter";
    }
  }
  for (int i = 0; i < DOOR_COUNT; i++) {
    const Door *d = &w->doors[i];
    if (d->floor != vf) continue;
    if ((d->mark == DMARK_SHUTTER || d->mark == DMARK_HAZARD) &&
        d->state == DOOR_UNLOCKED) {
      continue;
    }
    float ra = room_door_alpha(&w->rooms[d->room_a]);
    float rb = 0.0f;
    if (d->room_b >= 0) {
      rb = room_door_alpha(&w->rooms[d->room_b]);
    }
    float a = ra > rb ? ra : rb;
    if (a <= 0.01f) continue;
    float dx = g->cursor_x - mv_sx(m, d->x);
    float dy = g->cursor_y - mv_sy(m, d->y);
    float d2 = dx * dx + dy * dy;
    if (d2 < best_d2) {
      best_d2 = d2;
      label = door_hover_label(d);
    }
  }
  for (int i = 0; i < WINDOW_COUNT; i++) {
    const WindowSpot *win = &w->windows[i];
    if (win->floor != vf) continue;
    const Room *r = &w->rooms[win->room_id];
    if (!r->revealed || r->reveal <= 0.45f) continue;
    float dx = g->cursor_x - mv_sx(m, win->x);
    float dy = g->cursor_y - mv_sy(m, win->y);
    float d2 = dx * dx + dy * dy;
    if (d2 < best_d2) {
      best_d2 = d2;
      label = win->boarded ? "Boarded Window" : "Window";
    }
  }
  for (int i = 0; i < PUZZLE_COUNT; i++) {
    const PuzzleSpot *p = &w->puzzles[i];
    if (p->solved || p->floor != vf) continue;
    const Room *r = &w->rooms[p->room_id];
    if (!r->revealed || r->reveal <= 0.45f) continue;
    float dx = g->cursor_x - mv_sx(m, p->x);
    float dy = g->cursor_y - mv_sy(m, p->y);
    float d2 = dx * dx + dy * dy;
    if (d2 < best_d2) {
      best_d2 = d2;
      label = p->label ? p->label : "Puzzle";
    }
  }
  for (int i = 0; i < PORTAL_COUNT; i++) {
    const PortalSpot *pt = &w->portals[i];
    if (pt->floor != vf) continue;
    if (pt->lock_flag == 1 && g->medallions_placed != 7) continue;
    const Room *r = &w->rooms[pt->room_id];
    if (!r->revealed || r->reveal <= 0.45f) continue;
    float dx = g->cursor_x - mv_sx(m, pt->x);
    float dy = g->cursor_y - mv_sy(m, pt->y);
    float d2 = dx * dx + dy * dy;
    if (d2 < best_d2) {
      best_d2 = d2;
      label = pt->label ? pt->label : "Portal";
    }
  }
  if (!label) {
    return;
  }
  draw_re2r_popup(g->cursor_x, g->cursor_y, label, NULL, m->lw,
                  g->cursor_alpha);
}

static void draw_container_map(const Container *c, const MapView *m,
                               float a) {
  if (a <= 0.01f) {
    return;
  }
  float x = mv_sx(m, c->x0);
  float y = mv_sy(m, c->y0);
  float w = mv_sx(m, c->x1) - x;
  float h = mv_sy(m, c->y1) - y;
  if (w < 1.0f || h < 1.0f) {
    return;
  }
  if (!c->opened) {
    bool locked = c->required_item != ITEM_NONE;
    r_rect(x, y, w, h, ir_hex(0x2c3034, 0.96f * a));
    r_rect_outline(x, y, w, h, 1.5f,
                   locked ? ir_hex(0xb85848, 0.96f * a)
                          : ir_hex(0x8c9298, 0.96f * a));
    float lw = fminf(w * 0.34f, 9.0f);
    if (lw < 2.0f) lw = 2.0f;
    r_rect(x + w * 0.5f - lw * 0.5f, y + h - 3.0f, lw, 1.5f,
           ir_hex(0x8c9298, 0.72f * a));
  } else {
    r_rect(x, y, w, h, ir_hex(0x16181a, 0.94f * a));
    r_rect_outline(x, y, w, h, 1.2f, ir_hex(0x52565a, 0.86f * a));
  }
}

static void draw_map_scene(const Game *g, float lw, float lh, bool show_hud) {
  MapView m;
  m.z = g->zoom;
  m.ox = lw * 0.5f + g->pan_x - g->cam_x * g->zoom;
  m.oy = lh * 0.5f + g->pan_y - g->cam_y * g->zoom;
  m.lw = lw;
  m.lh = lh;
  const World *w = &g->world;
  FloorId vf = g->view_floor;

  draw_map_grid(g, &m);

  /* Outlined rooms revealed by the 1F map (not yet entered). */
  for (int i = 0; i < ROOM_COUNT; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor != vf || !r->outlined) {
      continue;
    }
    draw_room_outline_fill(r, &m, room_outline_fade(r));
  }

  /* Pass A: room fills, bevels */
  for (int i = 0; i < ROOM_COUNT; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor != vf || !r->revealed || r->reveal <= 0.001f) {
      continue;
    }
    IrColor center, edge;
    float a;
    room_colors(r, &center, &edge, &a);
    draw_room_fill(r, &m, center);
  }
  for (int i = 0; i < ROOM_COUNT; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor != vf || !r->revealed || r->reveal <= 0.001f) {
      continue;
    }
    IrColor center, edge;
    float a;
    room_colors(r, &center, &edge, &a);
    draw_room_bevel(r, &m, edge);
  }
  draw_extra_wall_bevels(g, &m);
  draw_wall_tip_fans(g, &m);

  /* Pass B: stairs, walls, extra walls, doors */
  for (int s = 0; s < STAIR_COUNT; s++) {
    const StairGraphic *st = &w->stairs[s];
    if (st->floor != vf) continue;
    const Room *r = &w->rooms[st->room_id];
    if (!r->revealed || r->reveal <= 0.001f) continue;
    draw_stair_graphic(st, &m, ir_smoothstep(0.0f, 1.0f, r->reveal));
  }
  if (w->rooms[4].floor == vf && w->rooms[4].revealed && w->rooms[4].reveal > 0.001f) {
    draw_fire_escape_stairs(&m, ir_smoothstep(0.0f, 1.0f, w->rooms[4].reveal));
  }
  if (vf == FLOOR_2F && w->rooms[28].revealed &&
      w->rooms[28].reveal > 0.001f) {
    draw_fire_escape_stairs(&m,
                            ir_smoothstep(0.0f, 1.0f, w->rooms[28].reveal));
  }
  for (int i = 0; i < ROOM_COUNT; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor != vf) continue;
    draw_room_walls(g, r, &m, false);
  }
  draw_extra_walls(g, w, &m, false);
  for (int i = 0; i < ROOM_COUNT; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor != vf) continue;
    draw_room_walls(g, r, &m, true);
  }
  draw_extra_walls(g, w, &m, true);
  draw_map_edge_fades(g, &m);
  for (int i = 0; i < DOOR_COUNT; i++) {
    draw_map_door(g, &m, &w->doors[i]);
  }

  /* Boardable windows */
  for (int i = 0; i < WINDOW_COUNT; i++) {
    const WindowSpot *win = &w->windows[i];
    if (win->floor != vf) continue;
    const Room *r = &w->rooms[win->room_id];
    if (!r->revealed || r->reveal <= 0.45f) continue;
    draw_window_icon(win, &m, ir_smoothstep(0.45f, 1.0f, r->reveal));
  }
  /* Containers */
  for (int i = 0; i < CONTAINER_COUNT; i++) {
    const Container *c = &w->containers[i];
    if (c->floor != vf) continue;
    const Room *r = &w->rooms[c->room_id];
    if (!r->revealed || r->reveal <= 0.45f) continue;
    draw_container_map(c, &m, ir_smoothstep(0.45f, 1.0f, r->reveal));
  }
  /* Items */
  for (int i = 0; i < WORLD_ITEM_COUNT; i++) {
    const WorldItem *it = &w->items[i];
    if (it->collected || it->floor != vf) continue;
    if (it->container_id >= 0 && it->container_id < CONTAINER_COUNT &&
        !w->containers[it->container_id].opened) continue;
    const Room *r = &w->rooms[it->room_id];
    if (!r->revealed || r->reveal <= 0.45f) continue;
    float a = ir_smoothstep(0.45f, 1.0f, r->reveal);
    float cx = mv_sx(&m, it->x), cy = mv_sy(&m, it->y);
    if (cx < -30.0f || cx > lw + 30.0f || cy < -30.0f || cy > lh + 30.0f) {
      continue;
    }
    float size = 22.0f;
    size *= 1.0f + 0.03f * sinf(g->time * 3.0f + (float)it->id * 1.7f);
    draw_item_shape(it->item, cx, cy, size, a, true);
  }

  /* Facilities */
  for (int i = 0; i < FACILITY_COUNT; i++) {
    const Facility *fac = &w->facilities[i];
    if (fac->floor != vf) continue;
    const Room *r = &w->rooms[fac->room_id];
    if (!r->revealed || r->reveal <= 0.45f) continue;
    float a = ir_smoothstep(0.45f, 1.0f, r->reveal);
    draw_facility_map(fac, g, &m, a);
  }

  /* Puzzle / landmark markers */
  for (int i = 0; i < PUZZLE_COUNT; i++) {
    const PuzzleSpot *p = &w->puzzles[i];
    if (p->floor != vf) continue;
    const Room *r = &w->rooms[p->room_id];
    if (!r->revealed || r->reveal <= 0.45f) continue;
    draw_puzzle_icon(p, g, &m, ir_smoothstep(0.45f, 1.0f, r->reveal));
  }

  /* Portal icons (ladders / elevators / secret passage) */
  for (int i = 0; i < PORTAL_COUNT; i++) {
    const PortalSpot *pt = &w->portals[i];
    if (pt->floor != vf) continue;
    if (pt->lock_flag == 1 && g->medallions_placed != 7) continue;
    const Room *r = &w->rooms[pt->room_id];
    if (!r->revealed || r->reveal <= 0.45f) continue;
    draw_portal_icon(pt, g, &m, ir_smoothstep(0.45f, 1.0f, r->reveal));
  }

  /* Room labels (drawn over fills and icons for legibility) */
  for (int i = 0; i < ROOM_COUNT; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor == vf) {
      draw_room_label(r, &m);
    }
  }

  if (show_hud && g->cursor_on_player) {
    draw_cursor_reticle(g, lw, lh);
  }

  /* Player arrow */
  if (vf == g->player_floor) {
    draw_player_arrow(g, &m);
  }

  if (show_hud) {
    draw_callout(g, &m);
    /* Soft top/bottom backdrops keep HUD chrome legible over scrolling rooms. */
    r_rect_grad_v(0.0f, 0.0f, lw, 220.0f, ir_hex(0x040405, 0.94f),
                  ir_hex(0x040405, 0.0f));
    r_rect_grad_v(0.0f, lh - 115.0f, lw, 115.0f, ir_hex(0x040405, 0.0f),
                  ir_hex(0x040405, 0.94f));
    if (!g->cursor_on_player) {
      draw_cursor_reticle(g, lw, lh);
    }
    draw_hover_tooltip(g, &m);
    draw_map_hud(g, &m);
  }
}

/* ------------------------------------------------------------------ */
/* Items screen                                                        */
/* ------------------------------------------------------------------ */

static void draw_action_menu(const Game *g) {
  int acts[7];
  int n = game_item_actions(&g->inv[g->items_sel], acts);
  if (n <= 0) {
    return;
  }
  float w = 206.0f;
  float row_h = 42.0f;
  float x = GRID_X + 380.0f + 16.0f;
  int row = g->items_sel / 4;
  float y = GRID_Y + (float)row * (SLOT_SZ + SLOT_GAP);
  float h = (float)n * row_h + 10.0f;
  int sel = g->action_sel;
  if (sel < 0 || sel >= n) sel = 0;
  r_round_rect(x - 4.0f, y - 4.0f, w + 8.0f, h + 8.0f, 4.0f,
               ir_rgb(0.0f, 0.0f, 0.0f, 0.35f));
  r_round_rect_grad(x, y, w, h, 3.0f, ir_hex(0x151517, 0.97f),
                    ir_hex(0x0b0b0d, 0.97f));
  r_round_rect_outline(x, y, w, h, 3.0f, 1.4f, ir_hex(0x55555a, 0.95f));
  for (int i = 0; i < n; i++) {
    float ry = y + 5.0f + (float)i * row_h;
    bool is_sel = (i == sel);
    if (is_sel) {
      r_round_rect(x + 4.0f, ry, w - 8.0f, row_h - 2.0f, 2.0f,
                   ir_hex(0xffffff, 0.06f));
      r_round_rect_grad(x + 4.0f, ry, w - 8.0f, row_h - 2.0f, 2.0f,
                        ir_hex(0x3a3a3a, 1.0f), ir_hex(0x222222, 1.0f));
      r_round_rect_outline(x + 4.0f, ry, w - 8.0f, row_h - 2.0f, 2.0f, 2.0f,
                           ir_hex(0xe6e6e0, 1.0f));
      r_tri(x + 15.0f, ry + row_h * 0.5f - 5.0f, x + 24.0f, ry + row_h * 0.5f,
            x + 15.0f, ry + row_h * 0.5f + 5.0f, ir_hex(0xe6e6e0, 1.0f));
    }
    r_text(F_REG_20, x + 30.0f,
           ry + (row_h - 2.0f - r_font_line_height(F_REG_20)) * 0.5f - 1.0f,
           is_sel ? ir_hex(0xf4f4f0, 1.0f) : ir_hex(0xb8b8b6, 1.0f),
           game_action_name(acts[i]));
  }
}

static void draw_quick_slots(const Game *g) {
  const ItemStack *slots[4] = { NULL, NULL, NULL, NULL }; /* up, down, left, right */
  for (int i = 0; i < INV_SLOTS; i++) {
    const ItemStack *st = &g->inv[i];
    if (st->id == ITEM_NONE || !st->equipped) continue;
    if (st->id == ITEM_SLS60) {
      slots[0] = st;
    } else if (st->id == ITEM_QUICKDRAW) {
      slots[1] = st;
    } else if (st->id == ITEM_COMBAT_KNIFE) {
      slots[2] = st;
    } else if (st->id == ITEM_HAND_GRENADE) {
      slots[3] = st;
    } else if (st->id == ITEM_SAMURAI_EDGE) {
      if (!slots[0]) slots[0] = st;
    }
  }
  ItemStack empty;
  empty.id = ITEM_NONE;
  empty.count = 0;
  empty.equipped = false;
  empty.used = false;
  float cx = QUICK_CX, cy = QUICK_CY;
  float pos[4][2] = {
    { cx - SLOT_SZ * 0.5f, 272.0f },
    { cx - SLOT_SZ * 0.5f, 506.0f },
    { 784.0f, cy - SLOT_SZ * 0.5f },
    { 1020.0f, cy - SLOT_SZ * 0.5f }
  };
  for (int k = 0; k < 4; k++) {
    draw_slot(g, pos[k][0], pos[k][1], slots[k] ? slots[k] : &empty,
              SLOT_NORMAL, false, 1.0f);
  }
  icon_dpad(cx, cy, 34.0f, ir_hex(0xb8b8b6, 0.95f), HX(0x0b0b0d));
}

static void draw_items_screen(const Game *g, float lw, float lh) {
  r_rect(0.0f, 0.0f, lw, lh, ir_rgb(0.024f, 0.024f, 0.031f, 0.92f));
  r_set_global_alpha(ir_smoothstep(0.0f, 1.0f, g->ui_fade));
  draw_navbar(g, lw, 0);
  draw_ecg(g, 64.0f, 712.0f, 380.0f, 200.0f);
  draw_quick_slots(g);

  for (int i = 0; i < INV_SLOTS; i++) {
    SlotState st = (i >= g->inv_capacity) ? SLOT_LOCKED : SLOT_NORMAL;
    if (st != SLOT_LOCKED) {
      if (g->move_mode) {
        if (i == g->move_src) {
          st = SLOT_SOURCE;
        } else if (i == g->items_sel) {
          st = SLOT_SELECTED;
        }
      } else if (g->combine_mode) {
        if (i == g->combine_src) {
          st = SLOT_SOURCE;
        } else if (game_combine_valid(g, g->combine_src, i)) {
          st = SLOT_COMBINE_VALID;
        } else if (g->inv[i].id != ITEM_NONE) {
          st = SLOT_COMBINE_INVALID;
        }
      } else if (i == g->items_sel) {
        st = SLOT_SELECTED;
      }
    }
    float x = GRID_X + (float)(i % 4) * (SLOT_SZ + SLOT_GAP);
    float y = GRID_Y + (float)(i / 4) * (SLOT_SZ + SLOT_GAP);
    draw_slot(g, x, y, &g->inv[i], st, true, 1.0f);
  }

  if (g->action_open && !g->combine_mode && !g->confirm_discard) {
    draw_action_menu(g);
  }

  const ItemStack *dst = &g->inv[g->items_sel];
  if (g->combine_mode && dst->id == ITEM_NONE) {
    dst = &g->inv[g->combine_src];
  }
  if (g->move_mode && dst->id == ITEM_NONE) {
    dst = &g->inv[g->move_src];
  }
  draw_item_desc(g, dst, DESC_X, DESC_Y, DESC_W, 1.0f,
                 g->examine_t > 0.0f && !g->action_open && !g->combine_mode &&
                     !g->move_mode);

  const char *hint = NULL;
  const char *subhint = NULL;
  if (g->move_mode) {
    hint = "Move item.";
    subhint = "Select destination slot to move or swap.";
  } else if (g->combine_mode) {
    hint = "Combine items.";
    subhint = "Select an item to combine with.";
  } else if (g->action_open && !g->confirm_discard) {
    int acts[7];
    int n = game_item_actions(&g->inv[g->items_sel], acts);
    if (n > 0) {
      int sel = g->action_sel;
      if (sel < 0 || sel >= n) sel = 0;
      hint = game_action_hint(acts[sel]);
    }
  } else if (g->examine_t > 0.0f) {
    hint = "Examine item.";
  }
  if (hint) {
    r_text_align(F_REG_20, lw * 0.5f, 948.0f, ir_hex(0xe6e6e2, 1.0f),
                 IR_ALIGN_CENTER, hint);
  }
  if (subhint) {
    r_text_align(F_REG_16, lw * 0.5f, 974.0f, ir_hex(0x9a9c9c, 1.0f),
                 IR_ALIGN_CENTER, subhint);
  }

  static const UiHint hints_normal[] = {
    { "Enter", "Confirm" }, { "M", "Move" }, { "Esc / Backspace", "Cancel" }
  };
  static const UiHint hints_plain[] = {
    { "Enter", "Confirm" }, { "Esc / Backspace", "Cancel" }
  };
  if (!g->move_mode && !g->combine_mode && !g->action_open) {
    draw_hints_right(hints_normal, 3, lw - 64.0f, 1044.0f, 1.0f);
  } else {
    draw_hints_right(hints_plain, 2, lw - 64.0f, 1044.0f, 1.0f);
  }

  if (g->confirm_discard) {
    r_set_global_alpha(1.0f);
    draw_confirm_modal(g, lw, lh, "Discarded items cannot be recovered.",
                       "Discard item?",
                       g->discard_choice);
  }
}

/* ------------------------------------------------------------------ */
/* Files screen                                                        */
/* ------------------------------------------------------------------ */

static void draw_files_screen(const Game *g, float lw, float lh) {
  r_rect(0.0f, 0.0f, lw, lh, ir_rgb(0.024f, 0.024f, 0.031f, 0.92f));
  r_set_global_alpha(ir_smoothstep(0.0f, 1.0f, g->ui_fade));
  draw_navbar(g, lw, 0);

  int list[MAX_WORLD_FILES];
  int n = 0;
  int nfiles = file_def_count();
  for (int i = 0; i < nfiles && n < MAX_WORLD_FILES; i++) {
    if (g->file_acquired[i]) list[n++] = i;
  }
  float x0 = 64.0f, y0 = 280.0f, row_h = 64.0f, w = 552.0f;
  for (int pos = 0; pos < n; pos++) {
    int fid = list[pos];
    const FileDef *fd = file_def(fid);
    if (!fd) continue;
    bool sel = (fid == g->files_sel);
    float ry = y0 + (float)pos * row_h;
    if (sel) {
      r_round_rect_outline(x0 - 4.0f, ry + 2.0f - 4.0f, w + 8.0f, row_h - 4.0f + 8.0f,
                           4.0f, 1.4f, ir_hex(0xffffff, 0.07f));
      r_round_rect_grad(x0, ry + 2.0f, w, row_h - 4.0f, 2.0f,
                        ir_hex(0x3a3a3a, 1.0f), ir_hex(0x1e1e1e, 1.0f));
      r_round_rect_outline(x0, ry + 2.0f, w, row_h - 4.0f, 2.0f, 2.0f,
                           ir_hex(0xe6e6e0, 1.0f));
    } else if ((pos & 1) == 1) {
      r_rect(x0, ry + 2.0f, w, row_h - 4.0f, ir_hex(0xffffff, 0.022f));
    }
    icon_doc(x0 + 30.0f, ry + row_h * 0.5f, 22.0f,
             sel ? ir_hex(0xf0f0ec, 0.95f) : ir_hex(0x9a9a98, 0.9f));
    r_text(F_SEMI_20, x0 + 56.0f, ry + 11.0f,
           sel ? ir_hex(0xf6f6f2, 1.0f) : ir_hex(0xd0d0ce, 1.0f), fd->title);
    r_text(F_REG_14, x0 + 56.0f, ry + 38.0f, ir_hex(0x8e908f, 1.0f),
           fd->location);
    if (g->file_unread[fid]) {
      r_circle(x0 + w - 24.0f, ry + row_h * 0.5f, 4.6f, ir_hex(0xf4f4f0, 0.18f));
      r_circle(x0 + w - 24.0f, ry + row_h * 0.5f, 3.2f, HX(0xf4f4f0));
    }
  }
  if (n == 0) {
    r_text(F_REG_18, x0 + 16.0f, y0 + 14.0f, ir_hex(0x8e908f, 1.0f),
           "No files.");
  }
  r_rect(646.0f, 280.0f, 1.0f, 660.0f, ir_hex(0xffffff, 0.18f));

  const FileDef *fd = file_def(g->files_sel);
  if (fd) {
    r_text(F_SEMI_28, 690.0f, 274.0f, ir_hex(0xf4f4f0, 1.0f), fd->title);
    r_text(F_REG_16, 690.0f, 314.0f, ir_hex(0x8e908f, 1.0f), fd->location);
    r_rect_grad_h(690.0f, 344.0f, 1060.0f, 1.0f, ir_hex(0xffffff, 0.28f),
                  ir_hex(0xffffff, 0.04f));
    int nlines = wrap_file_body(g->files_sel);
    int pages = (nlines + FILE_LINES_PER_PAGE - 1) / FILE_LINES_PER_PAGE;
    if (pages < 1) pages = 1;
    int page = g->files_page;
    if (page < 0) page = 0;
    if (page > pages - 1) page = pages - 1;
    int start = page * FILE_LINES_PER_PAGE;
    for (int i = 0; i < FILE_LINES_PER_PAGE && start + i < nlines; i++) {
      if (s_wrap_lines[start + i][0] != '\0') {
        r_text(F_REG_20, 690.0f, 364.0f + (float)i * 31.0f,
               ir_hex(0xe2e2e0, 1.0f), s_wrap_lines[start + i]);
      }
    }
    char pg[48];
    snprintf(pg, sizeof(pg), "Page %d / %d", page + 1, pages);
    r_text_align(F_REG_16, 1750.0f, 950.0f, ir_hex(0xa8a8a6, 1.0f),
                 IR_ALIGN_RIGHT, pg);
  }

  static const UiHint hints[] = {
    { "Up / Down", "Select" },
    { "Left / Right", "Page" },
    { "Esc / Tab", "Close" }
  };
  draw_hints_right(hints, 3, lw - 64.0f, 1044.0f, 1.0f);
}

/* ------------------------------------------------------------------ */
/* Item Box screen                                                     */
/* ------------------------------------------------------------------ */

static void draw_itembox_screen(const Game *g, float lw, float lh) {
  r_rect(0.0f, 0.0f, lw, lh, ir_rgb(0.024f, 0.024f, 0.031f, 0.92f));
  r_set_global_alpha(ir_smoothstep(0.0f, 1.0f, g->ui_fade));
  draw_navbar(g, lw, 2);

  const float tx = 110.0f, ty = 300.0f, tw = 800.0f, rh = 56.0f;
  r_text(F_REG_15, tx, 274.0f, ir_hex(0x8e908f, 1.0f), "ITEM BOX");
  r_text(F_REG_15, GRID_X, 274.0f, ir_hex(0x8e908f, 1.0f), "INVENTORY");

  r_round_rect_grad(tx - 2.0f, ty - 2.0f, tw + 4.0f, 10.0f * rh + 4.0f, 2.0f,
                    ir_hex(0x121214, 0.55f), ir_hex(0x0a0a0c, 0.55f));
  for (int r = 0; r <= 10; r++) {
    float y = ty + (float)r * rh;
    r_rect(tx, y, tw, 1.0f,
           ir_hex(0xffffff, (r == 0 || r == 10) ? 0.24f : 0.11f));
  }
  r_rect(tx + 86.0f, ty, 1.0f, 10.0f * rh, ir_hex(0xffffff, 0.10f));
  r_rect(tx + 690.0f, ty, 1.0f, 10.0f * rh, ir_hex(0xffffff, 0.10f));

  for (int vis = 0; vis < 10; vis++) {
    int idx = g->box_scroll + vis;
    if (idx >= g->box_count) break;
    float ry = ty + (float)vis * rh;
    bool sel = (g->box_side == 1 && idx == g->box_sel_row);
    if (sel) {
      r_round_rect(tx - 8.0f, ry + 2.0f, tw + 16.0f, rh - 4.0f, 3.0f,
                   ir_hex(0xffffff, 0.06f));
      r_round_rect_grad(tx - 4.0f, ry + 2.0f, tw + 8.0f, rh - 4.0f, 2.0f,
                        ir_hex(0x3a3a3a, 1.0f), ir_hex(0x202020, 1.0f));
      r_round_rect_outline(tx - 4.0f, ry + 2.0f, tw + 8.0f, rh - 4.0f, 2.0f,
                           2.2f, ir_hex(0xe6e6e0, 1.0f));
    }
    const ItemStack *e = &g->box[idx];
    const ItemDef *d = item_def(e->id);
    if (!d) continue;
    draw_item_shape(e->id, tx + 45.0f, ry + rh * 0.5f, 34.0f, 1.0f, false);
    r_text(F_REG_20, tx + 104.0f,
           ry + (rh - r_font_line_height(F_REG_20)) * 0.5f - 1.0f,
           sel ? ir_hex(0xf6f6f2, 1.0f) : ir_hex(0xe2e2e0, 1.0f), d->name);
    if (d->show_count) {
      char cnt[16];
      snprintf(cnt, sizeof(cnt), "%d", e->count);
      IrColor cc;
      if (e->count == 0) {
        cc = ir_hex(0xd03a3a, 1.0f);
      } else if (d->weapon) {
        cc = ir_hex(0x7ad47a, 1.0f);
      } else {
        cc = ir_hex(0xe2e2e0, 1.0f);
      }
      r_text_align(F_SEMI_20, tx + tw - 22.0f,
                   ry + (rh - r_font_line_height(F_SEMI_20)) * 0.5f - 1.0f,
                   cc, IR_ALIGN_RIGHT, cnt);
    }
    if (e->used) {
      draw_check(tx + 45.0f + 15.0f, ry + rh * 0.5f + 14.0f, 1.0f, 1.0f);
    }
  }
  if (g->box_count > 10) {
    float track_x = tx + tw - 8.0f;
    float track_y = ty + 4.0f;
    float track_h = 10.0f * rh - 8.0f;
    r_rect(track_x, track_y, 3.0f, track_h, ir_hex(0xffffff, 0.08f));
    float thumb_h = track_h * 10.0f / (float)g->box_count;
    float thumb_y = track_y + track_h * (float)g->box_scroll / (float)g->box_count;
    r_rect(track_x, thumb_y, 3.0f, thumb_h, ir_hex(0xffffff, 0.45f));
  }

  for (int i = 0; i < INV_SLOTS; i++) {
    SlotState st = (i >= g->inv_capacity)
                       ? SLOT_LOCKED
                       : ((g->box_side == 0 && i == g->box_sel_inv)
                              ? SLOT_SELECTED
                              : SLOT_NORMAL);
    float x = GRID_X + (float)(i % 4) * (SLOT_SZ + SLOT_GAP);
    float y = 300.0f + (float)(i / 4) * (SLOT_SZ + SLOT_GAP);
    draw_slot(g, x, y, &g->inv[i], st, true, 1.0f);
  }

  const ItemStack *focus = NULL;
  if (g->box_side == 1) {
    if (g->box_count > 0 && g->box_sel_row >= 0 &&
        g->box_sel_row < g->box_count) {
      focus = &g->box[g->box_sel_row];
    }
  } else {
    focus = &g->inv[g->box_sel_inv];
  }
  draw_item_desc(g, focus, DESC_X, 620.0f, DESC_W, 1.0f, false);

  r_text_align(F_REG_20, lw * 0.5f, 970.0f, ir_hex(0xe2e2e0, 1.0f),
               IR_ALIGN_CENTER, g->box_side == 0 ? "Select an item to store."
                                                 : "Select an item to take out.");
  static const UiHint hints[] = {
    { "Tab", "Switch Side" },
    { "Enter", "Confirm" },
    { "Esc", "Close" }
  };
  draw_hints_right(hints, 3, lw - 64.0f, 1044.0f, 1.0f);
}

/* ------------------------------------------------------------------ */
/* Use Item screen                                                     */
/* ------------------------------------------------------------------ */

static void draw_useitem_screen(const Game *g, float lw, float lh) {
  r_rect(0.0f, 0.0f, lw, lh, ir_rgb(0.024f, 0.024f, 0.031f, 0.88f));
  r_set_global_alpha(ir_smoothstep(0.0f, 1.0f, g->ui_fade));
  draw_navbar(g, lw, 3);

  const char *title = "Typewriter";
  const char *sub1 = "Use an Ink Ribbon to save your progress.";
  const char *sub2 = "Select the item to use.";
  ItemId req = ITEM_INK_RIBBON;
  if (g->use_ctx == USE_DOOR2) {
    title = "Courtyard Wire Fence Gate";
    sub1 = "The wire fence gate is locked.";
    sub2 = "Select the key item to use.";
    req = ITEM_COURTYARD_KEY;
  } else if (g->use_ctx == USE_DOOR10) {
    title = "Chained Door";
    sub1 = "A heavy chain holds this door shut.";
    sub2 = "Select the key item to use.";
    req = ITEM_CUTTING_TOOL;
  }

  r_round_rect_grad(120.0f, 280.0f, 640.0f, 580.0f, 4.0f,
                    ir_hex(0x121214, 0.55f), ir_hex(0x0a0a0c, 0.55f));
  r_round_rect_outline(120.0f, 280.0f, 640.0f, 580.0f, 4.0f, 1.3f,
                       ir_hex(0x3c3c40, 0.85f));
  r_text(F_SEMI_30, 160.0f, 310.0f, ir_hex(0xf2f2ee, 1.0f), title);
  r_text(F_REG_18, 160.0f, 360.0f, ir_hex(0xb8b8b6, 1.0f), sub1);
  r_text(F_REG_18, 160.0f, 388.0f, ir_hex(0xb8b8b6, 1.0f), sub2);
  r_rect_grad_h(160.0f, 428.0f, 560.0f, 1.0f, ir_hex(0xffffff, 0.25f),
                ir_hex(0xffffff, 0.04f));

  r_circle(440.0f, 562.0f, 96.0f, ir_hex(0x08090a, 0.55f));
  r_ring(440.0f, 562.0f, 96.0f, 1.3f, ir_hex(0xf0f0ee, 0.18f));
  if (req == ITEM_INK_RIBBON) {
    icon_typewriter(440.0f, 562.0f, 170.0f, ir_hex(0xf2f2ee, 0.95f),
                    ir_hex(0x0b0b0d, 0.9f));
  } else {
    icon_keyhole(440.0f, 562.0f, 172.0f, ir_hex(0xf2f2ee, 0.95f));
  }

  int slot = game_find_item_slot(g, req);
  const char *req_name = req == ITEM_COURTYARD_KEY ? "Courtyard Key"
                         : (req == ITEM_CUTTING_TOOL ? "Cutting Tool"
                                                     : "Ink Ribbon");
  char status[128];
  if (slot >= 0) {
    snprintf(status, sizeof(status), "%s: in inventory (%d)", req_name,
             g->inv[slot].count);
  } else {
    snprintf(status, sizeof(status), "%s: not in inventory", req_name);
  }
  r_circle(175.0f, 728.0f, 5.0f,
           slot >= 0 ? ir_hex(0x7ad47a, 1.0f) : ir_hex(0xd03a3a, 1.0f));
  r_text(F_REG_18, 190.0f, 717.0f,
         slot >= 0 ? ir_hex(0xd8e8d8, 1.0f) : ir_hex(0xd8b0b0, 1.0f), status);
  r_text(F_REG_15, 160.0f, 782.0f, ir_hex(0x8e908f, 1.0f),
         "Choose an item from your inventory.");

  for (int i = 0; i < INV_SLOTS; i++) {
    SlotState st = (i >= g->inv_capacity)
                       ? SLOT_LOCKED
                       : ((i == g->use_sel) ? SLOT_SELECTED : SLOT_NORMAL);
    float x = GRID_X + (float)(i % 4) * (SLOT_SZ + SLOT_GAP);
    float y = GRID_Y + (float)(i / 4) * (SLOT_SZ + SLOT_GAP);
    draw_slot(g, x, y, &g->inv[i], st, true, 1.0f);
  }
  draw_item_desc(g, &g->inv[g->use_sel], DESC_X, DESC_Y, DESC_W, 1.0f, false);

  static const UiHint hints[] = {
    { "Enter", "Confirm" }, { "Esc", "Cancel" }
  };
  draw_hints_right(hints, 2, lw - 64.0f, 1044.0f, 1.0f);
}

/* ------------------------------------------------------------------ */
/* Pickup screen                                                       */
/* ------------------------------------------------------------------ */

static void draw_pickup_screen(const Game *g, float lw, float lh) {
  r_rect(0.0f, 0.0f, lw, lh, ir_rgb(0.024f, 0.024f, 0.031f, 0.90f));
  r_set_global_alpha(ir_smoothstep(0.0f, 1.0f, g->ui_fade));
  draw_navbar(g, lw, 0);
  if (g->pickup_item < 0 || g->pickup_item >= WORLD_ITEM_COUNT) {
    return;
  }
  const WorldItem *it = &g->world.items[g->pickup_item];
  const ItemDef *d = item_def(it->item);
  if (!d) {
    return;
  }
  float cx = 520.0f, cy = 480.0f;
  draw_radial_glow(cx, cy, 230.0f, d->color, 0.22f, 12);
  draw_item_shape(it->item, cx, cy, 166.0f, 1.0f, false);
  if (d->show_count && it->count > 0) {
    char cnt[24];
    snprintf(cnt, sizeof(cnt), "x%d", it->count);
    r_text_shadow(F_SEMI_24, cx + 78.0f, cy + 62.0f, ir_hex(0xf4f4f0, 1.0f),
                  IR_ALIGN_LEFT, cnt);
  }

  r_text(F_REG_15, GRID_X, 204.0f, ir_hex(0x8e908f, 1.0f), "INVENTORY");
  int target = game_inv_target_slot(g, it->item, it->count);
  ItemStack preview[INV_SLOTS];
  memcpy(preview, g->inv, sizeof(preview));
  if (target >= 0) {
    if (preview[target].id == it->item) {
      preview[target].count += it->count;
    } else {
      preview[target].id = it->item;
      preview[target].count = it->count;
      preview[target].equipped = false;
      preview[target].used = false;
    }
  }
  for (int i = 0; i < INV_SLOTS; i++) {
    SlotState st = (i >= g->inv_capacity)
                       ? SLOT_LOCKED
                       : ((i == target) ? SLOT_TARGET : SLOT_NORMAL);
    float x = GRID_X + (float)(i % 4) * (SLOT_SZ + SLOT_GAP);
    float y = GRID_Y + (float)(i / 4) * (SLOT_SZ + SLOT_GAP);
    draw_slot(g, x, y, &preview[i], st, true, 1.0f);
  }
  if (target < 0) {
    r_text(F_SEMI_18, GRID_X, GRID_Y + 2.0f * SLOT_SZ + SLOT_GAP + 16.0f,
           ir_hex(0xd85a5a, 1.0f), "Inventory is full.");
  }
  ItemStack desc_item;
  desc_item.id = it->item;
  desc_item.count = it->count;
  desc_item.equipped = false;
  desc_item.used = false;
  draw_item_desc(g, &desc_item, DESC_X, DESC_Y, DESC_W, 1.0f, false);

  static const UiHint hints[] = {
    { "Enter / F", "Confirm" }, { "Esc", "Cancel" }
  };
  draw_hints_right(hints, 2, lw - 64.0f, 1044.0f, 1.0f);
}

/* ------------------------------------------------------------------ */
/* Save screen                                                         */
/* ------------------------------------------------------------------ */

static void draw_save_load_screen(const Game *g, float lw, float lh,
                                  bool is_load) {
  r_rect(0.0f, 0.0f, lw, lh, ir_rgb(0.024f, 0.024f, 0.031f, 0.91f));
  r_set_global_alpha(ir_smoothstep(0.0f, 1.0f, g->ui_fade));
  r_text_align(F_SEMI_56, lw * 0.5f, 86.0f, ir_hex(0xf4f4f0, 1.0f),
               IR_ALIGN_CENTER, is_load ? "LOAD" : "SAVE");

  float tw = 1000.0f;
  float x0 = lw * 0.5f - tw * 0.5f;
  float x1 = x0 + tw;
  r_text(F_REG_16, x0 + 14.0f, 206.0f, ir_hex(0xb8b8b6, 1.0f), "STORY");
  r_text(F_REG_16, x0 + 230.0f, 206.0f, ir_hex(0xb8b8b6, 1.0f), "GAME MODE");
  r_text(F_REG_16, x0 + 386.0f, 206.0f, ir_hex(0xb8b8b6, 1.0f), "SAVES");
  r_text(F_REG_16, x0 + 480.0f, 206.0f, ir_hex(0xb8b8b6, 1.0f), "AREA");
  r_text_align(F_REG_16, x1 - 10.0f, 206.0f, ir_hex(0xb8b8b6, 1.0f),
               IR_ALIGN_RIGHT, "LAST SAVED");
  r_rect(x0, 238.0f, tw, 1.2f, ir_hex(0xffffff, 0.42f));

  float ry0 = 248.0f, rh = 68.0f;
  for (int i = 0; i < SAVE_SLOTS; i++) {
    float ry = ry0 + (float)i * rh;
    bool sel = (i == g->save_sel);
    if (sel) {
      r_round_rect_outline(x0 - 4.0f, ry + 2.0f - 4.0f, tw + 8.0f, rh - 4.0f + 8.0f,
                           4.0f, 1.4f, ir_hex(0xffffff, 0.07f));
      r_round_rect_grad(x0, ry + 2.0f, tw, rh - 4.0f, 2.0f,
                        ir_hex(0x3a3a3a, 1.0f), ir_hex(0x222222, 1.0f));
      r_round_rect_outline(x0, ry + 2.0f, tw, rh - 4.0f, 2.0f, 2.2f,
                           ir_hex(0xe6e6e0, 1.0f));
    } else if (i & 1) {
      r_rect(x0, ry, tw, rh, ir_hex(0xffffff, 0.018f));
    }
    r_rect(x0, ry + rh - 0.5f, tw, 1.0f, ir_hex(0xffffff, 0.14f));

    /* Portrait tile */
    float px = x0 + 12.0f, py = ry + 11.0f, pw = 36.0f, ph = 46.0f;
    r_round_rect(px, py, pw, ph, 2.0f,
                 sel ? ir_hex(0x2a2a2c, 1.0f) : ir_hex(0x1a1a1c, 0.9f));
    r_round_rect_outline(px, py, pw, ph, 2.0f, 1.0f,
                         sel ? ir_hex(0x8a8a8e, 0.9f) : ir_hex(0x444448, 0.8f));
    const SaveSlot *s = &g->saves[i];
    IrColor sil = s->occupied
                      ? (sel ? ir_hex(0xc8b8b2, 1.0f) : ir_hex(0x8a7a76, 1.0f))
                      : ir_hex(0x3c3c40, 1.0f);
    r_circle(px + pw * 0.5f, py + 15.0f, 6.5f, sil);
    r_round_rect(px + pw * 0.5f - 11.0f, py + 22.0f, 22.0f, 18.0f, 8.0f, sil);

    if (s->occupied) {
      IrColor main = sel ? ir_hex(0xf6f6f2, 1.0f) : ir_hex(0xd8d8d6, 1.0f);
      r_text(F_REG_20, x0 + 66.0f, ry + 18.0f, main, s->story);
      r_text(F_REG_20, x0 + 230.0f, ry + 18.0f, main, s->mode);
      char sc[16];
      snprintf(sc, sizeof(sc), "%d", s->saves_count);
      r_text_align(F_SEMI_20, x0 + 420.0f, ry + 18.0f, main, IR_ALIGN_RIGHT, sc);
      r_text(F_REG_19, x0 + 480.0f, ry + 12.0f, main, s->area);
      r_text(F_REG_15, x0 + 480.0f, ry + 39.0f, ir_hex(0x8e908f, 1.0f),
             s->objective);
      r_text_align(F_REG_19, x1 - 10.0f, ry + 10.0f, main, IR_ALIGN_RIGHT,
                   s->date);
      r_text_align(F_REG_17, x1 - 10.0f, ry + 37.0f,
                   sel ? ir_hex(0xd8d8d6, 1.0f) : ir_hex(0xa8a8a6, 1.0f),
                   IR_ALIGN_RIGHT, s->time_str);
    } else {
      r_text(F_REG_18, x0 + 66.0f, ry + 21.0f, ir_hex(0x55575a, 1.0f),
             "No Data");
    }
  }

  const SaveSlot *cs = &g->saves[g->save_sel];
  const char *footer = "Save game here.";
  if (is_load) {
    footer = cs->occupied ? "Load saved game." : "No saved data in this slot.";
  } else if (cs->occupied) {
    footer = "Overwrite saved data.";
  }
  r_text_align(F_REG_20, lw * 0.5f, 884.0f, ir_hex(0xd8d8d6, 1.0f),
               IR_ALIGN_CENTER, footer);

  if (!is_load && g->save_banner_t > 0.0f) {
    float ba = ir_clampf(g->save_banner_t / 0.4f, 0.0f, 1.0f);
    float bw = 300.0f, bh = 46.0f;
    float bx = lw * 0.5f - bw * 0.5f, by = 928.0f;
    r_round_rect(bx, by, bw, bh, 4.0f, ir_hex(0x101512, 0.92f * ba));
    r_round_rect_outline(bx, by, bw, bh, 4.0f, 1.6f, ir_hex(0x7ad47a, 0.85f * ba));
    r_circle(bx + 34.0f, by + bh * 0.5f, 11.0f, ir_hex(0x2e7d32, ba));
    r_line(bx + 28.0f, by + bh * 0.5f, bx + 33.0f, by + bh * 0.5f + 5.0f, 2.4f,
           ir_hex(0xdcf0dc, ba));
    r_line(bx + 33.0f, by + bh * 0.5f + 5.0f, bx + 41.0f, by + bh * 0.5f - 5.0f,
           2.4f, ir_hex(0xdcf0dc, ba));
    r_text(F_SEMI_22, bx + 56.0f,
           by + (bh - r_font_line_height(F_SEMI_22)) * 0.5f - 1.0f,
           ir_hex(0xe8f4e8, ba), "Game saved.");
  }

  static const UiHint hints[] = {
    { "Up / Down", "Select" },
    { "Enter", "Confirm" },
    { "Esc", "Return" }
  };
  draw_hints_right(hints, 3, lw - 64.0f, 1044.0f, 1.0f);

  if (g->overwrite_modal) {
    r_set_global_alpha(1.0f);
    if (is_load) {
      draw_confirm_modal(g, lw, lh, "Load this saved game?",
                         "Unsaved progress will be lost.",
                         g->overwrite_choice);
    } else {
      draw_confirm_modal(g, lw, lh,
                         "There is a game already saved in this slot.",
                         "Overwrite saved data?", g->overwrite_choice);
    }
  }
}

static void draw_save_screen(const Game *g, float lw, float lh) {
  draw_save_load_screen(g, lw, lh, false);
}

static void draw_load_screen(const Game *g, float lw, float lh) {
  draw_save_load_screen(g, lw, lh, true);
}



/* ------------------------------------------------------------------ */
/* Pause screen                                                        */
/* ------------------------------------------------------------------ */

static void draw_dial_screen(const Game *g, float lw, float lh) {
  r_rect(0.0f, 0.0f, lw, lh, ir_rgb(0.014f, 0.015f, 0.018f, 0.82f));
  r_set_global_alpha(ir_smoothstep(0.0f, 1.0f, g->ui_fade));
  const PuzzleSpot *p = NULL;
  if (g->active_puzzle >= 0 && g->active_puzzle < PUZZLE_COUNT) {
    p = &g->world.puzzles[g->active_puzzle];
  }
  const float pw = 900.0f, ph = 650.0f;
  float px = lw * 0.5f - pw * 0.5f;
  float py = lh * 0.5f - ph * 0.5f - 10.0f;
  r_round_rect(px - 8.0f, py - 8.0f, pw + 16.0f, ph + 16.0f, 6.0f,
               ir_rgb(0.0f, 0.0f, 0.0f, 0.42f));
  r_round_rect_grad(px, py, pw, ph, 4.0f, ir_hex(0x121316, 0.94f),
                    ir_hex(0x08090b, 0.94f));
  r_round_rect_outline(px, py, pw, ph, 4.0f, 1.5f,
                       ir_hex(0x5c5e60, 0.92f));
  r_text_align(F_SEMI_32, lw * 0.5f, py + 32.0f, ir_hex(0xf4f4f0, 1.0f),
               IR_ALIGN_CENTER, p ? p->label : "Dial Lock");
  r_text_align(F_REG_17, lw * 0.5f, py + 80.0f, ir_hex(0xa4a6a6, 1.0f),
               IR_ALIGN_CENTER, "Set the three-letter combination.");
  r_rect_grad_h(px + 80.0f, py + 116.0f, (pw - 160.0f) * 0.5f, 1.0f,
                ir_hex(0xffffff, 0.0f), ir_hex(0xffffff, 0.24f));
  r_rect_grad_h(lw * 0.5f, py + 116.0f, (pw - 160.0f) * 0.5f, 1.0f,
                ir_hex(0xffffff, 0.24f), ir_hex(0xffffff, 0.0f));

  const float tw = 140.0f, th = 250.0f, gap = 190.0f;
  float top = py + 160.0f;
  for (int k = 0; k < 3; k++) {
    bool active = (k == g->dial_sel);
    float cx = lw * 0.5f + (float)(k - 1) * gap;
    float x = cx - tw * 0.5f;
    if (active) {
      for (int j = 3; j >= 1; j--) {
        float e = (float)j * 4.0f;
        r_round_rect_outline(x - e, top - e, tw + 2.0f * e, th + 2.0f * e,
                             5.0f, 1.4f,
                             ir_hex(0xffffff, 0.045f * (float)j));
      }
    }
    r_round_rect_grad(x, top, tw, th, 4.0f,
                      active ? ir_hex(0x2b2c30, 0.98f)
                             : ir_hex(0x1a1b1e, 0.96f),
                      ir_hex(0x0b0c0e, 0.98f));
    r_round_rect_outline(x, top, tw, th, 4.0f,
                         active ? 2.8f : 1.4f,
                         active ? ir_hex(0xecece6, 0.98f)
                                : ir_hex(0x4a4c4e, 0.85f));
    char cur = g->dial_letters[k];
    char prev = (char)('A' + ((cur - 'A' + 25) % 26));
    char next = (char)('A' + ((cur - 'A' + 1) % 26));
    char cs[2] = { cur, '\0' };
    char ps[2] = { prev, '\0' };
    char ns[2] = { next, '\0' };
    r_text_align(F_SEMI_24, cx, top + 22.0f,
                 active ? ir_hex(0x8f9498, 0.88f) : ir_hex(0x5b5f62, 0.80f),
                 IR_ALIGN_CENTER, ps);
    r_text_align(F_SEMI_56, cx, top + 82.0f,
                 active ? ir_hex(0xfafaf5, 1.0f) : ir_hex(0xcccfcf, 0.92f),
                 IR_ALIGN_CENTER, cs);
    r_text_align(F_SEMI_24, cx, top + 192.0f,
                 active ? ir_hex(0x8f9498, 0.88f) : ir_hex(0x5b5f62, 0.80f),
                 IR_ALIGN_CENTER, ns);
    if (active) {
      r_tri(cx, top + 8.0f, cx - 7.0f, top + 20.0f, cx + 7.0f, top + 20.0f,
            ir_hex(0xe8e8e2, 0.92f));
      r_tri(cx, top + th - 8.0f, cx - 7.0f, top + th - 20.0f,
            cx + 7.0f, top + th - 20.0f, ir_hex(0xe8e8e2, 0.92f));
    }
  }

  static const UiHint hints[] = {
    { "A/D", "Select Dial" },
    { "W/S", "Rotate" },
    { "F / Enter", "Unlock" },
    { "Esc", "Cancel" }
  };
  draw_hints_centered(hints, 4, lw * 0.5f, 978.0f, 30.0f, F_SEMI_16,
                      F_REG_24, 24.0f, 1.0f);
}

static void draw_safe_screen(const Game *g, float lw, float lh) {
  r_rect(0.0f, 0.0f, lw, lh, ir_rgb(0.014f, 0.015f, 0.018f, 0.82f));
  r_set_global_alpha(ir_smoothstep(0.0f, 1.0f, g->ui_fade));
  const PuzzleSpot *p = NULL;
  if (g->active_puzzle >= 0 && g->active_puzzle < PUZZLE_COUNT) {
    p = &g->world.puzzles[g->active_puzzle];
  }
  const float pw = 1060.0f, ph = 690.0f;
  float px = lw * 0.5f - pw * 0.5f;
  float py = lh * 0.5f - ph * 0.5f - 14.0f;
  r_round_rect(px - 8.0f, py - 8.0f, pw + 16.0f, ph + 16.0f, 6.0f,
               ir_rgb(0.0f, 0.0f, 0.0f, 0.42f));
  r_round_rect_grad(px, py, pw, ph, 4.0f, ir_hex(0x121316, 0.94f),
                    ir_hex(0x08090b, 0.94f));
  r_round_rect_outline(px, py, pw, ph, 4.0f, 1.5f,
                       ir_hex(0x5c5e60, 0.92f));
  r_text_align(F_SEMI_32, lw * 0.5f, py + 30.0f, ir_hex(0xf4f4f0, 1.0f),
               IR_ALIGN_CENTER, p ? p->label : "Safe");
  r_text_align(F_REG_17, lw * 0.5f, py + 78.0f, ir_hex(0xa4a6a6, 1.0f),
               IR_ALIGN_CENTER, "Rotate the dial to each number and lock it in.");

  float cx = px + 310.0f;
  float cy = py + 370.0f;
  float r = 190.0f;
  r_circle(cx, cy, r + 20.0f, ir_hex(0x030405, 0.72f));
  r_circle(cx, cy, r, ir_hex(0x1b1d20, 0.96f));
  r_ring(cx, cy, r, 22.0f, ir_hex(0x34383b, 0.96f));
  r_ring(cx, cy, r - 13.0f, 1.4f, ir_hex(0x8b8f91, 0.55f));
  r_circle(cx, cy, r - 56.0f, ir_hex(0x101214, 0.92f));
  r_ring(cx, cy, r - 56.0f, 1.2f, ir_hex(0x4b5054, 0.72f));

  for (int n = 0; n < 16; n++) {
    float ang = -1.5707963f + (float)n * (6.2831853f / 16.0f);
    float sn = sinf(ang), cs = cosf(ang);
    float tx0 = cx + cs * (r - 8.0f);
    float ty0 = cy + sn * (r - 8.0f);
    float tx1 = cx + cs * (r - 26.0f);
    float ty1 = cy + sn * (r - 26.0f);
    bool cur = (n == g->safe_dial);
    r_line(tx0, ty0, tx1, ty1, cur ? 2.6f : 1.6f,
           cur ? ir_hex(0xf4f4f0, 0.98f) : ir_hex(0x8c9296, 0.72f));
    char buf[4];
    snprintf(buf, sizeof(buf), "%d", n);
    float nr = r * 0.72f;
    float nx = cx + cs * nr;
    float ny = cy + sn * nr;
    r_text_align(cur ? F_SEMI_18 : F_SEMI_16, nx,
                 ny - r_font_line_height(cur ? F_SEMI_18 : F_SEMI_16) * 0.5f,
                 cur ? ir_hex(0xfafaf5, 1.0f) : ir_hex(0x848a8e, 0.86f),
                 IR_ALIGN_CENTER, buf);
  }
  {
    float ang = -1.5707963f + (float)g->safe_dial * (6.2831853f / 16.0f);
    float sn = sinf(ang), cs = cosf(ang);
    float nx = cx + cs * (r * 0.52f);
    float ny = cy + sn * (r * 0.52f);
    float ex = cx + cs * (r + 8.0f);
    float ey = cy + sn * (r + 8.0f);
    r_line(nx, ny, ex, ey, 3.2f, ir_hex(0xf4f4f0, 0.98f));
    r_circle(ex, ey, 4.2f, ir_hex(0xf4f4f0, 0.98f));
    r_circle(nx, ny, 4.8f, ir_hex(0xd8d8d4, 0.96f));
  }
  r_circle(cx, cy, 26.0f, ir_hex(0x25282b, 1.0f));
  r_ring(cx, cy, 26.0f, 1.4f, ir_hex(0x8e9497, 0.72f));

  float ix = px + 620.0f;
  char step_txt[32];
  int step_num = g->safe_step + 1;
  if (step_num > 3) step_num = 3;
  snprintf(step_txt, sizeof(step_txt), "STEP %d / 3", step_num);
  r_text(F_REG_16, ix, py + 190.0f, ir_hex(0x8f9395, 1.0f), "COMBINATION");
  r_text(F_SEMI_32, ix, py + 218.0f, ir_hex(0xf4f4f0, 1.0f), step_txt);
  r_rect_grad_h(ix, py + 272.0f, 300.0f, 1.0f, ir_hex(0xffffff, 0.26f),
                ir_hex(0xffffff, 0.0f));
  r_text(F_REG_16, ix, py + 300.0f, ir_hex(0x8f9395, 1.0f), "DIAL");
  char num_txt[16];
  snprintf(num_txt, sizeof(num_txt), "%d", g->safe_dial);
  r_text(F_SEMI_56, ix, py + 326.0f, ir_hex(0xfafaf5, 1.0f), num_txt);
  r_text(F_REG_16, ix + 170.0f, py + 300.0f, ir_hex(0x8f9395, 1.0f),
         "TURN");
  int want_dir = 0;
  if (p && g->safe_step >= 0 && g->safe_step < 3) {
    want_dir = p->steps[g->safe_step] < 0 ? -1 : 1;
  }
  const char *dir_arrow = want_dir < 0 ? "<" : (want_dir > 0 ? ">" : "-");
  const char *dir_letter = want_dir < 0 ? "L" : (want_dir > 0 ? "R" : "-");
  char dir_txt[32];
  snprintf(dir_txt, sizeof(dir_txt), "%s %s", dir_arrow, dir_letter);
  r_text(F_SEMI_56, ix + 170.0f, py + 326.0f, ir_hex(0xf4f4f0, 1.0f),
         dir_txt);
  r_text(F_REG_16, ix, py + 460.0f, ir_hex(0x8f9395, 1.0f), "LAST TURN");
  const char *last = g->safe_last_dir < 0 ? "LEFT"
                     : (g->safe_last_dir > 0 ? "RIGHT" : "NONE");
  r_text(F_SEMI_22, ix, py + 488.0f, ir_hex(0xdcdcd8, 1.0f), last);

  static const UiHint hints[] = {
    { "A/Left", "Turn Left" },
    { "D/Right", "Turn Right" },
    { "F / Enter", "Lock Number" },
    { "Esc", "Cancel" }
  };
  draw_hints_centered(hints, 4, lw * 0.5f, 978.0f, 30.0f, F_SEMI_16,
                      F_REG_24, 24.0f, 1.0f);
}

static void draw_pause_screen(const Game *g, float lw, float lh) {
  r_rect(0.0f, 0.0f, lw, lh, ir_rgb(0.024f, 0.024f, 0.031f, 0.85f));
  r_set_global_alpha(ir_smoothstep(0.0f, 1.0f, g->ui_fade));
  float mw = 560.0f, mh = 500.0f;
  float x = lw * 0.5f - mw * 0.5f, y = 270.0f;
  r_round_rect(x - 8.0f, y - 8.0f, mw + 16.0f, mh + 16.0f, 6.0f,
               ir_rgb(0.0f, 0.0f, 0.0f, 0.4f));
  r_round_rect_grad(x, y, mw, mh, 4.0f, ir_hex(0x18181b, 0.97f),
                    ir_hex(0x0b0b0d, 0.97f));
  r_round_rect_outline(x, y, mw, mh, 4.0f, 1.6f, ir_hex(0x55555a, 0.95f));
  r_text_align(F_SEMI_40, lw * 0.5f, y + 44.0f, ir_hex(0xf4f4f0, 1.0f),
               IR_ALIGN_CENTER, "PAUSED");
  r_text_align(F_REG_16, lw * 0.5f, y + 100.0f, ir_hex(0x8e908f, 1.0f),
               IR_ALIGN_CENTER, "Claire [2nd]  -  HARDCORE");
  r_rect_grad_h(x + 60.0f, y + 136.0f, (mw - 120.0f) * 0.5f, 1.0f,
                ir_rgb(1.0f, 1.0f, 1.0f, 0.0f), ir_rgb(1.0f, 1.0f, 1.0f, 0.28f));
  r_rect_grad_h(lw * 0.5f, y + 136.0f, (mw - 120.0f) * 0.5f, 1.0f,
                ir_rgb(1.0f, 1.0f, 1.0f, 0.28f), ir_rgb(1.0f, 1.0f, 1.0f, 0.0f));
  const char *items[3] = { "Return to Game", "Load Game", "Quit" };
  float iw = 420.0f, ih = 50.0f, ix = lw * 0.5f - iw * 0.5f;
  for (int k = 0; k < 3; k++) {
    float iy = y + 170.0f + (float)k * 66.0f;
    bool sel = (g->pause_sel == k);
    if (sel) {
      r_round_rect_outline(ix - 4.0f, iy - 4.0f, iw + 8.0f, ih + 8.0f, 4.0f,
                           1.4f, ir_hex(0xffffff, 0.07f));
      r_round_rect_grad(ix, iy, iw, ih, 2.0f, ir_hex(0x3a3a3a, 1.0f),
                        ir_hex(0x222222, 1.0f));
      r_round_rect_outline(ix, iy, iw, ih, 2.0f, 2.0f, ir_hex(0xe6e6e0, 1.0f));
    }
    r_text_align(F_REG_24, lw * 0.5f,
                 iy + (ih - r_font_line_height(F_REG_24)) * 0.5f - 1.0f,
                 sel ? ir_hex(0xf6f6f2, 1.0f) : ir_hex(0xb8b8b6, 1.0f),
                 IR_ALIGN_CENTER, items[k]);
  }
  r_text_align(F_REG_15, lw * 0.5f, y + 396.0f, ir_hex(0x8e908f, 1.0f),
               IR_ALIGN_CENTER, "W / S Select    Enter Confirm    Esc Resume");
  static const UiHint hints[] = {
    { "Enter", "Confirm" }, { "Esc", "Resume" }
  };
  draw_hints_right(hints, 2, lw - 64.0f, 1044.0f, 1.0f);
}

static int total_save_count(const Game *g) {
  int n = 0;
  for (int i = 0; i < SAVE_SLOTS; i++) {
    if (g->saves[i].occupied) {
      n += g->saves[i].saves_count;
    }
  }
  return n;
}

static void draw_complete_screen(const Game *g, float lw, float lh) {
  float fade = ir_smoothstep(0.0f, 1.0f, g->ui_fade);
  if (fade <= 0.001f) {
    return;
  }
  r_rect(0.0f, 0.0f, lw, lh, ir_rgb(0.008f, 0.009f, 0.012f, 0.90f * fade));
  r_rect_grad_v(0.0f, 0.0f, lw, 240.0f, ir_hex(0x040405, 0.88f * fade),
                ir_hex(0x040405, 0.0f));
  r_rect_grad_v(0.0f, lh - 240.0f, lw, 240.0f, ir_hex(0x040405, 0.0f),
                ir_hex(0x040405, 0.88f * fade));

  float mw = 980.0f, mh = 720.0f;
  float mx = lw * 0.5f - mw * 0.5f;
  float my = lh * 0.5f - mh * 0.5f - 12.0f;
  r_round_rect(mx - 8.0f, my - 8.0f, mw + 16.0f, mh + 16.0f, 6.0f,
               ir_rgb(0.0f, 0.0f, 0.0f, 0.45f * fade));
  r_round_rect_grad(mx, my, mw, mh, 4.0f, ir_hex(0x17191c, 0.97f * fade),
                    ir_hex(0x0a0b0d, 0.97f * fade));
  r_round_rect_outline(mx, my, mw, mh, 4.0f, 1.6f,
                       ir_hex(0x585c5f, 0.92f * fade));
  float cx = lw * 0.5f;
  r_text_align(F_SEMI_40, cx, my + 42.0f, ir_hex(0xf4f4f0, fade),
               IR_ALIGN_CENTER, "ESCAPE COMPLETE");
  r_text_align(F_REG_18, cx, my + 100.0f, ir_hex(0xaeb0b0, fade),
               IR_ALIGN_CENTER, "Claire [2nd]  -  HARDCORE");
  r_rect_grad_h(mx + 120.0f, my + 146.0f, (mw - 240.0f) * 0.5f, 1.1f,
                ir_hex(0xffffff, 0.0f * fade), ir_hex(0xffffff, 0.26f * fade));
  r_rect_grad_h(cx, my + 146.0f, (mw - 240.0f) * 0.5f, 1.1f,
                ir_hex(0xffffff, 0.26f * fade), ir_hex(0xffffff, 0.0f * fade));

  r_text_align(F_REG_18, cx, my + 176.0f, ir_hex(0x9a9c9c, fade),
               IR_ALIGN_CENTER, "CLEAR TIME");
  int total = (int)g->playtime;
  int hrs = total / 3600;
  int mins = (total % 3600) / 60;
  float secs = fmodf(g->playtime, 60.0f);
  char time_buf[32];
  snprintf(time_buf, sizeof(time_buf), "%02d:%02d:%04.1f", hrs, mins, secs);
  r_text_align(F_SEMI_56, cx + 1.5f, my + 216.5f,
               ir_hex(0x000000, 0.35f * fade), IR_ALIGN_CENTER, time_buf);
  r_text_align(F_SEMI_56, cx, my + 215.0f, ir_hex(0xf4f4f0, fade),
               IR_ALIGN_CENTER, time_buf);

  int items = 0;
  for (int i = 0; i < WORLD_ITEM_COUNT; i++) {
    if (g->world.items[i].collected) {
      items++;
    }
  }
  int files = 0;
  for (int i = 0; i < MAX_WORLD_FILES; i++) {
    if (g->file_acquired[i]) {
      files++;
    }
  }
  const char *labels[4] = {
    "Saves", "Puzzles Solved", "Items Collected", "Files Found"
  };
  int values[4] = {
    total_save_count(g), g->puzzles_solved, items, files
  };
  float tx = mx + 170.0f;
  float tw = mw - 340.0f;
  float ty = my + 332.0f;
  float rh = 56.0f;
  r_rect_grad_h(tx, ty, tw, 1.2f, ir_hex(0xffffff, 0.0f),
                ir_hex(0xffffff, 0.24f * fade));
  for (int i = 0; i < 4; i++) {
    float ry = ty + 8.0f + (float)i * rh;
    if ((i & 1) == 1) {
      r_rect(tx, ry, tw, rh, ir_hex(0xffffff, 0.022f * fade));
    }
    r_text(F_REG_20, tx + 16.0f, ry + 16.0f, ir_hex(0xc4c6c6, fade),
           labels[i]);
    char val[32];
    snprintf(val, sizeof(val), "%d", values[i]);
    r_text_align(F_SEMI_24, tx + tw - 18.0f, ry + 13.0f,
                 ir_hex(0xf4f4f0, fade), IR_ALIGN_RIGHT, val);
    r_rect(tx, ry + rh - 0.5f, tw, 1.0f, ir_hex(0xffffff, 0.09f * fade));
  }
  static const UiHint hints[] = {
    { "Enter / R", "Play Again" },
    { "Esc", "Quit" }
  };
  draw_hints_centered(hints, 2, cx, my + mh - 52.0f, 30.0f, F_SEMI_16,
                      F_REG_24, 30.0f, fade);
}

/* ------------------------------------------------------------------ */
/* Top-level draw                                                      */
/* ------------------------------------------------------------------ */

void ui_draw(const Game *g, float lw, float lh, float fps) {
  r_set_global_alpha(1.0f);
  draw_map_scene(g, lw, lh, g->screen == SCR_MAP);
  switch (g->screen) {
    case SCR_MAP:
      break;
    case SCR_ITEMS:
      draw_items_screen(g, lw, lh);
      break;
    case SCR_FILES:
      draw_files_screen(g, lw, lh);
      break;
    case SCR_ITEMBOX:
      draw_itembox_screen(g, lw, lh);
      break;
    case SCR_USEITEM:
      draw_useitem_screen(g, lw, lh);
      break;
    case SCR_PICKUP:
      draw_pickup_screen(g, lw, lh);
      break;
    case SCR_SAVE:
      draw_save_screen(g, lw, lh);
      break;
    case SCR_LOAD:
      draw_load_screen(g, lw, lh);
      break;
    case SCR_PAUSE:
      draw_pause_screen(g, lw, lh);
      break;
    case SCR_DIAL:
      draw_dial_screen(g, lw, lh);
      break;
    case SCR_SAFE:
      draw_safe_screen(g, lw, lh);
      break;
    case SCR_COMPLETE:
      draw_complete_screen(g, lw, lh);
      break;
    default:
      break;
  }
  r_set_global_alpha(1.0f);
  draw_toast(g, lw, lh);
  draw_fps(lw, fps);
}
