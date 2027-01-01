#ifndef IR_RENDERER_H
#define IR_RENDERER_H

#include <stdbool.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Colors                                                              */
/* ------------------------------------------------------------------ */

typedef struct IrColor {
  float r, g, b, a;
} IrColor;

IrColor ir_hex(uint32_t rgb, float a);
IrColor ir_rgb(float r, float g, float b, float a);
IrColor ir_mix(IrColor a, IrColor b, float t);
IrColor ir_alpha(IrColor c, float mul);

/* ------------------------------------------------------------------ */
/* Fonts                                                               */
/* ------------------------------------------------------------------ */

typedef enum FontId {
  F_REG_11, F_REG_12, F_REG_13, F_REG_14, F_REG_15, F_REG_16, F_REG_17,
  F_REG_18, F_REG_19, F_REG_20, F_REG_22, F_REG_24, F_REG_28, F_REG_32,
  F_REG_40, F_REG_52,
  F_SEMI_12, F_SEMI_13, F_SEMI_14, F_SEMI_15, F_SEMI_16, F_SEMI_17,
  F_SEMI_18, F_SEMI_20, F_SEMI_22, F_SEMI_24, F_SEMI_26, F_SEMI_28,
  F_SEMI_30, F_SEMI_32, F_SEMI_40, F_SEMI_56,
  FONT_COUNT
} FontId;

typedef enum IrAlign {
  IR_ALIGN_LEFT = 0,
  IR_ALIGN_CENTER,
  IR_ALIGN_RIGHT
} IrAlign;

/* ------------------------------------------------------------------ */
/* Frame lifecycle                                                     */
/* ------------------------------------------------------------------ */

bool r_init(const char *font_reg_path, const char *font_bold_path);
void r_shutdown(void);

/* Geometry is generated into a CPU vertex buffer between begin/end. */
void r_begin_frame(int fb_w, int fb_h, float time, float logical_h);
void r_end_frame(void);
void r_set_global_alpha(float alpha);

float r_logical_w(void);
float r_logical_h(void);
float r_fb_scale(void);

/* ------------------------------------------------------------------ */
/* Filled primitives (logical coordinates, +Y down)                    */
/* ------------------------------------------------------------------ */

void r_tri(float x0, float y0, float x1, float y1, float x2, float y2, IrColor c);
void r_tri_col(float x0, float y0, IrColor c0, float x1, float y1, IrColor c1,
               float x2, float y2, IrColor c2);
void r_quad(float x0, float y0, float x1, float y1, float x2, float y2,
            float x3, float y3, IrColor c);
void r_quad_col(float x0, float y0, IrColor c0, float x1, float y1, IrColor c1,
                float x2, float y2, IrColor c2, float x3, float y3, IrColor c3);

void r_rect(float x, float y, float w, float h, IrColor c);
void r_rect_grad_v(float x, float y, float w, float h, IrColor top, IrColor bot);
void r_rect_grad_h(float x, float y, float w, float h, IrColor left, IrColor right);
void r_rect_outline(float x, float y, float w, float h, float t, IrColor c);

/* Convex rounded rectangle with independent corner radii and vertical gradient. */
void r_round_rect_ex(float x, float y, float w, float h,
                     float r_tl, float r_tr, float r_br, float r_bl,
                     IrColor top, IrColor bot);
void r_round_rect(float x, float y, float w, float h, float r, IrColor c);
void r_round_rect_grad(float x, float y, float w, float h, float r,
                       IrColor top, IrColor bot);
void r_round_rect_outline(float x, float y, float w, float h, float r,
                          float t, IrColor c);

void r_circle(float cx, float cy, float r, IrColor c);
void r_ring(float cx, float cy, float r, float t, IrColor c);
void r_arc(float cx, float cy, float r, float a0, float a1, float t, IrColor c,
           bool cap_round);
void r_line(float x0, float y0, float x1, float y1, float t, IrColor c);
void r_dashed_line(float x0, float y0, float x1, float y1, float dash,
                   float gap, float t, IrColor c);

/* Star-shaped polygon triangle fan around (cx, cy). */
void r_poly_fan(const float *xy, int n, float cx, float cy, IrColor c);
void r_poly_fan_col(const float *xy, const IrColor *cols, int n,
                    float cx, float cy, IrColor center);

/* Thick polyline as a continuous triangle strip. */
void r_polyline(const float *xy, int n, float thickness, IrColor c, bool closed);
void r_polyline_grad(const float *xy, int n, float thickness,
                     IrColor c0, IrColor c1, bool closed);
void r_polyline_cols(const float *xy, int n, float thickness,
                     const IrColor *cols, bool closed);

/* ------------------------------------------------------------------ */
/* Text                                                                */
/* ------------------------------------------------------------------ */

float r_text_width(FontId f, const char *text);
float r_font_ascent(FontId f);
float r_font_line_height(FontId f);

/* Draws a single line (handles '\n' as line break). y is the top of line. */
float r_text(FontId f, float x, float y, IrColor c, const char *text);
float r_text_align(FontId f, float x, float y, IrColor c, IrAlign align,
                   const char *text);
float r_text_scaled(FontId f, float x, float y, float scale, IrColor c,
                    const char *text);
float r_text_align_scaled(FontId f, float x, float y, float scale, IrColor c,
                          IrAlign align, const char *text);
/* Same as r_text_align with a subtle 1px dark drop shadow. */
float r_text_shadow(FontId f, float x, float y, IrColor c, IrAlign align,
                    const char *text);

/* ------------------------------------------------------------------ */
/* GPU SDF Architectural Map Blueprint Layer                           */
/* ------------------------------------------------------------------ */

#define R_MAP_MAX_FLOORS 8
#define R_MAP_MAX_ROOMS  128

typedef struct MapRenderParams {
  int floor;
  float map_ox, map_oy;
  float map_w, map_h;
  float room_state[R_MAP_MAX_ROOMS * 4]; /* (reveal, search_mix, outlined, outline_only) */
  bool enabled;
} MapRenderParams;

bool r_has_floor_blueprint(int floor);
bool r_upload_floor_blueprint(int floor, int w, int h,
                              const uint8_t *room_id, const uint8_t *flags);
void r_map_invalidate_floors(void);
void r_set_map_params(const MapRenderParams *params);

#endif
