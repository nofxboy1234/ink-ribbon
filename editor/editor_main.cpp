#include <GL/gl.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>

#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_time.h"

#include "imgui.h"
#include "sokol_imgui.h"

#include "editor_render.h"
#include "editor_ui.h"

static EdApp s_app;
static char s_snap_path[1024];
static char s_project_path[1024];
static bool s_import_game = false;
static int s_floor_arg = -1;
static int s_onion_floor_arg = -1;
static bool s_onion_ref_flag = false;
static bool s_preview_flag = false;
static bool s_sections_flag = false;
static int s_sections_stage = -1;
static bool s_no_ref = false;
static float s_ref_opacity_override = -1.0f;
static int s_frame_count = 0;
static bool s_snap_done = false;
static int s_snap_frames = 5;
static int s_win_w = 1600;
static int s_win_h = 950;

static void ensure_parent_dirs(const char *path) {
  std::string p(path);
  size_t slash = p.find_last_of('/');
  if (slash == std::string::npos) return;
  std::string dir = p.substr(0, slash);
  if (dir.empty()) return;
  std::string cur;
  for (size_t i = 0; i < dir.size(); i++) {
    cur.push_back(dir[i]);
    if (dir[i] == '/' || i + 1 == dir.size()) {
      if (cur == "/" || cur.empty()) continue;
      mkdir(cur.c_str(), 0755);
    }
  }
}

static void capture_ppm(const char *path, int w, int h) {
  if (w <= 0 || h <= 0) return;
  unsigned char *rgb = (unsigned char *)malloc((size_t)w * (size_t)h * 3u);
  if (!rgb) return;
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, rgb);
  ensure_parent_dirs(path);
  FILE *f = fopen(path, "wb");
  if (f) {
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = h - 1; y >= 0; y--) {
      fwrite(rgb + (size_t)y * (size_t)w * 3u, 1, (size_t)w * 3u, f);
    }
    fclose(f);
  }
  free(rgb);
}

static void app_init(void) {
  stm_setup();
  sg_desc sgd = {};
  sgd.environment = sglue_environment();
  sg_setup(&sgd);

  simgui_desc_t simd = {};
  simd.no_default_font = true;
  simd.max_vertices = 131072;
  simgui_setup(&simd);

  ed_ui_init(s_app);
  ed_init_default_project(s_app.proj);

  if (s_project_path[0]) {
    ed_load_json(s_app.proj, s_project_path);
  }
  if (s_import_game) {
    ed_import_game_world(s_app.proj);
  }
  if (s_floor_arg >= 0 && s_floor_arg < (int)s_app.proj.floors.size()) {
    s_app.cur_floor = s_floor_arg;
  }
  if (s_app.cur_floor < 0 || s_app.cur_floor >= (int)s_app.proj.floors.size()) {
    s_app.cur_floor = 0;
  }
  if (s_onion_floor_arg >= 0 &&
      s_onion_floor_arg < (int)s_app.proj.floors.size()) {
    s_app.onion_enabled = true;
    s_app.onion_floor = s_onion_floor_arg;
  }
  if (s_onion_ref_flag) {
    s_app.onion_show_ref = true;
  }
  if (s_preview_flag) {
    s_app.preview_mode = true;
  }
  if (s_sections_flag) {
    s_app.show_reveal_sections = true;
    s_app.reveal_preview_stage = s_sections_stage;
  }
  EdFloor *fl = ed_floor_by_index(s_app.proj, s_app.cur_floor);
  if (fl) {
    if (s_no_ref) fl->ref_visible = false;
    if (s_ref_opacity_override >= 0.0f) {
      fl->ref_opacity = s_ref_opacity_override;
      fl->ref_visible = true;
    }
  }
  ed_render_init();
}

static void app_frame(void) {
  double raw_dt = sapp_frame_duration();
  if (raw_dt <= 0.0) raw_dt = 1.0 / 60.0;
  float dt = (float)raw_dt;
  if (dt > 0.05f) dt = 0.05f;
  int fb_w = sapp_width();
  int fb_h = sapp_height();
  if (fb_w <= 0 || fb_h <= 0) {
    sapp_quit();
    return;
  }

  simgui_frame_desc_t fd = {};
  fd.width = fb_w;
  fd.height = fb_h;
  fd.delta_time = dt;
  fd.dpi_scale = 1.0f;
  simgui_new_frame(&fd);

  ed_ui_frame(s_app, fb_w, fb_h, dt);
  simgui_flush();
  ed_render_gpu_frame(s_app, fb_w, fb_h);

  s_frame_count++;
  if (s_snap_path[0] && !s_snap_done && s_frame_count >= s_snap_frames) {
    capture_ppm(s_snap_path, fb_w, fb_h);
    s_snap_done = true;
    sapp_quit();
    return;
  }
  if (s_app.quit_requested) {
    sapp_quit();
  }
}

static void app_cleanup(void) {
  ed_render_shutdown();
  simgui_shutdown();
  sg_shutdown();
}

static void app_event(const sapp_event *ev) {
  switch (ev->type) {
    case SAPP_EVENTTYPE_QUIT_REQUESTED:
      s_app.quit_requested = true;
      break;
    default:
      break;
  }
  simgui_handle_event(ev);
}

sapp_desc sokol_main(int argc, char *argv[]) {
  s_snap_path[0] = '\0';
  s_project_path[0] = '\0';
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--snap") == 0 && i + 1 < argc) {
      snprintf(s_snap_path, sizeof(s_snap_path), "%s", argv[++i]);
    } else if (strcmp(argv[i], "--snap-frames") == 0 && i + 1 < argc) {
      s_snap_frames = atoi(argv[++i]);
      if (s_snap_frames < 1) s_snap_frames = 1;
    } else if (strcmp(argv[i], "--import-game") == 0) {
      s_import_game = true;
    } else if (strcmp(argv[i], "--floor") == 0 && i + 1 < argc) {
      s_floor_arg = atoi(argv[++i]);
    } else if (strcmp(argv[i], "--onion") == 0 && i + 1 < argc) {
      int fl = atoi(argv[++i]);
      if (fl >= 0) s_onion_floor_arg = fl;
    } else if (strcmp(argv[i], "--onion-ref") == 0) {
      s_onion_ref_flag = true;
    } else if (strcmp(argv[i], "--preview") == 0) {
      s_preview_flag = true;
    } else if (strcmp(argv[i], "--sections") == 0) {
      s_sections_flag = true;
    } else if (strcmp(argv[i], "--section-stage") == 0 && i + 1 < argc) {
      s_sections_flag = true;
      s_sections_stage = atoi(argv[++i]);
    } else if (strcmp(argv[i], "--no-ref") == 0) {
      s_no_ref = true;
    } else if (strcmp(argv[i], "--ref-opacity") == 0 && i + 1 < argc) {
      s_ref_opacity_override = (float)atof(argv[++i]);
    } else if (strcmp(argv[i], "--project") == 0 && i + 1 < argc) {
      snprintf(s_project_path, sizeof(s_project_path), "%s", argv[++i]);
    } else if (strcmp(argv[i], "--size") == 0 && i + 1 < argc) {
      int w = 0, h = 0;
      if (sscanf(argv[++i], "%dx%d", &w, &h) == 2 && w > 0 && h > 0) {
        s_win_w = w;
        s_win_h = h;
      }
    }
  }
  sapp_desc desc = {};
  desc.init_cb = app_init;
  desc.frame_cb = app_frame;
  desc.cleanup_cb = app_cleanup;
  desc.event_cb = app_event;
  desc.width = s_win_w;
  desc.height = s_win_h;
  desc.sample_count = 4;
  desc.swap_interval = 1;
  desc.high_dpi = false;
  desc.fullscreen = false;
  desc.depth_format = SAPP_PIXELFORMAT_DEPTH_STENCIL;
  desc.window_title = "Ink Ribbon Editor";
  desc.enable_clipboard = true;
  desc.clipboard_size = 65536;
  return desc;
}
