#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>

#include <GL/gl.h>

/* Minimal X11 declarations: including Xlib.h would collide with our Screen
 * enum. Display/Window are opaque handles returned by the sokol helpers. */
typedef struct _XDisplay Display;
typedef unsigned long XID;
typedef XID Window;
extern int XWarpPointer(Display *display, Window src_w, Window dest_w,
                        int src_x, int src_y, unsigned int src_width,
                        unsigned int src_height, int dest_x, int dest_y);
extern int XFlush(Display *display);

#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_time.h"

#include "game.h"
#include "renderer.h"
#include "ui.h"

#define TRACE_INTERVAL 0.1
#define MAX_SCRIPT_CMDS 131072
#define MAX_SCRIPT_HOLDS 8

/* ------------------------------------------------------------------ */
/* CLI config                                                          */
/* ------------------------------------------------------------------ */

static bool s_windowed = false;
static char s_trace_path[1024];
static char s_script_path[1024];
static char s_screenshot_dir[1024];
static char s_level_path[1024];
static bool s_builtin_flag = false;
static char s_record_raw_path[1024];
static int s_win_w = 1920;
static int s_win_h = 1080;
static bool s_no_msaa = false;
static double s_fixed_dt = 0.0;
static double s_pace_dt = 0.0;
static uint64_t s_last_pace_tick = 0;

/* ------------------------------------------------------------------ */
/* Input state                                                         */
/* ------------------------------------------------------------------ */

static bool s_real_down[IR_KEY_COUNT];
static bool s_real_edge[IR_KEY_COUNT];
static bool s_prev_comb[IR_KEY_COUNT];
static bool s_script_press[IR_KEY_COUNT];
static bool s_script_persist[IR_KEY_COUNT];
static bool s_real_mouse[3];
static float s_raw_mouse_x = 0.0f;
static float s_raw_mouse_y = 0.0f;
static float s_prev_mouse_x = 0.0f;
static float s_prev_mouse_y = 0.0f;
static bool s_mouse_pos_valid = false;
static bool s_warp_guard = false;
static float s_warp_target_x = 0.0f;
static float s_warp_target_y = 0.0f;
static float s_wheel_accum = 0.0f;
static bool s_script_mouse_drag = false;
static bool s_script_mode = false;
static bool s_window_focused = true;
static bool s_mouse_visible = true;

/* ------------------------------------------------------------------ */
/* Script playback                                                     */
/* ------------------------------------------------------------------ */

typedef enum ScriptCmdType {
  CMD_HOLD = 0,
  CMD_PRESS,
  CMD_WAIT,
  CMD_ZOOM,
  CMD_SCREENSHOT,
  CMD_DOWN,
  CMD_UP,
  CMD_MOUSE_MOVE,
  CMD_MOUSE_DRAG,
  CMD_QUIT
} ScriptCmdType;

typedef struct ScriptCmd {
  ScriptCmdType type;
  int keys[4];
  int nkeys;
  float dur;
  float zoom;
  float mouse_dx;
  float mouse_dy;
  char path[512];
} ScriptCmd;

typedef struct ScriptHold {
  int keys[4];
  int nkeys;
  double end_time;
} ScriptHold;

static ScriptCmd *s_cmds = NULL;
static int s_ncmds = 0;
static int s_cmd_idx = 0;
static double s_script_next_time = 0.0;
static ScriptHold s_holds[MAX_SCRIPT_HOLDS];
static int s_hold_count = 0;
static bool s_script_enabled = false;
static bool s_script_quit = false;

/* ------------------------------------------------------------------ */
/* App state                                                           */
/* ------------------------------------------------------------------ */

static Game s_game;
static double s_sim_time = 0.0;
static float s_fps_ema = 60.0f;
static FILE *s_trace_file = NULL;
static double s_trace_accum = 0.0;
static bool s_has_pending_shot = false;
static char s_pending_shot[1024];
static FILE *s_record_raw_file = NULL;
static unsigned char *s_record_raw_buf = NULL;
static int s_record_raw_w = 0;
static int s_record_raw_h = 0;

/* ------------------------------------------------------------------ */
/* Utility                                                             */
/* ------------------------------------------------------------------ */

static void ensure_parent_dirs(const char *path) {
  char tmp[1024];
  snprintf(tmp, sizeof(tmp), "%s", path);
  char *last_slash = strrchr(tmp, '/');
  if (!last_slash) {
    return;
  }
  *last_slash = '\0';
  if (tmp[0] == '\0') {
    return;
  }
  for (char *p = tmp + 1; *p; p++) {
    if (*p == '/') {
      *p = '\0';
      mkdir(tmp, 0755);
      *p = '/';
    }
  }
  mkdir(tmp, 0755);
}

static int key_from_name(const char *name) {
  char buf[32];
  size_t n = strlen(name);
  if (n == 0 || n >= sizeof(buf)) {
    return -1;
  }
  for (size_t i = 0; i <= n; i++) {
    buf[i] = (char)tolower((unsigned char)name[i]);
  }
  if (n == 1) {
    char c = buf[0];
    if (c >= 'a' && c <= 'z') {
      return (int)SAPP_KEYCODE_A + (c - 'a');
    }
    if (c >= '0' && c <= '9') {
      return (int)SAPP_KEYCODE_0 + (c - '0');
    }
    if (c == '[') return (int)SAPP_KEYCODE_LEFT_BRACKET;
    if (c == ']') return (int)SAPP_KEYCODE_RIGHT_BRACKET;
  }
  if (strcmp(buf, "up") == 0) return (int)SAPP_KEYCODE_UP;
  if (strcmp(buf, "down") == 0) return (int)SAPP_KEYCODE_DOWN;
  if (strcmp(buf, "left") == 0) return (int)SAPP_KEYCODE_LEFT;
  if (strcmp(buf, "right") == 0) return (int)SAPP_KEYCODE_RIGHT;
  if (strcmp(buf, "shift") == 0 || strcmp(buf, "lshift") == 0) {
    return (int)SAPP_KEYCODE_LEFT_SHIFT;
  }
  if (strcmp(buf, "rshift") == 0) return (int)SAPP_KEYCODE_RIGHT_SHIFT;
  if (strcmp(buf, "enter") == 0 || strcmp(buf, "return") == 0) {
    return (int)SAPP_KEYCODE_ENTER;
  }
  if (strcmp(buf, "kp_enter") == 0) return (int)SAPP_KEYCODE_KP_ENTER;
  if (strcmp(buf, "space") == 0) return (int)SAPP_KEYCODE_SPACE;
  if (strcmp(buf, "esc") == 0 || strcmp(buf, "escape") == 0) {
    return (int)SAPP_KEYCODE_ESCAPE;
  }
  if (strcmp(buf, "tab") == 0) return (int)SAPP_KEYCODE_TAB;
  if (strcmp(buf, "backspace") == 0) return (int)SAPP_KEYCODE_BACKSPACE;
  if (strcmp(buf, "pageup") == 0 || strcmp(buf, "page_up") == 0) {
    return (int)SAPP_KEYCODE_PAGE_UP;
  }
  if (strcmp(buf, "pagedown") == 0 || strcmp(buf, "page_down") == 0) {
    return (int)SAPP_KEYCODE_PAGE_DOWN;
  }
  if (strcmp(buf, "ctrl") == 0) return (int)SAPP_KEYCODE_LEFT_CONTROL;
  if (strcmp(buf, "alt") == 0) return (int)SAPP_KEYCODE_LEFT_ALT;
  return -1;
}

/* Parse "w", "shift+w", "shift, w" etc into keycodes. */
static int parse_key_combo(const char *spec, int out[4]) {
  int n = 0;
  char buf[128];
  snprintf(buf, sizeof(buf), "%s", spec);
  char *save = NULL;
  for (char *tok = strtok_r(buf, "+," , &save); tok && n < 4;
       tok = strtok_r(NULL, "+," , &save)) {
    while (*tok && isspace((unsigned char)*tok)) tok++;
    char *end = tok + strlen(tok);
    while (end > tok && isspace((unsigned char)end[-1])) *(--end) = '\0';
    int k = key_from_name(tok);
    if (k >= 0) {
      out[n++] = k;
    }
  }
  return n;
}

static char *trim_ws(char *s) {
  while (*s && isspace((unsigned char)*s)) s++;
  char *e = s + strlen(s);
  while (e > s && isspace((unsigned char)e[-1])) *(--e) = '\0';
  return s;
}

static void load_script(const char *path) {
  s_ncmds = 0;
  if (!path || !path[0]) {
    return;
  }
  FILE *f = fopen(path, "r");
  if (!f) {
    return;
  }
  if (!s_cmds) {
    s_cmds = (ScriptCmd *)calloc((size_t)MAX_SCRIPT_CMDS, sizeof(ScriptCmd));
    if (!s_cmds) {
      fclose(f);
      return;
    }
  }
  char line[1024];
  while (fgets(line, sizeof(line), f) && s_ncmds < MAX_SCRIPT_CMDS) {
    char *hash = strchr(line, '#');
    if (hash) *hash = '\0';
    char *p = trim_ws(line);
    if (*p == '\0') {
      continue;
    }
    char cmd[32];
    int ci = 0;
    while (*p && !isspace((unsigned char)*p) && ci < 31) {
      cmd[ci++] = *p++;
    }
    cmd[ci] = '\0';
    p = trim_ws(p);

    ScriptCmd *c = &s_cmds[s_ncmds];
    memset(c, 0, sizeof(*c));
    bool ok = false;
    if (strcmp(cmd, "hold") == 0) {
      char keytok[64];
      int ki = 0;
      while (*p && !isspace((unsigned char)*p) && ki < 63) {
        keytok[ki++] = *p++;
      }
      keytok[ki] = '\0';
      p = trim_ws(p);
      c->nkeys = parse_key_combo(keytok, c->keys);
      if (c->nkeys > 0) {
        c->type = CMD_HOLD;
        c->dur = (float)atof(p);
        if (c->dur < 0.0f) c->dur = 0.0f;
        ok = true;
      }
    } else if (strcmp(cmd, "press") == 0) {
      char keytok[64];
      int ki = 0;
      while (*p && !isspace((unsigned char)*p) && ki < 63) {
        keytok[ki++] = *p++;
      }
      keytok[ki] = '\0';
      c->nkeys = parse_key_combo(keytok, c->keys);
      c->type = CMD_PRESS;
      ok = c->nkeys > 0;
    } else if (strcmp(cmd, "down") == 0 || strcmp(cmd, "up") == 0) {
      char keytok[64];
      int ki = 0;
      while (*p && !isspace((unsigned char)*p) && ki < 63) {
        keytok[ki++] = *p++;
      }
      keytok[ki] = '\0';
      c->nkeys = parse_key_combo(keytok, c->keys);
      c->type = (strcmp(cmd, "down") == 0) ? CMD_DOWN : CMD_UP;
      ok = c->nkeys > 0;
    } else if (strcmp(cmd, "mouse_move") == 0 ||
               strcmp(cmd, "mouse_drag") == 0) {
      if (sscanf(p, "%f %f", &c->mouse_dx, &c->mouse_dy) == 2) {
        c->type = (strcmp(cmd, "mouse_move") == 0) ? CMD_MOUSE_MOVE
                                                   : CMD_MOUSE_DRAG;
        ok = true;
      }
    } else if (strcmp(cmd, "wait") == 0) {
      c->type = CMD_WAIT;
      c->dur = (float)atof(p);
      if (c->dur < 0.0f) c->dur = 0.0f;
      ok = true;
    } else if (strcmp(cmd, "zoom") == 0) {
      c->type = CMD_ZOOM;
      c->zoom = (float)atof(p);
      ok = true;
    } else if (strcmp(cmd, "screenshot") == 0) {
      c->type = CMD_SCREENSHOT;
      if (*p != '\0') {
        if (s_screenshot_dir[0] != '\0' && p[0] != '/') {
          size_t a = strlen(s_screenshot_dir);
          size_t b = strlen(p);
          if (a + 1u + b < sizeof(c->path)) {
            memcpy(c->path, s_screenshot_dir, a);
            c->path[a] = '/';
            memcpy(c->path + a + 1u, p, b + 1u);
          }
        } else {
          snprintf(c->path, sizeof(c->path), "%s", p);
        }
        ok = c->path[0] != '\0';
      }
    } else if (strcmp(cmd, "quit") == 0) {
      c->type = CMD_QUIT;
      ok = true;
    }
    if (ok) {
      s_ncmds++;
    }
  }
  fclose(f);
  s_script_enabled = s_ncmds > 0;
}

static void script_add_hold(const int *keys, int nkeys, double dur) {
  if (s_hold_count >= MAX_SCRIPT_HOLDS) {
    /* Drop oldest hold */
    for (int i = 0; i < s_hold_count - 1; i++) {
      s_holds[i] = s_holds[i + 1];
    }
    s_hold_count--;
  }
  ScriptHold *h = &s_holds[s_hold_count++];
  h->nkeys = nkeys < 4 ? nkeys : 4;
  for (int i = 0; i < h->nkeys; i++) {
    h->keys[i] = keys[i];
  }
  h->end_time = s_sim_time + (double)dur;
}

static void script_step(void) {
  /* Expire finished holds */
  int w = 0;
  for (int i = 0; i < s_hold_count; i++) {
    if (s_sim_time < s_holds[i].end_time - 1e-6) {
      s_holds[w++] = s_holds[i];
    }
  }
  s_hold_count = w;
  if (!s_script_enabled) {
    return;
  }
  while (s_cmd_idx < s_ncmds && s_sim_time + 1e-6 >= s_script_next_time) {
    const ScriptCmd *c = &s_cmds[s_cmd_idx];
    switch (c->type) {
      case CMD_HOLD:
        script_add_hold(c->keys, c->nkeys, (double)c->dur);
        s_script_next_time = s_sim_time + (double)c->dur;
        s_cmd_idx++;
        if (c->dur > 1e-4f) {
          return;
        }
        break;
      case CMD_PRESS:
        for (int i = 0; i < c->nkeys; i++) {
          int k = c->keys[i];
          if (k >= 0 && k < IR_KEY_COUNT) {
            s_script_press[k] = true;
          }
        }
        s_script_next_time = s_sim_time + 0.06;
        s_cmd_idx++;
        return;
      case CMD_WAIT:
        s_script_next_time = s_sim_time + (double)c->dur;
        s_cmd_idx++;
        return;
      case CMD_ZOOM:
        game_set_zoom(&s_game, c->zoom);
        s_script_next_time = s_sim_time + 0.05;
        s_cmd_idx++;
        return;
      case CMD_SCREENSHOT:
        snprintf(s_pending_shot, sizeof(s_pending_shot), "%s", c->path);
        s_has_pending_shot = true;
        s_script_next_time = s_sim_time + 0.10;
        s_cmd_idx++;
        return;
      case CMD_DOWN:
        for (int i = 0; i < c->nkeys; i++) {
          int k = c->keys[i];
          if (k >= 0 && k < IR_KEY_COUNT) {
            s_script_persist[k] = true;
          }
        }
        s_script_next_time = s_sim_time + 0.05;
        s_cmd_idx++;
        return;
      case CMD_UP:
        for (int i = 0; i < c->nkeys; i++) {
          int k = c->keys[i];
          if (k >= 0 && k < IR_KEY_COUNT) {
            s_script_persist[k] = false;
          }
        }
        s_script_next_time = s_sim_time + 0.05;
        s_cmd_idx++;
        return;
      case CMD_MOUSE_MOVE:
      case CMD_MOUSE_DRAG: {
        int sw = sapp_width();
        int sh = sapp_height();
        float lh = 1080.0f;
        float lw = (sh > 0) ? (float)sw * 1080.0f / (float)sh : 1920.0f;
        float scale = (sh > 0) ? (float)sh / 1080.0f : 1.0f;
        float base_x = s_game.cursor_x;
        float base_y = s_game.cursor_y;
        if (base_x < 0.0f) base_x = 0.0f;
        if (base_x > lw) base_x = lw;
        if (base_y < 0.0f) base_y = 0.0f;
        if (base_y > lh) base_y = lh;
        float tx = base_x + c->mouse_dx;
        float ty = base_y + c->mouse_dy;
        if (tx < 0.0f) tx = 0.0f;
        if (tx > lw) tx = lw;
        if (ty < 0.0f) ty = 0.0f;
        if (ty > lh) ty = lh;
        /* Drive the absolute pointer state from the current reticle position
         * plus the scripted delta so mouse_move/mouse_drag stay 1:1. */
        s_prev_mouse_x = base_x * scale;
        s_prev_mouse_y = base_y * scale;
        s_raw_mouse_x = tx * scale;
        s_raw_mouse_y = ty * scale;
        s_mouse_pos_valid = true;
        s_warp_guard = false;
        if (c->type == CMD_MOUSE_DRAG) {
          s_script_mouse_drag = true;
        }
        s_script_next_time = s_sim_time + 0.05;
        s_cmd_idx++;
        return;
      }
      case CMD_QUIT:
        s_script_quit = true;
        s_script_next_time = s_sim_time + 0.05;
        s_cmd_idx++;
        return;
      default:
        s_cmd_idx++;
        break;
    }
  }
}

/* ------------------------------------------------------------------ */
/* Input assembly                                                      */
/* ------------------------------------------------------------------ */

static void build_input(Input *in) {
  memset(in, 0, sizeof(*in));
  bool script_down[IR_KEY_COUNT];
  memcpy(script_down, s_script_persist, sizeof(script_down));
  for (int i = 0; i < s_hold_count; i++) {
    for (int k = 0; k < s_holds[i].nkeys; k++) {
      int key = s_holds[i].keys[k];
      if (key >= 0 && key < IR_KEY_COUNT) {
        script_down[key] = true;
      }
    }
  }
  for (int i = 0; i < IR_KEY_COUNT; i++) {
    bool comb = s_real_down[i] || script_down[i] || s_script_press[i];
    in->down[i] = comb;
    in->pressed[i] = (comb && !s_prev_comb[i]) || s_real_edge[i] ||
                     s_script_press[i];
    s_prev_comb[i] = comb;
    s_real_edge[i] = false;
    s_script_press[i] = false;
  }
  float scale = r_fb_scale();
  if (scale <= 0.001f) {
    scale = 1.0f;
  }
  in->wheel = s_wheel_accum;
  s_wheel_accum = 0.0f;
  in->mouse_x = s_raw_mouse_x / scale;
  in->mouse_y = s_raw_mouse_y / scale;
  if (s_mouse_pos_valid) {
    in->mouse_dx = (s_raw_mouse_x - s_prev_mouse_x) / scale;
    in->mouse_dy = (s_raw_mouse_y - s_prev_mouse_y) / scale;
  }
  s_prev_mouse_x = s_raw_mouse_x;
  s_prev_mouse_y = s_raw_mouse_y;
  for (int b = 0; b < 3; b++) {
    in->mouse_down[b] = s_real_mouse[b];
  }
  if (s_script_mouse_drag) {
    in->mouse_down[0] = true;
    s_script_mouse_drag = false;
  }
}

/* ------------------------------------------------------------------ */
/* Trace + screenshot                                                  */
/* ------------------------------------------------------------------ */

static const char *screen_name(Screen s) {
  switch (s) {
    case SCR_MAP: return "map";
    case SCR_ITEMS: return "items";
    case SCR_FILES: return "files";
    case SCR_ITEMBOX: return "itembox";
    case SCR_USEITEM: return "useitem";
    case SCR_PICKUP: return "pickup";
    case SCR_SAVE: return "save";
    case SCR_PAUSE: return "pause";
    case SCR_DIAL: return "dial";
    case SCR_SAFE: return "safe";
    case SCR_LOAD: return "load";
    case SCR_COMPLETE: return "complete";
    default: return "unknown";
  }
}

static const char *floor_name(FloorId f) {
  switch (f) {
    case FLOOR_B1: return "B1";
    case FLOOR_1F: return "1F";
    case FLOOR_2F: return "2F";
    case FLOOR_3F: return "3F";
    case FLOOR_4F: return "4F";
    case FLOOR_UG_LOWER: return "UG Lower";
    case FLOOR_UG_MIDDLE: return "UG Middle";
    case FLOOR_UG_UPPER: return "UG Upper";
    default: return "?";
  }
}

static void trace_write_snapshot(void) {
  if (!s_trace_file) {
    return;
  }
  const char *room = "None";
  if (s_game.current_room >= 0 &&
      s_game.current_room < s_game.world.room_count) {
    room = s_game.world.rooms[s_game.current_room].name;
  }
  float lh = 1080.0f;
  float lw = (sapp_height() > 0)
                 ? (float)sapp_width() * 1080.0f / (float)sapp_height()
                 : 1920.0f;
  float psx = lw * 0.5f + s_game.pan_x +
              (s_game.px - s_game.cam_x) * s_game.zoom;
  float psy = lh * 0.5f + s_game.pan_y +
              (s_game.py - s_game.cam_y) * s_game.zoom;
  int files = 0;
  for (int i = 0; i < MAX_WORLD_FILES; i++) {
    if (s_game.file_acquired[i]) {
      files++;
    }
  }
  fprintf(s_trace_file,
          "{\"t\":%.3f,\"x\":%.3f,\"y\":%.3f,\"floor\":\"%s\",\"room\":\"%s\","
          "\"facing\":%.3f,\"running\":%s,\"turning_in_place\":%s,"
          "\"was_moving\":%s,\"cam_x\":%.3f,\"cam_y\":%.3f,"
          "\"pan_x\":%.3f,\"pan_y\":%.3f,\"psx\":%.3f,\"psy\":%.3f,"
          "\"cursor_on_player\":%s,\"cursor_x\":%.3f,\"cursor_y\":%.3f,"
          "\"screen\":\"%s\",\"inv_count\":%d,\"saves\":%d,"
          "\"view_floor\":\"%s\",\"cursor_alpha\":%.3f,\"files\":%d,"
          "\"door4_state\":%d,\"inv_cap\":%d,\"boards_used\":%d,"
          "\"puzzles_solved\":%d}\n",
          (double)s_game.time, (double)s_game.px, (double)s_game.py,
          floor_name(s_game.player_floor), room,
          (double)s_game.facing, s_game.run_latched ? "true" : "false",
          s_game.turning_in_place ? "true" : "false",
          s_game.was_moving ? "true" : "false",
          (double)s_game.cam_x, (double)s_game.cam_y,
          (double)s_game.pan_x, (double)s_game.pan_y,
          (double)psx, (double)psy,
          s_game.cursor_on_player ? "true" : "false",
          (double)s_game.cursor_x, (double)s_game.cursor_y,
          screen_name(s_game.screen), s_game.inv_count,
          game_save_count(&s_game),
          floor_name(s_game.view_floor),
          (double)s_game.cursor_alpha, files,
          s_game.world.door_count > 4
              ? (int)s_game.world.doors[4].state : 0,
          s_game.inv_capacity, s_game.boards_used, s_game.puzzles_solved);
  fflush(s_trace_file);
}

static void capture_screenshot(const char *path) {
  int w = sapp_width();
  int h = sapp_height();
  if (w <= 0 || h <= 0) {
    return;
  }
  size_t nbytes = (size_t)w * (size_t)h * 3u;
  unsigned char *rgb = (unsigned char *)malloc(nbytes);
  if (!rgb) {
    return;
  }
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

static void record_raw_frame(void) {
  if (!s_record_raw_file) {
    return;
  }
  int w = sapp_width();
  int h = sapp_height();
  if (w <= 0 || h <= 0) {
    return;
  }
  if (!s_record_raw_buf || s_record_raw_w != w || s_record_raw_h != h) {
    free(s_record_raw_buf);
    s_record_raw_buf = (unsigned char *)malloc((size_t)w * (size_t)h * 3u);
    s_record_raw_w = w;
    s_record_raw_h = h;
    if (!s_record_raw_buf) {
      return;
    }
  }
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, s_record_raw_buf);
  fwrite(s_record_raw_buf, 1, (size_t)w * (size_t)h * 3u, s_record_raw_file);
}

/* Warp the real OS pointer onto Claire's screen pixel (startup / R reset) so
 * the absolute reticle always has physical room to move across the map. */
static void warp_os_pointer_to(float logical_x, float logical_y) {
  if (s_script_mode) {
    return;
  }
  const void *dpy_v = sapp_x11_get_display();
  const void *win_v = sapp_x11_get_window();
  int fbw = sapp_width();
  int fbh = sapp_height();
  if (!dpy_v || !win_v || fbw <= 0 || fbh <= 0) {
    return;
  }
  float scale = (float)fbh / 1080.0f;
  float lw = (float)fbw / scale;
  float lh = 1080.0f;
  if (logical_x < 0.0f) logical_x = 0.0f;
  if (logical_x > lw) logical_x = lw;
  if (logical_y < 0.0f) logical_y = 0.0f;
  if (logical_y > lh) logical_y = lh;
  int wx = (int)(logical_x * scale + 0.5f);
  int wy = (int)(logical_y * scale + 0.5f);
  if (wx < 0) wx = 0;
  if (wx >= fbw) wx = fbw - 1;
  if (wy < 0) wy = 0;
  if (wy >= fbh) wy = fbh - 1;
  Display *dpy = (Display *)dpy_v;
  Window win = (Window)(uintptr_t)win_v;
  XWarpPointer(dpy, 0, win, 0, 0, 0, 0, wx, wy);
  XFlush(dpy);
  s_raw_mouse_x = (float)wx;
  s_raw_mouse_y = (float)wy;
  s_prev_mouse_x = s_raw_mouse_x;
  s_prev_mouse_y = s_raw_mouse_y;
  s_warp_target_x = s_raw_mouse_x;
  s_warp_target_y = s_raw_mouse_y;
  s_warp_guard = true;
  s_mouse_pos_valid = true;
}

/* ------------------------------------------------------------------ */
/* Sokol callbacks                                                     */
/* ------------------------------------------------------------------ */

static void app_init(void) {
  stm_setup();
  sg_setup(&(sg_desc){
    .environment = sglue_environment(),
  });
  if (!r_init("assets/fonts/NotoSans-Condensed.ttf",
              "assets/fonts/NotoSans-CondensedSemiBold.ttf")) {
    if (!r_init("/usr/share/fonts/google-noto/NotoSans-Condensed.ttf",
                "/usr/share/fonts/google-noto/NotoSans-CondensedSemiBold.ttf")) {
      /* Fonts are required to render; keep running so the window can close. */
    }
  }
  memset(s_real_down, 0, sizeof(s_real_down));
  memset(s_real_edge, 0, sizeof(s_real_edge));
  memset(s_prev_comb, 0, sizeof(s_prev_comb));
  memset(s_script_press, 0, sizeof(s_script_press));
  memset(s_script_persist, 0, sizeof(s_script_persist));
  memset(s_real_mouse, 0, sizeof(s_real_mouse));
  s_raw_mouse_x = 0.0f;
  s_raw_mouse_y = 0.0f;
  s_prev_mouse_x = 0.0f;
  s_prev_mouse_y = 0.0f;
  s_mouse_pos_valid = false;
  s_warp_guard = false;
  s_warp_target_x = 0.0f;
  s_warp_target_y = 0.0f;
  s_script_mouse_drag = false;
  s_script_mode = (s_script_path[0] != '\0');
  s_window_focused = true;
  s_mouse_visible = true;
  s_hold_count = 0;
  s_cmd_idx = 0;
  s_script_next_time = 0.0;
  s_sim_time = 0.0;
  s_fps_ema = 60.0f;
  s_trace_accum = 0.0;
  s_has_pending_shot = false;
  s_script_quit = false;

  load_script(s_script_path);
  game_init(&s_game);
  s_last_pace_tick = stm_now();

  if (s_trace_path[0] != '\0') {
    ensure_parent_dirs(s_trace_path);
    s_trace_file = fopen(s_trace_path, "w");
    if (s_trace_file) {
      trace_write_snapshot();
    }
  }
  if (s_record_raw_path[0] != '\0') {
    s_record_raw_file = fopen(s_record_raw_path, "wb");
  }
}

static void app_frame(void) {
  double raw_dt = sapp_frame_duration();
  if (raw_dt <= 0.0) {
    raw_dt = 1.0 / 60.0;
  }
  if (s_fps_ema <= 0.0f) {
    s_fps_ema = (float)(1.0 / raw_dt);
  } else {
    float inst = (float)(1.0 / raw_dt);
    if (inst > 1000.0f) inst = 1000.0f;
    s_fps_ema += (inst - s_fps_ema) * 0.08f;
  }
  float dt;
  if (s_fixed_dt > 0.0) {
    dt = (float)s_fixed_dt;
  } else {
    dt = (float)raw_dt;
    if (dt > 0.05f) dt = 0.05f;
  }

  script_step();
  Input in;
  build_input(&in);
  game_update(&s_game, &in, dt);
  s_sim_time += (double)dt;

  /* Hide the OS pointer on the map (the reticle is the cursor) and restore
   * it on every overlay/menu screen or while the window is unfocused. */
  bool want_mouse_visible = (s_game.screen != SCR_MAP) || !s_window_focused;
  if (want_mouse_visible != s_mouse_visible) {
    s_mouse_visible = want_mouse_visible;
    sapp_show_mouse(s_mouse_visible);
  }

  if (s_game.pointer_warp_requested) {
    s_game.pointer_warp_requested = false;
    if (!s_script_mode && s_game.screen == SCR_MAP) {
      warp_os_pointer_to(s_game.cursor_x, s_game.cursor_y);
    }
  }

  r_begin_frame(sapp_width(), sapp_height(), s_game.time, 1080.0f);
  ui_draw(&s_game, r_logical_w(), r_logical_h(), s_fps_ema);
  r_end_frame();
  record_raw_frame();

  if (s_has_pending_shot) {
    capture_screenshot(s_pending_shot);
    s_has_pending_shot = false;
  }

  s_trace_accum += (double)dt;
  if (s_trace_file && s_trace_accum >= TRACE_INTERVAL) {
    s_trace_accum = 0.0;
    trace_write_snapshot();
  }

  if (s_pace_dt > 0.0) {
    double elapsed = stm_sec(stm_since(s_last_pace_tick));
    if (elapsed < s_pace_dt) {
      double rem = s_pace_dt - elapsed;
      struct timespec ts;
      ts.tv_sec = (time_t)rem;
      ts.tv_nsec = (long)((rem - (double)ts.tv_sec) * 1e9);
      nanosleep(&ts, NULL);
    }
    s_last_pace_tick = stm_now();
  }

  if (s_game.request_quit || s_script_quit) {
    if (s_trace_file) {
      trace_write_snapshot();
      fflush(s_trace_file);
    }
    sapp_quit();
  }
}

static void app_cleanup(void) {
  if (s_trace_file) {
    fclose(s_trace_file);
    s_trace_file = NULL;
  }
  if (s_record_raw_file) {
    fclose(s_record_raw_file);
    s_record_raw_file = NULL;
  }
  free(s_record_raw_buf);
  s_record_raw_buf = NULL;
  s_record_raw_w = 0;
  s_record_raw_h = 0;
  free(s_cmds);
  s_cmds = NULL;
  r_shutdown();
  sg_shutdown();
}

static void app_event(const sapp_event *ev) {
  switch (ev->type) {
    case SAPP_EVENTTYPE_KEY_DOWN: {
      int k = (int)ev->key_code;
      if (k >= 0 && k < IR_KEY_COUNT) {
        if (!s_real_down[k] && !ev->key_repeat) {
          s_real_edge[k] = true;
        }
        s_real_down[k] = true;
      }
      break;
    }
    case SAPP_EVENTTYPE_KEY_UP: {
      int k = (int)ev->key_code;
      if (k >= 0 && k < IR_KEY_COUNT) {
        s_real_down[k] = false;
      }
      break;
    }
    case SAPP_EVENTTYPE_MOUSE_DOWN:
      if ((int)ev->mouse_button < 3) {
        s_real_mouse[(int)ev->mouse_button] = true;
      }
      break;
    case SAPP_EVENTTYPE_MOUSE_UP:
      if ((int)ev->mouse_button < 3) {
        s_real_mouse[(int)ev->mouse_button] = false;
      }
      break;
    case SAPP_EVENTTYPE_MOUSE_MOVE:
      if (s_warp_guard &&
          fabsf(ev->mouse_x - s_warp_target_x) <= 1.0f &&
          fabsf(ev->mouse_y - s_warp_target_y) <= 1.0f) {
        /* Synthetic motion from our own pointer warp: sync absolute/previous
         * with zero delta so cursor_on_player stays armed. */
        s_raw_mouse_x = ev->mouse_x;
        s_raw_mouse_y = ev->mouse_y;
        s_prev_mouse_x = s_raw_mouse_x;
        s_prev_mouse_y = s_raw_mouse_y;
        s_mouse_pos_valid = true;
        s_warp_guard = false;
        break;
      }
      s_warp_guard = false;
      if (!s_mouse_pos_valid) {
        /* First valid position syncs without emitting motion. */
        s_mouse_pos_valid = true;
        s_raw_mouse_x = ev->mouse_x;
        s_raw_mouse_y = ev->mouse_y;
        s_prev_mouse_x = s_raw_mouse_x;
        s_prev_mouse_y = s_raw_mouse_y;
      } else {
        s_raw_mouse_x = ev->mouse_x;
        s_raw_mouse_y = ev->mouse_y;
      }
      break;
    case SAPP_EVENTTYPE_MOUSE_ENTER:
      s_raw_mouse_x = ev->mouse_x;
      s_raw_mouse_y = ev->mouse_y;
      s_prev_mouse_x = s_raw_mouse_x;
      s_prev_mouse_y = s_raw_mouse_y;
      s_mouse_pos_valid = true;
      s_warp_guard = false;
      break;
    case SAPP_EVENTTYPE_MOUSE_SCROLL:
      s_wheel_accum += ev->scroll_y;
      break;
    case SAPP_EVENTTYPE_FOCUSED:
      s_window_focused = true;
      s_raw_mouse_x = ev->mouse_x;
      s_raw_mouse_y = ev->mouse_y;
      s_prev_mouse_x = s_raw_mouse_x;
      s_prev_mouse_y = s_raw_mouse_y;
      s_mouse_pos_valid = true;
      s_warp_guard = false;
      break;
    case SAPP_EVENTTYPE_UNFOCUSED:
      s_window_focused = false;
      s_mouse_pos_valid = false;
      s_warp_guard = false;
      memset(s_real_down, 0, sizeof(s_real_down));
      memset(s_real_mouse, 0, sizeof(s_real_mouse));
      break;
    default:
      break;
  }
}

sapp_desc sokol_main(int argc, char *argv[]) {
  s_windowed = false;
  s_trace_path[0] = '\0';
  s_script_path[0] = '\0';
  s_screenshot_dir[0] = '\0';
  s_level_path[0] = '\0';
  s_record_raw_path[0] = '\0';
  s_builtin_flag = false;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--windowed") == 0) {
      s_windowed = true;
    } else if (strcmp(argv[i], "--builtin") == 0) {
      s_builtin_flag = true;
    } else if (strcmp(argv[i], "--level") == 0 && i + 1 < argc) {
      snprintf(s_level_path, sizeof(s_level_path), "%s", argv[++i]);
    } else if (strcmp(argv[i], "--trace") == 0 && i + 1 < argc) {
      snprintf(s_trace_path, sizeof(s_trace_path), "%s", argv[++i]);
    } else if ((strcmp(argv[i], "--input-script") == 0 ||
                strcmp(argv[i], "--script") == 0) &&
               i + 1 < argc) {
      snprintf(s_script_path, sizeof(s_script_path), "%s", argv[++i]);
    } else if (strcmp(argv[i], "--record-raw") == 0 && i + 1 < argc) {
      snprintf(s_record_raw_path, sizeof(s_record_raw_path), "%s", argv[++i]);
    } else if (strcmp(argv[i], "--screenshot-dir") == 0 && i + 1 < argc) {
      snprintf(s_screenshot_dir, sizeof(s_screenshot_dir), "%s", argv[++i]);
    } else if (strcmp(argv[i], "--no-msaa") == 0) {
      s_no_msaa = true;
    } else if (strcmp(argv[i], "--fixed-dt") == 0 && i + 1 < argc) {
      double v = atof(argv[++i]);
      if (v >= 0.001 && v <= 0.1) s_fixed_dt = v;
    } else if (strcmp(argv[i], "--fps") == 0 && i + 1 < argc) {
      double v = atof(argv[++i]);
      if (v >= 1.0 && v <= 240.0) {
        s_pace_dt = 1.0 / v;
        if (s_fixed_dt <= 0.0) s_fixed_dt = s_pace_dt;
      }
    } else if ((strcmp(argv[i], "--width") == 0 ||
                strcmp(argv[i], "--height") == 0) && i + 1 < argc) {
      int v = atoi(argv[++i]);
      if (v >= 320 && v <= 3840) {
        if (strcmp(argv[i - 1], "--width") == 0) s_win_w = v;
        else s_win_h = v;
      }
    }
  }
  bool custom_active = false;
  const char *default_custom = "assets/custom_level.json";
  if (s_level_path[0] != '\0') {
    FILE *lf = fopen(s_level_path, "rb");
    if (lf) {
      fclose(lf);
      custom_active = true;
    }
    world_set_custom_level_path(s_level_path);
  } else if (!s_builtin_flag) {
    FILE *lf = fopen(default_custom, "rb");
    if (lf) {
      fclose(lf);
      world_set_custom_level_path(default_custom);
      custom_active = true;
    } else {
      world_set_custom_level_path(NULL);
    }
  } else {
    world_set_custom_level_path(NULL);
  }
  sapp_desc desc = {0};
  desc.init_cb = app_init;
  desc.frame_cb = app_frame;
  desc.cleanup_cb = app_cleanup;
  desc.event_cb = app_event;
  desc.width = s_win_w;
  desc.height = s_win_h;
  desc.sample_count = s_no_msaa ? 1 : 4;
  desc.swap_interval = (s_record_raw_path[0] != '\0') ? 0 : 1;
  desc.high_dpi = true;
  desc.fullscreen = !s_windowed;
  desc.window_title = custom_active ? "Ink Ribbon - Custom Level"
                                    : "Ink Ribbon";
  return desc;
}
