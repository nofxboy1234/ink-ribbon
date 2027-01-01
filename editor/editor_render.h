#ifndef IR_EDITOR_RENDER_H
#define IR_EDITOR_RENDER_H

#include <stdbool.h>
#include <string>

struct EdApp;

bool ed_render_init(void);
void ed_render_shutdown(void);

/* Appends all Capcom map graphics and editor overlays to ImGui's background
 * draw list. Must be called after UI layout has populated app.canvas and
 * before simgui_flush(). */
void ed_render_build_drawlist(EdApp &app);

/* Runs the Sokol GFX pass: background grid, reference image quad, stenciled
 * room fills, capsule wall shadows, then simgui_draw(). Must be called after
 * simgui_flush(). */
void ed_render_gpu_frame(EdApp &app, int fb_w, int fb_h);

/* Check whether the reference image at path is loaded, optionally reporting
 * its pixel dimensions. */
bool ed_render_ref_status(const std::string &path, int *out_w, int *out_h);

/* Drop any cached reference texture for path so it is reloaded on demand. */
void ed_render_reload_ref(const std::string &path);

#endif
