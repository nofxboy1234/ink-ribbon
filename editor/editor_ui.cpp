#include "editor_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#include "imgui.h"

#include "editor_render.h"
#include "editor_poly.h"

static const float kPi = 3.14159265358979323846f;

static bool do_union_rooms(EdApp &app,
                           const std::vector<uint32_t> &room_uids);
static bool auto_union_new_room(EdApp &app, uint32_t new_uid);

static float clampf_u(float v, float a, float b) {
  return v < a ? a : (v > b ? b : v);
}

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

template <typename T>
static T *find_uid(std::vector<T> &v, uint32_t uid) {
  for (auto &o : v) {
    if (o.uid == uid) return &o;
  }
  return nullptr;
}

template <typename T>
static const T *find_uid(const std::vector<T> &v, uint32_t uid) {
  for (const auto &o : v) {
    if (o.uid == uid) return &o;
  }
  return nullptr;
}

static bool contains_ci(const std::string &hay, const std::string &needle) {
  if (needle.empty()) return true;
  if (hay.size() < needle.size()) return false;
  for (size_t i = 0; i + needle.size() <= hay.size(); i++) {
    bool ok = true;
    for (size_t j = 0; j < needle.size(); j++) {
      char a = hay[i + j];
      char b = needle[j];
      if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
      if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
      if (a != b) { ok = false; break; }
    }
    if (ok) return true;
  }
  return false;
}

static const char *floor_label(int idx) {
  switch (idx) {
    case 0: return "B1";
    case 1: return "1F";
    case 2: return "2F";
    case 3: return "3F";
    case 4: return "4F";
    case 5: return "UG Low";
    case 6: return "UG Mid";
    case 7: return "UG Up";
    default: return "Floor";
  }
}

static const std::string floor_short_name(const EdProject &proj, int idx) {
  if (idx < 0 || idx >= (int)proj.floors.size()) return "?";
  const EdFloor &fl = proj.floors[(size_t)idx];
  if (fl.name == "UG Lower") return "UG Low";
  if (fl.name == "UG Middle") return "UG Mid";
  if (fl.name == "UG Upper") return "UG Up";
  const char *lab = floor_label(idx);
  if (strcmp(lab, "Floor") != 0) return lab;
  return fl.name.empty() ? std::string("Floor") : fl.name;
}

static inline bool onion_snap_active(const EdApp &app) {
  return app.onion_enabled && app.onion_snap &&
         app.onion_floor >= 0 &&
         app.onion_floor < (int)app.proj.floors.size() &&
         app.onion_floor != app.cur_floor;
}

static void ed_onion_pick_other_floor(EdApp &app) {
  if (app.cur_floor > 0) {
    app.onion_floor = app.cur_floor - 1;
  } else if (app.cur_floor + 1 < (int)app.proj.floors.size()) {
    app.onion_floor = app.cur_floor + 1;
  }
}

static void ed_onion_set_enabled(EdApp &app, bool on) {
  app.onion_enabled = on;
  if (on && (app.onion_floor == app.cur_floor ||
             app.onion_floor < 0 ||
             app.onion_floor >= (int)app.proj.floors.size())) {
    ed_onion_pick_other_floor(app);
  }
}

static void ed_switch_cur_floor(EdApp &app, int new_floor) {
  if (new_floor < 0 || new_floor >= (int)app.proj.floors.size()) return;
  if (app.cur_floor == new_floor) return;
  app.ref_align_active = false;
  app.ref_align_step = 0;
  int prev_floor = app.cur_floor;
  app.cur_floor = new_floor;
  if (app.onion_enabled && app.onion_floor == app.cur_floor) {
    app.onion_floor = prev_floor;
  }
}

static const char *tool_name(EdTool t) {
  switch (t) {
    case TOOL_SELECT: return "Select";
    case TOOL_ROOM_RECT: return "Room Rect";
    case TOOL_ROOM_POLY: return "Room Poly";
    case TOOL_WALL: return "Wall";
    case TOOL_DOOR: return "Door";
    case TOOL_STAIR: return "Stair";
    case TOOL_ITEM: return "Item";
    case TOOL_CONTAINER: return "Container";
    case TOOL_PUZZLE: return "Puzzle";
    case TOOL_PORTAL: return "Portal";
    case TOOL_FACILITY: return "Facility / Misc";
    case TOOL_PLAYER_START: return "Player Start";
    case TOOL_LINK: return "Link";
    default: return "Tool";
  }
}

static const char *tool_hotkey(EdTool t) {
  switch (t) {
    case TOOL_SELECT: return "V";
    case TOOL_ROOM_RECT: return "R";
    case TOOL_ROOM_POLY: return "G";
    case TOOL_WALL: return "W";
    case TOOL_DOOR: return "D";
    case TOOL_STAIR: return "S";
    case TOOL_ITEM: return "I";
    case TOOL_CONTAINER: return "C";
    case TOOL_PUZZLE: return "Z";
    case TOOL_PORTAL: return "E";
    case TOOL_FACILITY: return "F";
    case TOOL_PLAYER_START: return "Shift+P";
    case TOOL_LINK: return "L";
    default: return "";
  }
}

static const char *tool_hint(EdTool t) {
  switch (t) {
    case TOOL_SELECT:
      return "Click to select, Shift+Click multi-select. Drag objects or handles. Drag empty space for marquee.";
    case TOOL_ROOM_RECT:
      return "Click-drag a rectangle to create a room.";
    case TOOL_ROOM_POLY:
      return "Click vertices. [C] toggles Straight / Bezier Curve. Click first vertex, double-click or Enter to close. Right-click / Esc cancels.";
    case TOOL_WALL:
      return "Click-click polyline walls. Double-click / Enter / right-click finishes. Esc cancels. Curved Arc uses 3 clicks (start, end, control).";
    case TOOL_DOOR:
      return "Hover near a wall to snap & align. Click to place a door.";
    case TOOL_STAIR:
      return "Click-drag a staircase rectangle.";
    case TOOL_ITEM:
      return "Click to place the selected item.";
    case TOOL_CONTAINER:
      return "Click to place a container.";
    case TOOL_PUZZLE:
      return "Click to place a puzzle / device marker.";
    case TOOL_PORTAL:
      return "Click to place a Ladder, Elevator shaft or Secret Passage.";
    case TOOL_FACILITY:
      return "Click to place Typewriter, Item Box, File or Boardable Window.";
    case TOOL_PLAYER_START:
      return "Click to place Player Start. Drag to set facing angle.";
    case TOOL_LINK:
      return "Drag from one object to another to create a typed link. Use Inspector for cross-floor links.";
    default: return "";
  }
}

static const char *tool_short_hint(EdTool t) {
  switch (t) {
    case TOOL_SELECT: return "click/drag";
    case TOOL_ROOM_RECT: return "drag rect";
    case TOOL_ROOM_POLY: return "click verts, Enter closes";
    case TOOL_WALL: return "click polyline";
    case TOOL_DOOR: return "snap to wall & click";
    case TOOL_STAIR: return "drag rect";
    case TOOL_ITEM: return "click place";
    case TOOL_CONTAINER: return "click place";
    case TOOL_PUZZLE: return "click place";
    case TOOL_PORTAL: return "click place";
    case TOOL_FACILITY: return "click place";
    case TOOL_PLAYER_START: return "click, drag angle";
    case TOOL_LINK: return "drag object to object";
    default: return "";
  }
}

static const char *container_kind_name(int k) {
  switch (k) {
    case 0: return "Locker";
    case 1: return "Body Locker";
    case 2: return "Cabinet";
    case 3: return "Car Trunk";
    case 4: return "Bag";
    case 5: return "Basket";
    default: return "Locker";
  }
}

static const char *puzzle_kind_name(int k) {
  switch (k) {
    case PUZ_DIAL: return "Dial Lock";
    case PUZ_SAFE: return "Safe";
    case PUZ_KEYCARD: return "Keycard Lock";
    case PUZ_INFO: return "Info Point";
    case PUZ_FUSEBOX: return "Fuse Box";
    case PUZ_GODDESS: return "Goddess Statue";
    case PUZ_ART_STATUE: return "Art Statue";
    case PUZ_STARS_PC: return "S.T.A.R.S. PC";
    case PUZ_C4: return "C4 Barricade";
    case PUZ_JACK: return "Bookcase Jack";
    case PUZ_ELEV_POWER: return "Elevator Power";
    case PUZ_FIRE_VALVE: return "Fire Valve";
    case PUZ_CLOCK: return "Clock";
    case PUZ_POWER_PANEL: return "Power Panel";
    case PUZ_CARD_READER: return "Card Reader";
    case PUZ_VALVE: return "Steam Valve";
    default: return "Puzzle";
  }
}

static const char *portal_kind_name(int k) {
  switch (k) {
    case 0: return "Ladder";
    case 1: return "Elevator";
    case 2: return "Secret Passage";
    default: return "Ladder";
  }
}

static const char *link_kind_name(int k) {
  switch (k) {
    case ELINK_UNLOCKS: return "Unlocks";
    case ELINK_CONTAINS: return "Contains";
    case ELINK_SOLVES: return "Solves";
    case ELINK_TRIGGERS: return "Triggers";
    case ELINK_CONNECTS: return "Connects";
    case ELINK_COMBINES: return "Combines";
    case ELINK_REVEALS: return "Reveals";
    default: return "Link";
  }
}

static void cancel_drafts(EdApp &app) {
  app.draft_pts.clear();
  app.draft_curves.clear();
  app.draft_awaiting_ctrl = false;
  app.draft_closing_curve = false;
  app.wall_chain_segments = 0;
  app.draft_has_rect = false;
  app.door_ghost_valid = false;
  app.link_drag_active = false;
  app.link_drag_from = 0;
  app.marquee_active = false;
  app.drag_mode = ED_DRAG_NONE;
  app.drag_handle_kind = ED_HANDLE_NONE;
  app.drag_handle_uid = 0;
  app.drag_handle_index = 0;
  app.drag_undo_pushed = false;
  app.drag_moved = false;
  app.right_pan_candidate = false;
  app.snap_kind = 0;
}

static void set_tool(EdApp &app, EdTool t) {
  if (app.tool != t) {
    cancel_drafts(app);
    app.tool = t;
  }
}

static void prune_selection(EdApp &app) {
  std::vector<uint32_t> kept;
  for (uint32_t uid : app.selection) {
    if (uid == ED_UID_PLAYER_START) {
      kept.push_back(uid);
    } else if (app.proj.find_obj_floor(uid, nullptr)) {
      kept.push_back(uid);
    }
  }
  app.selection.swap(kept);
}

bool ed_ui_has_selection(const EdApp &app) {
  return !app.selection.empty();
}

uint32_t ed_ui_primary(const EdApp &app) {
  return app.selection.empty() ? 0 : app.selection.back();
}

void ed_ui_select_only(EdApp &app, uint32_t uid) {
  app.selection.clear();
  if (uid != 0) app.selection.push_back(uid);
}

void ed_ui_select_toggle(EdApp &app, uint32_t uid) {
  if (uid == 0) return;
  for (size_t i = 0; i < app.selection.size(); i++) {
    if (app.selection[i] == uid) {
      app.selection.erase(app.selection.begin() + (long)i);
      return;
    }
  }
  app.selection.push_back(uid);
}

void ed_ui_clear_selection(EdApp &app) {
  app.selection.clear();
}

static bool is_selected(const EdApp &app, uint32_t uid) {
  for (uint32_t s : app.selection) {
    if (s == uid) return true;
  }
  return false;
}

void ed_ui_center_on(EdApp &app, float wx, float wy) {
  app.cam_x = wx;
  app.cam_y = wy;
}

/* ------------------------------------------------------------------ */
/* Coordinate transforms                                               */
/* ------------------------------------------------------------------ */

static Vec2 screen_to_world(const EdApp &app, float sx, float sy) {
  float cx = app.canvas.x + app.canvas.w * 0.5f;
  float cy = app.canvas.y + app.canvas.h * 0.5f;
  float z = app.zoom > 1e-4f ? app.zoom : 1e-4f;
  return Vec2{ app.cam_x + (sx - cx) / z, app.cam_y + (sy - cy) / z };
}

static ImVec2 world_to_screen(const EdApp &app, float wx, float wy) {
  float cx = app.canvas.x + app.canvas.w * 0.5f;
  float cy = app.canvas.y + app.canvas.h * 0.5f;
  return ImVec2(cx + (wx - app.cam_x) * app.zoom,
                cy + (wy - app.cam_y) * app.zoom);
}

/* ------------------------------------------------------------------ */
/* Snapping                                                            */
/* ------------------------------------------------------------------ */

static Vec2 snap_grid_val(const EdApp &app, Vec2 p) {
  float g = app.grid_size > 0.5f ? app.grid_size : 8.0f;
  return Vec2{ std::round(p.x / g) * g, std::round(p.y / g) * g };
}

static bool nearest_vertex_snap(const EdApp &app, Vec2 p, uint32_t exclude,
                                const Vec2 *exclude_pt, Vec2 *out) {
  float best_d2 = 1e30f;
  Vec2 best{ 0, 0 };
  bool found = false;
  float max_d = 10.0f / std::max(app.zoom, 0.05f);
  float max_d2 = max_d * max_d;
  auto test = [&](float x, float y, uint32_t uid) {
    if (exclude != 0 && uid == exclude) return;
    if (exclude_pt &&
        std::fabs(x - exclude_pt->x) <= 1e-3f &&
        std::fabs(y - exclude_pt->y) <= 1e-3f) {
      return;
    }
    float dx = p.x - x, dy = p.y - y;
    float d2 = dx * dx + dy * dy;
    if (d2 < best_d2 && d2 <= max_d2) {
      best_d2 = d2;
      best = Vec2{ x, y };
      found = true;
    }
  };
  for (const auto &r : app.proj.rooms) {
    if (r.floor != app.cur_floor) continue;
    for (const auto &v : r.poly) test(v.x, v.y, r.uid);
    for (const auto &h : r.holes) {
      for (const auto &v : h) test(v.x, v.y, r.uid);
    }
  }
  for (const auto &w : app.proj.walls) {
    if (w.floor != app.cur_floor) continue;
    test(w.x0, w.y0, w.uid);
    test(w.x1, w.y1, w.uid);
    if (w.kind == EWALL_ARC) test(w.cx, w.cy, w.uid);
  }
  for (const auto &s : app.proj.stairs) {
    if (s.floor != app.cur_floor) continue;
    test(s.x0, s.y0, s.uid);
    test(s.x1, s.y0, s.uid);
    test(s.x1, s.y1, s.uid);
    test(s.x0, s.y1, s.uid);
  }
  for (const auto &c : app.proj.containers) {
    if (c.floor != app.cur_floor) continue;
    test(c.x - c.w * 0.5f, c.y - c.h * 0.5f, c.uid);
    test(c.x + c.w * 0.5f, c.y - c.h * 0.5f, c.uid);
    test(c.x + c.w * 0.5f, c.y + c.h * 0.5f, c.uid);
    test(c.x - c.w * 0.5f, c.y + c.h * 0.5f, c.uid);
  }
  for (const auto &pt : app.proj.portals) {
    if (pt.floor != app.cur_floor) continue;
    test(pt.x, pt.y, pt.uid);
  }
  for (const auto &d : app.proj.doors) {
    if (d.floor != app.cur_floor) continue;
    test(d.x, d.y, d.uid);
  }
  if (app.proj.player_start.floor == app.cur_floor) {
    test(app.proj.player_start.x, app.proj.player_start.y,
         ED_UID_PLAYER_START);
  }
  if (onion_snap_active(app)) {
    int of = app.onion_floor;
    auto test_onion = [&](float x, float y) { test(x, y, 0); };
    for (const auto &r : app.proj.rooms) {
      if (r.floor != of) continue;
      for (const auto &v : r.poly) test_onion(v.x, v.y);
      for (const auto &h : r.holes) {
        for (const auto &v : h) test_onion(v.x, v.y);
      }
    }
    for (const auto &w : app.proj.walls) {
      if (w.floor != of) continue;
      test_onion(w.x0, w.y0);
      test_onion(w.x1, w.y1);
      if (w.kind == EWALL_ARC) test_onion(w.cx, w.cy);
    }
    for (const auto &s : app.proj.stairs) {
      if (s.floor != of) continue;
      test_onion(s.x0, s.y0);
      test_onion(s.x1, s.y0);
      test_onion(s.x1, s.y1);
      test_onion(s.x0, s.y1);
      test_onion((s.x0 + s.x1) * 0.5f, (s.y0 + s.y1) * 0.5f);
    }
    for (const auto &pt : app.proj.portals) {
      if (pt.floor != of) continue;
      test_onion(pt.x, pt.y);
      if (pt.kind == 1) {
        float hw = pt.w * 0.5f, hh = pt.h * 0.5f;
        test_onion(pt.x - hw, pt.y - hh);
        test_onion(pt.x + hw, pt.y - hh);
        test_onion(pt.x + hw, pt.y + hh);
        test_onion(pt.x - hw, pt.y + hh);
      }
    }
    for (const auto &d : app.proj.doors) {
      if (d.floor != of) continue;
      test_onion(d.x, d.y);
    }
    for (const auto &w : app.proj.windows) {
      if (w.floor != of) continue;
      test_onion(w.x, w.y);
    }
    for (const auto &c : app.proj.containers) {
      if (c.floor != of) continue;
      test_onion(c.x - c.w * 0.5f, c.y - c.h * 0.5f);
      test_onion(c.x + c.w * 0.5f, c.y - c.h * 0.5f);
      test_onion(c.x + c.w * 0.5f, c.y + c.h * 0.5f);
      test_onion(c.x - c.w * 0.5f, c.y + c.h * 0.5f);
    }
    for (const auto &f : app.proj.facilities) {
      if (f.floor != of) continue;
      test_onion(f.x, f.y);
    }
    for (const auto &it : app.proj.items) {
      if (it.floor != of) continue;
      test_onion(it.x, it.y);
    }
    for (const auto &p : app.proj.puzzles) {
      if (p.floor != of) continue;
      test_onion(p.x, p.y);
    }
    for (const auto &f : app.proj.files) {
      if (f.floor != of) continue;
      test_onion(f.x, f.y);
    }
  }
  if (found && out) *out = best;
  return found;
}

static void collect_guide_candidates(const EdApp &app,
                                     const Vec2 *exclude_pt,
                                     std::vector<Vec2> &out) {
  out.clear();
  auto add = [&](float x, float y) {
    if (exclude_pt &&
        std::fabs(x - exclude_pt->x) <= 1e-3f &&
        std::fabs(y - exclude_pt->y) <= 1e-3f) {
      return;
    }
    out.push_back(Vec2{ x, y });
  };
  for (const auto &r : app.proj.rooms) {
    if (r.floor != app.cur_floor) continue;
    for (const auto &v : r.poly) add(v.x, v.y);
    for (const auto &h : r.holes) {
      for (const auto &v : h) add(v.x, v.y);
    }
  }
  for (const auto &w : app.proj.walls) {
    if (w.floor != app.cur_floor) continue;
    add(w.x0, w.y0);
    add(w.x1, w.y1);
  }
  for (const auto &p : app.draft_pts) add(p.x, p.y);
  for (const auto &s : app.proj.stairs) {
    if (s.floor != app.cur_floor) continue;
    add(s.x0, s.y0);
    add(s.x1, s.y0);
    add(s.x1, s.y1);
    add(s.x0, s.y1);
  }
  for (const auto &d : app.proj.doors) {
    if (d.floor != app.cur_floor) continue;
    add(d.x, d.y);
  }
  for (const auto &w : app.proj.windows) {
    if (w.floor != app.cur_floor) continue;
    add(w.x, w.y);
  }
  for (const auto &p : app.proj.portals) {
    if (p.floor != app.cur_floor) continue;
    add(p.x, p.y);
  }
  if (onion_snap_active(app)) {
    int of = app.onion_floor;
    for (const auto &r : app.proj.rooms) {
      if (r.floor != of) continue;
      for (const auto &v : r.poly) add(v.x, v.y);
      for (const auto &h : r.holes) {
        for (const auto &v : h) add(v.x, v.y);
      }
    }
    for (const auto &w : app.proj.walls) {
      if (w.floor != of) continue;
      add(w.x0, w.y0);
      add(w.x1, w.y1);
    }
    for (const auto &s : app.proj.stairs) {
      if (s.floor != of) continue;
      add(s.x0, s.y0);
      add(s.x1, s.y0);
      add(s.x1, s.y1);
      add(s.x0, s.y1);
      add((s.x0 + s.x1) * 0.5f, (s.y0 + s.y1) * 0.5f);
    }
    for (const auto &p : app.proj.portals) {
      if (p.floor != of) continue;
      add(p.x, p.y);
      if (p.kind == 1) {
        float hw = p.w * 0.5f, hh = p.h * 0.5f;
        add(p.x - hw, p.y - hh);
        add(p.x + hw, p.y - hh);
        add(p.x + hw, p.y + hh);
        add(p.x - hw, p.y + hh);
      }
    }
    for (const auto &d : app.proj.doors) {
      if (d.floor != of) continue;
      add(d.x, d.y);
    }
    for (const auto &w : app.proj.windows) {
      if (w.floor != of) continue;
      add(w.x, w.y);
    }
    for (const auto &f : app.proj.facilities) {
      if (f.floor != of) continue;
      add(f.x, f.y);
    }
  }
}

static bool find_best_guide_x(const std::vector<Vec2> &cands, Vec2 raw,
                              float tol, Vec2 *out) {
  bool found = false;
  float best_dx = tol + 1.0f;
  float best_dy = 1e30f;
  Vec2 best{ 0.0f, 0.0f };
  for (const auto &c : cands) {
    float dx = std::fabs(c.x - raw.x);
    if (dx > tol) continue;
    float dy = std::fabs(c.y - raw.y);
    if (!found || dx < best_dx - 1e-6f ||
        (std::fabs(dx - best_dx) <= 1e-6f && dy < best_dy)) {
      found = true;
      best_dx = dx;
      best_dy = dy;
      best = c;
    }
  }
  if (found && out) *out = best;
  return found;
}

static bool find_best_guide_y(const std::vector<Vec2> &cands, Vec2 raw,
                              float tol, Vec2 *out) {
  bool found = false;
  float best_dy = tol + 1.0f;
  float best_dx = 1e30f;
  Vec2 best{ 0.0f, 0.0f };
  for (const auto &c : cands) {
    float dy = std::fabs(c.y - raw.y);
    if (dy > tol) continue;
    float dx = std::fabs(c.x - raw.x);
    if (!found || dy < best_dy - 1e-6f ||
        (std::fabs(dy - best_dy) <= 1e-6f && dx < best_dx)) {
      found = true;
      best_dy = dy;
      best_dx = dx;
      best = c;
    }
  }
  if (found && out) *out = best;
  return found;
}

static Vec2 snap_point(EdApp &app, Vec2 raw, uint32_t exclude,
                       const Vec2 *exclude_pt, bool have_anchor, Vec2 anchor,
                       int *out_kind) {
  app.guide_x_active = false;
  app.guide_y_active = false;
  Vec2 res = raw;
  int kind = 0;
  if (app.snap_vertex) {
    Vec2 v;
    if (nearest_vertex_snap(app, raw, exclude, exclude_pt, &v)) {
      res = v;
      kind = 2;
    }
  }
  bool guides_active =
      app.snap_guides &&
      (app.tool == TOOL_ROOM_POLY || app.tool == TOOL_WALL ||
       app.tool == TOOL_ROOM_RECT ||
       (app.tool == TOOL_SELECT && app.drag_mode == ED_DRAG_HANDLE &&
        (app.drag_handle_kind == ED_HANDLE_ROOM_VERT ||
         app.drag_handle_kind == ED_HANDLE_WALL_P0 ||
         app.drag_handle_kind == ED_HANDLE_WALL_P1)));
  if (kind == 0 && guides_active) {
    std::vector<Vec2> cands;
    collect_guide_candidates(app, exclude_pt, cands);
    float gtol = 9.0f / std::max(app.zoom, 0.1f);
    bool done = false;
    if (have_anchor && app.snap_ortho) {
      float dx = raw.x - anchor.x;
      float dy = raw.y - anchor.y;
      if (std::fabs(dx) > 1e-4f || std::fabs(dy) > 1e-4f) {
        float ang = std::atan2(dy, dx);
        float step = kPi / 4.0f;
        float snapped = std::round(ang / step) * step;
        float sn = std::sin(snapped);
        float cs = std::cos(snapped);
        bool horiz = std::fabs(sn) < 0.01f;
        bool vert = std::fabs(cs) < 0.01f;
        auto ortho_grid_fallback = [&]() {
          float len = std::sqrt(dx * dx + dy * dy);
          if (app.snap_grid) {
            float g = app.grid_size > 0.5f ? app.grid_size : 8.0f;
            len = std::round(len / g) * g;
          }
          res = Vec2{ anchor.x + cs * len, anchor.y + sn * len };
          kind = 1;
        };
        if (horiz) {
          Vec2 bx;
          if (find_best_guide_x(cands, raw, gtol, &bx)) {
            res = Vec2{ bx.x, anchor.y };
            app.guide_x_active = true;
            app.guide_x = bx.x;
            app.guide_x_ref = bx;
            kind = 3;
          } else {
            ortho_grid_fallback();
          }
          done = true;
        } else if (vert) {
          Vec2 by;
          if (find_best_guide_y(cands, raw, gtol, &by)) {
            res = Vec2{ anchor.x, by.y };
            app.guide_y_active = true;
            app.guide_y = by.y;
            app.guide_y_ref = by;
            kind = 3;
          } else {
            ortho_grid_fallback();
          }
          done = true;
        } else {
          Vec2 bx, by;
          bool fbx = find_best_guide_x(cands, raw, gtol, &bx);
          bool fby = find_best_guide_y(cands, raw, gtol, &by);
          bool have_px = false, have_py = false;
          Vec2 proj_x{ 0.0f, 0.0f }, proj_y{ 0.0f, 0.0f };
          float d2x = 1e30f, d2y = 1e30f;
          if (fbx && std::fabs(cs) > 1e-4f) {
            float t = (bx.x - anchor.x) / cs;
            proj_x = Vec2{ bx.x, anchor.y + sn * t };
            float ddx = proj_x.x - raw.x, ddy = proj_x.y - raw.y;
            d2x = ddx * ddx + ddy * ddy;
            have_px = true;
          }
          if (fby && std::fabs(sn) > 1e-4f) {
            float t = (by.y - anchor.y) / sn;
            proj_y = Vec2{ anchor.x + cs * t, by.y };
            float ddx = proj_y.x - raw.x, ddy = proj_y.y - raw.y;
            d2y = ddx * ddx + ddy * ddy;
            have_py = true;
          }
          if (have_px && (!have_py || d2x <= d2y)) {
            res = proj_x;
            app.guide_x_active = true;
            app.guide_x = bx.x;
            app.guide_x_ref = bx;
            kind = 3;
          } else if (have_py) {
            res = proj_y;
            app.guide_y_active = true;
            app.guide_y = by.y;
            app.guide_y_ref = by;
            kind = 3;
          } else {
            ortho_grid_fallback();
          }
          done = true;
        }
      }
    }
    if (!done) {
      Vec2 gridded = snap_grid_val(app, raw);
      Vec2 bx, by;
      bool fbx = find_best_guide_x(cands, raw, gtol, &bx);
      bool fby = find_best_guide_y(cands, raw, gtol, &by);
      if (fbx) {
        res.x = bx.x;
        app.guide_x_active = true;
        app.guide_x = bx.x;
        app.guide_x_ref = bx;
      } else if (app.snap_grid) {
        res.x = gridded.x;
      }
      if (fby) {
        res.y = by.y;
        app.guide_y_active = true;
        app.guide_y = by.y;
        app.guide_y_ref = by;
      } else if (app.snap_grid) {
        res.y = gridded.y;
      }
      if (fbx || fby) kind = 3;
      else if (app.snap_grid) kind = 1;
    }
  } else if (kind == 0 && have_anchor && app.snap_ortho) {
    float dx = raw.x - anchor.x;
    float dy = raw.y - anchor.y;
    if (std::fabs(dx) > 1e-4f || std::fabs(dy) > 1e-4f) {
      float ang = std::atan2(dy, dx);
      float step = kPi / 4.0f;
      float snapped = std::round(ang / step) * step;
      float len = std::sqrt(dx * dx + dy * dy);
      if (app.snap_grid) {
        float g = app.grid_size > 0.5f ? app.grid_size : 8.0f;
        len = std::round(len / g) * g;
      }
      res = Vec2{ anchor.x + std::cos(snapped) * len,
                  anchor.y + std::sin(snapped) * len };
      kind = 1;
    }
  }
  if (kind == 0 && app.snap_grid) {
    res = snap_grid_val(app, raw);
    kind = 1;
  }
  if (out_kind) *out_kind = kind;
  return res;
}

/* ------------------------------------------------------------------ */
/* Wall snapping for doors/windows                                     */
/* ------------------------------------------------------------------ */

struct WallSnap {
  bool found = false;
  Vec2 p;
  bool horizontal = true;
  float dist = 1e30f;
};

static void test_wall_seg(WallSnap &best, Vec2 a, Vec2 b, Vec2 p,
                          float max_d) {
  float dx = b.x - a.x, dy = b.y - a.y;
  float l2 = dx * dx + dy * dy;
  if (l2 < 1e-6f) return;
  float t = ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2;
  if (t < 0.0f) t = 0.0f;
  if (t > 1.0f) t = 1.0f;
  float qx = a.x + dx * t, qy = a.y + dy * t;
  float ddx = p.x - qx, ddy = p.y - qy;
  float d = std::sqrt(ddx * ddx + ddy * ddy);
  if (d <= max_d && d < best.dist) {
    best.found = true;
    best.dist = d;
    best.p = Vec2{ qx, qy };
    best.horizontal = std::fabs(dx) >= std::fabs(dy);
  }
}

static void scan_wall_snap_floor(const EdApp &app, int floor, Vec2 p,
                                 float max_d, WallSnap &best) {
  for (const auto &r : app.proj.rooms) {
    if (r.floor != floor || !r.auto_walls) continue;
    std::vector<Vec2> flat;
    ed_room_flatten_poly(r, flat);
    for (size_t i = 0; i < flat.size(); i++) {
      test_wall_seg(best, flat[i], flat[(i + 1) % flat.size()], p, max_d);
    }
    for (const auto &h : r.holes) {
      for (size_t i = 0; i < h.size(); i++) {
        test_wall_seg(best, h[i], h[(i + 1) % h.size()], p, max_d);
      }
    }
  }
  for (const auto &w : app.proj.walls) {
    if (w.floor != floor) continue;
    if (w.kind == EWALL_OPEN || w.kind == EWALL_DECOR) continue;
    if (w.kind == EWALL_ARC) {
      Vec2 p0{ w.x0, w.y0 }, p1{ w.x1, w.y1 }, c{ w.cx, w.cy };
      Vec2 prev = p0;
      for (int i = 1; i <= 12; i++) {
        float t = (float)i / 12.0f;
        float u = 1.0f - t;
        Vec2 q{ u * u * p0.x + 2.0f * u * t * c.x + t * t * p1.x,
                u * u * p0.y + 2.0f * u * t * c.y + t * t * p1.y };
        test_wall_seg(best, prev, q, p, max_d);
        prev = q;
      }
    } else {
      test_wall_seg(best, Vec2{ w.x0, w.y0 }, Vec2{ w.x1, w.y1 }, p, max_d);
    }
  }
}

static WallSnap nearest_wall_snap(const EdApp &app, Vec2 p) {
  WallSnap best;
  float max_d = 15.0f / std::max(app.zoom, 0.05f);
  scan_wall_snap_floor(app, app.cur_floor, p, max_d, best);
  if (!best.found && onion_snap_active(app)) {
    scan_wall_snap_floor(app, app.onion_floor, p, max_d, best);
  }
  return best;
}

/* ------------------------------------------------------------------ */
/* Hit testing                                                         */
/* ------------------------------------------------------------------ */

struct EdHit {
  uint32_t uid = 0;
  int kind = OBJ_NONE;
};

static float point_seg_dist(Vec2 p, Vec2 a, Vec2 b) {
  float dx = b.x - a.x, dy = b.y - a.y;
  float l2 = dx * dx + dy * dy;
  if (l2 < 1e-6f) {
    float ex = p.x - a.x, ey = p.y - a.y;
    return std::sqrt(ex * ex + ey * ey);
  }
  float t = ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2;
  if (t < 0.0f) t = 0.0f;
  if (t > 1.0f) t = 1.0f;
  float qx = a.x + dx * t, qy = a.y + dy * t;
  float ex = p.x - qx, ey = p.y - qy;
  return std::sqrt(ex * ex + ey * ey);
}

static EdHit hit_test_objects(const EdApp &app, Vec2 w, bool include_rooms) {
  float th = 10.0f / std::max(app.zoom, 0.05f);
  // Items
  for (const auto &o : app.proj.items) {
    if (o.floor != app.cur_floor) continue;
    if (std::fabs(o.x - w.x) <= th && std::fabs(o.y - w.y) <= th) {
      return EdHit{ o.uid, OBJ_ITEM };
    }
  }
  // Files
  for (const auto &o : app.proj.files) {
    if (o.floor != app.cur_floor) continue;
    if (std::fabs(o.x - w.x) <= th && std::fabs(o.y - w.y) <= th) {
      return EdHit{ o.uid, OBJ_FILE };
    }
  }
  // Puzzles
  for (const auto &o : app.proj.puzzles) {
    if (o.floor != app.cur_floor) continue;
    if (std::fabs(o.x - w.x) <= th * 1.2f &&
        std::fabs(o.y - w.y) <= th * 1.2f) {
      return EdHit{ o.uid, OBJ_PUZZLE };
    }
  }
  // Facilities
  for (const auto &o : app.proj.facilities) {
    if (o.floor != app.cur_floor) continue;
    if (std::fabs(o.x - w.x) <= th * 1.4f &&
        std::fabs(o.y - w.y) <= th * 1.4f) {
      return EdHit{ o.uid, OBJ_FACILITY };
    }
  }
  // Containers
  for (const auto &o : app.proj.containers) {
    if (o.floor != app.cur_floor) continue;
    float hw = o.w * 0.5f + th * 0.5f;
    float hh = o.h * 0.5f + th * 0.5f;
    if (std::fabs(o.x - w.x) <= hw && std::fabs(o.y - w.y) <= hh) {
      return EdHit{ o.uid, OBJ_CONTAINER };
    }
  }
  // Portals
  for (const auto &o : app.proj.portals) {
    if (o.floor != app.cur_floor) continue;
    if (o.kind == 1) {
      float hw = std::max(8.0f / app.zoom, o.w * 0.5f) + th * 0.3f;
      float hh = std::max(8.0f / app.zoom, o.h * 0.5f) + th * 0.3f;
      if (std::fabs(o.x - w.x) <= hw && std::fabs(o.y - w.y) <= hh) {
        return EdHit{ o.uid, OBJ_PORTAL };
      }
    } else if (std::fabs(o.x - w.x) <= th * 1.2f &&
               std::fabs(o.y - w.y) <= th * 1.2f) {
      return EdHit{ o.uid, OBJ_PORTAL };
    }
  }
  // Doors
  for (const auto &o : app.proj.doors) {
    if (o.floor != app.cur_floor) continue;
    float half = o.width * 0.5f + th * 0.4f;
    if (o.horizontal) {
      if (std::fabs(o.y - w.y) <= th * 0.8f &&
          std::fabs(o.x - w.x) <= half) {
        return EdHit{ o.uid, OBJ_DOOR };
      }
    } else {
      if (std::fabs(o.x - w.x) <= th * 0.8f &&
          std::fabs(o.y - w.y) <= half) {
        return EdHit{ o.uid, OBJ_DOOR };
      }
    }
  }
  // Windows
  for (const auto &o : app.proj.windows) {
    if (o.floor != app.cur_floor) continue;
    if (std::fabs(o.x - w.x) <= th * 1.1f &&
        std::fabs(o.y - w.y) <= th * 1.1f) {
      return EdHit{ o.uid, OBJ_WINDOW };
    }
  }
  // Stairs
  for (const auto &o : app.proj.stairs) {
    if (o.floor != app.cur_floor) continue;
    float x0 = std::min(o.x0, o.x1), x1 = std::max(o.x0, o.x1);
    float y0 = std::min(o.y0, o.y1), y1 = std::max(o.y0, o.y1);
    if (w.x >= x0 && w.x <= x1 && w.y >= y0 && w.y <= y1) {
      return EdHit{ o.uid, OBJ_STAIR };
    }
  }
  // Walls
  for (const auto &o : app.proj.walls) {
    if (o.floor != app.cur_floor) continue;
    if (o.kind == EWALL_ARC) {
      Vec2 p0{ o.x0, o.y0 }, p1{ o.x1, o.y1 }, c{ o.cx, o.cy };
      Vec2 prev = p0;
      for (int i = 1; i <= 16; i++) {
        float t = (float)i / 16.0f;
        float u = 1.0f - t;
        Vec2 q{ u * u * p0.x + 2.0f * u * t * c.x + t * t * p1.x,
                u * u * p0.y + 2.0f * u * t * c.y + t * t * p1.y };
        if (point_seg_dist(w, prev, q) <= th * 0.8f) {
          return EdHit{ o.uid, OBJ_WALL };
        }
        prev = q;
      }
    } else if (point_seg_dist(w, Vec2{ o.x0, o.y0 }, Vec2{ o.x1, o.y1 }) <=
               th * 0.8f) {
      return EdHit{ o.uid, OBJ_WALL };
    }
  }
  // Rooms
  if (include_rooms) {
    for (const auto &o : app.proj.rooms) {
      if (o.floor != app.cur_floor) continue;
      if (ed_room_contains(o, w.x, w.y)) {
        return EdHit{ o.uid, OBJ_ROOM };
      }
    }
  }
  return EdHit{};
}

static bool player_start_hit(const EdApp &app, Vec2 w) {
  if (app.proj.player_start.floor != app.cur_floor) return false;
  float th = 12.0f / std::max(app.zoom, 0.05f);
  float dx = w.x - app.proj.player_start.x;
  float dy = w.y - app.proj.player_start.y;
  if (dx * dx + dy * dy <= th * th) return true;
  float ex = app.proj.player_start.x + std::cos(app.proj.player_start.angle) * 18.0f;
  float ey = app.proj.player_start.y + std::sin(app.proj.player_start.angle) * 18.0f;
  dx = w.x - ex;
  dy = w.y - ey;
  return dx * dx + dy * dy <= th * th;
}

/* ------------------------------------------------------------------ */
/* Handles                                                             */
/* ------------------------------------------------------------------ */

struct EdHandleInfo {
  Vec2 pos;
  int kind = ED_HANDLE_NONE;
  uint32_t uid = 0;
  int index = 0;
};

static void collect_handles(const EdApp &app, std::vector<EdHandleInfo> &out) {
  out.clear();
  if (app.selection.empty()) return;
  uint32_t uid = app.selection.back();
  if (uid == ED_UID_PLAYER_START) {
    if (app.proj.player_start.floor != app.cur_floor) return;
    float ang = app.proj.player_start.angle;
    out.push_back(EdHandleInfo{
      Vec2{ app.proj.player_start.x + std::cos(ang) * 28.0f / app.zoom,
            app.proj.player_start.y + std::sin(ang) * 28.0f / app.zoom },
      ED_HANDLE_PLAYER_ANGLE, uid, 0 });
    out.push_back(EdHandleInfo{
      Vec2{ app.proj.player_start.x, app.proj.player_start.y },
      ED_HANDLE_PLAYER_POS, uid, 0 });
    return;
  }
  int kind = app.proj.find_obj_kind(uid);
  if (kind == OBJ_ROOM) {
    const EdRoom *r = find_uid(app.proj.rooms, uid);
    if (r) {
      for (size_t i = 0; i < r->poly.size(); i++) {
        out.push_back(EdHandleInfo{ r->poly[i], ED_HANDLE_ROOM_VERT, uid,
                                    (int)i });
      }
      size_t n = r->poly.size();
      for (size_t i = 0; i < n; i++) {
        const Vec2 &a = r->poly[i];
        const Vec2 &b = r->poly[(i + 1) % n];
        bool active = i < r->poly_curves.size() && r->poly_curves[i].active;
        if (active) {
          out.push_back(EdHandleInfo{
            Vec2{ r->poly_curves[i].cx, r->poly_curves[i].cy },
            ED_HANDLE_ROOM_CURVE_CTRL, uid, (int)i });
        } else {
          out.push_back(EdHandleInfo{
            Vec2{ (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f },
            ED_HANDLE_ROOM_EDGE_MID, uid, (int)i });
        }
      }
    }
  } else if (kind == OBJ_WALL) {
    const EdWall *w = find_uid(app.proj.walls, uid);
    if (w) {
      out.push_back(EdHandleInfo{ Vec2{ w->x0, w->y0 }, ED_HANDLE_WALL_P0,
                                  uid, 0 });
      out.push_back(EdHandleInfo{ Vec2{ w->x1, w->y1 }, ED_HANDLE_WALL_P1,
                                  uid, 0 });
      if (w->kind == EWALL_ARC) {
        out.push_back(EdHandleInfo{ Vec2{ w->cx, w->cy }, ED_HANDLE_WALL_CTRL,
                                    uid, 0 });
      }
    }
  } else if (kind == OBJ_STAIR) {
    const EdStair *s = find_uid(app.proj.stairs, uid);
    if (s) {
      out.push_back(EdHandleInfo{ Vec2{ s->x0, s->y0 },
                                  ED_HANDLE_STAIR_CORNER, uid, 0 });
      out.push_back(EdHandleInfo{ Vec2{ s->x1, s->y0 },
                                  ED_HANDLE_STAIR_CORNER, uid, 1 });
      out.push_back(EdHandleInfo{ Vec2{ s->x1, s->y1 },
                                  ED_HANDLE_STAIR_CORNER, uid, 2 });
      out.push_back(EdHandleInfo{ Vec2{ s->x0, s->y1 },
                                  ED_HANDLE_STAIR_CORNER, uid, 3 });
    }
  } else if (kind == OBJ_CONTAINER) {
    const EdContainer *c = find_uid(app.proj.containers, uid);
    if (c) {
      out.push_back(EdHandleInfo{
        Vec2{ c->x - c->w * 0.5f, c->y - c->h * 0.5f },
        ED_HANDLE_BOX_CORNER, uid, 0 });
      out.push_back(EdHandleInfo{
        Vec2{ c->x + c->w * 0.5f, c->y - c->h * 0.5f },
        ED_HANDLE_BOX_CORNER, uid, 1 });
      out.push_back(EdHandleInfo{
        Vec2{ c->x + c->w * 0.5f, c->y + c->h * 0.5f },
        ED_HANDLE_BOX_CORNER, uid, 2 });
      out.push_back(EdHandleInfo{
        Vec2{ c->x - c->w * 0.5f, c->y + c->h * 0.5f },
        ED_HANDLE_BOX_CORNER, uid, 3 });
    }
  } else if (kind == OBJ_PORTAL) {
    const EdPortal *p = find_uid(app.proj.portals, uid);
    if (p && p->kind == 1) {
      out.push_back(EdHandleInfo{
        Vec2{ p->x - p->w * 0.5f, p->y - p->h * 0.5f },
        ED_HANDLE_BOX_CORNER, uid, 0 });
      out.push_back(EdHandleInfo{
        Vec2{ p->x + p->w * 0.5f, p->y - p->h * 0.5f },
        ED_HANDLE_BOX_CORNER, uid, 1 });
      out.push_back(EdHandleInfo{
        Vec2{ p->x + p->w * 0.5f, p->y + p->h * 0.5f },
        ED_HANDLE_BOX_CORNER, uid, 2 });
      out.push_back(EdHandleInfo{
        Vec2{ p->x - p->w * 0.5f, p->y + p->h * 0.5f },
        ED_HANDLE_BOX_CORNER, uid, 3 });
    }
  }
}

static bool hit_handle(const EdApp &app, Vec2 w, EdHandleInfo *out) {
  std::vector<EdHandleInfo> hs;
  collect_handles(app, hs);
  float best = 1e30f;
  bool found = false;
  float rad = 9.0f / std::max(app.zoom, 0.05f);
  float rad2 = rad * rad;
  for (const auto &h : hs) {
    float dx = w.x - h.pos.x, dy = w.y - h.pos.y;
    float d2 = dx * dx + dy * dy;
    if (d2 <= rad2 && d2 < best) {
      best = d2;
      found = true;
      if (out) *out = h;
    }
  }
  return found;
}

/* ------------------------------------------------------------------ */
/* Object mutators                                                     */
/* ------------------------------------------------------------------ */

static int next_object_number(const EdProject &p, int kind) {
  int n = 1;
  switch (kind) {
    case OBJ_ROOM: n = (int)p.rooms.size() + 1; break;
    case OBJ_STAIR: n = (int)p.stairs.size() + 1; break;
    case OBJ_DOOR: n = (int)p.doors.size() + 1; break;
    case OBJ_CONTAINER: n = (int)p.containers.size() + 1; break;
    case OBJ_PUZZLE: n = (int)p.puzzles.size() + 1; break;
    default: n = 1; break;
  }
  return n;
}

static Vec2 poly_centroid(const std::vector<Vec2> &pts) {
  if (pts.empty()) return Vec2{ 0, 0 };
  double sx = 0, sy = 0;
  for (const auto &p : pts) { sx += p.x; sy += p.y; }
  return Vec2{ (float)(sx / (double)pts.size()),
               (float)(sy / (double)pts.size()) };
}

static EdWallRoomDefaults wall_room_defaults(const EdApp &app) {
  EdWallRoomDefaults defs;
  defs.label_size = app.new_room_label_size > 0.5f
                        ? app.new_room_label_size
                        : ED_DEFAULT_ROOM_LABEL_SIZE;
  defs.initially_revealed = app.new_room_initially_revealed;
  defs.initially_outlined = app.new_room_initially_outlined;
  defs.reveal_section = app.new_room_reveal_section;
  defs.reveal_order = app.new_room_reveal_order;
  defs.outline_only = app.new_room_outline_only;
  defs.color_mode = app.new_room_color;
  return defs;
}

static bool sync_wall_rooms_for_floor(EdApp &app, int floor,
                                      EdWallRoomSyncStats *out_stats = nullptr,
                                      const std::vector<uint32_t> *touched_uids =
                                          nullptr) {
  if (floor < 0 || floor >= (int)app.proj.floors.size()) return false;
  EdWallRoomDefaults defs = wall_room_defaults(app);
  EdWallRoomSyncStats local;
  bool changed = ed_sync_wall_rooms(app.proj, floor, defs,
                                    out_stats ? out_stats : &local,
                                    touched_uids);
  int removed = out_stats ? out_stats->removed : local.removed;
  if (changed && removed > 0) prune_selection(app);
  return changed;
}

static bool selection_touches_walls_or_doors(const EdApp &app) {
  for (uint32_t uid : app.selection) {
    for (const auto &w : app.proj.walls) {
      if (w.uid == uid && w.floor == app.cur_floor) return true;
    }
    for (const auto &d : app.proj.doors) {
      if (d.uid == uid && d.floor == app.cur_floor) return true;
    }
  }
  return false;
}

static void collect_wall_door_uids(const EdProject &proj,
                                   const std::vector<uint32_t> &uids,
                                   int floor,
                                   std::vector<uint32_t> &out) {
  out.clear();
  for (uint32_t uid : uids) {
    bool found = false;
    for (const auto &w : proj.walls) {
      if (w.uid == uid && w.floor == floor) {
        found = true;
        break;
      }
    }
    if (!found) {
      for (const auto &d : proj.doors) {
        if (d.uid == uid && d.floor == floor) {
          found = true;
          break;
        }
      }
    }
    if (found && std::find(out.begin(), out.end(), uid) == out.end()) {
      out.push_back(uid);
    }
  }
}

static bool translate_uid(EdProject &proj, uint32_t uid, float dx, float dy) {
  if (uid == ED_UID_PLAYER_START) {
    proj.player_start.x += dx;
    proj.player_start.y += dy;
    return true;
  }
  for (auto &o : proj.rooms) {
    if (o.uid != uid) continue;
    ed_room_translate(o, dx, dy);
    return true;
  }
  for (auto &o : proj.walls) {
    if (o.uid != uid) continue;
    o.x0 += dx; o.y0 += dy; o.x1 += dx; o.y1 += dy;
    o.cx += dx; o.cy += dy;
    return true;
  }
  for (auto &o : proj.doors) {
    if (o.uid == uid) { o.x += dx; o.y += dy; return true; }
  }
  for (auto &o : proj.windows) {
    if (o.uid == uid) { o.x += dx; o.y += dy; return true; }
  }
  for (auto &o : proj.stairs) {
    if (o.uid != uid) continue;
    o.x0 += dx; o.y0 += dy; o.x1 += dx; o.y1 += dy;
    return true;
  }
  for (auto &o : proj.portals) {
    if (o.uid == uid) { o.x += dx; o.y += dy; return true; }
  }
  for (auto &o : proj.facilities) {
    if (o.uid == uid) { o.x += dx; o.y += dy; return true; }
  }
  for (auto &o : proj.containers) {
    if (o.uid == uid) { o.x += dx; o.y += dy; return true; }
  }
  for (auto &o : proj.puzzles) {
    if (o.uid == uid) { o.x += dx; o.y += dy; return true; }
  }
  for (auto &o : proj.items) {
    if (o.uid == uid) { o.x += dx; o.y += dy; return true; }
  }
  for (auto &o : proj.files) {
    if (o.uid == uid) { o.x += dx; o.y += dy; return true; }
  }
  return false;
}

static void duplicate_selected(EdApp &app) {
  if (app.selection.empty()) return;
  bool touches_walls = selection_touches_walls_or_doors(app);
  app.proj.push_undo();
  std::vector<uint32_t> new_sel;
  uint32_t alloc = app.proj.next_uid;
  auto selected = [&](uint32_t uid) {
    for (uint32_t s : app.selection) if (s == uid) return true;
    return false;
  };
  size_t n_rooms = app.proj.rooms.size();
  for (size_t i = 0; i < n_rooms; i++) {
    if (!selected(app.proj.rooms[i].uid)) continue;
    EdRoom c = app.proj.rooms[i];
    c.uid = app.proj.alloc_uid();
    ed_room_translate(c, 20.0f, 20.0f);
    uint32_t nu = c.uid;
    app.proj.rooms.push_back(std::move(c));
    new_sel.push_back(nu);
  }
  size_t n_walls = app.proj.walls.size();
  for (size_t i = 0; i < n_walls; i++) {
    if (!selected(app.proj.walls[i].uid)) continue;
    EdWall c = app.proj.walls[i];
    c.uid = app.proj.alloc_uid();
    c.x0 += 20.0f; c.y0 += 20.0f; c.x1 += 20.0f; c.y1 += 20.0f;
    c.cx += 20.0f; c.cy += 20.0f;
    uint32_t nu = c.uid;
    app.proj.walls.push_back(c);
    new_sel.push_back(nu);
  }
  size_t n_doors = app.proj.doors.size();
  for (size_t i = 0; i < n_doors; i++) {
    if (!selected(app.proj.doors[i].uid)) continue;
    EdDoor c = app.proj.doors[i];
    c.uid = app.proj.alloc_uid();
    c.x += 20.0f; c.y += 20.0f;
    uint32_t nu = c.uid;
    app.proj.doors.push_back(std::move(c));
    new_sel.push_back(nu);
  }
  size_t n_wins = app.proj.windows.size();
  for (size_t i = 0; i < n_wins; i++) {
    if (!selected(app.proj.windows[i].uid)) continue;
    EdWindow c = app.proj.windows[i];
    c.uid = app.proj.alloc_uid();
    c.x += 20.0f; c.y += 20.0f;
    uint32_t nu = c.uid;
    app.proj.windows.push_back(c);
    new_sel.push_back(nu);
  }
  size_t n_stairs = app.proj.stairs.size();
  for (size_t i = 0; i < n_stairs; i++) {
    if (!selected(app.proj.stairs[i].uid)) continue;
    EdStair c = app.proj.stairs[i];
    c.uid = app.proj.alloc_uid();
    c.x0 += 20.0f; c.y0 += 20.0f; c.x1 += 20.0f; c.y1 += 20.0f;
    uint32_t nu = c.uid;
    app.proj.stairs.push_back(std::move(c));
    new_sel.push_back(nu);
  }
  size_t n_portals = app.proj.portals.size();
  for (size_t i = 0; i < n_portals; i++) {
    if (!selected(app.proj.portals[i].uid)) continue;
    EdPortal c = app.proj.portals[i];
    c.uid = app.proj.alloc_uid();
    c.x += 20.0f; c.y += 20.0f;
    uint32_t nu = c.uid;
    app.proj.portals.push_back(std::move(c));
    new_sel.push_back(nu);
  }
  size_t n_fac = app.proj.facilities.size();
  for (size_t i = 0; i < n_fac; i++) {
    if (!selected(app.proj.facilities[i].uid)) continue;
    EdFacility c = app.proj.facilities[i];
    c.uid = app.proj.alloc_uid();
    c.x += 20.0f; c.y += 20.0f;
    uint32_t nu = c.uid;
    app.proj.facilities.push_back(std::move(c));
    new_sel.push_back(nu);
  }
  size_t n_cont = app.proj.containers.size();
  for (size_t i = 0; i < n_cont; i++) {
    if (!selected(app.proj.containers[i].uid)) continue;
    EdContainer c = app.proj.containers[i];
    c.uid = app.proj.alloc_uid();
    c.x += 20.0f; c.y += 20.0f;
    uint32_t nu = c.uid;
    app.proj.containers.push_back(std::move(c));
    new_sel.push_back(nu);
  }
  size_t n_puz = app.proj.puzzles.size();
  for (size_t i = 0; i < n_puz; i++) {
    if (!selected(app.proj.puzzles[i].uid)) continue;
    EdPuzzle c = app.proj.puzzles[i];
    c.uid = app.proj.alloc_uid();
    c.x += 20.0f; c.y += 20.0f;
    uint32_t nu = c.uid;
    app.proj.puzzles.push_back(std::move(c));
    new_sel.push_back(nu);
  }
  size_t n_items = app.proj.items.size();
  for (size_t i = 0; i < n_items; i++) {
    if (!selected(app.proj.items[i].uid)) continue;
    EdItem c = app.proj.items[i];
    c.uid = app.proj.alloc_uid();
    c.x += 20.0f; c.y += 20.0f;
    uint32_t nu = c.uid;
    app.proj.items.push_back(std::move(c));
    new_sel.push_back(nu);
  }
  size_t n_files = app.proj.files.size();
  for (size_t i = 0; i < n_files; i++) {
    if (!selected(app.proj.files[i].uid)) continue;
    EdFile c = app.proj.files[i];
    c.uid = app.proj.alloc_uid();
    c.x += 20.0f; c.y += 20.0f;
    uint32_t nu = c.uid;
    app.proj.files.push_back(std::move(c));
    new_sel.push_back(nu);
  }
  (void)alloc;
  app.selection.swap(new_sel);
  if (app.auto_wall_rooms && touches_walls) {
    std::vector<uint32_t> touched;
    collect_wall_door_uids(app.proj, app.selection, app.cur_floor, touched);
    sync_wall_rooms_for_floor(app, app.cur_floor, nullptr, &touched);
  }
}

/* ------------------------------------------------------------------ */
/* Inspector property helpers                                          */
/* ------------------------------------------------------------------ */

static bool input_string(const char *label, std::string &s, bool multiline = false) {
  char buf[2048];
  snprintf(buf, sizeof(buf), "%s", s.c_str());
  bool changed;
  if (multiline) {
    changed = ImGui::InputTextMultiline(label, buf, sizeof(buf),
                                        ImVec2(-1.0f, 86.0f));
  } else {
    changed = ImGui::InputText(label, buf, sizeof(buf));
  }
  if (changed) s = buf;
  return changed;
}

static bool item_combo(const char *label, int *item_id, bool allow_none) {
  const ItemDef *cur = (*item_id >= 0 && *item_id < ITEM_COUNT)
                           ? item_def((ItemId)*item_id)
                           : nullptr;
  const char *preview = cur && cur->name ? cur->name : "None";
  bool changed = false;
  if (ImGui::BeginCombo(label, preview)) {
    if (allow_none) {
      bool sel = (*item_id == ITEM_NONE);
      if (ImGui::Selectable("None", sel)) {
        *item_id = ITEM_NONE;
        changed = true;
      }
    }
    std::string last_cat;
    for (int i = 0; i < ITEM_COUNT; i++) {
      const ItemDef *d = item_def((ItemId)i);
      if (!d) continue;
      const char *cat = d->category ? d->category : "";
      if (last_cat != cat) {
        last_cat = cat;
        ImGui::SeparatorText(cat);
      }
      bool sel = (*item_id == i);
      char lbl[128];
      snprintf(lbl, sizeof(lbl), "%s##item%d", d->name ? d->name : "Item", i);
      if (ImGui::Selectable(lbl, sel)) {
        *item_id = i;
        changed = true;
      }
      if (sel) ImGui::SetItemDefaultFocus();
    }
    ImGui::EndCombo();
  }
  return changed;
}

static bool floor_combo(const char *label, int *floor_idx, const EdProject &proj) {
  int cur = *floor_idx;
  const char *preview = (cur >= 0 && cur < (int)proj.floors.size())
                            ? proj.floors[(size_t)cur].name.c_str()
                            : "?";
  bool changed = false;
  if (ImGui::BeginCombo(label, preview)) {
    for (int i = 0; i < (int)proj.floors.size(); i++) {
      const EdFloor &fl = proj.floors[(size_t)i];
      bool sel = (i == cur);
      char lbl[128];
      snprintf(lbl, sizeof(lbl), "%s##floor%d", fl.name.c_str(), i);
      if (ImGui::Selectable(lbl, sel)) {
        *floor_idx = i;
        changed = true;
      }
      if (sel) ImGui::SetItemDefaultFocus();
    }
    ImGui::EndCombo();
  }
  return changed;
}

/* ------------------------------------------------------------------ */
/* Input processing                                                    */
/* ------------------------------------------------------------------ */

static void apply_handle_drag(EdApp &app, const EdSnapshot &snap,
                              const EdHandleInfo &h, Vec2 cursor) {
  if (!app.drag_moved) return;
  if (!app.drag_undo_pushed) {
    app.proj.undo_stack.push_back(snap);
    if (app.proj.undo_stack.size() > 64) {
      app.proj.undo_stack.erase(app.proj.undo_stack.begin());
    }
    app.proj.redo_stack.clear();
    app.drag_undo_pushed = true;
  }
  app.proj.restore(snap);
  int kind = app.proj.find_obj_kind(h.uid);
  int sk = 0;
  if (h.kind == ED_HANDLE_PLAYER_ANGLE) {
    float dx = cursor.x - app.proj.player_start.x;
    float dy = cursor.y - app.proj.player_start.y;
    if (std::fabs(dx) > 1e-4f || std::fabs(dy) > 1e-4f) {
      app.proj.player_start.angle = std::atan2(dy, dx);
    }
    app.snap_kind = 0;
    return;
  }
  if (h.kind == ED_HANDLE_PLAYER_POS) {
    Vec2 sp = snap_point(app, cursor, h.uid, nullptr, false, Vec2{ 0, 0 }, &sk);
    app.proj.player_start.x = sp.x;
    app.proj.player_start.y = sp.y;
    app.snap_pos = sp;
    app.snap_kind = sk;
    return;
  }
  if (kind == OBJ_ROOM && h.kind == ED_HANDLE_ROOM_VERT) {
    EdRoom *r = find_uid(app.proj.rooms, h.uid);
    if (r && h.index >= 0 && h.index < (int)r->poly.size()) {
      Vec2 exclude_pt = r->poly[(size_t)h.index];
      Vec2 sp = snap_point(app, cursor, 0, &exclude_pt, false, Vec2{ 0, 0 }, &sk);
      r->poly[(size_t)h.index] = sp;
      app.snap_pos = sp;
      app.snap_kind = sk;
    }
    return;
  }
  if (kind == OBJ_ROOM &&
      (h.kind == ED_HANDLE_ROOM_CURVE_CTRL ||
       h.kind == ED_HANDLE_ROOM_EDGE_MID)) {
    EdRoom *r = find_uid(app.proj.rooms, h.uid);
    if (!r) return;
    size_t n = r->poly.size();
    if (n == 0 || h.index < 0 || h.index >= (int)n) return;
    if (r->poly_curves.size() < n) r->poly_curves.resize(n);
    Vec2 sp = snap_point(app, cursor, h.uid, nullptr, false, Vec2{ 0, 0 }, &sk);
    EdCurveCtrl &cv = r->poly_curves[(size_t)h.index];
    cv.active = true;
    cv.cx = sp.x;
    cv.cy = sp.y;
    app.snap_pos = sp;
    app.snap_kind = sk;
    return;
  }
  if (kind == OBJ_WALL) {
    EdWall *w = find_uid(app.proj.walls, h.uid);
    if (!w) return;
    if (h.kind == ED_HANDLE_WALL_P0) {
      Vec2 anchor{ w->x1, w->y1 };
      Vec2 exclude_pt{ w->x0, w->y0 };
      Vec2 sp = snap_point(app, cursor, 0, &exclude_pt, true, anchor, &sk);
      w->x0 = sp.x; w->y0 = sp.y;
      app.snap_pos = sp; app.snap_kind = sk;
    } else if (h.kind == ED_HANDLE_WALL_P1) {
      Vec2 anchor{ w->x0, w->y0 };
      Vec2 exclude_pt{ w->x1, w->y1 };
      Vec2 sp = snap_point(app, cursor, 0, &exclude_pt, true, anchor, &sk);
      w->x1 = sp.x; w->y1 = sp.y;
      app.snap_pos = sp; app.snap_kind = sk;
    } else if (h.kind == ED_HANDLE_WALL_CTRL) {
      Vec2 sp = snap_point(app, cursor, h.uid, nullptr, false, Vec2{ 0, 0 }, &sk);
      w->cx = sp.x; w->cy = sp.y;
      app.snap_pos = sp; app.snap_kind = sk;
    }
    return;
  }
  if (kind == OBJ_STAIR && h.kind == ED_HANDLE_STAIR_CORNER) {
    EdStair *s = find_uid(app.proj.stairs, h.uid);
    if (!s) return;
    Vec2 corners[4] = {
      Vec2{ s->x0, s->y0 }, Vec2{ s->x1, s->y0 },
      Vec2{ s->x1, s->y1 }, Vec2{ s->x0, s->y1 }
    };
    Vec2 opp = corners[h.index ^ 2];
    Vec2 exclude_pt = corners[h.index];
    Vec2 sp = snap_point(app, cursor, 0, &exclude_pt, false, Vec2{ 0, 0 }, &sk);
    s->x0 = std::min(opp.x, sp.x);
    s->x1 = std::max(opp.x, sp.x);
    s->y0 = std::min(opp.y, sp.y);
    s->y1 = std::max(opp.y, sp.y);
    ed_stair_update_step_count_from_size(*s);
    app.snap_pos = sp; app.snap_kind = sk;
    return;
  }
  if (h.kind == ED_HANDLE_BOX_CORNER) {
    Vec2 sp = snap_point(app, cursor, h.uid, nullptr, false, Vec2{ 0, 0 }, &sk);
    if (kind == OBJ_CONTAINER) {
      EdContainer *c = find_uid(app.proj.containers, h.uid);
      if (!c) return;
      Vec2 corners[4] = {
        Vec2{ c->x - c->w * 0.5f, c->y - c->h * 0.5f },
        Vec2{ c->x + c->w * 0.5f, c->y - c->h * 0.5f },
        Vec2{ c->x + c->w * 0.5f, c->y + c->h * 0.5f },
        Vec2{ c->x - c->w * 0.5f, c->y + c->h * 0.5f }
      };
      Vec2 opp = corners[h.index ^ 2];
      c->x = (opp.x + sp.x) * 0.5f;
      c->y = (opp.y + sp.y) * 0.5f;
      c->w = std::max(4.0f, std::fabs(sp.x - opp.x));
      c->h = std::max(4.0f, std::fabs(sp.y - opp.y));
      app.snap_pos = sp; app.snap_kind = sk;
    } else if (kind == OBJ_PORTAL) {
      EdPortal *p = find_uid(app.proj.portals, h.uid);
      if (!p) return;
      Vec2 corners[4] = {
        Vec2{ p->x - p->w * 0.5f, p->y - p->h * 0.5f },
        Vec2{ p->x + p->w * 0.5f, p->y - p->h * 0.5f },
        Vec2{ p->x + p->w * 0.5f, p->y + p->h * 0.5f },
        Vec2{ p->x - p->w * 0.5f, p->y + p->h * 0.5f }
      };
      Vec2 opp = corners[h.index ^ 2];
      p->x = (opp.x + sp.x) * 0.5f;
      p->y = (opp.y + sp.y) * 0.5f;
      p->w = std::max(8.0f, std::fabs(sp.x - opp.x));
      p->h = std::max(8.0f, std::fabs(sp.y - opp.y));
      app.snap_pos = sp; app.snap_kind = sk;
    }
  }
}

static void commit_room_poly(EdApp &app) {
  if (app.draft_pts.size() < 3) {
    app.draft_pts.clear();
    app.draft_curves.clear();
    app.draft_awaiting_ctrl = false;
    app.draft_closing_curve = false;
    return;
  }
  app.proj.push_undo();
  EdRoom r;
  r.uid = app.proj.alloc_uid();
  r.floor = app.cur_floor;
  r.name = "Room " + std::to_string(next_object_number(app.proj, OBJ_ROOM));
  r.label = r.name;
  Vec2 c = poly_centroid(app.draft_pts);
  r.label_x = c.x;
  r.label_y = c.y;
  r.initially_revealed = app.new_room_initially_revealed;
  r.initially_outlined = app.new_room_initially_outlined;
  r.reveal_section = app.new_room_reveal_section;
  r.reveal_order = app.new_room_reveal_order;
  r.outline_only = app.new_room_outline_only;
  r.color_mode = app.new_room_color;
  r.auto_walls = app.new_room_auto_walls;
  r.label_size = app.new_room_label_size > 0.5f
                     ? app.new_room_label_size
                     : ED_DEFAULT_ROOM_LABEL_SIZE;
  r.poly = app.draft_pts;
  r.poly_curves = app.draft_curves;
  r.poly_curves.resize(r.poly.size());
  uint32_t nu = r.uid;
  app.proj.rooms.push_back(std::move(r));
  app.draft_pts.clear();
  app.draft_curves.clear();
  app.draft_awaiting_ctrl = false;
  app.draft_closing_curve = false;
  ed_ui_select_only(app, nu);
  auto_union_new_room(app, nu);
}

static void finish_wall_tool(EdApp &app) {
  app.draft_pts.clear();
  app.wall_chain_segments = 0;
}

static void handle_right_click_tool(EdApp &app) {
  if (app.tool == TOOL_ROOM_POLY) {
    app.draft_pts.clear();
    app.draft_curves.clear();
    app.draft_awaiting_ctrl = false;
    app.draft_closing_curve = false;
    app.draft_has_rect = false;
  } else if (app.tool == TOOL_WALL) {
    finish_wall_tool(app);
  } else if (app.tool == TOOL_LINK) {
    app.link_drag_active = false;
    app.link_drag_from = 0;
  } else if (app.drag_mode != ED_DRAG_NONE) {
    // cancel current drag, restore snapshot if applicable
    if ((app.drag_mode == ED_DRAG_MOVE || app.drag_mode == ED_DRAG_HANDLE) &&
        !app.drag_undo_pushed) {
      app.proj.restore(app.drag_snapshot);
    }
    app.drag_mode = ED_DRAG_NONE;
    app.drag_moved = false;
    app.drag_undo_pushed = false;
  }
}

static void ed_set_status(EdApp &app, const char *msg) {
  snprintf(app.status_msg, sizeof(app.status_msg), "%s", msg ? msg : "");
  app.status_msg_timer = 4.0f;
}

static void collect_selected_floor_rooms(const EdApp &app,
                                         std::vector<uint32_t> &out) {
  out.clear();
  std::vector<uint32_t> found;
  for (uint32_t uid : app.selection) {
    const EdRoom *r = find_uid(app.proj.rooms, uid);
    if (!r || r->floor != app.cur_floor) continue;
    if (std::find(found.begin(), found.end(), uid) != found.end()) continue;
    found.push_back(uid);
  }
  if (found.empty()) return;
  uint32_t primary = found.back();
  out.push_back(primary);
  for (uint32_t uid : found) {
    if (uid != primary) out.push_back(uid);
  }
}

static void collect_selected_floor_walls(const EdApp &app,
                                         std::vector<uint32_t> &out) {
  out.clear();
  for (uint32_t uid : app.selection) {
    const EdWall *w = find_uid(app.proj.walls, uid);
    if (!w || w->floor != app.cur_floor || w->kind == EWALL_DECOR) continue;
    if (std::find(out.begin(), out.end(), uid) != out.end()) continue;
    out.push_back(uid);
  }
}

static bool do_close_open_shape_as_room(EdApp &app) {
  std::vector<uint32_t> walls;
  collect_selected_floor_walls(app, walls);
  if (walls.empty()) {
    ed_set_status(app, "Select at least one structural wall to close.");
    return false;
  }
  app.proj.push_undo();
  EdCloseOpenWallsResult res;
  EdWallRoomDefaults defs = wall_room_defaults(app);
  bool ok = ed_close_open_wall_shape(app.proj, app.cur_floor, walls, defs,
                                     &res);
  prune_selection(app);
  char msg[192];
  if (ok) {
    if (res.rooms_updated > 0) {
      snprintf(msg, sizeof(msg),
               "Closed open shape: +%d open %s, +%d room%s, %d updated",
               res.caps_added,
               res.caps_added == 1 ? "boundary" : "boundaries",
               res.rooms_created,
               res.rooms_created == 1 ? "" : "s",
               res.rooms_updated);
    } else {
      snprintf(msg, sizeof(msg),
               "Closed open shape: +%d open %s, +%d room%s",
               res.caps_added,
               res.caps_added == 1 ? "boundary" : "boundaries",
               res.rooms_created,
               res.rooms_created == 1 ? "" : "s");
    }
  } else {
    snprintf(msg, sizeof(msg),
             "Close Open Shape: no clean non-crossing cap pairing found");
  }
  ed_set_status(app, msg);
  return ok;
}

static bool do_union_rooms(EdApp &app,
                           const std::vector<uint32_t> &room_uids) {
  if (room_uids.size() < 2) return false;
  EdUnionProjectStats stats;
  if (!ed_project_union_rooms(app.proj, room_uids, &stats)) {
    return false;
  }
  app.selection.clear();
  for (size_t i = 1; i < stats.result_uids.size(); i++) {
    app.selection.push_back(stats.result_uids[i]);
  }
  if (!stats.result_uids.empty()) {
    app.selection.push_back(stats.result_uids[0]);
  }
  char buf[192];
  snprintf(buf, sizeof(buf), "Unioned %d rooms -> %d room%s (%d vertices)",
           stats.absorbed + 1, stats.islands,
           stats.islands == 1 ? "" : "s", stats.vertices);
  ed_set_status(app, buf);
  return true;
}

static bool auto_union_new_room(EdApp &app, uint32_t new_uid) {
  if (!app.new_room_auto_union) return false;
  if (app.tool != TOOL_ROOM_RECT && app.tool != TOOL_ROOM_POLY) return false;
  const EdRoom *nr = find_uid(app.proj.rooms, new_uid);
  if (!nr || nr->floor != app.cur_floor) return false;
  EdRoom new_copy = *nr;
  std::vector<uint32_t> uids;
  uids.push_back(new_uid);
  for (const auto &r : app.proj.rooms) {
    if (r.uid == new_uid || r.floor != app.cur_floor) continue;
    if (ed_rooms_overlap_or_touch(new_copy, r)) uids.push_back(r.uid);
  }
  if (uids.size() < 2) return false;
  return do_union_rooms(app, uids);
}

static void launch_playtest(EdApp &app, bool windowed) {
  if (app.playtest_pid > 0) {
    int st = 0;
    pid_t r = waitpid(app.playtest_pid, &st, WNOHANG);
    if (r == app.playtest_pid) {
      app.playtest_pid = -1;
    } else {
      ed_set_status(app, "Playtest already running");
      return;
    }
  }
  if (!ed_save_json(app.proj, ".playtest_level.json")) {
    ed_set_status(app, "Failed to save .playtest_level.json");
    return;
  }
  if (access("./ink-ribbon", X_OK) != 0) {
    ed_set_status(app, "Game binary ./ink-ribbon not found — run 'make' first.");
    return;
  }
  pid_t pid = fork();
  if (pid < 0) {
    ed_set_status(app, "Failed to launch playtest.");
    return;
  }
  if (pid == 0) {
    char *const argv[] = {
      (char *)"./ink-ribbon",
      (char *)"--level",
      (char *)".playtest_level.json",
      windowed ? (char *)"--windowed" : nullptr,
      nullptr
    };
    execv("./ink-ribbon", argv);
    _exit(127);
  }
  app.playtest_pid = pid;
  ed_set_status(app, "Playtesting .playtest_level.json...");
}

static void process_hotkeys(EdApp &app) {
  ImGuiIO &io = ImGui::GetIO();
  if (io.WantTextInput || app.modal != 0) return;

  if (ImGui::IsKeyPressed(ImGuiKey_F5, false)) {
    if (io.KeyShift) {
      app.playtest_windowed = !app.playtest_windowed;
    }
    launch_playtest(app, app.playtest_windowed);
    return;
  }

  if (ImGui::IsKeyPressed(ImGuiKey_P, false)) {
    if (io.KeyShift) {
      if (!app.preview_mode) set_tool(app, TOOL_PLAYER_START);
    } else {
      app.preview_mode = !app.preview_mode;
      if (app.preview_mode) {
        cancel_drafts(app);
        app.ref_align_active = false;
        app.ref_align_step = 0;
      }
    }
  }
  if (app.preview_mode) {
    if (ImGui::IsKeyPressed(ImGuiKey_Home, false)) {
      app.cam_x = 2650.0f; app.cam_y = 1100.0f; app.zoom = 0.5f;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_K, false)) app.show_links = !app.show_links;
    if (ImGui::IsKeyPressed(ImGuiKey_B, false)) {
      EdFloor *fl = ed_floor_by_index(app.proj, app.cur_floor);
      if (fl) fl->ref_visible = !fl->ref_visible;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) app.preview_mode = false;
    return;
  }

  bool ctrl = io.KeyCtrl;
  if (io.KeyShift && !ctrl && !io.KeyAlt &&
      ImGui::IsKeyPressed(ImGuiKey_C, false)) {
    std::vector<uint32_t> close_walls;
    collect_selected_floor_walls(app, close_walls);
    if (!close_walls.empty()) do_close_open_shape_as_room(app);
  }
  if (ctrl && ImGui::IsKeyPressed(ImGuiKey_N, false)) {
    ed_init_default_project(app.proj);
    cancel_drafts(app);
    app.selection.clear();
    app.cur_floor = 1;
    app.cam_x = 2650.0f; app.cam_y = 1100.0f; app.zoom = 0.5f;
  }
  if (ctrl && ImGui::IsKeyPressed(ImGuiKey_O, false)) {
    app.modal = 1;
    if (app.modal_path[0] == '\0') snprintf(app.modal_path, sizeof(app.modal_path), "%s", "map.json");
  }
  if (!ctrl && ImGui::IsKeyPressed(ImGuiKey_O, false)) {
    ed_onion_set_enabled(app, !app.onion_enabled);
  }
  if (!ctrl && ImGui::IsKeyPressed(ImGuiKey_M, false)) {
    app.show_reveal_sections = !app.show_reveal_sections;
  }
  if (ctrl && ImGui::IsKeyPressed(ImGuiKey_S, false)) {
    if (app.proj.current_path.empty()) {
      app.modal = 2;
      snprintf(app.modal_path, sizeof(app.modal_path), "%s", "map.json");
    } else {
      ed_save_json(app.proj, app.proj.current_path.c_str());
    }
  }
  if (ctrl && !io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
    if (app.proj.undo()) {
      prune_selection(app);
      cancel_drafts(app);
    }
  }
  if ((ctrl && ImGui::IsKeyPressed(ImGuiKey_Y, false)) ||
      (ctrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z, false))) {
    if (app.proj.redo()) {
      prune_selection(app);
      cancel_drafts(app);
    }
  }
  if (ctrl && ImGui::IsKeyPressed(ImGuiKey_D, false)) {
    duplicate_selected(app);
  }
  if (ctrl && ImGui::IsKeyPressed(ImGuiKey_A, false)) {
    app.selection.clear();
    for (const auto &o : app.proj.rooms) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
    for (const auto &o : app.proj.walls) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
    for (const auto &o : app.proj.doors) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
    for (const auto &o : app.proj.windows) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
    for (const auto &o : app.proj.stairs) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
    for (const auto &o : app.proj.portals) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
    for (const auto &o : app.proj.facilities) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
    for (const auto &o : app.proj.containers) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
    for (const auto &o : app.proj.puzzles) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
    for (const auto &o : app.proj.items) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
    for (const auto &o : app.proj.files) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
  }
  if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) ||
      ImGui::IsKeyPressed(ImGuiKey_Backspace, false)) {
    if (!app.selection.empty()) {
      bool touches_walls = selection_touches_walls_or_doors(app);
      app.proj.push_undo();
      for (uint32_t uid : app.selection) app.proj.delete_uid(uid);
      app.selection.clear();
      cancel_drafts(app);
      if (app.auto_wall_rooms && touches_walls) {
        std::vector<uint32_t> touched;
        sync_wall_rooms_for_floor(app, app.cur_floor, nullptr, &touched);
      }
    }
  }
  if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
    if (app.ref_align_active) {
      app.ref_align_active = false;
      app.ref_align_step = 0;
      ed_set_status(app, "Ref Align canceled");
    } else if (!app.draft_pts.empty() || app.draft_has_rect || app.link_drag_active ||
        app.draft_awaiting_ctrl || app.drag_mode != ED_DRAG_NONE) {
      if ((app.drag_mode == ED_DRAG_MOVE || app.drag_mode == ED_DRAG_HANDLE) &&
          !app.drag_undo_pushed) {
        app.proj.restore(app.drag_snapshot);
      }
      cancel_drafts(app);
    } else {
      app.selection.clear();
    }
  }
  if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
      ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)) {
    if (app.tool == TOOL_ROOM_POLY) {
      if (app.draft_awaiting_ctrl) {
        app.draft_awaiting_ctrl = false;
        app.draft_closing_curve = false;
      } else {
        commit_room_poly(app);
      }
    }
    else if (app.tool == TOOL_WALL) finish_wall_tool(app);
  }
  if (ImGui::IsKeyPressed(ImGuiKey_Home, false)) {
    app.cam_x = 2650.0f; app.cam_y = 1100.0f; app.zoom = 0.5f;
  }
  if (ImGui::IsKeyPressed(ImGuiKey_K, false)) app.show_links = !app.show_links;
  if (ImGui::IsKeyPressed(ImGuiKey_B, false)) {
    EdFloor *fl = ed_floor_by_index(app.proj, app.cur_floor);
    if (fl) fl->ref_visible = !fl->ref_visible;
  }
  if (io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_3, false)) {
    app.show_grid = !app.show_grid;
  }
  if (!ctrl && !io.KeyShift && !io.KeyAlt) {
    if (ImGui::IsKeyPressed(ImGuiKey_V, false)) set_tool(app, TOOL_SELECT);
    if (ImGui::IsKeyPressed(ImGuiKey_R, false)) set_tool(app, TOOL_ROOM_RECT);
    if (ImGui::IsKeyPressed(ImGuiKey_G, false)) set_tool(app, TOOL_ROOM_POLY);
    if (ImGui::IsKeyPressed(ImGuiKey_W, false)) set_tool(app, TOOL_WALL);
    if (ImGui::IsKeyPressed(ImGuiKey_D, false)) set_tool(app, TOOL_DOOR);
    if (ImGui::IsKeyPressed(ImGuiKey_S, false)) set_tool(app, TOOL_STAIR);
    if (ImGui::IsKeyPressed(ImGuiKey_I, false)) set_tool(app, TOOL_ITEM);
    if (ImGui::IsKeyPressed(ImGuiKey_C, false)) {
      if (app.tool == TOOL_ROOM_POLY) {
        app.draft_curve_mode = !app.draft_curve_mode;
        app.draft_awaiting_ctrl = false;
        app.draft_closing_curve = false;
        ed_set_status(app, app.draft_curve_mode
                              ? "Room Poly: Bezier Curve mode. Click endpoint, then curve bulge."
                              : "Room Poly: Straight mode.");
      } else {
        set_tool(app, TOOL_CONTAINER);
      }
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Z, false)) set_tool(app, TOOL_PUZZLE);
    if (ImGui::IsKeyPressed(ImGuiKey_E, false)) set_tool(app, TOOL_PORTAL);
    if (ImGui::IsKeyPressed(ImGuiKey_F, false)) set_tool(app, TOOL_FACILITY);
    if (ImGui::IsKeyPressed(ImGuiKey_L, false)) set_tool(app, TOOL_LINK);
    if (ImGui::IsKeyPressed(ImGuiKey_U, false)) {
      std::vector<uint32_t> uids;
      collect_selected_floor_rooms(app, uids);
      if (uids.size() >= 2) do_union_rooms(app, uids);
    }
  }
}

static void create_room_rect(EdApp &app, Vec2 a, Vec2 b) {
  float x0 = std::min(a.x, b.x), x1 = std::max(a.x, b.x);
  float y0 = std::min(a.y, b.y), y1 = std::max(a.y, b.y);
  if (x1 - x0 < 2.0f || y1 - y0 < 2.0f) return;
  app.proj.push_undo();
  EdRoom r;
  r.uid = app.proj.alloc_uid();
  r.floor = app.cur_floor;
  r.name = "Room " + std::to_string(next_object_number(app.proj, OBJ_ROOM));
  r.label = r.name;
  r.label_x = (x0 + x1) * 0.5f;
  r.label_y = (y0 + y1) * 0.5f;
  r.initially_revealed = app.new_room_initially_revealed;
  r.initially_outlined = app.new_room_initially_outlined;
  r.reveal_section = app.new_room_reveal_section;
  r.reveal_order = app.new_room_reveal_order;
  r.outline_only = app.new_room_outline_only;
  r.color_mode = app.new_room_color;
  r.auto_walls = app.new_room_auto_walls;
  r.label_size = app.new_room_label_size > 0.5f
                     ? app.new_room_label_size
                     : ED_DEFAULT_ROOM_LABEL_SIZE;
  r.poly = { Vec2{ x0, y0 }, Vec2{ x1, y0 }, Vec2{ x1, y1 }, Vec2{ x0, y1 } };
  uint32_t nu = r.uid;
  app.proj.rooms.push_back(std::move(r));
  ed_ui_select_only(app, nu);
  auto_union_new_room(app, nu);
}

static void create_stair_rect(EdApp &app, Vec2 a, Vec2 b) {
  float x0 = std::min(a.x, b.x), x1 = std::max(a.x, b.x);
  float y0 = std::min(a.y, b.y), y1 = std::max(a.y, b.y);
  if (x1 - x0 < 2.0f || y1 - y0 < 2.0f) return;
  EdStair s;
  s.floor = app.cur_floor;
  s.name = "Stair " + std::to_string(next_object_number(app.proj, OBJ_STAIR));
  s.x0 = x0; s.y0 = y0; s.x1 = x1; s.y1 = y1;
  s.vertical_run = app.stair_vertical;
  s.step_size = app.stair_step_size;
  if (s.step_size < 1.0f) s.step_size = ED_DEFAULT_STAIR_STEP_SIZE;
  ed_stair_update_step_count_from_size(s);
  s.step_count = ed_stair_tread_count(s);
  s.fade_dir = app.stair_fade_dir;
  s.rail_l = app.stair_rail_l;
  s.rail_r = app.stair_rail_r;
  s.rail_t = app.stair_rail_t;
  s.rail_b = app.stair_rail_b;
  s.has_transition = app.stair_has_transition;
  s.target_floor = app.stair_target_floor;
  s.trans_dir = app.stair_trans_dir;
  s.keep_pos = app.stair_keep_pos;
  s.dest_x = (x0 + x1) * 0.5f;
  s.dest_y = (y0 + y1) * 0.5f;
  std::vector<uint32_t> created;
  ed_project_add_stair_procedural(app.proj, s, app.stair_auto_join, &created);
  if (!created.empty()) {
    uint32_t sel = created.back();
    for (uint32_t uid : created) {
      const EdStair *cs = find_uid(app.proj.stairs, uid);
      if (cs && cs->is_landing) {
        sel = uid;
        break;
      }
    }
    ed_ui_select_only(app, sel);
  }
}

static void update_canvas_and_input(EdApp &app, int fb_w, int fb_h,
                                    bool ui_block, float dt) {
  (void)fb_w;
  (void)fb_h;
  (void)dt;
  ImGuiIO &io = ImGui::GetIO();
  app.guide_x_active = false;
  app.guide_y_active = false;
  if (!std::isfinite(io.MousePos.x) || !std::isfinite(io.MousePos.y) ||
      io.MousePos.x < -100000.0f || io.MousePos.y < -100000.0f) {
    app.cursor_screen_x = 0.0f;
    app.cursor_screen_y = 0.0f;
    app.cursor_world_x = 0.0f;
    app.cursor_world_y = 0.0f;
    app.cursor_in_canvas = false;
    app.canvas_hovered = false;
    app.door_ghost_valid = false;
    app.snap_kind = 0;
    return;
  }
  ImVec2 mp = io.MousePos;
  app.cursor_screen_x = mp.x;
  app.cursor_screen_y = mp.y;
  app.canvas_hovered = false;
  app.cursor_in_canvas = false;
  app.door_ghost_valid = false;
  app.snap_kind = 0;

  bool in_canvas = mp.x >= app.canvas.x &&
                   mp.x <= app.canvas.x + app.canvas.w &&
                   mp.y >= app.canvas.y &&
                   mp.y <= app.canvas.y + app.canvas.h;
  bool modal_block = (app.modal != 0) ||
                     ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId |
                                                ImGuiPopupFlags_AnyPopupLevel);
  bool blocked = ui_block || modal_block;
  Vec2 raw = screen_to_world(app, mp.x, mp.y);
  app.cursor_world_x = raw.x;
  app.cursor_world_y = raw.y;
  app.canvas_hovered = in_canvas && !blocked;
  app.cursor_in_canvas = app.canvas_hovered;

  if (app.preview_mode) {
    // Pan & zoom only while previewing.
    if (app.canvas_hovered) {
      if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle) ||
          ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
        app.cam_x -= io.MouseDelta.x / app.zoom;
        app.cam_y -= io.MouseDelta.y / app.zoom;
      }
      if (io.MouseWheel != 0.0f) {
        float cx = app.canvas.x + app.canvas.w * 0.5f;
        float cy = app.canvas.y + app.canvas.h * 0.5f;
        Vec2 before = raw;
        float new_z = clampf_u(app.zoom * std::pow(1.15f, io.MouseWheel),
                               0.2f, 12.0f);
        app.zoom = new_z;
        app.cam_x = before.x - (mp.x - cx) / new_z;
        app.cam_y = before.y - (mp.y - cy) / new_z;
      }
    }
    return;
  }

  // Camera pan/zoom (always available on canvas).
  bool space_held = ImGui::IsKeyDown(ImGuiKey_Space) && !io.WantTextInput;
  bool right_clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Right);
  bool right_released = ImGui::IsMouseReleased(ImGuiMouseButton_Right);
  if (app.ref_align_active && right_clicked && app.canvas_hovered) {
    app.ref_align_active = false;
    app.ref_align_step = 0;
    app.right_pan_candidate = false;
    ed_set_status(app, "Ref Align canceled");
    return;
  }
  if (right_clicked && app.canvas_hovered) {
    app.right_pan_candidate = true;
    app.right_pan_start = Vec2{ mp.x, mp.y };
  }
  bool panning = false;
  if (app.canvas_hovered) {
    if (ImGui::IsMouseDown(ImGuiMouseButton_Middle) ||
        (space_held && ImGui::IsMouseDown(ImGuiMouseButton_Left))) {
      app.cam_x -= io.MouseDelta.x / app.zoom;
      app.cam_y -= io.MouseDelta.y / app.zoom;
      panning = true;
    }
    if (ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
      if (app.right_pan_candidate) {
        float dx = mp.x - app.right_pan_start.x;
        float dy = mp.y - app.right_pan_start.y;
        if (dx * dx + dy * dy > 16.0f) {
          app.right_pan_candidate = false;
        }
      }
      if (!app.right_pan_candidate) {
        app.cam_x -= io.MouseDelta.x / app.zoom;
        app.cam_y -= io.MouseDelta.y / app.zoom;
        panning = true;
      }
    }
    if (io.MouseWheel != 0.0f) {
      float cx = app.canvas.x + app.canvas.w * 0.5f;
      float cy = app.canvas.y + app.canvas.h * 0.5f;
      Vec2 before = raw;
      float new_z = clampf_u(app.zoom * std::pow(1.15f, io.MouseWheel),
                             0.2f, 12.0f);
      app.zoom = new_z;
      app.cam_x = before.x - (mp.x - cx) / new_z;
      app.cam_y = before.y - (mp.y - cy) / new_z;
    }
  }
  if (right_released) {
    if (app.right_pan_candidate && app.canvas_hovered && !blocked) {
      handle_right_click_tool(app);
    }
    app.right_pan_candidate = false;
  }

  if (blocked) {
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
      if (app.drag_mode == ED_DRAG_MOVE || app.drag_mode == ED_DRAG_HANDLE) {
        if (!app.drag_undo_pushed) app.proj.restore(app.drag_snapshot);
      }
      app.drag_mode = ED_DRAG_NONE;
      app.link_drag_active = false;
      app.marquee_active = false;
      app.draft_has_rect = false;
    }
    return;
  }

  bool left_clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  bool left_down = ImGui::IsMouseDown(ImGuiMouseButton_Left);
  bool left_released = ImGui::IsMouseReleased(ImGuiMouseButton_Left);
  bool dbl_click = ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
  bool shift = io.KeyShift;

  // Track current drag start snapshot if needed on release.
  if (!app.canvas_hovered) {
    if (left_released) {
      if (app.drag_mode == ED_DRAG_MOVE || app.drag_mode == ED_DRAG_HANDLE) {
        bool moved = app.drag_moved;
        bool pushed = app.drag_undo_pushed;
        bool is_move = app.drag_mode == ED_DRAG_MOVE;
        uint32_t handle_uid = app.drag_handle_uid;
        bool wall_handle =
            app.drag_mode == ED_DRAG_HANDLE &&
            (app.drag_handle_kind == ED_HANDLE_WALL_P0 ||
             app.drag_handle_kind == ED_HANDLE_WALL_P1 ||
             app.drag_handle_kind == ED_HANDLE_WALL_CTRL);
        bool touches =
            is_move
                ? selection_touches_walls_or_doors(app)
                : wall_handle;
        std::vector<uint32_t> touched;
        if (is_move) {
          collect_wall_door_uids(app.proj, app.selection, app.cur_floor,
                                 touched);
        } else if (wall_handle) {
          touched.push_back(handle_uid);
        }
        if (!moved) app.proj.restore(app.drag_snapshot);
        app.drag_mode = ED_DRAG_NONE;
        app.drag_undo_pushed = false;
        app.drag_moved = false;
        if (moved && pushed && touches && app.auto_wall_rooms) {
          sync_wall_rooms_for_floor(app, app.cur_floor, nullptr, &touched);
        }
      } else if (app.drag_mode == ED_DRAG_CREATE_RECT ||
                 app.drag_mode == ED_DRAG_CREATE_STAIR) {
        app.draft_has_rect = false;
        app.drag_mode = ED_DRAG_NONE;
      } else if (app.drag_mode == ED_DRAG_MARQUEE) {
        app.marquee_active = false;
        app.drag_mode = ED_DRAG_NONE;
      } else if (app.drag_mode == ED_DRAG_LINK) {
        app.link_drag_active = false;
        app.link_drag_from = 0;
        app.drag_mode = ED_DRAG_NONE;
      } else if (app.drag_mode == ED_DRAG_PLAYER) {
        app.drag_mode = ED_DRAG_NONE;
        app.drag_moved = false;
      }
    }
    return;
  }
  if (panning) {
    return;
  }

  if (app.ref_align_active) {
    if (left_clicked) {
      EdFloor *fl = ed_floor_by_index(app.proj, app.cur_floor);
      if (app.ref_align_step == 0) {
        app.ref_align_p0 = raw;
        app.ref_align_step = 1;
        ed_set_status(app, "Ref Align 2/2: Click the matching stairwell point on the ONION SKIN floor");
      } else if (fl) {
        app.proj.push_undo();
        fl = ed_floor_by_index(app.proj, app.cur_floor);
        if (fl) {
          float dx = raw.x - app.ref_align_p0.x;
          float dy = raw.y - app.ref_align_p0.y;
          fl->ref_x += dx;
          fl->ref_y += dy;
          char msg[192];
          snprintf(msg, sizeof(msg),
                   "Aligned background image by (%.2f, %.2f) px", dx, dy);
          ed_set_status(app, msg);
        }
        app.ref_align_active = false;
        app.ref_align_step = 0;
      }
    }
    return;
  }

  int sk = 0;

  // ---------- Active drag updates ----------
  if (app.drag_mode == ED_DRAG_HANDLE) {
    if (left_down) {
      float ddx = mp.x - (app.canvas.x + app.canvas.w * 0.5f +
                          (app.drag_start_world.x - app.cam_x) * app.zoom);
      float ddy = mp.y - (app.canvas.y + app.canvas.h * 0.5f +
                          (app.drag_start_world.y - app.cam_y) * app.zoom);
      if (!app.drag_moved && ddx * ddx + ddy * ddy > 4.0f) {
        app.drag_moved = true;
      }
      if (app.drag_moved) {
        EdHandleInfo h;
        h.kind = app.drag_handle_kind;
        h.uid = app.drag_handle_uid;
        h.index = app.drag_handle_index;
        apply_handle_drag(app, app.drag_snapshot, h, raw);
      }
    }
    if (left_released) {
      bool moved = app.drag_moved;
      bool pushed = app.drag_undo_pushed;
      int hkind = app.drag_handle_kind;
      uint32_t huid = app.drag_handle_uid;
      if (!moved) app.proj.restore(app.drag_snapshot);
      app.drag_mode = ED_DRAG_NONE;
      app.drag_undo_pushed = false;
      app.drag_moved = false;
      if (moved && pushed && app.auto_wall_rooms &&
          (hkind == ED_HANDLE_WALL_P0 || hkind == ED_HANDLE_WALL_P1 ||
           hkind == ED_HANDLE_WALL_CTRL)) {
        std::vector<uint32_t> touched{ huid };
        sync_wall_rooms_for_floor(app, app.cur_floor, nullptr, &touched);
      }
    }
  } else if (app.drag_mode == ED_DRAG_MOVE) {
    if (left_down) {
      float sx0 = app.canvas.x + app.canvas.w * 0.5f +
                  (app.drag_start_world.x - app.cam_x) * app.zoom;
      float sy0 = app.canvas.y + app.canvas.h * 0.5f +
                  (app.drag_start_world.y - app.cam_y) * app.zoom;
      float ddx = mp.x - sx0, ddy = mp.y - sy0;
      if (!app.drag_moved && ddx * ddx + ddy * ddy > 9.0f) {
        app.drag_moved = true;
      }
      if (app.drag_moved) {
        if (!app.drag_undo_pushed) {
          app.proj.undo_stack.push_back(app.drag_snapshot);
          if (app.proj.undo_stack.size() > 64) {
            app.proj.undo_stack.erase(app.proj.undo_stack.begin());
          }
          app.proj.redo_stack.clear();
          app.drag_undo_pushed = true;
        }
        app.proj.restore(app.drag_snapshot);
        float dx = raw.x - app.drag_start_world.x;
        float dy = raw.y - app.drag_start_world.y;
        if (app.snap_grid) {
          if (app.selection.size() <= 1) {
            Vec2 target = snap_grid_val(app, Vec2{ app.drag_handle_orig.x + dx,
                                                   app.drag_handle_orig.y + dy });
            dx = target.x - app.drag_handle_orig.x;
            dy = target.y - app.drag_handle_orig.y;
          } else {
            float g = app.grid_size > 0.5f ? app.grid_size : 8.0f;
            dx = std::round(dx / g) * g;
            dy = std::round(dy / g) * g;
          }
          app.snap_pos = Vec2{ app.drag_handle_orig.x + dx,
                               app.drag_handle_orig.y + dy };
          app.snap_kind = 1;
        }
        for (uint32_t uid : app.selection) {
          translate_uid(app.proj, uid, dx, dy);
        }
      }
    }
    if (left_released) {
      bool moved = app.drag_moved;
      bool pushed = app.drag_undo_pushed;
      bool touches_walls = selection_touches_walls_or_doors(app);
      std::vector<uint32_t> touched;
      if (touches_walls) {
        collect_wall_door_uids(app.proj, app.selection, app.cur_floor,
                               touched);
      }
      if (!moved) app.proj.restore(app.drag_snapshot);
      app.drag_mode = ED_DRAG_NONE;
      app.drag_undo_pushed = false;
      app.drag_moved = false;
      if (moved && pushed && touches_walls && app.auto_wall_rooms) {
        sync_wall_rooms_for_floor(app, app.cur_floor, nullptr, &touched);
      }
    }
  } else if (app.drag_mode == ED_DRAG_CREATE_RECT ||
             app.drag_mode == ED_DRAG_CREATE_STAIR) {
    if (left_down) {
      app.draft_rect_b = snap_point(app, raw, 0, nullptr, false, Vec2{ 0, 0 }, &sk);
      app.snap_pos = app.draft_rect_b;
      app.snap_kind = sk;
    }
    if (left_released) {
      if (app.drag_mode == ED_DRAG_CREATE_RECT) {
        create_room_rect(app, app.draft_rect_a, app.draft_rect_b);
      } else {
        create_stair_rect(app, app.draft_rect_a, app.draft_rect_b);
      }
      app.draft_has_rect = false;
      app.drag_mode = ED_DRAG_NONE;
    }
  } else if (app.drag_mode == ED_DRAG_PLAYER) {
    if (left_down) {
      float sx0 = app.canvas.x + app.canvas.w * 0.5f +
                  (app.drag_start_world.x - app.cam_x) * app.zoom;
      float sy0 = app.canvas.y + app.canvas.h * 0.5f +
                  (app.drag_start_world.y - app.cam_y) * app.zoom;
      float ddx = mp.x - sx0, ddy = mp.y - sy0;
      if (ddx * ddx + ddy * ddy > 9.0f) app.drag_moved = true;
      if (app.drag_moved) {
        float dx = raw.x - app.proj.player_start.x;
        float dy = raw.y - app.proj.player_start.y;
        if (std::fabs(dx) > 1e-4f || std::fabs(dy) > 1e-4f) {
          app.proj.player_start.angle = std::atan2(dy, dx);
        }
      }
    }
    if (left_released) {
      app.drag_mode = ED_DRAG_NONE;
      app.drag_moved = false;
    }
  } else if (app.drag_mode == ED_DRAG_MARQUEE) {
    if (left_down) {
      app.marquee_b = raw;
    }
    if (left_released) {
      app.marquee_active = false;
      float x0 = std::min(app.marquee_a.x, app.marquee_b.x);
      float x1 = std::max(app.marquee_a.x, app.marquee_b.x);
      float y0 = std::min(app.marquee_a.y, app.marquee_b.y);
      float y1 = std::max(app.marquee_a.y, app.marquee_b.y);
      bool add = io.KeyShift;
      if (!add) app.selection.clear();
      auto consider = [&](uint32_t uid) {
        Vec2 p;
        if (!app.proj.find_obj_pos(uid, &p)) return;
        int fl = -1;
        if (!app.proj.find_obj_floor(uid, &fl) || fl != app.cur_floor) return;
        if (p.x >= x0 && p.x <= x1 && p.y >= y0 && p.y <= y1) {
          if (!is_selected(app, uid)) app.selection.push_back(uid);
        }
      };
      for (const auto &o : app.proj.items) if (o.floor == app.cur_floor) consider(o.uid);
      for (const auto &o : app.proj.doors) if (o.floor == app.cur_floor) consider(o.uid);
      for (const auto &o : app.proj.files) if (o.floor == app.cur_floor) consider(o.uid);
      for (const auto &o : app.proj.puzzles) if (o.floor == app.cur_floor) consider(o.uid);
      for (const auto &o : app.proj.facilities) if (o.floor == app.cur_floor) consider(o.uid);
      for (const auto &o : app.proj.containers) if (o.floor == app.cur_floor) consider(o.uid);
      for (const auto &o : app.proj.portals) if (o.floor == app.cur_floor) consider(o.uid);
      for (const auto &o : app.proj.stairs) if (o.floor == app.cur_floor) consider(o.uid);
      for (const auto &o : app.proj.windows) if (o.floor == app.cur_floor) consider(o.uid);
      app.drag_mode = ED_DRAG_NONE;
    }
  } else if (app.drag_mode == ED_DRAG_LINK) {
    if (left_down) {
      app.link_drag_to = raw;
    }
    if (left_released) {
      EdHit hit = hit_test_objects(app, raw, true);
      if (hit.uid != 0 && hit.uid != app.link_drag_from &&
          app.link_drag_from != 0) {
        app.proj.push_undo();
        app.proj.add_link(app.link_drag_from, hit.uid, app.link_kind, "");
        ed_ui_select_only(app, hit.uid);
      }
      app.link_drag_active = false;
      app.link_drag_from = 0;
      app.drag_mode = ED_DRAG_NONE;
    }
  } else {
    // ---------- Hover previews & new clicks ----------
    if (app.tool == TOOL_SELECT) {
      // Hover snap for handles/objects is subtle; no ring.
      if (left_clicked) {
        EdHandleInfo h;
        if (hit_handle(app, raw, &h)) {
          app.drag_mode = ED_DRAG_HANDLE;
          app.drag_handle_kind = h.kind;
          app.drag_handle_uid = h.uid;
          app.drag_handle_index = h.index;
          app.drag_handle_orig = h.pos;
          app.drag_start_world = h.pos;
          app.drag_snapshot = app.proj.snapshot();
          app.drag_moved = false;
          app.drag_undo_pushed = false;
        } else {
          // Player start hit first if visible
          EdHit hit;
          if (player_start_hit(app, raw)) {
            hit = EdHit{ ED_UID_PLAYER_START, OBJ_PLAYER_START };
          } else {
            hit = hit_test_objects(app, raw, true);
          }
          if (hit.uid != 0) {
            if (shift) {
              ed_ui_select_toggle(app, hit.uid);
            } else {
              if (!is_selected(app, hit.uid)) ed_ui_select_only(app, hit.uid);
              app.drag_mode = ED_DRAG_MOVE;
              app.drag_start_world = raw;
              app.drag_snapshot = app.proj.snapshot();
              app.drag_moved = false;
              app.drag_undo_pushed = false;
              Vec2 p;
              if (app.proj.find_obj_pos(hit.uid, &p)) app.drag_handle_orig = p;
              else app.drag_handle_orig = raw;
            }
          } else {
            if (!shift) app.selection.clear();
            app.drag_mode = ED_DRAG_MARQUEE;
            app.marquee_active = true;
            app.marquee_a = raw;
            app.marquee_b = raw;
          }
        }
      }
    } else if (app.tool == TOOL_ROOM_RECT || app.tool == TOOL_STAIR) {
      app.snap_pos = snap_point(app, raw, 0, nullptr, false, Vec2{ 0, 0 }, &sk);
      app.snap_kind = sk;
      if (left_clicked) {
        app.drag_mode = (app.tool == TOOL_ROOM_RECT) ? ED_DRAG_CREATE_RECT
                                                     : ED_DRAG_CREATE_STAIR;
        app.drag_start_world = app.snap_pos;
        app.draft_rect_a = app.snap_pos;
        app.draft_rect_b = app.snap_pos;
        app.draft_has_rect = true;
      }
    } else if (app.tool == TOOL_ROOM_POLY) {
      bool have_anchor = !app.draft_pts.empty();
      Vec2 anchor = have_anchor ? app.draft_pts.back() : Vec2{ 0, 0 };
      bool curve_draft = app.draft_curve_mode && have_anchor;
      if (curve_draft && app.draft_awaiting_ctrl) {
        app.snap_pos = snap_point(app, raw, 0, nullptr, false, Vec2{ 0, 0 }, &sk);
      } else {
        app.snap_pos =
            snap_point(app, raw, 0, nullptr, have_anchor, anchor, &sk);
      }
      app.snap_kind = sk;
      if (!curve_draft) {
        if (dbl_click && !app.draft_curve_mode) {
          commit_room_poly(app);
        } else if (left_clicked) {
          bool close = false;
          if (app.draft_pts.size() >= 3) {
            ImVec2 first = world_to_screen(app, app.draft_pts[0].x,
                                           app.draft_pts[0].y);
            float dx = mp.x - first.x, dy = mp.y - first.y;
            if (dx * dx + dy * dy <= 10.0f * 10.0f) close = true;
          }
          if (close) {
            commit_room_poly(app);
          } else {
            app.draft_pts.push_back(app.snap_pos);
            if (app.draft_curves.size() < app.draft_pts.size() - 1) {
              app.draft_curves.resize(app.draft_pts.size() - 1);
            }
            app.draft_curves.push_back(EdCurveCtrl{});
            if (app.draft_curves.size() > app.draft_pts.size()) {
              app.draft_curves.resize(app.draft_pts.size());
            }
          }
        }
      } else if (left_clicked) {
        if (app.draft_awaiting_ctrl) {
          if (app.draft_curves.size() < app.draft_pts.size()) {
            app.draft_curves.resize(app.draft_pts.size());
          }
          if (!app.draft_curves.empty()) {
            app.draft_curves.back().active = true;
            app.draft_curves.back().cx = app.snap_pos.x;
            app.draft_curves.back().cy = app.snap_pos.y;
          }
          bool closing = app.draft_closing_curve;
          app.draft_awaiting_ctrl = false;
          app.draft_closing_curve = false;
          if (closing) {
            commit_room_poly(app);
          } else {
            app.draft_pts.push_back(app.draft_curve_end);
            app.draft_curves.resize(app.draft_pts.size());
          }
        } else {
          bool close = false;
          if (app.draft_pts.size() >= 3) {
            ImVec2 first = world_to_screen(app, app.draft_pts[0].x,
                                           app.draft_pts[0].y);
            float dx = mp.x - first.x, dy = mp.y - first.y;
            if (dx * dx + dy * dy <= 10.0f * 10.0f) close = true;
          }
          if (close) {
            app.draft_awaiting_ctrl = true;
            app.draft_closing_curve = true;
            app.draft_curve_end = app.draft_pts[0];
          } else {
            app.draft_curve_end = app.snap_pos;
            app.draft_awaiting_ctrl = true;
            app.draft_closing_curve = false;
          }
        }
      }
    } else if (app.tool == TOOL_WALL) {
      bool have_anchor = !app.draft_pts.empty();
      Vec2 anchor = have_anchor ? app.draft_pts.back() : Vec2{ 0, 0 };
      if (app.wall_kind == EWALL_ARC) {
        app.snap_pos = snap_point(app, raw, 0, nullptr, false, Vec2{ 0, 0 }, &sk);
      } else {
        app.snap_pos = snap_point(app, raw, 0, nullptr, have_anchor, anchor, &sk);
      }
      app.snap_kind = sk;
      if (app.wall_kind == EWALL_ARC) {
        if (left_clicked) {
          if (app.draft_pts.size() < 2) {
            app.draft_pts.push_back(app.snap_pos);
          } else {
            app.proj.push_undo();
            EdWall w;
            w.uid = app.proj.alloc_uid();
            w.floor = app.cur_floor;
            w.x0 = app.draft_pts[0].x;
            w.y0 = app.draft_pts[0].y;
            w.x1 = app.draft_pts[1].x;
            w.y1 = app.draft_pts[1].y;
            w.cx = app.snap_pos.x;
            w.cy = app.snap_pos.y;
            w.kind = EWALL_ARC;
            w.cast_shadow = app.wall_cast_shadow;
            uint32_t nu = w.uid;
            app.proj.walls.push_back(w);
            app.draft_pts.clear();
            app.wall_chain_segments = 0;
            ed_ui_select_only(app, nu);
            if (app.auto_wall_rooms) {
              std::vector<uint32_t> touched{ nu };
              sync_wall_rooms_for_floor(app, app.cur_floor, nullptr, &touched);
            }
          }
        }
      } else {
        if (dbl_click) {
          finish_wall_tool(app);
        } else if (left_clicked) {
          if (!have_anchor) {
            app.draft_pts.clear();
            app.draft_pts.push_back(app.snap_pos);
            app.wall_chain_start = app.snap_pos;
            app.wall_chain_segments = 0;
          } else {
            Vec2 from = app.draft_pts.back();
            Vec2 to = app.snap_pos;
            int next_segments = app.wall_chain_segments + 1;
            float cdx = to.x - app.wall_chain_start.x;
            float cdy = to.y - app.wall_chain_start.y;
            bool closes =
                next_segments >= 2 && cdx * cdx + cdy * cdy <= 4.0f;
            if (closes) to = app.wall_chain_start;
            float sdx = to.x - from.x;
            float sdy = to.y - from.y;
            if (sdx * sdx + sdy * sdy > 0.25f) {
              app.proj.push_undo();
              EdWall w;
              w.uid = app.proj.alloc_uid();
              w.floor = app.cur_floor;
              w.x0 = from.x;
              w.y0 = from.y;
              w.x1 = to.x;
              w.y1 = to.y;
              w.cx = (from.x + to.x) * 0.5f;
              w.cy = (from.y + to.y) * 0.5f;
              w.kind = app.wall_kind == EWALL_ARC ? EWALL_SOLID
                                                  : app.wall_kind;
              w.cast_shadow =
                  w.kind == EWALL_OPEN ? false : app.wall_cast_shadow;
              uint32_t nu = w.uid;
              app.proj.walls.push_back(w);
              app.wall_chain_segments = next_segments;
              ed_ui_select_only(app, nu);
              if (app.auto_wall_rooms) {
                std::vector<uint32_t> touched{ nu };
                sync_wall_rooms_for_floor(app, app.cur_floor, nullptr,
                                          &touched);
              }
              if (closes) {
                app.draft_pts.clear();
                app.wall_chain_segments = 0;
              } else {
                app.draft_pts.clear();
                app.draft_pts.push_back(to);
              }
            }
          }
        }
      }
    } else if (app.tool == TOOL_DOOR) {
      WallSnap wsnap = nearest_wall_snap(app, raw);
      if (wsnap.found) {
        app.door_ghost_valid = true;
        app.door_ghost_pos = wsnap.p;
        app.door_ghost_horizontal = wsnap.horizontal;
        app.snap_pos = wsnap.p;
        app.snap_kind = 3;
      } else {
        Vec2 sp = snap_point(app, raw, 0, nullptr, false, Vec2{ 0, 0 }, &sk);
        app.door_ghost_valid = true;
        app.door_ghost_pos = sp;
        app.door_ghost_horizontal = true;
        app.snap_pos = sp;
        app.snap_kind = sk;
      }
      if (left_clicked) {
        app.proj.push_undo();
        EdDoor d;
        d.uid = app.proj.alloc_uid();
        d.floor = app.cur_floor;
        d.name = "Door " + std::to_string(next_object_number(app.proj, OBJ_DOOR));
        d.x = app.door_ghost_pos.x;
        d.y = app.door_ghost_pos.y;
        d.horizontal = app.door_ghost_horizontal;
        d.width = app.door_width;
        d.thickness = app.door_thickness;
        d.init_state = app.door_init_state;
        d.mark = app.door_mark;
        d.reveal_radius = app.door_reveal_radius;
        d.auto_unlock = app.door_auto_unlock;
        d.required_item = app.door_required_item;
        uint32_t nu = d.uid;
        app.proj.doors.push_back(std::move(d));
        ed_ui_select_only(app, nu);
        if (app.auto_wall_rooms) {
          std::vector<uint32_t> touched{ nu };
          sync_wall_rooms_for_floor(app, app.cur_floor, nullptr, &touched);
        }
      }
    } else if (app.tool == TOOL_ITEM || app.tool == TOOL_CONTAINER ||
               app.tool == TOOL_PUZZLE || app.tool == TOOL_PORTAL ||
               app.tool == TOOL_FACILITY) {
      WallSnap window_snap;
      if (app.tool == TOOL_FACILITY && app.facility_sub == 3) {
        window_snap = nearest_wall_snap(app, raw);
        if (window_snap.found) {
          app.snap_pos = window_snap.p;
          app.snap_kind = 3;
          sk = 3;
        } else {
          app.snap_pos =
              snap_point(app, raw, 0, nullptr, false, Vec2{ 0, 0 }, &sk);
          app.snap_kind = sk;
        }
      } else {
        app.snap_pos =
            snap_point(app, raw, 0, nullptr, false, Vec2{ 0, 0 }, &sk);
        app.snap_kind = sk;
      }
      Vec2 p = app.snap_pos;
      if (left_clicked) {
        uint32_t nu = 0;
        if (app.tool == TOOL_ITEM) {
          app.proj.push_undo();
          EdItem e;
          e.uid = app.proj.alloc_uid();
          e.floor = app.cur_floor;
          e.item_id = app.item_sel;
          e.count = app.item_count > 0 ? app.item_count : 1;
          e.x = p.x; e.y = p.y;
          nu = e.uid;
          app.proj.items.push_back(std::move(e));
        } else if (app.tool == TOOL_CONTAINER) {
          app.proj.push_undo();
          EdContainer e;
          e.uid = app.proj.alloc_uid();
          e.floor = app.cur_floor;
          e.kind = app.container_kind;
          e.name = container_kind_name(app.container_kind);
          e.x = p.x; e.y = p.y;
          e.w = app.container_w;
          e.h = app.container_h;
          if (e.w <= 0.5f) e.w = ED_DEFAULT_CONTAINER_W;
          if (e.h <= 0.5f) e.h = ED_DEFAULT_CONTAINER_H;
          e.required_item = app.container_required_item;
          e.initially_open = app.container_initially_open;
          nu = e.uid;
          app.proj.containers.push_back(std::move(e));
        } else if (app.tool == TOOL_PUZZLE) {
          app.proj.push_undo();
          EdPuzzle e;
          e.uid = app.proj.alloc_uid();
          e.floor = app.cur_floor;
          e.kind = app.puzzle_kind;
          e.label = puzzle_kind_name(app.puzzle_kind);
          e.x = p.x; e.y = p.y;
          nu = e.uid;
          app.proj.puzzles.push_back(std::move(e));
        } else if (app.tool == TOOL_PORTAL) {
          app.proj.push_undo();
          EdPortal e;
          e.uid = app.proj.alloc_uid();
          e.floor = app.cur_floor;
          e.kind = app.portal_kind;
          e.label = portal_kind_name(app.portal_kind);
          e.x = p.x; e.y = p.y;
          e.w = app.portal_w;
          e.h = app.portal_h;
          if (e.w <= 0.5f) {
            e.w = e.kind == 1 ? ED_DEFAULT_ELEVATOR_W
                              : ED_DEFAULT_PORTAL_W;
          }
          if (e.h <= 0.5f) {
            e.h = e.kind == 1 ? ED_DEFAULT_ELEVATOR_H
                              : ED_DEFAULT_PORTAL_H;
          }
          e.dest_floor = app.cur_floor;
          e.dest_x = p.x; e.dest_y = p.y;
          e.lock_flag = app.portal_lock_flag;
          nu = e.uid;
          app.proj.portals.push_back(std::move(e));
        } else {
          app.proj.push_undo();
          if (app.facility_sub == 0 || app.facility_sub == 1) {
            EdFacility e;
            e.uid = app.proj.alloc_uid();
            e.floor = app.cur_floor;
            e.type = app.facility_sub;
            e.name = app.facility_sub == 0 ? "Item Box" : "Typewriter";
            e.x = p.x; e.y = p.y;
            nu = e.uid;
            app.proj.facilities.push_back(std::move(e));
          } else if (app.facility_sub == 2) {
            EdFile e;
            e.uid = app.proj.alloc_uid();
            e.floor = app.cur_floor;
            e.file_id = app.file_sel;
            const FileDef *fd = file_def(e.file_id);
            if (fd) {
              e.title = fd->title ? fd->title : "";
              e.body = fd->body ? fd->body : "";
            }
            e.x = p.x; e.y = p.y;
            nu = e.uid;
            app.proj.files.push_back(std::move(e));
          } else {
            EdWindow e;
            e.uid = app.proj.alloc_uid();
            e.floor = app.cur_floor;
            e.x = p.x; e.y = p.y;
            e.horizontal = window_snap.found ? window_snap.horizontal : true;
            e.boarded = app.window_boarded;
            nu = e.uid;
            app.proj.windows.push_back(e);
          }
        }
        if (nu) ed_ui_select_only(app, nu);
      }
    } else if (app.tool == TOOL_PLAYER_START) {
      app.snap_pos = snap_point(app, raw, 0, nullptr, false, Vec2{ 0, 0 }, &sk);
      app.snap_kind = sk;
      if (left_clicked) {
        app.proj.push_undo();
        app.proj.player_start.floor = app.cur_floor;
        app.proj.player_start.x = app.snap_pos.x;
        app.proj.player_start.y = app.snap_pos.y;
        app.drag_mode = ED_DRAG_PLAYER;
        app.drag_start_world = app.snap_pos;
        app.drag_moved = false;
        app.drag_undo_pushed = true;
        ed_ui_select_only(app, ED_UID_PLAYER_START);
      }
    } else if (app.tool == TOOL_LINK) {
      EdHit hover = hit_test_objects(app, raw, true);
      if (hover.uid != 0) {
        Vec2 op;
        if (app.proj.find_obj_pos(hover.uid, &op)) {
          app.snap_pos = op;
          app.snap_kind = 2;
        }
      }
      if (left_clicked) {
        EdHit hit = hit_test_objects(app, raw, true);
        if (hit.uid != 0) {
          app.link_drag_active = true;
          app.link_drag_from = hit.uid;
          app.link_drag_to = raw;
          app.drag_mode = ED_DRAG_LINK;
        }
      }
    }
  }
}

/* ------------------------------------------------------------------ */
/* Left tool palette                                                   */
/* ------------------------------------------------------------------ */

static bool stair_step_size_ui(const char *id, float *step_size) {
  bool changed = false;
  ImGui::PushID(id);
  if (ImGui::DragFloat("Step size (px)", step_size, 0.25f, 1.0f, 64.0f,
                       "%.1f px")) {
    if (*step_size < 1.0f) *step_size = 1.0f;
    changed = true;
  }
  if (ImGui::IsItemHovered()) {
    ImGui::SetTooltip("Tread spacing in 4K px (Capcom default: 7.0 px)");
  }
  static const float kPresets[5] = {
    ED_DEFAULT_STAIR_STEP_SIZE, 6.0f, 8.0f, 10.0f, 12.0f
  };
  static const char *kLabels[5] = {
    "Default (7)", "6", "8", "10", "12"
  };
  for (int i = 0; i < 5; i++) {
    if (i > 0) ImGui::SameLine(0.0f, 3.0f);
    if (ImGui::SmallButton(kLabels[i])) {
      *step_size = kPresets[i];
      changed = true;
    }
  }
  ImGui::PopID();
  return changed;
}

static bool room_label_size_ui(const char *id, float *label_size) {
  bool changed = false;
  ImGui::PushID(id);
  if (ImGui::DragFloat("Label size", label_size, 0.5f, 6.0f, 64.0f,
                       "%.1f px")) {
    if (*label_size < 6.0f) *label_size = 6.0f;
    changed = true;
  }
  static const float kPresets[4] = {
    ED_DEFAULT_ROOM_LABEL_SIZE, 12.0f, 20.0f, 26.0f
  };
  static const char *kLabels[4] = { "Default (15)", "12", "20", "26" };
  for (int i = 0; i < 4; i++) {
    if (i > 0) ImGui::SameLine(0.0f, 3.0f);
    if (ImGui::SmallButton(kLabels[i])) {
      *label_size = kPresets[i];
      changed = true;
    }
  }
  ImGui::PopID();
  return changed;
}

static bool door_width_ui(const char *id, float *width) {
  bool changed = false;
  ImGui::PushID(id);
  if (ImGui::DragFloat("Width", width, 0.5f, 4.0f, 400.0f, "%.1f px")) {
    changed = true;
  }
  if (ImGui::SmallButton("Single (23)")) {
    *width = 23.0f;
    changed = true;
  }
  ImGui::SameLine(0.0f, 3.0f);
  if (ImGui::SmallButton("Double (47)")) {
    *width = 47.0f;
    changed = true;
  }
  ImGui::PopID();
  return changed;
}

static bool door_thickness_ui(const char *id, float *thickness) {
  bool changed = false;
  ImGui::PushID(id);
  if (ImGui::DragFloat("Thickness", thickness, 0.5f, 2.0f, 48.0f,
                       "%.1f px")) {
    changed = true;
  }
  if (ImGui::SmallButton("Default (8)")) {
    *thickness = 8.0f;
    changed = true;
  }
  ImGui::PopID();
  return changed;
}

static void ui_tool_options(EdApp &app) {
  ImGui::SeparatorText("Tool Options");
  switch (app.tool) {
    case TOOL_SELECT:
      ImGui::TextWrapped("%s", tool_hint(TOOL_SELECT));
      break;
    case TOOL_ROOM_RECT:
    case TOOL_ROOM_POLY: {
      ImGui::TextWrapped("%s", tool_hint(app.tool));
      if (app.tool == TOOL_ROOM_POLY) {
        ImGui::SeparatorText("Segment Mode");
        if (ImGui::RadioButton("Straight", !app.draft_curve_mode)) {
          app.draft_curve_mode = false;
          app.draft_awaiting_ctrl = false;
          app.draft_closing_curve = false;
        }
        ImGui::SameLine();
        if (ImGui::RadioButton("Bezier Curve [C]", app.draft_curve_mode)) {
          app.draft_curve_mode = true;
        }
        if (app.draft_curve_mode) {
          ImGui::TextWrapped(
              "Curve mode: click endpoint, then click curve bulge. [C] toggle Straight/Curve.");
        }
      }
      ImGui::Checkbox("Auto walls", &app.new_room_auto_walls);
      ImGui::Checkbox("Outline only", &app.new_room_outline_only);
      ImGui::Checkbox("Auto-union with overlapping rooms",
                      &app.new_room_auto_union);
      room_label_size_ui("tool_room_label_size", &app.new_room_label_size);
      const char *modes[3] = { "Auto", "Blue Completed", "Red Searching" };
      ImGui::SetNextItemWidth(-1.0f);
      ImGui::Combo("Color mode", &app.new_room_color, modes, 3);
      ImGui::SeparatorText("Progressive Loading");
      ImGui::Checkbox("Initially revealed", &app.new_room_initially_revealed);
      ImGui::Checkbox("Initially outlined", &app.new_room_initially_outlined);
      ImGui::InputText("Map section", app.new_room_reveal_section,
                       sizeof(app.new_room_reveal_section));
      ImGui::InputInt("Reveal stage", &app.new_room_reveal_order, 1, 1);
      if (app.new_room_reveal_order < 0) app.new_room_reveal_order = 0;
      break;
    }
    case TOOL_WALL: {
      static const char *kinds[5] = { "Solid", "Decor", "Outline",
                                      "Curved Arc", "Open Boundary" };
      ImGui::SetNextItemWidth(-1.0f);
      ImGui::Combo("Kind", &app.wall_kind, kinds, 5);
      if (app.wall_kind == EWALL_OPEN) {
        ImGui::BeginDisabled();
        ImGui::Checkbox("Cast Shadow", &app.wall_cast_shadow);
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
          ImGui::SetTooltip(
              "Invisible open room edge (closes rooms without "
              "drawing/colliding wall)");
        }
      } else {
        ImGui::Checkbox("Cast Shadow", &app.wall_cast_shadow);
      }
      ImGui::Checkbox("Auto-room closed walls", &app.auto_wall_rooms);
      if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(
            "Closed wall shapes automatically become rooms.");
      }
      ImGui::TextWrapped("%s", tool_hint(TOOL_WALL));
      break;
    }
    case TOOL_DOOR: {
      static const char *states[3] = { "White Unknown", "Red Locked",
                                       "Blue Unlocked" };
      static const char *marks[10] = {
        "None", "Spade", "Heart", "Club", "Diamond",
        "Vault", "Shutter", "Bar", "Hazard", "Elec"
      };
      ImGui::SetNextItemWidth(-1.0f);
      ImGui::Combo("Init state", &app.door_init_state, states, 3);
      ImGui::SetNextItemWidth(-1.0f);
      ImGui::Combo("Mark", &app.door_mark, marks, 10);
      door_width_ui("tool_door_width", &app.door_width);
      door_thickness_ui("tool_door_thickness", &app.door_thickness);
      ImGui::DragFloat("Reveal radius", &app.door_reveal_radius, 0.5f, 4.0f,
                       400.0f, "%.1f px");
      ImGui::Checkbox("Auto unlock", &app.door_auto_unlock);
      item_combo("Required item", &app.door_required_item, true);
      ImGui::TextWrapped("%s", tool_hint(TOOL_DOOR));
      break;
    }
    case TOOL_STAIR: {
      if (ImGui::Checkbox("Vertical run", &app.stair_vertical)) {
        if (app.stair_vertical) {
          app.stair_rail_l = true;
          app.stair_rail_r = true;
          app.stair_rail_t = false;
          app.stair_rail_b = false;
        } else {
          app.stair_rail_l = false;
          app.stair_rail_r = false;
          app.stair_rail_t = true;
          app.stair_rail_b = true;
        }
      }
      ImGui::Checkbox("Procedural join & landing", &app.stair_auto_join);
      stair_step_size_ui("tool_stair_step", &app.stair_step_size);
      ImGui::InputInt("Steps", &app.stair_steps, 1, 4);
      if (app.stair_steps < 1) app.stair_steps = 1;
      if (app.stair_steps > 96) app.stair_steps = 96;
      if (app.stair_step_size > 0.5f) {
        bool have_eff = false;
        int eff = 0;
        if (app.draft_has_rect) {
          float span = app.stair_vertical
                           ? std::fabs(app.draft_rect_b.y - app.draft_rect_a.y)
                           : std::fabs(app.draft_rect_b.x - app.draft_rect_a.x);
          if (span > 0.5f) {
            eff = (int)std::round(span / app.stair_step_size);
            if (eff < 1) eff = 1;
            if (eff > 256) eff = 256;
            have_eff = true;
          }
        }
        if (!have_eff && !app.selection.empty()) {
          const EdStair *sel = find_uid(app.proj.stairs,
                                        app.selection.back());
          if (sel) {
            eff = ed_stair_tread_count(*sel);
            have_eff = true;
          }
        }
        if (have_eff) {
          ImGui::TextDisabled("Effective steps: %d", eff);
        }
      }
      static const char *fades[3] = { "-1 (fade -axis)", "0 (subtle +axis)",
                                      "+1 (fade +axis)" };
      int fsel = app.stair_fade_dir + 1;
      ImGui::SetNextItemWidth(-1.0f);
      ImGui::Combo("Fade dir", &fsel, fades, 3);
      app.stair_fade_dir = fsel - 1;
      ImGui::Checkbox("Rail L", &app.stair_rail_l);
      ImGui::SameLine();
      ImGui::Checkbox("Rail R", &app.stair_rail_r);
      ImGui::Checkbox("Rail T", &app.stair_rail_t);
      ImGui::SameLine();
      ImGui::Checkbox("Rail B", &app.stair_rail_b);
      ImGui::Checkbox("Has transition", &app.stair_has_transition);
      if (app.stair_has_transition) {
        if (floor_combo("Target floor", &app.stair_target_floor, app.proj)) {}
        const char *dirs[3] = { "-1", "0", "+1" };
        int dsel = app.stair_trans_dir + 1;
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::Combo("Trans dir", &dsel, dirs, 3);
        app.stair_trans_dir = dsel - 1;
        ImGui::Checkbox("Keep position", &app.stair_keep_pos);
      }
      ImGui::TextWrapped("%s", tool_hint(TOOL_STAIR));
      break;
    }
    case TOOL_ITEM: {
      ImGui::InputText("Search", app.item_search, sizeof(app.item_search));
      ImGui::BeginChild("itemlist", ImVec2(0.0f, 210.0f), true);
      std::string last_cat;
      for (int i = 0; i < ITEM_COUNT; i++) {
        const ItemDef *d = item_def((ItemId)i);
        if (!d) continue;
        const char *nm = d->name ? d->name : "Item";
        const char *cat = d->category ? d->category : "Other";
        if (!contains_ci(nm, app.item_search) &&
            !contains_ci(cat, app.item_search)) {
          continue;
        }
        if (app.item_search[0] == '\0' && last_cat != cat) {
          last_cat = cat;
          ImGui::SeparatorText(cat);
        }
        char lbl[128];
        snprintf(lbl, sizeof(lbl), "%s##pickitem%d", nm, i);
        if (ImGui::Selectable(lbl, app.item_sel == i)) {
          app.item_sel = i;
        }
        if (ImGui::IsItemHovered() && d->desc) {
          ImGui::SetTooltip("%s", d->desc);
        }
      }
      ImGui::EndChild();
      const ItemDef *cur = item_def((ItemId)app.item_sel);
      if (cur) ImGui::TextWrapped("%s", cur->desc ? cur->desc : "");
      ImGui::InputInt("Count", &app.item_count, 1, 10);
      if (app.item_count < 1) app.item_count = 1;
      if (app.item_count > 999) app.item_count = 999;
      ImGui::TextWrapped("%s", tool_hint(TOOL_ITEM));
      break;
    }
    case TOOL_CONTAINER: {
      static const char *kinds[6] = { "Locker", "Body Locker", "Cabinet",
                                      "Car Trunk", "Bag", "Basket" };
      ImGui::SetNextItemWidth(-1.0f);
      ImGui::Combo("Kind", &app.container_kind, kinds, 6);
      if (ImGui::DragFloat("W", &app.container_w, 0.5f, 4.0f, 400.0f,
                           "%.1f px")) {
        if (app.container_w < 4.0f) app.container_w = 4.0f;
      }
      if (ImGui::DragFloat("H", &app.container_h, 0.5f, 4.0f, 400.0f,
                           "%.1f px")) {
        if (app.container_h < 4.0f) app.container_h = 4.0f;
      }
      item_combo("Required item", &app.container_required_item, true);
      ImGui::Checkbox("Initially open", &app.container_initially_open);
      ImGui::TextWrapped("%s", tool_hint(TOOL_CONTAINER));
      break;
    }
    case TOOL_PUZZLE: {
      static const char *kinds[16] = {
        "Dial Lock", "Safe", "Keycard Lock", "Info Point", "Fuse Box",
        "Goddess Statue", "Art Statue", "S.T.A.R.S. PC", "C4 Barricade",
        "Bookcase Jack", "Elevator Power", "Fire Valve", "Clock",
        "Power Panel", "Card Reader", "Steam Valve"
      };
      ImGui::SetNextItemWidth(-1.0f);
      ImGui::Combo("Kind", &app.puzzle_kind, kinds, 16);
      ImGui::TextWrapped("%s", tool_hint(TOOL_PUZZLE));
      break;
    }
    case TOOL_PORTAL: {
      static const char *kinds[3] = { "Ladder", "Elevator", "Secret Passage" };
      static const char *locks[3] = { "Open", "Goddess Statue", "Elevator Power" };
      ImGui::SetNextItemWidth(-1.0f);
      if (ImGui::Combo("Kind", &app.portal_kind, kinds, 3)) {
        if (app.portal_kind == 1) {
          app.portal_w = ED_DEFAULT_ELEVATOR_W;
          app.portal_h = ED_DEFAULT_ELEVATOR_H;
        } else {
          app.portal_w = ED_DEFAULT_PORTAL_W;
          app.portal_h = ED_DEFAULT_PORTAL_H;
        }
      }
      if (ImGui::DragFloat("W", &app.portal_w, 0.5f, 4.0f, 1000.0f,
                           "%.1f px")) {
        if (app.portal_w < 4.0f) app.portal_w = 4.0f;
      }
      if (ImGui::DragFloat("H", &app.portal_h, 0.5f, 4.0f, 1000.0f,
                           "%.1f px")) {
        if (app.portal_h < 4.0f) app.portal_h = 4.0f;
      }
      ImGui::SetNextItemWidth(-1.0f);
      ImGui::Combo("Lock flag", &app.portal_lock_flag, locks, 3);
      ImGui::TextWrapped("%s", tool_hint(TOOL_PORTAL));
      break;
    }
    case TOOL_FACILITY: {
      static const char *subs[4] = { "Item Box", "Typewriter", "File",
                                     "Boardable Window" };
      ImGui::SetNextItemWidth(-1.0f);
      ImGui::Combo("Type", &app.facility_sub, subs, 4);
      if (app.facility_sub == 2) {
        int nf = file_def_count();
        const FileDef *cur = file_def(app.file_sel);
        if (ImGui::BeginCombo("File def",
                              cur && cur->title ? cur->title : "Select...")) {
          for (int i = 0; i < nf; i++) {
            const FileDef *fd = file_def(i);
            char lbl[160];
            snprintf(lbl, sizeof(lbl), "%s##filedef%d",
                     fd && fd->title ? fd->title : "File", i);
            if (ImGui::Selectable(lbl, app.file_sel == i)) app.file_sel = i;
          }
          ImGui::EndCombo();
        }
      } else if (app.facility_sub == 3) {
        ImGui::Checkbox("Boarded", &app.window_boarded);
      }
      ImGui::TextWrapped("%s", tool_hint(TOOL_FACILITY));
      break;
    }
    case TOOL_PLAYER_START: {
      ImGui::TextWrapped("%s", tool_hint(TOOL_PLAYER_START));
      ImGui::Text("Player start floor: %s", floor_label(app.proj.player_start.floor));
      if (app.proj.player_start.floor != app.cur_floor) {
        if (ImGui::Button("Set on current floor")) {
          app.proj.push_undo();
          app.proj.player_start.floor = app.cur_floor;
        }
      }
      break;
    }
    case TOOL_LINK: {
      static const char *kinds[7] = { "Unlocks (Item -> Door/Container/Puzzle)",
                                      "Contains (Container/Puzzle -> Item)",
                                      "Solves (File/Hint -> Puzzle)",
                                      "Triggers (Puzzle -> Door/Portal)",
                                      "Connects (Portal/Stair -> Target)",
                                      "Combines (Item <-> Item)",
                                      "Reveals (Room/Door/Item/Puzzle -> Room)" };
      ImGui::SetNextItemWidth(-1.0f);
      ImGui::Combo("Link kind", &app.link_kind, kinds, 7);
      ImGui::TextWrapped("%s", tool_hint(TOOL_LINK));
      break;
    }
    default:
      break;
  }
}

/* ------------------------------------------------------------------ */
/* Inspector                                                           */
/* ------------------------------------------------------------------ */

static void ui_links_section(EdApp &app, uint32_t uid) {
  ImGui::SeparatorText("Object Links");
  std::vector<uint32_t> remove_ids;
  auto draw_link_row = [&](const EdLink &l, bool outgoing) {
    ImGui::PushID((int)l.uid);
    std::string txt = std::string(link_kind_name(l.kind)) + ": " +
                      app.proj.describe_uid(outgoing ? l.to_uid : l.from_uid);
    ImGui::TextWrapped("%s", txt.c_str());
    if (!l.note.empty()) {
      ImGui::SameLine();
      ImGui::TextDisabled("(%s)", l.note.c_str());
    }
    uint32_t other = outgoing ? l.to_uid : l.from_uid;
    if (ImGui::SmallButton("Jump")) {
      int fl = -1;
      Vec2 pos;
      if (app.proj.find_obj_floor(other, &fl)) {
        ed_switch_cur_floor(app, fl);
        ed_ui_select_only(app, other);
        if (app.proj.find_obj_pos(other, &pos)) ed_ui_center_on(app, pos.x, pos.y);
      }
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Remove")) {
      remove_ids.push_back(l.uid);
    }
    ImGui::Separator();
    ImGui::PopID();
  };
  bool any_out = false, any_in = false;
  for (const auto &l : app.proj.links) {
    if (l.from_uid == uid) {
      any_out = true;
      draw_link_row(l, true);
    }
  }
  for (const auto &l : app.proj.links) {
    if (l.to_uid == uid) {
      any_in = true;
      draw_link_row(l, false);
    }
  }
  if (!any_out && !any_in) {
    ImGui::TextDisabled("No links yet.");
  }
  if (!remove_ids.empty()) {
    app.proj.push_undo();
    for (uint32_t id : remove_ids) app.proj.remove_link(id);
  }

  ImGui::Spacing();
  ImGui::SeparatorText("Add Link");
  static const char *lk[7] = { "Unlocks", "Contains", "Solves",
                               "Triggers", "Connects", "Combines", "Reveals" };
  ImGui::SetNextItemWidth(-1.0f);
  ImGui::Combo("Link kind##add", &app.addlink_kind, lk, 7);
  ImGui::InputText("Link note", app.addlink_note, sizeof(app.addlink_note));
  ImGui::InputText("Search objects", app.addlink_search,
                   sizeof(app.addlink_search));
  struct ObjRef { uint32_t uid; int floor; std::string label; };
  std::vector<ObjRef> refs;
  auto add_ref = [&](uint32_t id, int fl) {
    if (id == uid) return;
    std::string desc = app.proj.describe_uid(id);
    if (!contains_ci(desc, app.addlink_search)) return;
    refs.push_back(ObjRef{ id, fl, desc });
  };
  for (const auto &o : app.proj.rooms) add_ref(o.uid, o.floor);
  for (const auto &o : app.proj.doors) add_ref(o.uid, o.floor);
  for (const auto &o : app.proj.walls) add_ref(o.uid, o.floor);
  for (const auto &o : app.proj.windows) add_ref(o.uid, o.floor);
  for (const auto &o : app.proj.stairs) add_ref(o.uid, o.floor);
  for (const auto &o : app.proj.portals) add_ref(o.uid, o.floor);
  for (const auto &o : app.proj.facilities) add_ref(o.uid, o.floor);
  for (const auto &o : app.proj.containers) add_ref(o.uid, o.floor);
  for (const auto &o : app.proj.puzzles) add_ref(o.uid, o.floor);
  for (const auto &o : app.proj.items) add_ref(o.uid, o.floor);
  for (const auto &o : app.proj.files) add_ref(o.uid, o.floor);
  ImGui::BeginChild("##linktargets", ImVec2(0.0f, 140.0f), true);
  for (const auto &r : refs) {
    const EdFloor *fl = ed_floor_by_index(app.proj, r.floor);
    char lbl[256];
    snprintf(lbl, sizeof(lbl), "[%s] %s##lt%u",
             fl ? fl->name.c_str() : "?", r.label.c_str(), (unsigned)r.uid);
    if (ImGui::Selectable(lbl, app.addlink_target == r.uid)) {
      app.addlink_target = r.uid;
    }
  }
  ImGui::EndChild();
  if (app.addlink_target != 0) {
    ImGui::TextWrapped("Target: %s",
                       app.proj.describe_uid(app.addlink_target).c_str());
  }
  if (ImGui::Button("Add Link", ImVec2(-1.0f, 0.0f))) {
    if (app.addlink_target != 0 && app.addlink_target != uid) {
      app.proj.push_undo();
      app.proj.add_link(uid, app.addlink_target, app.addlink_kind,
                        app.addlink_note);
      app.addlink_note[0] = '\0';
    }
  }
}

static void ui_inspector_properties(EdApp &app, uint32_t uid) {
  if (uid == ED_UID_PLAYER_START) {
    EdPlayerStart &ps = app.proj.player_start;
    ImGui::SeparatorText("Player Start");
    if (floor_combo("Floor", &ps.floor, app.proj)) app.editing_inspector = true;
    if (ImGui::DragFloat("X", &ps.x, 1.0f)) app.editing_inspector = true;
    if (ImGui::DragFloat("Y", &ps.y, 1.0f)) app.editing_inspector = true;
    float deg = ps.angle * 180.0f / kPi;
    if (ImGui::DragFloat("Angle (deg)", &deg, 1.0f, -360.0f, 360.0f)) {
      ps.angle = deg * kPi / 180.0f;
      app.editing_inspector = true;
    }
    if (ImGui::Button("Center camera")) {
      ed_ui_center_on(app, ps.x, ps.y);
    }
    ImGui::TextDisabled("Tip: In Select tool, drag the handle to rotate.");
    return;
  }
  int kind = app.proj.find_obj_kind(uid);
  if (kind == OBJ_ROOM) {
    EdRoom *o = find_uid(app.proj.rooms, uid);
    if (!o) return;
    ImGui::SeparatorText("Room");
    if (o->from_walls) {
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.82f, 0.95f, 1.0f));
      ImGui::TextUnformatted("Auto-room from walls");
      ImGui::PopStyleColor();
      if (ImGui::Button("Detach from walls")) {
        app.proj.push_undo();
        o->from_walls = false;
        ed_set_status(app, "Detached room from walls");
      }
    }
    if (input_string("Name", o->name)) app.editing_inspector = true;
    if (input_string("Label", o->label, true)) app.editing_inspector = true;
    if (floor_combo("Floor", &o->floor, app.proj)) app.editing_inspector = true;
    if (ImGui::DragFloat("Label X", &o->label_x, 1.0f)) app.editing_inspector = true;
    if (ImGui::DragFloat("Label Y", &o->label_y, 1.0f)) app.editing_inspector = true;
    if (room_label_size_ui("insp_room_label_size", &o->label_size)) {
      app.editing_inspector = true;
    }
    ImGui::SeparatorText("Progressive Map Loading");
    if (ImGui::Checkbox("Initially revealed", &o->initially_revealed)) app.editing_inspector = true;
    if (ImGui::Checkbox("Initially outlined", &o->initially_outlined)) app.editing_inspector = true;
    if (input_string("Map section", o->reveal_section)) app.editing_inspector = true;
    {
      std::vector<std::string> sections;
      for (const auto &rm : app.proj.rooms) {
        if (rm.reveal_section.empty()) continue;
        if (std::find(sections.begin(), sections.end(), rm.reveal_section) ==
            sections.end()) {
          sections.push_back(rm.reveal_section);
        }
      }
      if (!sections.empty()) {
        const char *prev = o->reveal_section.empty()
                               ? "(None — solo room)"
                               : o->reveal_section.c_str();
        if (ImGui::BeginCombo("Assign section", prev)) {
          if (ImGui::Selectable("(None — solo room)",
                                o->reveal_section.empty())) {
            app.proj.push_undo();
            o = find_uid(app.proj.rooms, uid);
            if (o) o->reveal_section.clear();
          }
          for (const auto &sec : sections) {
            if (ImGui::Selectable(sec.c_str(), o && o->reveal_section == sec)) {
              app.proj.push_undo();
              o = find_uid(app.proj.rooms, uid);
              if (o) o->reveal_section = sec;
            }
          }
          ImGui::EndCombo();
        }
      }
    }
    if (o && ImGui::InputInt("Reveal stage", &o->reveal_order, 1, 1)) {
      if (o->reveal_order < 0) o->reveal_order = 0;
      app.editing_inspector = true;
    }
    ImGui::TextDisabled("Tip: Rooms sharing a Map section reveal together.\n"
                        "Use Link [L] -> Reveals to reveal rooms from doors/items/rooms.");
    ImGui::Separator();
    if (!o) return;
    if (ImGui::Checkbox("Outline only", &o->outline_only)) app.editing_inspector = true;
    const char *cm[3] = { "Auto", "Blue Completed", "Red Searching" };
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("Color mode", &o->color_mode, cm, 3)) app.editing_inspector = true;
    if (ImGui::Checkbox("Auto walls (perimeter shadow + wall line)", &o->auto_walls)) app.editing_inspector = true;
    if (ImGui::Button("Add Rect Hole at Label")) {
      app.proj.push_undo();
      float hw = 18.0f, hh = 14.0f;
      std::vector<Vec2> hole = {
        Vec2{ o->label_x - hw, o->label_y - hh },
        Vec2{ o->label_x + hw, o->label_y - hh },
        Vec2{ o->label_x + hw, o->label_y + hh },
        Vec2{ o->label_x - hw, o->label_y + hh }
      };
      o->holes.push_back(hole);
    }
    ImGui::SameLine();
    if (ImGui::Button("Clear Holes")) {
      if (!o->holes.empty()) {
        app.proj.push_undo();
        o->holes.clear();
      }
    }
    ImGui::TextDisabled("Poly vertices: %d  Holes: %d", (int)o->poly.size(),
                        (int)o->holes.size());
    int curve_count = 0;
    for (size_t ci = 0;
         ci < o->poly.size() && ci < o->poly_curves.size(); ci++) {
      if (o->poly_curves[ci].active) curve_count++;
    }
    ImGui::Text("Curved Edges: %d", curve_count);
    ImGui::SameLine();
    if (curve_count > 0) {
      if (ImGui::SmallButton("Flatten All Curves")) {
        app.proj.push_undo();
        std::vector<Vec2> flat;
        ed_room_flatten_poly(*o, flat);
        if (flat.size() >= 3) {
          o->poly = flat;
          o->poly_curves.clear();
        }
      }
    } else {
      ImGui::TextDisabled("Flatten All Curves");
    }
  } else if (kind == OBJ_WALL) {
    EdWall *o = find_uid(app.proj.walls, uid);
    if (!o) return;
    ImGui::SeparatorText("Wall");
    int old_floor = o->floor;
    int old_kind = o->kind;
    bool changed = false;
    if (floor_combo("Floor", &o->floor, app.proj)) changed = true;
    static const char *wk[5] = { "Solid", "Decor", "Outline", "Curved Arc",
                                 "Open Boundary" };
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("Kind", &o->kind, wk, 5)) {
      changed = true;
      if (o->kind == EWALL_OPEN) o->cast_shadow = false;
    }
    if (ImGui::DragFloat("X0", &o->x0, 1.0f)) changed = true;
    if (ImGui::DragFloat("Y0", &o->y0, 1.0f)) changed = true;
    if (ImGui::DragFloat("X1", &o->x1, 1.0f)) changed = true;
    if (ImGui::DragFloat("Y1", &o->y1, 1.0f)) changed = true;
    if (o->kind == EWALL_ARC) {
      if (ImGui::DragFloat("Ctrl X", &o->cx, 1.0f)) changed = true;
      if (ImGui::DragFloat("Ctrl Y", &o->cy, 1.0f)) changed = true;
    }
    if (o->kind == EWALL_OPEN) {
      ImGui::BeginDisabled();
      ImGui::Checkbox("Cast shadow", &o->cast_shadow);
      ImGui::EndDisabled();
      if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip(
            "Invisible open room edge (closes rooms without "
            "drawing/colliding wall)");
      }
    } else {
      if (ImGui::Checkbox("Cast shadow", &o->cast_shadow)) changed = true;
    }
    bool switched_open = (o->kind == EWALL_OPEN && old_kind != EWALL_OPEN);
    if (changed) {
      app.editing_inspector = true;
      if (app.auto_wall_rooms || switched_open) {
        std::vector<uint32_t> touched{ o->uid };
        sync_wall_rooms_for_floor(app, old_floor, nullptr, &touched);
        if (o->floor != old_floor) {
          sync_wall_rooms_for_floor(app, o->floor, nullptr, &touched);
        }
      }
    }
    if (app.selection.size() == 1) {
      if (ImGui::Button("Close Open Shape as Room (Shift+C)",
                        ImVec2(-1.0f, 0.0f))) {
        do_close_open_shape_as_room(app);
      }
    }
  } else if (kind == OBJ_DOOR) {
    EdDoor *o = find_uid(app.proj.doors, uid);
    if (!o) return;
    ImGui::SeparatorText("Door");
    int old_floor = o->floor;
    bool changed = false;
    if (input_string("Name", o->name)) changed = true;
    if (floor_combo("Floor", &o->floor, app.proj)) changed = true;
    if (ImGui::DragFloat("X", &o->x, 1.0f)) changed = true;
    if (ImGui::DragFloat("Y", &o->y, 1.0f)) changed = true;
    if (ImGui::Checkbox("Horizontal", &o->horizontal)) changed = true;
    if (door_width_ui("insp_door_width", &o->width)) changed = true;
    if (door_thickness_ui("insp_door_thickness", &o->thickness)) {
      changed = true;
    }
    static const char *states[3] = { "White Unknown", "Red Locked", "Blue Unlocked" };
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("Init state", &o->init_state, states, 3)) changed = true;
    static const char *marks[10] = { "None", "Spade", "Heart", "Club", "Diamond", "Vault", "Shutter", "Bar", "Hazard", "Elec" };
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("Mark", &o->mark, marks, 10)) changed = true;
    if (ImGui::DragFloat("Reveal radius", &o->reveal_radius, 0.5f, 4.0f, 400.0f)) changed = true;
    if (ImGui::Checkbox("Auto unlock", &o->auto_unlock)) changed = true;
    if (item_combo("Required item", &o->required_item, true)) changed = true;
    if (changed) {
      app.editing_inspector = true;
      if (app.auto_wall_rooms) {
        std::vector<uint32_t> touched{ o->uid };
        sync_wall_rooms_for_floor(app, old_floor, nullptr, &touched);
        if (o->floor != old_floor) {
          sync_wall_rooms_for_floor(app, o->floor, nullptr, &touched);
        }
      }
    }
  } else if (kind == OBJ_WINDOW) {
    EdWindow *o = find_uid(app.proj.windows, uid);
    if (!o) return;
    ImGui::SeparatorText("Window");
    if (floor_combo("Floor", &o->floor, app.proj)) app.editing_inspector = true;
    if (ImGui::DragFloat("X", &o->x, 1.0f)) app.editing_inspector = true;
    if (ImGui::DragFloat("Y", &o->y, 1.0f)) app.editing_inspector = true;
    if (ImGui::Checkbox("Horizontal", &o->horizontal)) app.editing_inspector = true;
    if (ImGui::Checkbox("Boarded", &o->boarded)) app.editing_inspector = true;
  } else if (kind == OBJ_STAIR) {
    EdStair *o = find_uid(app.proj.stairs, uid);
    if (!o) return;
    auto update_stair_span = [&]() {
      if (!o->is_landing) {
        ed_stair_normalize_step_size(*o);
        if (o->step_size < 1.0f) o->step_size = ED_DEFAULT_STAIR_STEP_SIZE;
        ed_stair_update_step_count_from_size(*o);
      }
    };
    ImGui::SeparatorText("Stair");
    if (input_string("Name", o->name)) app.editing_inspector = true;
    if (floor_combo("Floor", &o->floor, app.proj)) app.editing_inspector = true;
    if (ImGui::DragFloat("X0", &o->x0, 1.0f)) {
      update_stair_span();
      app.editing_inspector = true;
    }
    if (ImGui::DragFloat("Y0", &o->y0, 1.0f)) {
      update_stair_span();
      app.editing_inspector = true;
    }
    if (ImGui::DragFloat("X1", &o->x1, 1.0f)) {
      update_stair_span();
      app.editing_inspector = true;
    }
    if (ImGui::DragFloat("Y1", &o->y1, 1.0f)) {
      update_stair_span();
      app.editing_inspector = true;
    }
    if (ImGui::Checkbox("Is Landing", &o->is_landing)) app.editing_inspector = true;
    if (!o->is_landing) {
      if (ImGui::Checkbox("Vertical run", &o->vertical_run)) {
        if (o->step_size > 0.5f) {
          ed_stair_update_step_count_from_size(*o);
        }
        app.editing_inspector = true;
      }
      if (stair_step_size_ui("insp_stair_step", &o->step_size)) {
        if (o->step_size > 0.5f) {
          ed_stair_update_step_count_from_size(*o);
        }
        app.editing_inspector = true;
      }
      if (ImGui::InputInt("Steps", &o->step_count, 1, 4)) {
        if (o->step_count < 1) o->step_count = 1;
        if (o->step_count > 256) o->step_count = 256;
        if (o->step_size > 0.5f) {
          ed_stair_resize_run_for_steps(*o);
        }
        app.editing_inspector = true;
      }
      if (o->step_size > 0.5f) {
        ImGui::TextDisabled("Effective steps: %d", ed_stair_tread_count(*o));
      }
      static const char *fades[3] = { "-1", "0", "+1" };
      int fs = o->fade_dir + 1; if (fs < 0) fs = 0; if (fs > 2) fs = 2;
      ImGui::SetNextItemWidth(-1.0f);
      if (ImGui::Combo("Fade dir", &fs, fades, 3)) { o->fade_dir = fs - 1; app.editing_inspector = true; }
    }
    if (ImGui::Checkbox("Rail L", &o->rail_l)) app.editing_inspector = true;
    ImGui::SameLine();
    if (ImGui::Checkbox("Rail R", &o->rail_r)) app.editing_inspector = true;
    if (ImGui::Checkbox("Rail T", &o->rail_t)) app.editing_inspector = true;
    ImGui::SameLine();
    if (ImGui::Checkbox("Rail B", &o->rail_b)) app.editing_inspector = true;
    if (ImGui::Checkbox("Has transition", &o->has_transition)) app.editing_inspector = true;
    if (o->has_transition) {
      if (floor_combo("Target floor", &o->target_floor, app.proj)) app.editing_inspector = true;
      const char *dirs[3] = { "-1", "0", "+1" };
      int ds = o->trans_dir + 1; if (ds < 0) ds = 0; if (ds > 2) ds = 2;
      ImGui::SetNextItemWidth(-1.0f);
      if (ImGui::Combo("Trans dir", &ds, dirs, 3)) { o->trans_dir = ds - 1; app.editing_inspector = true; }
      if (ImGui::Checkbox("Keep pos", &o->keep_pos)) app.editing_inspector = true;
      if (ImGui::DragFloat("Dest X", &o->dest_x, 1.0f)) app.editing_inspector = true;
      if (ImGui::DragFloat("Dest Y", &o->dest_y, 1.0f)) app.editing_inspector = true;
    }
  } else if (kind == OBJ_PORTAL) {
    EdPortal *o = find_uid(app.proj.portals, uid);
    if (!o) return;
    ImGui::SeparatorText("Portal");
    if (floor_combo("Floor", &o->floor, app.proj)) app.editing_inspector = true;
    static const char *pk[3] = { "Ladder", "Elevator", "Secret Passage" };
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("Kind", &o->kind, pk, 3)) app.editing_inspector = true;
    if (input_string("Label", o->label)) app.editing_inspector = true;
    if (ImGui::DragFloat("X", &o->x, 1.0f)) app.editing_inspector = true;
    if (ImGui::DragFloat("Y", &o->y, 1.0f)) app.editing_inspector = true;
    if (ImGui::DragFloat("W", &o->w, 1.0f, 4.0f, 1000.0f)) app.editing_inspector = true;
    if (ImGui::DragFloat("H", &o->h, 1.0f, 4.0f, 1000.0f)) app.editing_inspector = true;
    if (floor_combo("Dest floor", &o->dest_floor, app.proj)) app.editing_inspector = true;
    if (ImGui::DragFloat("Dest X", &o->dest_x, 1.0f)) app.editing_inspector = true;
    if (ImGui::DragFloat("Dest Y", &o->dest_y, 1.0f)) app.editing_inspector = true;
    static const char *lf[3] = { "Open", "Goddess Statue", "Elevator Power" };
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("Lock flag", &o->lock_flag, lf, 3)) app.editing_inspector = true;
  } else if (kind == OBJ_FACILITY) {
    EdFacility *o = find_uid(app.proj.facilities, uid);
    if (!o) return;
    ImGui::SeparatorText("Facility");
    if (floor_combo("Floor", &o->floor, app.proj)) app.editing_inspector = true;
    static const char *ft[2] = { "Item Box", "Typewriter" };
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("Type", &o->type, ft, 2)) app.editing_inspector = true;
    if (input_string("Name", o->name)) app.editing_inspector = true;
    if (ImGui::DragFloat("X", &o->x, 1.0f)) app.editing_inspector = true;
    if (ImGui::DragFloat("Y", &o->y, 1.0f)) app.editing_inspector = true;
  } else if (kind == OBJ_CONTAINER) {
    EdContainer *o = find_uid(app.proj.containers, uid);
    if (!o) return;
    ImGui::SeparatorText("Container");
    if (floor_combo("Floor", &o->floor, app.proj)) app.editing_inspector = true;
    static const char *ck[6] = { "Locker", "Body Locker", "Cabinet",
                                 "Car Trunk", "Bag", "Basket" };
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("Kind", &o->kind, ck, 6)) app.editing_inspector = true;
    if (input_string("Name", o->name)) app.editing_inspector = true;
    if (ImGui::DragFloat("X", &o->x, 1.0f)) app.editing_inspector = true;
    if (ImGui::DragFloat("Y", &o->y, 1.0f)) app.editing_inspector = true;
    if (ImGui::DragFloat("W", &o->w, 0.5f, 4.0f, 400.0f)) app.editing_inspector = true;
    if (ImGui::DragFloat("H", &o->h, 0.5f, 4.0f, 400.0f)) app.editing_inspector = true;
    if (item_combo("Required item", &o->required_item, true)) app.editing_inspector = true;
    if (ImGui::Checkbox("Initially open", &o->initially_open)) app.editing_inspector = true;
  } else if (kind == OBJ_PUZZLE) {
    EdPuzzle *o = find_uid(app.proj.puzzles, uid);
    if (!o) return;
    ImGui::SeparatorText("Puzzle");
    if (floor_combo("Floor", &o->floor, app.proj)) app.editing_inspector = true;
    static const char *pk[16] = {
      "Dial Lock", "Safe", "Keycard Lock", "Info Point", "Fuse Box",
      "Goddess Statue", "Art Statue", "S.T.A.R.S. PC", "C4 Barricade",
      "Bookcase Jack", "Elevator Power", "Fire Valve", "Clock",
      "Power Panel", "Card Reader", "Steam Valve"
    };
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("Kind", &o->kind, pk, 16)) app.editing_inspector = true;
    if (input_string("Label", o->label)) app.editing_inspector = true;
    if (ImGui::DragFloat("X", &o->x, 1.0f)) app.editing_inspector = true;
    if (ImGui::DragFloat("Y", &o->y, 1.0f)) app.editing_inspector = true;
    if (input_string("Code", o->code)) app.editing_inspector = true;
    int st[3] = { o->steps[0], o->steps[1], o->steps[2] };
    if (ImGui::InputInt3("Steps", st)) {
      o->steps[0] = st[0]; o->steps[1] = st[1]; o->steps[2] = st[2];
      app.editing_inspector = true;
    }
    if (input_string("Info msg", o->info_msg, true)) app.editing_inspector = true;
  } else if (kind == OBJ_ITEM) {
    EdItem *o = find_uid(app.proj.items, uid);
    if (!o) return;
    ImGui::SeparatorText("Item");
    if (floor_combo("Floor", &o->floor, app.proj)) app.editing_inspector = true;
    if (item_combo("Item", &o->item_id, false)) app.editing_inspector = true;
    if (ImGui::InputInt("Count", &o->count, 1, 10)) app.editing_inspector = true;
    if (o->count < 1) o->count = 1;
    if (ImGui::DragFloat("X", &o->x, 1.0f)) app.editing_inspector = true;
    if (ImGui::DragFloat("Y", &o->y, 1.0f)) app.editing_inspector = true;
    if (input_string("Note", o->note, true)) app.editing_inspector = true;
  } else if (kind == OBJ_FILE) {
    EdFile *o = find_uid(app.proj.files, uid);
    if (!o) return;
    ImGui::SeparatorText("File");
    if (floor_combo("Floor", &o->floor, app.proj)) app.editing_inspector = true;
    {
      int nf = file_def_count();
      const FileDef *cur = file_def(o->file_id);
      if (ImGui::BeginCombo("File def", cur && cur->title ? cur->title : "Custom")) {
        for (int i = 0; i < nf; i++) {
          const FileDef *fd = file_def(i);
          char lbl[160];
          snprintf(lbl, sizeof(lbl), "%s##insfile%d",
                   fd && fd->title ? fd->title : "File", i);
          if (ImGui::Selectable(lbl, o->file_id == i)) {
            o->file_id = i;
            if (fd) {
              o->title = fd->title ? fd->title : "";
              o->body = fd->body ? fd->body : "";
            }
            app.editing_inspector = true;
          }
        }
        ImGui::EndCombo();
      }
    }
    if (ImGui::DragFloat("X", &o->x, 1.0f)) app.editing_inspector = true;
    if (ImGui::DragFloat("Y", &o->y, 1.0f)) app.editing_inspector = true;
    if (input_string("Title", o->title)) app.editing_inspector = true;
    if (input_string("Body", o->body, true)) app.editing_inspector = true;
  }
  if (kind != OBJ_NONE) ui_links_section(app, uid);
}

static void ui_floor_inspector(EdApp &app) {
  EdFloor *fl = ed_floor_by_index(app.proj, app.cur_floor);
  if (!fl) return;
  ImGui::SeparatorText("Floor & Reference Image");
  if (input_string("Floor name", fl->name)) {}
  static const char *areas[2] = { "Police Station", "Underground Facility" };
  ImGui::SetNextItemWidth(-1.0f);
  if (ImGui::Combo("Area", &fl->area, areas, 2)) {
    fl->world_scale = ed_area_scale(fl->area);
  }
  if (ImGui::DragFloat("World scale", &fl->world_scale, 0.01f, 0.1f, 20.0f,
                       "%.4f")) {}
  ImGui::Checkbox("Reference Visible [B]", &fl->ref_visible);
  ImGui::SliderFloat("Opacity", &fl->ref_opacity, 0.0f, 1.0f, "%.2f");
  ImGui::DragFloat("Scale", &fl->ref_scale, 0.01f, 0.05f, 8.0f, "%.2f");
  ImGui::DragFloat("Offset X", &fl->ref_x, 1.0f, -4000.0f, 4000.0f);
  ImGui::DragFloat("Offset Y", &fl->ref_y, 1.0f, -4000.0f, 4000.0f);
  if (ImGui::Button("Reset to 1:1 4K", ImVec2(-1.0f, 0.0f))) {
    app.proj.push_undo();
    fl = ed_floor_by_index(app.proj, app.cur_floor);
    if (fl) {
      ed_default_ref_offset(fl->ref_path, &fl->ref_x, &fl->ref_y);
      fl->ref_scale = 1.0f;
      fl->ref_opacity = 0.45f;
    }
  }
  if (ImGui::Button("Align All Refs (Stairwells)", ImVec2(-1.0f, 0.0f))) {
    app.proj.push_undo();
    for (auto &flr : app.proj.floors) {
      flr.ref_scale = 1.0f;
      ed_default_ref_offset(flr.ref_path, &flr.ref_x, &flr.ref_y);
    }
    ed_set_status(app, "Aligned all floor background images to stairwells");
  }
  if (app.ref_align_active) {
    if (ImGui::Button("Cancel Ref Align", ImVec2(-1.0f, 0.0f))) {
      app.ref_align_active = false;
      app.ref_align_step = 0;
      ed_set_status(app, "Ref Align canceled");
    }
  } else if (ImGui::Button("Align Ref to Onion Skin (2-Click)",
                           ImVec2(-1.0f, 0.0f))) {
    ed_onion_set_enabled(app, true);
    app.onion_show_ref = true;
    fl->ref_visible = true;
    app.ref_align_active = true;
    app.ref_align_step = 0;
    ed_set_status(app, "Ref Align 1/2: Click a stairwell point on the CURRENT floor image");
  }
  if (ImGui::Button("Center Camera on Floor", ImVec2(-1.0f, 0.0f))) {
    ed_ui_center_on(app, 2650.0f, 1100.0f);
    app.zoom = 0.5f;
  }
  ImGui::SeparatorText("Reference Quick-Select");
  static const char *ref_names[8] = {
    "B1", "1F", "2F", "3F", "4F", "UG Lower", "UG Middle", "UG Upper"
  };
  static const char *ref_files[8] = {
    "RESIDENT EVIL 2_20270101101044.png",
    "RESIDENT EVIL 2_20270101101035.png",
    "RESIDENT EVIL 2_20270101101051.png",
    "RESIDENT EVIL 2_20270101101056.png",
    "RESIDENT EVIL 2_20270101101102.png",
    "RESIDENT EVIL 2_20270101101130.png",
    "RESIDENT EVIL 2_20270101101121.png",
    "RESIDENT EVIL 2_20270101101126.png"
  };
  const char *cur_ref = "Custom";
  for (int i = 0; i < 8; i++) {
    std::string full = std::string("reference/claire-2nd-run-hardcore/all-floors/") + ref_files[i];
    if (fl->ref_path == full) { cur_ref = ref_names[i]; break; }
  }
  if (ImGui::BeginCombo("Reference PNG", cur_ref)) {
    for (int i = 0; i < 8; i++) {
      std::string full = std::string("reference/claire-2nd-run-hardcore/all-floors/") + ref_files[i];
      if (ImGui::Selectable(ref_names[i], fl->ref_path == full)) {
        app.proj.push_undo();
        fl = ed_floor_by_index(app.proj, app.cur_floor);
        if (fl) {
          fl->ref_path = full;
          fl->ref_visible = true;
          ed_default_ref_offset(full, &fl->ref_x, &fl->ref_y);
          fl->ref_scale = 1.0f;
        }
      }
    }
    ImGui::EndCombo();
  }
  if (input_string("Ref path", fl->ref_path)) {}
  if (ImGui::Button("Load Reference", ImVec2(-1.0f, 0.0f))) {
    fl = ed_floor_by_index(app.proj, app.cur_floor);
    if (fl) {
      ed_render_reload_ref(fl->ref_path);
      fl->ref_visible = true;
      if (fl->ref_opacity <= 0.01f) fl->ref_opacity = 0.45f;
    }
  }
  if (fl->ref_path.empty()) {
    ImGui::TextDisabled("No reference image set");
  } else {
    int rw = 0, rh = 0;
    if (ed_render_ref_status(fl->ref_path, &rw, &rh)) {
      ImGui::TextColored(ImVec4(0.55f, 0.85f, 0.55f, 1.0f),
                         "Loaded: %dx%d", rw, rh);
    } else {
      ImGui::TextColored(ImVec4(0.90f, 0.45f, 0.45f, 1.0f),
                         "Failed to load image (check path)");
    }
  }
  ImGui::SeparatorText("Onion Skin (Other Floor)");
  {
    bool onion_on = app.onion_enabled;
    if (ImGui::Checkbox("Show Onion Skin [O]", &onion_on)) {
      ed_onion_set_enabled(app, onion_on);
    }
    ImGui::Checkbox("Show Onion Ref Image", &app.onion_show_ref);
    if (floor_combo("Onion Floor", &app.onion_floor, app.proj)) {
      if (app.onion_floor != app.cur_floor) app.onion_enabled = true;
    }
    ImGui::SliderFloat("Onion Opacity", &app.onion_opacity, 0.05f, 0.95f,
                       "%.2f");
    ImGui::Checkbox("Snap to Onion Floor", &app.onion_snap);
    ImGui::Checkbox("Draw Onion On Top", &app.onion_on_top);
  }
  ImGui::SeparatorText("Progressive Map Sections");
  {
    ImGui::Checkbox("Show Sections Overlay [M]", &app.show_reveal_sections);
    int max_stage = 0;
    std::vector<std::string> sections;
    for (const auto &rm : app.proj.rooms) {
      if (rm.reveal_order > max_stage) max_stage = rm.reveal_order;
      if (!rm.reveal_section.empty() &&
          std::find(sections.begin(), sections.end(), rm.reveal_section) ==
              sections.end()) {
        sections.push_back(rm.reveal_section);
      }
    }
    bool previewing = (app.reveal_preview_stage >= 0);
    if (ImGui::Checkbox("Preview Stage Filter", &previewing)) {
      app.reveal_preview_stage = previewing ? 0 : -1;
      if (previewing) app.show_reveal_sections = true;
    }
    if (app.reveal_preview_stage >= 0) {
      int lim = max_stage < 1 ? 1 : max_stage;
      if (app.reveal_preview_stage > lim) app.reveal_preview_stage = lim;
      if (ImGui::SliderInt("Stage <= ", &app.reveal_preview_stage, 0, lim)) {
        app.show_reveal_sections = true;
      }
    }
    if (!sections.empty()) {
      ImGui::TextDisabled("Sections (%d) — click to select:", (int)sections.size());
      for (const auto &sec : sections) {
        int cnt = 0;
        for (const auto &rm : app.proj.rooms) {
          if (rm.reveal_section == sec) cnt++;
        }
        char blbl[128];
        snprintf(blbl, sizeof(blbl), "%s (%d)##secsel_%s", sec.c_str(), cnt,
                 sec.c_str());
        if (ImGui::SmallButton(blbl)) {
          app.selection.clear();
          int first_fl = -1;
          for (const auto &rm : app.proj.rooms) {
            if (rm.reveal_section == sec) {
              if (first_fl < 0) first_fl = rm.floor;
              if (rm.floor == app.cur_floor) app.selection.push_back(rm.uid);
            }
          }
          if (app.selection.empty() && first_fl >= 0) {
            app.cur_floor = first_fl;
            for (const auto &rm : app.proj.rooms) {
              if (rm.reveal_section == sec && rm.floor == app.cur_floor) {
                app.selection.push_back(rm.uid);
              }
            }
          }
        }
      }
    }
  }
  ImGui::SeparatorText("Player Start");
  EdPlayerStart &ps = app.proj.player_start;
  if (floor_combo("Start floor", &ps.floor, app.proj)) {}
  if (ImGui::DragFloat("Start X", &ps.x, 1.0f)) {}
  if (ImGui::DragFloat("Start Y", &ps.y, 1.0f)) {}
  float deg = ps.angle * 180.0f / kPi;
  if (ImGui::DragFloat("Start angle", &deg, 1.0f, -360.0f, 360.0f)) {
    ps.angle = deg * kPi / 180.0f;
  }
  if (ImGui::Button("Select Player Start", ImVec2(-1.0f, 0.0f))) {
    ed_switch_cur_floor(app, ps.floor);
    ed_ui_select_only(app, ED_UID_PLAYER_START);
  }
  if (ImGui::Button("Center on Player Start", ImVec2(-1.0f, 0.0f))) {
    ed_switch_cur_floor(app, ps.floor);
    ed_ui_center_on(app, ps.x, ps.y);
  }
  ImGui::SeparatorText("Floor Counts");
  int nr = 0, nd = 0, nst = 0, ni = 0, nw = 0, np = 0, nc = 0, npz = 0,
      nf = 0, nfcy = 0, nf2 = 0;
  for (const auto &o : app.proj.rooms) if (o.floor == app.cur_floor) nr++;
  for (const auto &o : app.proj.doors) if (o.floor == app.cur_floor) nd++;
  for (const auto &o : app.proj.stairs) if (o.floor == app.cur_floor) nst++;
  for (const auto &o : app.proj.items) if (o.floor == app.cur_floor) ni++;
  for (const auto &o : app.proj.walls) if (o.floor == app.cur_floor) nw++;
  for (const auto &o : app.proj.portals) if (o.floor == app.cur_floor) np++;
  for (const auto &o : app.proj.containers) if (o.floor == app.cur_floor) nc++;
  for (const auto &o : app.proj.puzzles) if (o.floor == app.cur_floor) npz++;
  for (const auto &o : app.proj.files) if (o.floor == app.cur_floor) nf++;
  for (const auto &o : app.proj.facilities) if (o.floor == app.cur_floor) nfcy++;
  for (const auto &o : app.proj.windows) if (o.floor == app.cur_floor) nf2++;
  ImGui::TextWrapped("Rooms %d | Walls %d | Doors %d | Windows %d", nr, nw, nd, nf2);
  ImGui::TextWrapped("Stairs %d | Portals %d | Facilities %d", nst, np, nfcy);
  ImGui::TextWrapped("Containers %d | Puzzles %d | Items %d | Files %d",
                     nc, npz, ni, nf);
  ImGui::TextWrapped("Links total: %d", (int)app.proj.links.size());
}

static void ui_right_panel(EdApp &app, float x, float y, float w, float h) {
  ImGui::SetNextWindowPos(ImVec2(x, y), 0);
  ImGui::SetNextWindowSize(ImVec2(w, h), 0);
  ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar |
                           ImGuiWindowFlags_NoResize |
                           ImGuiWindowFlags_NoMove |
                           ImGuiWindowFlags_NoCollapse |
                           ImGuiWindowFlags_NoSavedSettings |
                           ImGuiWindowFlags_NoBringToFrontOnFocus;
  ImGui::Begin("##right_panel", nullptr, flags);
  if (ImGui::BeginTabBar("##right_tabs", ImGuiTabBarFlags_None)) {
    if (ImGui::BeginTabItem("Inspector")) {
      app.right_tab = 0;
      ImGui::BeginChild("##inspector_scroll", ImVec2(0, 0), false,
                        ImGuiWindowFlags_AlwaysVerticalScrollbar);
      if (app.selection.empty()) {
        ui_floor_inspector(app);
      } else {
        std::vector<uint32_t> union_uids;
        collect_selected_floor_rooms(app, union_uids);
        if (union_uids.size() >= 2) {
          char lbl[96];
          snprintf(lbl, sizeof(lbl),
                   "Union %d Selected Rooms [U]##union_btn",
                   (int)union_uids.size());
          ImGui::PushStyleColor(ImGuiCol_Button,
                                ImVec4(0.28f, 0.22f, 0.10f, 1.0f));
          ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                                ImVec4(0.38f, 0.30f, 0.13f, 1.0f));
          ImGui::PushStyleColor(ImGuiCol_ButtonActive,
                                ImVec4(0.46f, 0.36f, 0.15f, 1.0f));
          if (ImGui::Button(lbl, ImVec2(-1.0f, 28.0f))) {
            do_union_rooms(app, union_uids);
          }
          ImGui::PopStyleColor(3);
          ImGui::SeparatorText("Batch Progressive Section");
          ImGui::InputText("Section##batchsec", app.batch_reveal_section,
                           sizeof(app.batch_reveal_section));
          ImGui::InputInt("Stage##batchstg", &app.batch_reveal_order, 1, 1);
          if (app.batch_reveal_order < 0) app.batch_reveal_order = 0;
          if (ImGui::Button("Apply Section & Stage to Selected",
                            ImVec2(-1.0f, 0.0f))) {
            app.proj.push_undo();
            for (uint32_t ruid : union_uids) {
              EdRoom *rm = find_uid(app.proj.rooms, ruid);
              if (rm) {
                rm->reveal_section = app.batch_reveal_section;
                rm->reveal_order = app.batch_reveal_order;
              }
            }
            char msg[96];
            snprintf(msg, sizeof(msg),
                     "Updated progressive section on %d rooms",
                     (int)union_uids.size());
            ed_set_status(app, msg);
          }
          if (ImGui::SmallButton("Reveal All")) {
            app.proj.push_undo();
            for (uint32_t ruid : union_uids) {
              EdRoom *rm = find_uid(app.proj.rooms, ruid);
              if (rm) rm->initially_revealed = true;
            }
          }
          ImGui::SameLine();
          if (ImGui::SmallButton("Hide All")) {
            app.proj.push_undo();
            for (uint32_t ruid : union_uids) {
              EdRoom *rm = find_uid(app.proj.rooms, ruid);
              if (rm) rm->initially_revealed = false;
            }
          }
          ImGui::SameLine();
          if (ImGui::SmallButton("Outline All")) {
            app.proj.push_undo();
            for (uint32_t ruid : union_uids) {
              EdRoom *rm = find_uid(app.proj.rooms, ruid);
              if (rm) rm->initially_outlined = true;
            }
          }
          ImGui::Spacing();
        }
        uint32_t uid = app.selection.back();
        if (app.selection.size() > 1) {
          ImGui::TextDisabled("Selected: %d objects (primary: %s)",
                              (int)app.selection.size(),
                              app.proj.describe_uid(uid).c_str());
          std::vector<uint32_t> close_walls;
          collect_selected_floor_walls(app, close_walls);
          if (!close_walls.empty()) {
            if (ImGui::Button("Close Open Shape as Room (Shift+C)",
                              ImVec2(-1.0f, 0.0f))) {
              do_close_open_shape_as_room(app);
            }
          }
        }
        ui_inspector_properties(app, uid);
      }
      ImGui::EndChild();
      ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem("Outliner")) {
      app.right_tab = 1;
      ImGui::InputText("Filter", app.outliner_search, sizeof(app.outliner_search));
      ImGui::BeginChild("##outliner_scroll", ImVec2(0, 0), false,
                        ImGuiWindowFlags_AlwaysVerticalScrollbar);
      bool filter_active = app.outliner_search[0] != '\0';
      auto pick_row = [&](const char *label, uint32_t uid, int fl) {
        if (!contains_ci(label, app.outliner_search)) return;
        char lbl[256];
        snprintf(lbl, sizeof(lbl), "%s##out%u", label, (unsigned)uid);
        bool sel = is_selected(app, uid);
        if (ImGui::Selectable(lbl, sel,
                              ImGuiSelectableFlags_AllowDoubleClick)) {
          if (ImGui::GetIO().KeyShift) ed_ui_select_toggle(app, uid);
          else ed_ui_select_only(app, uid);
          if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            Vec2 p;
            if (app.proj.find_obj_pos(uid, &p)) ed_ui_center_on(app, p.x, p.y);
          }
        }
        (void)fl;
      };
      auto open_flag = [&](bool has_match) {
        return (filter_active && has_match) ? ImGuiTreeNodeFlags_DefaultOpen
                                            : ImGuiTreeNodeFlags_None;
      };
      auto any_floor = [&](auto pred) {
        bool any = false;
        if (!filter_active) return true;
        if (pred()) any = true;
        (void)any;
        return any;
      };
      (void)any_floor;
      // Rooms
      {
        int total = 0, match = 0;
        for (const auto &o : app.proj.rooms) {
          if (o.floor != app.cur_floor) continue;
          total++;
          std::string nm = o.label.empty() ? o.name : o.label;
          if (contains_ci(nm, app.outliner_search)) match++;
        }
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Rooms (%d)###or_rooms", total);
        if (ImGui::CollapsingHeader(hdr, ImGuiTreeNodeFlags_DefaultOpen | open_flag(match > 0))) {
          for (const auto &o : app.proj.rooms) {
            if (o.floor != app.cur_floor) continue;
            std::string nm = o.label.empty() ? o.name : o.label;
            pick_row(nm.c_str(), o.uid, o.floor);
          }
        }
      }
      // Walls
      {
        int total = 0, match = 0;
        for (const auto &o : app.proj.walls) {
          if (o.floor != app.cur_floor) continue;
          total++;
          if (contains_ci(app.proj.describe_uid(o.uid), app.outliner_search)) match++;
        }
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Walls (%d)###or_walls", total);
        if (ImGui::CollapsingHeader(hdr, open_flag(match > 0))) {
          for (const auto &o : app.proj.walls) {
            if (o.floor != app.cur_floor) continue;
            std::string nm = app.proj.describe_uid(o.uid);
            pick_row(nm.c_str(), o.uid, o.floor);
          }
        }
      }
      // Doors
      {
        int total = 0, match = 0;
        for (const auto &o : app.proj.doors) {
          if (o.floor != app.cur_floor) continue;
          total++;
          if (contains_ci(o.name, app.outliner_search)) match++;
        }
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Doors (%d)###or_doors", total);
        if (ImGui::CollapsingHeader(hdr, ImGuiTreeNodeFlags_DefaultOpen | open_flag(match > 0))) {
          for (const auto &o : app.proj.doors) {
            if (o.floor != app.cur_floor) continue;
            pick_row(o.name.c_str(), o.uid, o.floor);
          }
        }
      }
      // Windows
      {
        int total = 0, match = 0;
        for (const auto &o : app.proj.windows) {
          if (o.floor != app.cur_floor) continue;
          total++;
          if (contains_ci(app.proj.describe_uid(o.uid), app.outliner_search)) match++;
        }
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Windows (%d)###or_windows", total);
        if (ImGui::CollapsingHeader(hdr, open_flag(match > 0))) {
          for (const auto &o : app.proj.windows) {
            if (o.floor != app.cur_floor) continue;
            std::string nm = app.proj.describe_uid(o.uid);
            pick_row(nm.c_str(), o.uid, o.floor);
          }
        }
      }
      // Stairs
      {
        int total = 0, match = 0;
        for (const auto &o : app.proj.stairs) {
          if (o.floor != app.cur_floor) continue;
          total++;
          std::string nm = o.name.empty() ? ("Stair #" + std::to_string(o.uid)) : o.name;
          if (contains_ci(nm, app.outliner_search)) match++;
        }
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Stairs (%d)###or_stairs", total);
        if (ImGui::CollapsingHeader(hdr, open_flag(match > 0))) {
          for (const auto &o : app.proj.stairs) {
            if (o.floor != app.cur_floor) continue;
            std::string nm = o.name.empty() ? ("Stair #" + std::to_string(o.uid)) : o.name;
            pick_row(nm.c_str(), o.uid, o.floor);
          }
        }
      }
      // Portals
      {
        int total = 0, match = 0;
        for (const auto &o : app.proj.portals) {
          if (o.floor != app.cur_floor) continue;
          total++;
          if (contains_ci(app.proj.describe_uid(o.uid), app.outliner_search)) match++;
        }
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Portals (%d)###or_portals", total);
        if (ImGui::CollapsingHeader(hdr, open_flag(match > 0))) {
          for (const auto &o : app.proj.portals) {
            if (o.floor != app.cur_floor) continue;
            std::string nm = app.proj.describe_uid(o.uid);
            pick_row(nm.c_str(), o.uid, o.floor);
          }
        }
      }
      // Facilities
      {
        int total = 0, match = 0;
        for (const auto &o : app.proj.facilities) {
          if (o.floor != app.cur_floor) continue;
          total++;
          if (contains_ci(app.proj.describe_uid(o.uid), app.outliner_search)) match++;
        }
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Facilities (%d)###or_fac", total);
        if (ImGui::CollapsingHeader(hdr, open_flag(match > 0))) {
          for (const auto &o : app.proj.facilities) {
            if (o.floor != app.cur_floor) continue;
            std::string nm = app.proj.describe_uid(o.uid);
            pick_row(nm.c_str(), o.uid, o.floor);
          }
        }
      }
      // Containers
      {
        int total = 0, match = 0;
        for (const auto &o : app.proj.containers) {
          if (o.floor != app.cur_floor) continue;
          total++;
          if (contains_ci(app.proj.describe_uid(o.uid), app.outliner_search)) match++;
        }
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Containers (%d)###or_cont", total);
        if (ImGui::CollapsingHeader(hdr, open_flag(match > 0))) {
          for (const auto &o : app.proj.containers) {
            if (o.floor != app.cur_floor) continue;
            std::string nm = app.proj.describe_uid(o.uid);
            pick_row(nm.c_str(), o.uid, o.floor);
          }
        }
      }
      // Puzzles
      {
        int total = 0, match = 0;
        for (const auto &o : app.proj.puzzles) {
          if (o.floor != app.cur_floor) continue;
          total++;
          if (contains_ci(app.proj.describe_uid(o.uid), app.outliner_search)) match++;
        }
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Puzzles (%d)###or_puz", total);
        if (ImGui::CollapsingHeader(hdr, open_flag(match > 0))) {
          for (const auto &o : app.proj.puzzles) {
            if (o.floor != app.cur_floor) continue;
            std::string nm = app.proj.describe_uid(o.uid);
            pick_row(nm.c_str(), o.uid, o.floor);
          }
        }
      }
      // Items
      {
        int total = 0, match = 0;
        for (const auto &o : app.proj.items) {
          if (o.floor != app.cur_floor) continue;
          total++;
          if (contains_ci(app.proj.describe_uid(o.uid), app.outliner_search)) match++;
        }
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Items (%d)###or_items", total);
        if (ImGui::CollapsingHeader(hdr, open_flag(match > 0))) {
          for (const auto &o : app.proj.items) {
            if (o.floor != app.cur_floor) continue;
            const ItemDef *d = item_def((ItemId)o.item_id);
            char nm[160];
            snprintf(nm, sizeof(nm), "%s x%d", d && d->name ? d->name : "Item",
                     o.count);
            pick_row(nm, o.uid, o.floor);
          }
        }
      }
      // Files
      {
        int total = 0, match = 0;
        for (const auto &o : app.proj.files) {
          if (o.floor != app.cur_floor) continue;
          total++;
          std::string nm = o.title.empty() ? ("File #" + std::to_string(o.uid)) : o.title;
          if (contains_ci(nm, app.outliner_search)) match++;
        }
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Files (%d)###or_files", total);
        if (ImGui::CollapsingHeader(hdr, open_flag(match > 0))) {
          for (const auto &o : app.proj.files) {
            if (o.floor != app.cur_floor) continue;
            std::string nm = o.title.empty() ? ("File #" + std::to_string(o.uid)) : o.title;
            pick_row(nm.c_str(), o.uid, o.floor);
          }
        }
      }
      // Links
      {
        int count = 0;
        for (const auto &l : app.proj.links) {
          int ff = -1, ft = -1;
          app.proj.find_obj_floor(l.from_uid, &ff);
          app.proj.find_obj_floor(l.to_uid, &ft);
          if (ff == app.cur_floor || ft == app.cur_floor) count++;
        }
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "Links (%d)###or_links", count);
        if (ImGui::CollapsingHeader(hdr, open_flag(filter_active))) {
          for (const auto &l : app.proj.links) {
            int ff = -1, ft = -1;
            app.proj.find_obj_floor(l.from_uid, &ff);
            app.proj.find_obj_floor(l.to_uid, &ft);
            if (ff != app.cur_floor && ft != app.cur_floor) continue;
            std::string txt = std::string("[") + link_kind_name(l.kind) +
                              "] " + app.proj.describe_uid(l.from_uid) +
                              " -> " + app.proj.describe_uid(l.to_uid);
            if (!contains_ci(txt, app.outliner_search)) continue;
            char lbl[320];
            snprintf(lbl, sizeof(lbl), "%s##lnk%u", txt.c_str(), (unsigned)l.uid);
            if (ImGui::Selectable(lbl, false,
                                  ImGuiSelectableFlags_AllowDoubleClick)) {
              int target_floor = (ff == app.cur_floor) ? ff : ft;
              if (target_floor >= 0) ed_switch_cur_floor(app, target_floor);
              ed_ui_select_only(app, l.from_uid);
              if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                Vec2 p;
                if (app.proj.find_obj_pos(l.from_uid, &p)) {
                  ed_ui_center_on(app, p.x, p.y);
                }
              }
            }
          }
        }
      }
      // Player start row
      {
        const EdPlayerStart &ps = app.proj.player_start;
        if (ps.floor == app.cur_floor) {
          if (ImGui::Selectable("Player Start",
                                is_selected(app, ED_UID_PLAYER_START),
                                ImGuiSelectableFlags_AllowDoubleClick)) {
            ed_ui_select_only(app, ED_UID_PLAYER_START);
            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
              ed_ui_center_on(app, ps.x, ps.y);
            }
          }
        }
      }
      ImGui::EndChild();
      ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
  }
  ImGui::End();
}

/* ------------------------------------------------------------------ */
/* Toolbar / menus / status / modal                                    */
/* ------------------------------------------------------------------ */

static void ui_menu_bar(EdApp &app, float *out_height) {
  if (ImGui::BeginMainMenuBar()) {
    if (ImGui::BeginMenu("File")) {
      if (ImGui::MenuItem("New Project", "Ctrl+N")) {
        ed_init_default_project(app.proj);
        cancel_drafts(app);
        app.selection.clear();
        app.cur_floor = 1;
        app.cam_x = 2650.0f; app.cam_y = 1100.0f; app.zoom = 0.5f;
      }
      if (ImGui::MenuItem("Open JSON...", "Ctrl+O")) {
        app.modal = 1;
        if (app.modal_path[0] == '\0') snprintf(app.modal_path, sizeof(app.modal_path), "%s", "map.json");
      }
      if (ImGui::MenuItem("Save", "Ctrl+S")) {
        if (app.proj.current_path.empty()) {
          app.modal = 2;
          snprintf(app.modal_path, sizeof(app.modal_path), "%s", "map.json");
        } else {
          ed_save_json(app.proj, app.proj.current_path.c_str());
        }
      }
      if (ImGui::MenuItem("Save As...")) {
        app.modal = 2;
        snprintf(app.modal_path, sizeof(app.modal_path), "%s",
                 app.proj.current_path.empty() ? "map.json"
                                               : app.proj.current_path.c_str());
      }
      ImGui::Separator();
      if (ImGui::MenuItem("Playtest Level [F5]")) {
        launch_playtest(app, app.playtest_windowed);
      }
      if (ImGui::MenuItem("Windowed Playtest", nullptr,
                          &app.playtest_windowed)) {
      }
      if (ImGui::MenuItem("Publish as Default Game Level (assets/custom_level.json)")) {
        if (ed_save_json(app.proj, "assets/custom_level.json")) {
          ed_set_status(app,
                        "Published to assets/custom_level.json — run 'make run' to play");
        } else {
          ed_set_status(app, "Failed to publish assets/custom_level.json");
        }
      }
      bool has_default = access("assets/custom_level.json", F_OK) == 0;
      if (ImGui::MenuItem("Remove Default Custom Level", nullptr, false,
                          has_default)) {
        if (remove("assets/custom_level.json") == 0) {
          ed_set_status(app,
                        "Removed assets/custom_level.json — built-in campaign restored.");
        } else {
          ed_set_status(app, "Failed to remove assets/custom_level.json");
        }
      }
      ImGui::Separator();
      if (ImGui::MenuItem("Import Current RE2R Game World")) {
        ed_import_game_world(app.proj);
        cancel_drafts(app);
        app.selection.clear();
        app.cur_floor = 1;
        app.cam_x = 2650.0f; app.cam_y = 1100.0f; app.zoom = 0.5f;
      }
      if (ImGui::MenuItem("Export C Header...")) {
        app.modal = 3;
        snprintf(app.modal_path, sizeof(app.modal_path), "%s", "editor_export.h");
      }
      ImGui::Separator();
      if (ImGui::MenuItem("Quit")) {
        app.quit_requested = true;
      }
      ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit")) {
      if (ImGui::MenuItem("Undo", "Ctrl+Z", false, !app.proj.undo_stack.empty())) {
        if (app.proj.undo()) {
          prune_selection(app);
          cancel_drafts(app);
        }
      }
      if (ImGui::MenuItem("Redo", "Ctrl+Y", false, !app.proj.redo_stack.empty())) {
        if (app.proj.redo()) {
          prune_selection(app);
          cancel_drafts(app);
        }
      }
      ImGui::Separator();
      if (ImGui::MenuItem("Duplicate Selected", "Ctrl+D", false, !app.selection.empty())) {
        duplicate_selected(app);
      }
      std::vector<uint32_t> union_uids;
      collect_selected_floor_rooms(app, union_uids);
      if (ImGui::MenuItem("Union Selected Rooms [U]", nullptr, false,
                          union_uids.size() >= 2)) {
        do_union_rooms(app, union_uids);
      }
      if (ImGui::MenuItem("Detect Rooms from Walls")) {
        app.proj.push_undo();
        EdWallRoomSyncStats stats;
        EdWallRoomDefaults defs = wall_room_defaults(app);
        ed_sync_wall_rooms(app.proj, app.cur_floor, defs, &stats, nullptr);
        prune_selection(app);
        char msg[160];
        snprintf(msg, sizeof(msg),
                 "Detect Rooms from Walls: %d created, %d updated, %d removed",
                 stats.created, stats.updated, stats.removed);
        ed_set_status(app, msg);
      }
      {
        std::vector<uint32_t> close_walls;
        collect_selected_floor_walls(app, close_walls);
        if (ImGui::MenuItem("Close Open Shape as Room", "Shift+C", false,
                            !close_walls.empty())) {
          do_close_open_shape_as_room(app);
        }
      }
      if (ImGui::MenuItem("Delete Selected", "Del", false, !app.selection.empty())) {
        bool touches_walls = selection_touches_walls_or_doors(app);
        app.proj.push_undo();
        for (uint32_t uid : app.selection) app.proj.delete_uid(uid);
        app.selection.clear();
        cancel_drafts(app);
        if (app.auto_wall_rooms && touches_walls) {
          std::vector<uint32_t> touched;
          sync_wall_rooms_for_floor(app, app.cur_floor, nullptr, &touched);
        }
      }
      if (ImGui::MenuItem("Select All", "Ctrl+A")) {
        app.selection.clear();
        for (const auto &o : app.proj.rooms) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
        for (const auto &o : app.proj.walls) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
        for (const auto &o : app.proj.doors) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
        for (const auto &o : app.proj.windows) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
        for (const auto &o : app.proj.stairs) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
        for (const auto &o : app.proj.portals) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
        for (const auto &o : app.proj.facilities) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
        for (const auto &o : app.proj.containers) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
        for (const auto &o : app.proj.puzzles) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
        for (const auto &o : app.proj.items) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
        for (const auto &o : app.proj.files) if (o.floor == app.cur_floor) app.selection.push_back(o.uid);
      }
      if (ImGui::MenuItem("Deselect", "Esc", false, !app.selection.empty())) {
        app.selection.clear();
        cancel_drafts(app);
      }
      ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("View")) {
      EdFloor *fl = ed_floor_by_index(app.proj, app.cur_floor);
      bool ref_vis = fl ? fl->ref_visible : false;
      if (ImGui::MenuItem("Toggle Reference Image", "B", &ref_vis)) {
        if (fl) fl->ref_visible = !fl->ref_visible;
      }
      if (ImGui::MenuItem("Preview Mode", "P", app.preview_mode)) {
        app.preview_mode = !app.preview_mode;
        if (app.preview_mode) cancel_drafts(app);
      }
      if (ImGui::MenuItem("Toggle Links", "K", &app.show_links)) {
      }
      if (ImGui::MenuItem("Toggle Grid", "#", &app.show_grid)) {
      }
      if (ImGui::MenuItem("Guides", nullptr, &app.snap_guides)) {
      }
      {
        bool onion_on = app.onion_enabled;
        if (ImGui::MenuItem("Onion Skin [O]", nullptr, &onion_on)) {
          ed_onion_set_enabled(app, onion_on);
        }
      }
      ImGui::MenuItem("Snap to Onion Floor", nullptr, &app.onion_snap);
      ImGui::MenuItem("Draw Onion On Top", nullptr, &app.onion_on_top);
      ImGui::MenuItem("Progressive Sections Overlay", "M",
                      &app.show_reveal_sections);
      if (ImGui::MenuItem("Toggle Room Labels", nullptr, &app.show_room_labels)) {
      }
      if (ImGui::BeginMenu("Room Color Preview")) {
        if (ImGui::MenuItem("Auto", nullptr, app.room_color_preview == 0)) app.room_color_preview = 0;
        if (ImGui::MenuItem("Force Blue", nullptr, app.room_color_preview == 1)) app.room_color_preview = 1;
        if (ImGui::MenuItem("Force Red", nullptr, app.room_color_preview == 2)) app.room_color_preview = 2;
        ImGui::EndMenu();
      }
      ImGui::Separator();
      if (ImGui::MenuItem("Reset Camera", "Home")) {
        app.cam_x = 2650.0f; app.cam_y = 1100.0f; app.zoom = 0.5f;
      }
      ImGui::EndMenu();
    }
    ImVec2 ws = ImGui::GetWindowSize();
    if (out_height) *out_height = ws.y;
    ImGui::EndMainMenuBar();
  }
}

static void ui_toolbar(EdApp &app, float menu_h, float fb_w) {
  ImGui::SetNextWindowPos(ImVec2(0.0f, menu_h), 0);
  ImGui::SetNextWindowSize(ImVec2((float)fb_w, 46.0f), 0);
  ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar |
                           ImGuiWindowFlags_NoResize |
                           ImGuiWindowFlags_NoMove |
                           ImGuiWindowFlags_NoCollapse |
                           ImGuiWindowFlags_NoScrollbar |
                           ImGuiWindowFlags_NoSavedSettings |
                           ImGuiWindowFlags_NoBringToFrontOnFocus;
  ImGui::Begin("##toolbar", nullptr, flags);
  ImGui::BeginChild("##toolbar_row", ImVec2(0, 0), false,
                    ImGuiWindowFlags_NoScrollbar |
                    ImGuiWindowFlags_NoScrollWithMouse);
  ImGui::SetCursorPosY(8.0f);
  ImGui::TextUnformatted("Area:");
  ImGui::SameLine(0.0f, 4.0f);
  {
    const EdFloor *curfl = ed_floor_by_index(app.proj, app.cur_floor);
    bool rpd_area = curfl && curfl->area == 0;
    if (rpd_area) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.34f, 0.39f, 1.0f));
    if (ImGui::Button("Police", ImVec2(0.0f, 24.0f))) {
      int target = -1;
      for (int i = 0; i < (int)app.proj.floors.size(); i++) {
        if (app.proj.floors[(size_t)i].area == 0 &&
            app.proj.floors[(size_t)i].name == "1F") {
          target = i;
          break;
        }
      }
      if (target < 0) {
        for (int i = 0; i < (int)app.proj.floors.size(); i++) {
          if (app.proj.floors[(size_t)i].area == 0) { target = i; break; }
        }
      }
      if (target >= 0) { ed_switch_cur_floor(app, target); cancel_drafts(app); }
    }
    if (rpd_area) ImGui::PopStyleColor();
    ImGui::SameLine(0.0f, 2.0f);
    if (!rpd_area && curfl) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.34f, 0.39f, 1.0f));
    if (ImGui::Button("UG Facility", ImVec2(0.0f, 24.0f))) {
      int target = -1;
      for (int i = 0; i < (int)app.proj.floors.size(); i++) {
        if (app.proj.floors[(size_t)i].area == 1) { target = i; break; }
      }
      if (target >= 0) { ed_switch_cur_floor(app, target); cancel_drafts(app); }
    }
    if (!rpd_area && curfl) ImGui::PopStyleColor();
  }
  ImGui::SameLine(0.0f, 12.0f);
  ImGui::TextUnformatted("Floors:");
  ImGui::SameLine();
  int nfloors = (int)app.proj.floors.size();
  for (int i = 0; i < nfloors; i++) {
    const EdFloor &fl = app.proj.floors[(size_t)i];
    const char *nm = fl.name.c_str();
    char short_nm[24];
    if (fl.name == "UG Lower") { snprintf(short_nm, sizeof(short_nm), "%s", "UG Low"); nm = short_nm; }
    else if (fl.name == "UG Middle") { snprintf(short_nm, sizeof(short_nm), "%s", "UG Mid"); nm = short_nm; }
    else if (fl.name == "UG Upper") { snprintf(short_nm, sizeof(short_nm), "%s", "UG Up"); nm = short_nm; }
    char lbl[64];
    snprintf(lbl, sizeof(lbl), "%s##fl%d", nm, i);
    bool active = (app.cur_floor == i);
    if (active) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.34f, 0.39f, 1.0f));
    if (ImGui::Button(lbl, ImVec2(0.0f, 24.0f))) {
      if (app.cur_floor != i) {
        ed_switch_cur_floor(app, i);
        cancel_drafts(app);
      }
    }
    if (active) ImGui::PopStyleColor();
    if (i + 1 < nfloors) ImGui::SameLine(0.0f, 2.0f);
  }
  ImGui::SameLine(0.0f, 4.0f);
  if (ImGui::Button("+##addfloor", ImVec2(0.0f, 24.0f))) {
    app.proj.push_undo();
    EdFloor nf;
    nf.id = (int)app.proj.floors.size();
    nf.name = "Floor " + std::to_string(nf.id);
    nf.area = 0;
    nf.world_scale = 2.75f;
    nf.ref_visible = false;
    nf.ref_opacity = 0.45f;
    nf.ref_x = 0.0f; nf.ref_y = 0.0f; nf.ref_scale = 1.0f;
    app.proj.floors.push_back(nf);
    ed_switch_cur_floor(app, (int)app.proj.floors.size() - 1);
    cancel_drafts(app);
  }
  ImGui::SameLine(0.0f, 14.0f);
  EdFloor *fl = ed_floor_by_index(app.proj, app.cur_floor);
  if (fl) {
    char reflbl[48];
    snprintf(reflbl, sizeof(reflbl), "[B] Ref: %s", fl->ref_visible ? "ON" : "OFF");
    if (ImGui::Button(reflbl, ImVec2(0.0f, 24.0f))) fl->ref_visible = !fl->ref_visible;
    ImGui::SameLine(0.0f, 4.0f);
    ImGui::SetNextItemWidth(90.0f);
    ImGui::SliderFloat("##refop", &fl->ref_opacity, 0.0f, 1.0f, "op %.2f");
  }
  ImGui::SameLine(0.0f, 12.0f);
  ImGui::Checkbox("Grid", &app.snap_grid);
  ImGui::SameLine(0.0f, 4.0f);
  ImGui::Checkbox("Vertex", &app.snap_vertex);
  ImGui::SameLine(0.0f, 4.0f);
  ImGui::Checkbox("Ortho 90/45", &app.snap_ortho);
  ImGui::SameLine(0.0f, 4.0f);
  ImGui::Checkbox("Guides", &app.snap_guides);
  ImGui::SameLine(0.0f, 8.0f);
  {
    std::string onion_short = floor_short_name(app.proj, app.onion_floor);
    char onion_lbl[64];
    if (app.onion_enabled) {
      snprintf(onion_lbl, sizeof(onion_lbl), "[O] Onion: %s",
               onion_short.c_str());
    } else {
      snprintf(onion_lbl, sizeof(onion_lbl), "[O] Onion: OFF");
    }
    if (app.onion_enabled) {
      ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.10f, 0.42f, 0.48f, 1.0f));
      ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                            ImVec4(0.14f, 0.52f, 0.58f, 1.0f));
      ImGui::PushStyleColor(ImGuiCol_ButtonActive,
                            ImVec4(0.08f, 0.34f, 0.40f, 1.0f));
    }
    if (ImGui::Button(onion_lbl, ImVec2(0.0f, 24.0f))) {
      ed_onion_set_enabled(app, !app.onion_enabled);
    }
    if (app.onion_enabled) ImGui::PopStyleColor(3);
    ImGui::SameLine(0.0f, 4.0f);
    ImGui::SetNextItemWidth(62.0f);
    std::string onion_preview = floor_short_name(app.proj, app.onion_floor);
    if (ImGui::BeginCombo("##onionfl", onion_preview.c_str())) {
      for (int i = 0; i < nfloors; i++) {
        std::string sf = floor_short_name(app.proj, i);
        char lbl[96];
        snprintf(lbl, sizeof(lbl), "%s##onionfl%d", sf.c_str(), i);
        bool sel = (app.onion_floor == i);
        if (ImGui::Selectable(lbl, sel)) {
          if (app.onion_floor != i) {
            app.onion_floor = i;
            if (app.onion_floor != app.cur_floor) app.onion_enabled = true;
          }
        }
        if (sel) ImGui::SetItemDefaultFocus();
      }
      ImGui::EndCombo();
    }
  }
  ImGui::SameLine(0.0f, 8.0f);
  static const float sizes[4] = { 2.0f, 4.0f, 8.0f, 16.0f };
  int gsel = 0;
  for (int i = 0; i < 4; i++) if (std::fabs(app.grid_size - sizes[i]) < 0.01f) gsel = i;
  ImGui::SetNextItemWidth(58.0f);
  if (ImGui::BeginCombo("##gridsize", (std::to_string((int)sizes[gsel]) + " px").c_str())) {
    for (int i = 0; i < 4; i++) {
      char lbl[24];
      snprintf(lbl, sizeof(lbl), "%d px", (int)sizes[i]);
      if (ImGui::Selectable(lbl, gsel == i)) app.grid_size = sizes[i];
    }
    ImGui::EndCombo();
  }
  ImGui::SameLine(0.0f, 12.0f);
  bool prev = app.preview_mode;
  if (ImGui::Checkbox("Preview [P]", &prev)) {
    app.preview_mode = prev;
    if (app.preview_mode) cancel_drafts(app);
  }
  ImGui::SameLine(0.0f, 8.0f);
  ImGui::Checkbox("Links [K]", &app.show_links);
  ImGui::SameLine(0.0f, 6.0f);
  if (app.show_reveal_sections) {
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.10f, 0.44f, 0.30f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                          ImVec4(0.14f, 0.54f, 0.38f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,
                          ImVec4(0.08f, 0.36f, 0.24f, 1.0f));
  }
  if (ImGui::Button("Sections [M]", ImVec2(0.0f, 24.0f))) {
    app.show_reveal_sections = !app.show_reveal_sections;
  }
  if (app.show_reveal_sections) ImGui::PopStyleColor(3);
  ImGui::SameLine(0.0f, 10.0f);
  ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.40f, 0.22f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                        ImVec4(0.20f, 0.50f, 0.27f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive,
                        ImVec4(0.12f, 0.34f, 0.18f, 1.0f));
  if (ImGui::Button("Play [F5]", ImVec2(0.0f, 24.0f))) {
    launch_playtest(app, app.playtest_windowed);
  }
  ImGui::PopStyleColor(3);
  ImGui::EndChild();
  ImGui::End();
}

static void ui_status_bar(EdApp &app, float fb_w, float fb_h) {
  const float h = 26.0f;
  ImGui::SetNextWindowPos(ImVec2(0.0f, fb_h - h), 0);
  ImGui::SetNextWindowSize(ImVec2((float)fb_w, h), 0);
  ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar |
                           ImGuiWindowFlags_NoResize |
                           ImGuiWindowFlags_NoMove |
                           ImGuiWindowFlags_NoCollapse |
                           ImGuiWindowFlags_NoScrollbar |
                           ImGuiWindowFlags_NoSavedSettings |
                           ImGuiWindowFlags_NoBringToFrontOnFocus;
  ImGui::Begin("##statusbar", nullptr, flags);
  ImGui::SetCursorPosY(4.0f);
  int nr = 0, nd = 0, ns = 0, ni = 0, nw = 0;
  for (const auto &o : app.proj.rooms) if (o.floor == app.cur_floor) nr++;
  for (const auto &o : app.proj.doors) if (o.floor == app.cur_floor) nd++;
  for (const auto &o : app.proj.stairs) if (o.floor == app.cur_floor) ns++;
  for (const auto &o : app.proj.items) if (o.floor == app.cur_floor) ni++;
  for (const auto &o : app.proj.walls) if (o.floor == app.cur_floor) nw++;
  const char *short_hint = tool_short_hint(app.tool);
  if (app.tool == TOOL_ROOM_POLY) {
    if (app.draft_awaiting_ctrl) {
      short_hint = "click curve bulge [C] toggle";
    } else if (app.draft_curve_mode) {
      short_hint = "click endpoint, then bulge. [C] toggle";
    }
  }
  char buf[512];
  snprintf(buf, sizeof(buf),
           "4K Cursor: (%.0f, %.0f)   Zoom: %.0f%%   Tool: %s (%s)   Undo: %d   "
           "Floor %d: Rooms %d Walls %d Doors %d Stairs %d Items %d Links %d",
           app.cursor_world_x, app.cursor_world_y, app.zoom * 100.0f,
           tool_name(app.tool), short_hint,
           (int)app.proj.undo_stack.size(),
           app.cur_floor, nr, nw, nd, ns, ni, (int)app.proj.links.size());
  ImGui::TextUnformatted(buf);
  if (app.status_msg_timer > 0.0f && app.status_msg[0] != '\0') {
    ImVec2 ts = ImGui::CalcTextSize(app.status_msg);
    float tx = (float)fb_w - ts.x - 14.0f;
    float fade = app.status_msg_timer < 0.5f ? app.status_msg_timer / 0.5f
                                             : 1.0f;
    ImGui::SetCursorPos(ImVec2(tx, 4.0f));
    ImGui::PushStyleColor(ImGuiCol_Text,
                          ImVec4(0.62f, 0.86f, 0.66f, 0.95f * fade));
    ImGui::TextUnformatted(app.status_msg);
    ImGui::PopStyleColor();
  }
  ImGui::End();
}

static void ui_modal(EdApp &app) {
  static int last_modal = 0;
  static bool had_error = false;
  if (app.modal != 0 && app.modal != last_modal) {
    ImGui::OpenPopup("##ed_path_modal");
    had_error = false;
  }
  last_modal = app.modal;
  if (ImGui::BeginPopupModal("##ed_path_modal", nullptr,
                             ImGuiWindowFlags_AlwaysAutoResize)) {
    const char *title = app.modal == 1 ? "Open Project JSON"
                       : app.modal == 2 ? "Save Project JSON"
                                        : "Export C Header";
    ImGui::TextUnformatted(title);
    ImGui::Separator();
    ImGui::SetNextItemWidth(560.0f);
    ImGui::InputText("##modalpath", app.modal_path, sizeof(app.modal_path));
    if (had_error) {
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.35f, 0.30f, 1.0f));
      ImGui::TextUnformatted("Operation failed. Check the path and try again.");
      ImGui::PopStyleColor();
    }
    bool enter = ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
                 ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
    if (ImGui::Button("OK", ImVec2(120.0f, 0.0f)) || enter) {
      bool ok = false;
      int modal = app.modal;
      if (modal == 1) {
        ok = ed_load_json(app.proj, app.modal_path);
        if (ok) {
          cancel_drafts(app);
          app.selection.clear();
          if (app.cur_floor < 0 || app.cur_floor >= (int)app.proj.floors.size()) {
            app.cur_floor = app.proj.floors.empty() ? 0 : 1;
            if (app.cur_floor >= (int)app.proj.floors.size()) app.cur_floor = 0;
          }
        }
      } else if (modal == 2) {
        ok = ed_save_json(app.proj, app.modal_path);
        if (ok) app.proj.current_path = app.modal_path;
      } else if (modal == 3) {
        ok = ed_export_c_header(app.proj, app.modal_path);
      }
      if (ok) {
        app.modal = 0;
        last_modal = 0;
        ImGui::CloseCurrentPopup();
      } else {
        had_error = true;
      }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f)) ||
        ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
      app.modal = 0;
      last_modal = 0;
      ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
  }
}

/* ------------------------------------------------------------------ */
/* Init / frame                                                        */
/* ------------------------------------------------------------------ */

void ed_ui_init(EdApp &app) {
  ImGui::StyleColorsDark();
  ImGuiStyle &st = ImGui::GetStyle();
  st.WindowRounding = 0.0f;
  st.ChildRounding = 3.0f;
  st.FrameRounding = 3.0f;
  st.GrabRounding = 2.0f;
  st.PopupRounding = 4.0f;
  st.ScrollbarRounding = 2.0f;
  st.TabRounding = 2.0f;
  st.WindowPadding = ImVec2(8.0f, 8.0f);
  st.FramePadding = ImVec2(6.0f, 4.0f);
  st.ItemSpacing = ImVec2(6.0f, 5.0f);
  st.WindowBorderSize = 1.0f;
  st.ChildBorderSize = 1.0f;
  st.FrameBorderSize = 1.0f;
  st.SeparatorTextBorderSize = 1.0f;
  ImVec4 *c = st.Colors;
  c[ImGuiCol_Text] = ImVec4(0.91f, 0.90f, 0.85f, 1.00f);
  c[ImGuiCol_TextDisabled] = ImVec4(0.46f, 0.47f, 0.45f, 1.00f);
  c[ImGuiCol_WindowBg] = ImVec4(0.055f, 0.060f, 0.064f, 0.985f);
  c[ImGuiCol_ChildBg] = ImVec4(0.045f, 0.050f, 0.054f, 0.96f);
  c[ImGuiCol_PopupBg] = ImVec4(0.060f, 0.066f, 0.070f, 0.99f);
  c[ImGuiCol_Border] = ImVec4(0.16f, 0.18f, 0.19f, 0.95f);
  c[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
  c[ImGuiCol_FrameBg] = ImVec4(0.10f, 0.11f, 0.12f, 1.00f);
  c[ImGuiCol_FrameBgHovered] = ImVec4(0.14f, 0.16f, 0.18f, 1.00f);
  c[ImGuiCol_FrameBgActive] = ImVec4(0.18f, 0.21f, 0.23f, 1.00f);
  c[ImGuiCol_TitleBg] = ImVec4(0.06f, 0.07f, 0.075f, 1.0f);
  c[ImGuiCol_TitleBgActive] = ImVec4(0.08f, 0.09f, 0.10f, 1.0f);
  c[ImGuiCol_MenuBarBg] = ImVec4(0.045f, 0.050f, 0.054f, 1.0f);
  c[ImGuiCol_ScrollbarBg] = ImVec4(0.03f, 0.035f, 0.038f, 1.0f);
  c[ImGuiCol_ScrollbarGrab] = ImVec4(0.20f, 0.22f, 0.23f, 1.0f);
  c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.27f, 0.30f, 0.32f, 1.0f);
  c[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.32f, 0.36f, 0.39f, 1.0f);
  c[ImGuiCol_CheckMark] = ImVec4(0.80f, 0.82f, 0.76f, 1.0f);
  c[ImGuiCol_SliderGrab] = ImVec4(0.45f, 0.66f, 0.72f, 1.0f);
  c[ImGuiCol_SliderGrabActive] = ImVec4(0.55f, 0.78f, 0.84f, 1.0f);
  c[ImGuiCol_Button] = ImVec4(0.11f, 0.12f, 0.13f, 1.0f);
  c[ImGuiCol_ButtonHovered] = ImVec4(0.17f, 0.21f, 0.24f, 1.0f);
  c[ImGuiCol_ButtonActive] = ImVec4(0.22f, 0.31f, 0.36f, 1.0f);
  c[ImGuiCol_Header] = ImVec4(0.16f, 0.25f, 0.29f, 1.0f);
  c[ImGuiCol_HeaderHovered] = ImVec4(0.21f, 0.33f, 0.38f, 1.0f);
  c[ImGuiCol_HeaderActive] = ImVec4(0.25f, 0.39f, 0.45f, 1.0f);
  c[ImGuiCol_Separator] = ImVec4(0.18f, 0.20f, 0.21f, 1.0f);
  c[ImGuiCol_SeparatorHovered] = ImVec4(0.28f, 0.36f, 0.40f, 1.0f);
  c[ImGuiCol_SeparatorActive] = ImVec4(0.34f, 0.46f, 0.51f, 1.0f);
  c[ImGuiCol_Tab] = ImVec4(0.08f, 0.09f, 0.10f, 1.0f);
  c[ImGuiCol_TabHovered] = ImVec4(0.18f, 0.26f, 0.30f, 1.0f);
  c[ImGuiCol_TabSelected] = ImVec4(0.16f, 0.25f, 0.29f, 1.0f);
  c[ImGuiCol_TableHeaderBg] = ImVec4(0.09f, 0.10f, 0.11f, 1.0f);
  c[ImGuiCol_TableBorderStrong] = ImVec4(0.15f, 0.17f, 0.18f, 1.0f);
  c[ImGuiCol_TableBorderLight] = ImVec4(0.10f, 0.11f, 0.12f, 1.0f);

  ImGuiIO &io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  const char *reg_paths[] = {
    "assets/fonts/NotoSans-Condensed.ttf",
    "/usr/share/fonts/google-noto/NotoSans-Condensed.ttf",
    "/home/dylan/repos/ink-ribbon/assets/fonts/NotoSans-Condensed.ttf",
    nullptr
  };
  const char *bold_paths[] = {
    "assets/fonts/NotoSans-CondensedSemiBold.ttf",
    "/usr/share/fonts/google-noto/NotoSans-CondensedSemiBold.ttf",
    "/home/dylan/repos/ink-ribbon/assets/fonts/NotoSans-CondensedSemiBold.ttf",
    nullptr
  };
  ImFont *ui_font = nullptr;
  for (int i = 0; reg_paths[i]; i++) {
    ui_font = io.Fonts->AddFontFromFileTTF(reg_paths[i], 17.0f);
    if (ui_font) break;
  }
  if (!ui_font) ui_font = io.Fonts->AddFontDefault();
  ImFont *label_font = nullptr;
  for (int i = 0; bold_paths[i]; i++) {
    label_font = io.Fonts->AddFontFromFileTTF(bold_paths[i], 22.0f);
    if (label_font) break;
  }
  if (!label_font) label_font = ui_font;
  app.ui_font = ui_font;
  app.label_font = label_font;
  io.FontDefault = ui_font;
  st.FontSizeBase = 17.0f;

  app.cam_x = 2650.0f;
  app.cam_y = 1100.0f;
  app.zoom = 0.5f;
  app.cur_floor = 1;
}

void ed_ui_frame(EdApp &app, int fb_w, int fb_h, float dt) {
  if (app.proj.floors.empty()) {
    ed_init_default_project(app.proj);
  }
  if (app.cur_floor < 0 || app.cur_floor >= (int)app.proj.floors.size()) {
    app.cur_floor = 0;
  }
  ImGuiIO &io = ImGui::GetIO();
  if (app.playtest_pid > 0) {
    int st = 0;
    pid_t r = waitpid(app.playtest_pid, &st, WNOHANG);
    if (r == app.playtest_pid) {
      app.playtest_pid = -1;
    }
  }
  if (app.status_msg_timer > 0.0f) {
    app.status_msg_timer -= dt;
    if (app.status_msg_timer < 0.0f) {
      app.status_msg_timer = 0.0f;
    }
  }
  app.editing_inspector = false;
  EdSnapshot pre_frame = app.proj.snapshot();

  if (app.preview_mode) {
    process_hotkeys(app);
    app.canvas.x = 0.0f;
    app.canvas.y = 0.0f;
    app.canvas.w = (float)fb_w;
    app.canvas.h = (float)fb_h;
    update_canvas_and_input(app, fb_w, fb_h, false, dt);
    ed_render_build_drawlist(app);
    if (app.editing_inspector) {
      // not expected in preview
    }
    return;
  }

  float menu_h = 24.0f;
  ui_menu_bar(app, &menu_h);
  ui_toolbar(app, menu_h, (float)fb_w);
  const float toolbar_h = 46.0f;
  const float left_w = 210.0f;
  const float right_w = 330.0f;
  const float status_h = 26.0f;
  float mid_y = menu_h + toolbar_h;
  float mid_h = (float)fb_h - mid_y - status_h;
  if (mid_h < 40.0f) mid_h = 40.0f;
  app.canvas.x = left_w;
  app.canvas.y = mid_y;
  app.canvas.w = std::max(1.0f, (float)fb_w - left_w - right_w);
  app.canvas.h = std::max(1.0f, mid_h);

  // Left palette docked below toolbar.
  ImGui::SetNextWindowPos(ImVec2(0.0f, mid_y), 0);
  ImGui::SetNextWindowSize(ImVec2(left_w, mid_h), 0);
  {
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar |
                             ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoCollapse |
                             ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("##tool_palette", nullptr, flags);
    ImGui::BeginChild("##tool_scroll", ImVec2(0.0f, 0.0f), false,
                      ImGuiWindowFlags_AlwaysVerticalScrollbar);
    for (int i = 0; i < TOOL_COUNT; i++) {
      EdTool t = (EdTool)i;
      char lbl[96];
      if (t == TOOL_PLAYER_START) {
        snprintf(lbl, sizeof(lbl), "%s [Shift+P]", tool_name(t));
      } else {
        snprintf(lbl, sizeof(lbl), "%s  [%s]", tool_name(t), tool_hotkey(t));
      }
      bool active = (app.tool == t);
      if (active) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.34f, 0.39f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.40f, 0.46f, 1.0f));
      }
      if (ImGui::Button(lbl, ImVec2(-1.0f, 25.0f))) {
        set_tool(app, t);
      }
      if (active) ImGui::PopStyleColor(2);
    }
    ImGui::Spacing();
    ui_tool_options(app);
    ImGui::EndChild();
    ImGui::End();
  }

  ui_right_panel(app, (float)fb_w - right_w, mid_y, right_w, mid_h);
  ui_status_bar(app, (float)fb_w, (float)fb_h);
  ui_modal(app);

  process_hotkeys(app);

  bool modal_open = app.modal != 0 ||
                    ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId |
                                               ImGuiPopupFlags_AnyPopupLevel);
  update_canvas_and_input(app, fb_w, fb_h, modal_open, dt);
  ed_render_build_drawlist(app);

  // Inspector undo recording: push the pre-frame snapshot once per active
  // widget interaction.
  bool active = ImGui::IsAnyItemActive();
  if (app.editing_inspector) {
    if (app.used_undo_active_id == 0) {
      app.proj.undo_stack.push_back(pre_frame);
      if (app.proj.undo_stack.size() > 64) {
        app.proj.undo_stack.erase(app.proj.undo_stack.begin());
      }
      app.proj.redo_stack.clear();
      app.used_undo_active_id = 1;
    }
  }
  if (!active) app.used_undo_active_id = 0;
  (void)io;
}
