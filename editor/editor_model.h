#ifndef IR_EDITOR_MODEL_H
#define IR_EDITOR_MODEL_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

extern "C" {
#include "world.h"
}

static constexpr float ED_DEFAULT_STAIR_STEP_SIZE = 7.0f; /* Measured Capcom 4K tread spacing */
static constexpr float ED_DEFAULT_ROOM_LABEL_SIZE = 15.0f;
static constexpr float ED_DEFAULT_DOOR_WIDTH      = 23.0f; /* Measured Capcom 4K single door */
static constexpr float ED_DEFAULT_DOOR_THICKNESS  = 8.0f;  /* Measured Capcom 4K door bar */
static constexpr float ED_DEFAULT_DOOR_REVEAL_R   = 50.0f;
static constexpr float ED_DEFAULT_CONTAINER_W     = 18.0f;
static constexpr float ED_DEFAULT_CONTAINER_H     = 18.0f;
static constexpr float ED_DEFAULT_ELEVATOR_W      = 78.0f;
static constexpr float ED_DEFAULT_ELEVATOR_H      = 70.0f;
static constexpr float ED_DEFAULT_PORTAL_W        = 40.0f;
static constexpr float ED_DEFAULT_PORTAL_H        = 40.0f;

/* ------------------------------------------------------------------ */
/* Editor coordinate helpers                                           */
/* ------------------------------------------------------------------ */

struct Vec2 {
  float x = 0.0f;
  float y = 0.0f;
};

static inline float ed_area_scale(int area) {
  return area == 1 ? 3.4375f : 2.75f;
}

static inline Vec2 ed_world_to_px4(int area, float wx, float wy) {
  float sc = ed_area_scale(area);
  return Vec2{ wx * sc + 1768.0f, wy * sc + 460.0f };
}

static inline Vec2 ed_px4_to_world(int area, float px, float py) {
  float sc = ed_area_scale(area);
  return Vec2{ (px - 1768.0f) / sc, (py - 460.0f) / sc };
}

static inline float ed_floor_scale(const struct EdFloor &f);

enum EdTool {
  TOOL_SELECT = 0,
  TOOL_ROOM_RECT,
  TOOL_ROOM_POLY,
  TOOL_WALL,
  TOOL_DOOR,
  TOOL_STAIR,
  TOOL_ITEM,
  TOOL_CONTAINER,
  TOOL_PUZZLE,
  TOOL_PORTAL,
  TOOL_FACILITY,
  TOOL_PLAYER_START,
  TOOL_LINK,
  TOOL_COUNT
};

enum EdObjKind {
  OBJ_NONE = 0,
  OBJ_ROOM,
  OBJ_WALL,
  OBJ_DOOR,
  OBJ_WINDOW,
  OBJ_STAIR,
  OBJ_PORTAL,
  OBJ_FACILITY,
  OBJ_CONTAINER,
  OBJ_PUZZLE,
  OBJ_ITEM,
  OBJ_FILE,
  OBJ_PLAYER_START
};

enum EdLinkKind {
  ELINK_UNLOCKS = 0,
  ELINK_CONTAINS = 1,
  ELINK_SOLVES = 2,
  ELINK_TRIGGERS = 3,
  ELINK_CONNECTS = 4,
  ELINK_COMBINES = 5,
  ELINK_REVEALS = 6,
  ELINK_COUNT
};

enum EdWallKind {
  EWALL_SOLID = 0,
  EWALL_DECOR = 1,
  EWALL_OUTLINE = 2,
  EWALL_ARC = 3,
  EWALL_OPEN = 4 /* Invisible/non-colliding room boundary for open ends & archways */
};

/* Special selection uid for the singleton player start marker. */
static const uint32_t ED_UID_PLAYER_START = 0xFFFFFFFFu;

/* ------------------------------------------------------------------ */
/* Project data                                                        */
/* ------------------------------------------------------------------ */

struct EdFloor {
  int id = 0;
  std::string name;
  int area = 0;
  float world_scale = 2.75f;
  std::string ref_path;
  bool ref_visible = true;
  float ref_opacity = 0.45f;
  float ref_x = 0.0f;
  float ref_y = 0.0f;
  float ref_scale = 1.0f;
};

static inline float ed_floor_scale(const EdFloor &f) {
  return f.world_scale > 0.0f ? f.world_scale : ed_area_scale(f.area);
}

static inline void ed_default_ref_offset(const std::string &ref_path,
                                         float *out_x, float *out_y) {
  float x = 0.0f, y = 0.0f;
  if (ref_path.find("RESIDENT EVIL 2_20270101101044.png") != std::string::npos) {
    x = 0.0f; y = 4.0f;   /* B1 aligned to 1F stairwells */
  } else if (ref_path.find("RESIDENT EVIL 2_20270101101126.png") != std::string::npos) {
    x = -2.5f; y = 9.5f;  /* UG Upper aligned to UG Middle elevator shaft */
  }
  if (out_x) *out_x = x;
  if (out_y) *out_y = y;
}

struct EdCurveCtrl {
  bool active = false;
  float cx = 0.0f;
  float cy = 0.0f;
};

struct EdRoom {
  uint32_t uid = 0;
  int floor = 0;
  std::string name;
  std::string label;
  float label_x = 0.0f;
  float label_y = 0.0f;
  float label_size = ED_DEFAULT_ROOM_LABEL_SIZE;
  bool initially_revealed = true;
  bool initially_outlined = false;
  std::string reveal_section;
  int reveal_order = 0;
  bool outline_only = false;
  int color_mode = 0; /* 0=Auto, 1=Blue Completed, 2=Red Searching */
  bool auto_walls = true;
  bool from_walls = false;
  std::vector<Vec2> poly;
  std::vector<std::vector<Vec2>> holes;
  std::vector<EdCurveCtrl> poly_curves;
};

struct EdWall {
  uint32_t uid = 0;
  int floor = 0;
  float x0 = 0.0f;
  float y0 = 0.0f;
  float x1 = 0.0f;
  float y1 = 0.0f;
  float cx = 0.0f;
  float cy = 0.0f;
  int kind = EWALL_SOLID;
  bool cast_shadow = true;
};

struct EdDoor {
  uint32_t uid = 0;
  int floor = 0;
  std::string name;
  float x = 0.0f;
  float y = 0.0f;
  bool horizontal = true;
  float width = ED_DEFAULT_DOOR_WIDTH;
  float thickness = ED_DEFAULT_DOOR_THICKNESS;
  int init_state = 0; /* 0=White Unknown, 1=Red Locked, 2=Blue Unlocked */
  int mark = 0;       /* DoorMark 0..9 */
  float reveal_radius = ED_DEFAULT_DOOR_REVEAL_R;
  bool auto_unlock = false;
  int required_item = ITEM_NONE;
};

struct EdWindow {
  uint32_t uid = 0;
  int floor = 0;
  float x = 0.0f;
  float y = 0.0f;
  bool horizontal = true;
  bool boarded = false;
};

struct EdStair {
  uint32_t uid = 0;
  int floor = 0;
  std::string name;
  float x0 = 0.0f;
  float y0 = 0.0f;
  float x1 = 0.0f;
  float y1 = 0.0f;
  bool vertical_run = true;
  int step_count = 12;
  float step_size = ED_DEFAULT_STAIR_STEP_SIZE;
  int fade_dir = 1;
  bool rail_l = false;
  bool rail_r = false;
  bool rail_t = false;
  bool rail_b = false;
  bool is_landing = false;
  bool has_transition = false;
  int target_floor = 0;
  int trans_dir = 0;
  bool keep_pos = true;
  float dest_x = 0.0f;
  float dest_y = 0.0f;
};

static inline void ed_stair_normalize_step_size(EdStair &s) {
  if (s.step_size <= 0.5f) {
    float span = s.vertical_run ? std::fabs(s.y1 - s.y0) : std::fabs(s.x1 - s.x0);
    if (span > 0.5f && s.step_count > 0) {
      float computed = span / (float)s.step_count;
      if (computed < 2.0f) computed = 2.0f;
      if (computed > 64.0f) computed = 64.0f;
      s.step_size = computed;
    } else {
      s.step_size = ED_DEFAULT_STAIR_STEP_SIZE;
    }
  }
}

static inline int ed_stair_tread_count(const EdStair &s) {
  float span = s.vertical_run ? std::fabs(s.y1 - s.y0) : std::fabs(s.x1 - s.x0);
  if (s.step_size > 0.5f && span > 0.5f) {
    int n = (int)std::round(span / s.step_size);
    if (n < 1) n = 1;
    if (n > 256) n = 256;
    return n;
  }
  return s.step_count > 0 ? s.step_count : 12;
}

static inline void ed_stair_update_step_count_from_size(EdStair &s) {
  if (s.step_size <= 0.5f) return;
  float span = s.vertical_run ? std::fabs(s.y1 - s.y0)
                              : std::fabs(s.x1 - s.x0);
  int cnt = (int)std::round(span / s.step_size);
  if (cnt < 1) cnt = 1;
  if (cnt > 256) cnt = 256;
  s.step_count = cnt;
}

static inline void ed_stair_resize_run_for_steps(EdStair &s) {
  if (s.step_size <= 0.5f) return;
  if (s.step_count < 1) s.step_count = 1;
  if (s.step_count > 256) s.step_count = 256;
  float span = (float)s.step_count * s.step_size;
  if (s.vertical_run) {
    float ymin = std::min(s.y0, s.y1);
    if (s.y0 <= s.y1) {
      s.y0 = ymin;
      s.y1 = ymin + span;
    } else {
      s.y1 = ymin;
      s.y0 = ymin + span;
    }
  } else {
    float xmin = std::min(s.x0, s.x1);
    if (s.x0 <= s.x1) {
      s.x0 = xmin;
      s.x1 = xmin + span;
    } else {
      s.x1 = xmin;
      s.x0 = xmin + span;
    }
  }
}

struct EdPortal {
  uint32_t uid = 0;
  int floor = 0;
  int kind = 0; /* 0=Ladder, 1=Elevator, 2=Secret Passage */
  std::string label;
  float x = 0.0f;
  float y = 0.0f;
  float w = ED_DEFAULT_PORTAL_W;
  float h = ED_DEFAULT_PORTAL_H;
  int dest_floor = 0;
  float dest_x = 0.0f;
  float dest_y = 0.0f;
  int lock_flag = 0; /* 0=Open, 1=Goddess Statue, 2=Elevator Power */
};

struct EdFacility {
  uint32_t uid = 0;
  int floor = 0;
  int type = 0; /* 0=Item Box, 1=Typewriter */
  std::string name;
  float x = 0.0f;
  float y = 0.0f;
};

struct EdContainer {
  uint32_t uid = 0;
  int floor = 0;
  int kind = 0; /* ContainerKind 0..5 */
  std::string name;
  float x = 0.0f;
  float y = 0.0f;
  float w = ED_DEFAULT_CONTAINER_W;
  float h = ED_DEFAULT_CONTAINER_H;
  int required_item = ITEM_NONE;
  bool initially_open = false;
};

struct EdPuzzle {
  uint32_t uid = 0;
  int floor = 0;
  int kind = 0; /* PuzzleKind 0..15 */
  std::string label;
  float x = 0.0f;
  float y = 0.0f;
  std::string code;
  int steps[3] = { 0, 0, 0 };
  std::string info_msg;
};

struct EdItem {
  uint32_t uid = 0;
  int floor = 0;
  int item_id = 0;
  int count = 1;
  float x = 0.0f;
  float y = 0.0f;
  std::string note;
};

struct EdFile {
  uint32_t uid = 0;
  int floor = 0;
  int file_id = 0;
  float x = 0.0f;
  float y = 0.0f;
  std::string title;
  std::string body;
};

struct EdPlayerStart {
  int floor = 1;
  float x = 1840.0f;
  float y = 1520.0f;
  float angle = 0.0f;
};

struct EdLink {
  uint32_t uid = 0;
  uint32_t from_uid = 0;
  uint32_t to_uid = 0;
  int kind = ELINK_UNLOCKS;
  std::string note;
};

/* ------------------------------------------------------------------ */
/* Snapshot / project                                                  */
/* ------------------------------------------------------------------ */

struct EdSnapshot {
  std::vector<EdFloor> floors;
  std::vector<EdRoom> rooms;
  std::vector<EdWall> walls;
  std::vector<EdDoor> doors;
  std::vector<EdWindow> windows;
  std::vector<EdStair> stairs;
  std::vector<EdPortal> portals;
  std::vector<EdFacility> facilities;
  std::vector<EdContainer> containers;
  std::vector<EdPuzzle> puzzles;
  std::vector<EdItem> items;
  std::vector<EdFile> files;
  std::vector<EdLink> links;
  EdPlayerStart player_start;
  uint32_t next_uid = 1;
};

static inline bool ed_point_in_poly(const std::vector<Vec2> &poly, float x,
                                    float y) {
  bool inside = false;
  size_t n = poly.size();
  if (n < 3) {
    return false;
  }
  for (size_t i = 0, j = n - 1; i < n; j = i++) {
    const Vec2 &a = poly[i];
    const Vec2 &b = poly[j];
    if (((a.y > y) != (b.y > y)) &&
        (x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x)) {
      inside = !inside;
    }
  }
  return inside;
}

static inline bool ed_room_has_active_curves(const EdRoom &room) {
  size_t n = std::min(room.poly.size(), room.poly_curves.size());
  for (size_t i = 0; i < n; i++) {
    if (room.poly_curves[i].active) return true;
  }
  return false;
}

static inline void ed_room_flatten_poly(const EdRoom &r,
                                        std::vector<Vec2> &out,
                                        int segs = 16) {
  out.clear();
  size_t n = r.poly.size();
  if (n == 0) return;
  if (segs < 1) segs = 1;
  out.reserve(n + std::min((size_t)segs, (size_t)64) *
                          std::min(n, r.poly_curves.size()));
  for (size_t i = 0; i < n; i++) {
    const Vec2 &p0 = r.poly[i];
    const Vec2 &p1 = r.poly[(i + 1) % n];
    bool curved = i < r.poly_curves.size() && r.poly_curves[i].active;
    if (!curved) {
      out.push_back(p0);
      continue;
    }
    Vec2 ctrl{ r.poly_curves[i].cx, r.poly_curves[i].cy };
    for (int s = 0; s < segs; s++) {
      float t = (float)s / (float)segs;
      float u = 1.0f - t;
      out.push_back(Vec2{
        u * u * p0.x + 2.0f * u * t * ctrl.x + t * t * p1.x,
        u * u * p0.y + 2.0f * u * t * ctrl.y + t * t * p1.y
      });
    }
  }
}

static inline bool ed_room_contains(const EdRoom &room, float x, float y) {
  if (ed_room_has_active_curves(room)) {
    std::vector<Vec2> flat;
    ed_room_flatten_poly(room, flat);
    if (!ed_point_in_poly(flat, x, y)) return false;
  } else if (!ed_point_in_poly(room.poly, x, y)) {
    return false;
  }
  for (const auto &hole : room.holes) {
    if (ed_point_in_poly(hole, x, y)) {
      return false;
    }
  }
  return true;
}

static inline void ed_room_insert_vertex(EdRoom &r, size_t index, Vec2 p) {
  size_t old_n = r.poly.size();
  if (index > old_n) index = old_n;
  if (r.poly_curves.size() < old_n) r.poly_curves.resize(old_n);
  r.poly.insert(r.poly.begin() + (long)index, p);
  r.poly_curves.insert(r.poly_curves.begin() + (long)index, EdCurveCtrl{});
  if (r.poly_curves.size() > r.poly.size()) {
    r.poly_curves.resize(r.poly.size());
  }
}

static inline void ed_room_remove_vertex(EdRoom &r, size_t index) {
  size_t n = r.poly.size();
  if (index >= n) return;
  if (n <= 1) {
    r.poly.clear();
    r.poly_curves.clear();
    return;
  }
  if (r.poly_curves.size() < n) r.poly_curves.resize(n);
  r.poly.erase(r.poly.begin() + (long)index);
  size_t new_n = n - 1;
  if (index < r.poly_curves.size()) {
    r.poly_curves.erase(r.poly_curves.begin() + (long)index);
  }
  if (r.poly_curves.size() < new_n) r.poly_curves.resize(new_n);
  if (r.poly_curves.size() > new_n) r.poly_curves.resize(new_n);
  if (new_n > 0) {
    size_t prev = (index + new_n - 1) % new_n;
    r.poly_curves[prev].active = false;
  }
}

static inline void ed_room_translate(EdRoom &r, float dx, float dy) {
  for (auto &p : r.poly) {
    p.x += dx;
    p.y += dy;
  }
  for (auto &h : r.holes) {
    for (auto &p : h) {
      p.x += dx;
      p.y += dy;
    }
  }
  for (auto &c : r.poly_curves) {
    c.cx += dx;
    c.cy += dy;
  }
  r.label_x += dx;
  r.label_y += dy;
}

struct EdProject {
  std::vector<EdFloor> floors;
  std::vector<EdRoom> rooms;
  std::vector<EdWall> walls;
  std::vector<EdDoor> doors;
  std::vector<EdWindow> windows;
  std::vector<EdStair> stairs;
  std::vector<EdPortal> portals;
  std::vector<EdFacility> facilities;
  std::vector<EdContainer> containers;
  std::vector<EdPuzzle> puzzles;
  std::vector<EdItem> items;
  std::vector<EdFile> files;
  EdPlayerStart player_start;
  uint32_t next_uid = 1;
  std::string current_path;
  std::vector<EdSnapshot> undo_stack;
  std::vector<EdSnapshot> redo_stack;

  uint32_t alloc_uid(void) {
    if (next_uid == 0) {
      next_uid = 1;
    }
    return next_uid++;
  }

  EdSnapshot snapshot(void) const {
    EdSnapshot s;
    s.floors = floors;
    s.rooms = rooms;
    s.walls = walls;
    s.doors = doors;
    s.windows = windows;
    s.stairs = stairs;
    s.portals = portals;
    s.facilities = facilities;
    s.containers = containers;
    s.puzzles = puzzles;
    s.items = items;
    s.files = files;
    s.links = links;
    s.player_start = player_start;
    s.next_uid = next_uid;
    return s;
  }

  void restore(const EdSnapshot &s) {
    floors = s.floors;
    rooms = s.rooms;
    walls = s.walls;
    doors = s.doors;
    windows = s.windows;
    stairs = s.stairs;
    portals = s.portals;
    facilities = s.facilities;
    containers = s.containers;
    puzzles = s.puzzles;
    items = s.items;
    files = s.files;
    links = s.links;
    player_start = s.player_start;
    next_uid = s.next_uid;
  }

  void push_undo(void) {
    undo_stack.push_back(snapshot());
    if (undo_stack.size() > 64) {
      undo_stack.erase(undo_stack.begin());
    }
    redo_stack.clear();
  }

  bool undo(void) {
    if (undo_stack.empty()) {
      return false;
    }
    redo_stack.push_back(snapshot());
    if (redo_stack.size() > 64) {
      redo_stack.erase(redo_stack.begin());
    }
    restore(undo_stack.back());
    undo_stack.pop_back();
    return true;
  }

  bool redo(void) {
    if (redo_stack.empty()) {
      return false;
    }
    undo_stack.push_back(snapshot());
    if (undo_stack.size() > 64) {
      undo_stack.erase(undo_stack.begin());
    }
    restore(redo_stack.back());
    redo_stack.pop_back();
    return true;
  }

  template <typename T>
  static bool erase_uid(std::vector<T> &v, uint32_t uid) {
    for (size_t i = 0; i < v.size(); i++) {
      if (v[i].uid == uid) {
        v.erase(v.begin() + (long)i);
        return true;
      }
    }
    return false;
  }

  bool delete_uid(uint32_t uid) {
    if (uid == 0 || uid == ED_UID_PLAYER_START) {
      return false;
    }
    bool removed = false;
    removed |= erase_uid(rooms, uid);
    removed |= erase_uid(walls, uid);
    removed |= erase_uid(doors, uid);
    removed |= erase_uid(windows, uid);
    removed |= erase_uid(stairs, uid);
    removed |= erase_uid(portals, uid);
    removed |= erase_uid(facilities, uid);
    removed |= erase_uid(containers, uid);
    removed |= erase_uid(puzzles, uid);
    removed |= erase_uid(items, uid);
    removed |= erase_uid(files, uid);
    for (size_t i = 0; i < links.size();) {
      if (links[i].from_uid == uid || links[i].to_uid == uid ||
          links[i].uid == uid) {
        links.erase(links.begin() + (long)i);
      } else {
        i++;
      }
    }
    return removed;
  }

  bool find_obj_pos(uint32_t uid, Vec2 *out) const {
    if (uid == ED_UID_PLAYER_START) {
      if (out) *out = Vec2{ player_start.x, player_start.y };
      return true;
    }
    for (const auto &o : rooms) {
      if (o.uid == uid) {
        if (out) {
          if (!o.poly.empty()) {
            float sx = 0.0f, sy = 0.0f;
            for (const auto &p : o.poly) { sx += p.x; sy += p.y; }
            float n = (float)o.poly.size();
            *out = Vec2{ sx / n, sy / n };
          } else {
            *out = Vec2{ o.label_x, o.label_y };
          }
        }
        return true;
      }
    }
    for (const auto &o : walls) {
      if (o.uid == uid) {
        if (out) *out = Vec2{ (o.x0 + o.x1) * 0.5f, (o.y0 + o.y1) * 0.5f };
        return true;
      }
    }
    for (const auto &o : doors) {
      if (o.uid == uid) {
        if (out) *out = Vec2{ o.x, o.y };
        return true;
      }
    }
    for (const auto &o : windows) {
      if (o.uid == uid) {
        if (out) *out = Vec2{ o.x, o.y };
        return true;
      }
    }
    for (const auto &o : stairs) {
      if (o.uid == uid) {
        if (out) *out = Vec2{ (o.x0 + o.x1) * 0.5f, (o.y0 + o.y1) * 0.5f };
        return true;
      }
    }
    for (const auto &o : portals) {
      if (o.uid == uid) {
        if (out) *out = Vec2{ o.x, o.y };
        return true;
      }
    }
    for (const auto &o : facilities) {
      if (o.uid == uid) {
        if (out) *out = Vec2{ o.x, o.y };
        return true;
      }
    }
    for (const auto &o : containers) {
      if (o.uid == uid) {
        if (out) *out = Vec2{ o.x, o.y };
        return true;
      }
    }
    for (const auto &o : puzzles) {
      if (o.uid == uid) {
        if (out) *out = Vec2{ o.x, o.y };
        return true;
      }
    }
    for (const auto &o : items) {
      if (o.uid == uid) {
        if (out) *out = Vec2{ o.x, o.y };
        return true;
      }
    }
    for (const auto &o : files) {
      if (o.uid == uid) {
        if (out) *out = Vec2{ o.x, o.y };
        return true;
      }
    }
    return false;
  }

  bool find_obj_floor(uint32_t uid, int *out) const {
    if (uid == ED_UID_PLAYER_START) {
      if (out) *out = player_start.floor;
      return true;
    }
    for (const auto &o : rooms) if (o.uid == uid) { if (out) *out = o.floor; return true; }
    for (const auto &o : walls) if (o.uid == uid) { if (out) *out = o.floor; return true; }
    for (const auto &o : doors) if (o.uid == uid) { if (out) *out = o.floor; return true; }
    for (const auto &o : windows) if (o.uid == uid) { if (out) *out = o.floor; return true; }
    for (const auto &o : stairs) if (o.uid == uid) { if (out) *out = o.floor; return true; }
    for (const auto &o : portals) if (o.uid == uid) { if (out) *out = o.floor; return true; }
    for (const auto &o : facilities) if (o.uid == uid) { if (out) *out = o.floor; return true; }
    for (const auto &o : containers) if (o.uid == uid) { if (out) *out = o.floor; return true; }
    for (const auto &o : puzzles) if (o.uid == uid) { if (out) *out = o.floor; return true; }
    for (const auto &o : items) if (o.uid == uid) { if (out) *out = o.floor; return true; }
    for (const auto &o : files) if (o.uid == uid) { if (out) *out = o.floor; return true; }
    return false;
  }

  int find_obj_kind(uint32_t uid) const {
    if (uid == ED_UID_PLAYER_START) return OBJ_PLAYER_START;
    for (const auto &o : rooms) if (o.uid == uid) return OBJ_ROOM;
    for (const auto &o : walls) if (o.uid == uid) return OBJ_WALL;
    for (const auto &o : doors) if (o.uid == uid) return OBJ_DOOR;
    for (const auto &o : windows) if (o.uid == uid) return OBJ_WINDOW;
    for (const auto &o : stairs) if (o.uid == uid) return OBJ_STAIR;
    for (const auto &o : portals) if (o.uid == uid) return OBJ_PORTAL;
    for (const auto &o : facilities) if (o.uid == uid) return OBJ_FACILITY;
    for (const auto &o : containers) if (o.uid == uid) return OBJ_CONTAINER;
    for (const auto &o : puzzles) if (o.uid == uid) return OBJ_PUZZLE;
    for (const auto &o : items) if (o.uid == uid) return OBJ_ITEM;
    for (const auto &o : files) if (o.uid == uid) return OBJ_FILE;
    return OBJ_NONE;
  }

  std::string describe_uid(uint32_t uid) const {
    if (uid == ED_UID_PLAYER_START) {
      return std::string("Player Start");
    }
    for (const auto &o : rooms) {
      if (o.uid == uid) {
        return std::string("Room: ") + (o.label.empty() ? o.name : o.label);
      }
    }
    for (const auto &o : walls) {
      if (o.uid == uid) {
        static const char *kinds[] = { "Wall", "Decor Wall", "Outline Wall",
                                       "Arc Wall", "Open Boundary" };
        const char *k = kinds[(o.kind >= 0 && o.kind < 5) ? o.kind : 0];
        return std::string(k) + " #" + std::to_string(o.uid);
      }
    }
    for (const auto &o : doors) {
      if (o.uid == uid) return std::string("Door: ") + o.name;
    }
    for (const auto &o : windows) {
      if (o.uid == uid) return std::string("Window #") + std::to_string(o.uid);
    }
    for (const auto &o : stairs) {
      if (o.uid == uid) {
        return std::string("Stair: ") + (o.name.empty() ? std::to_string(o.uid) : o.name);
      }
    }
    for (const auto &o : portals) {
      if (o.uid == uid) {
        static const char *kinds[] = { "Ladder", "Elevator", "Secret Passage" };
        const char *k = kinds[(o.kind >= 0 && o.kind < 3) ? o.kind : 0];
        return std::string(k) + (o.label.empty() ? "" : (std::string(": ") + o.label));
      }
    }
    for (const auto &o : facilities) {
      if (o.uid == uid) {
        return std::string(o.type == 0 ? "Item Box" : "Typewriter") +
               (o.name.empty() ? "" : (std::string(": ") + o.name));
      }
    }
    for (const auto &o : containers) {
      if (o.uid == uid) {
        return std::string("Container: ") + (o.name.empty() ? "Locker" : o.name);
      }
    }
    for (const auto &o : puzzles) {
      if (o.uid == uid) {
        return std::string("Puzzle: ") + (o.label.empty() ? "Puzzle" : o.label);
      }
    }
    for (const auto &o : items) {
      if (o.uid == uid) {
        const ItemDef *d = item_def((ItemId)o.item_id);
        return std::string("Item: ") + (d && d->name ? d->name : "Item");
      }
    }
    for (const auto &o : files) {
      if (o.uid == uid) {
        return std::string("File: ") + (o.title.empty() ? "File" : o.title);
      }
    }
    return std::string("Object #") + std::to_string(uid);
  }

  uint32_t add_link(uint32_t from_uid, uint32_t to_uid, int kind,
                    const std::string &note = std::string()) {
    for (auto &existing : links) {
      if (existing.from_uid == from_uid && existing.to_uid == to_uid &&
          existing.kind == kind) {
        if (!note.empty()) existing.note = note;
        return existing.uid;
      }
    }
    EdLink l;
    l.uid = alloc_uid();
    l.from_uid = from_uid;
    l.to_uid = to_uid;
    l.kind = kind;
    l.note = note;
    links.push_back(l);
    return l.uid;
  }

  bool remove_link(uint32_t link_uid) {
    for (size_t i = 0; i < links.size(); i++) {
      if (links[i].uid == link_uid) {
        links.erase(links.begin() + (long)i);
        return true;
      }
    }
    return false;
  }

  bool room_has_items(const EdRoom &room) const {
    for (const auto &it : items) {
      if (it.floor == room.floor && ed_room_contains(room, it.x, it.y)) {
        return true;
      }
    }
    for (const auto &p : puzzles) {
      if (p.floor == room.floor && ed_room_contains(room, p.x, p.y)) {
        if (p.kind == PUZ_DIAL || p.kind == PUZ_SAFE || p.kind == PUZ_KEYCARD) {
          return true;
        }
      }
    }
    return false;
  }

  std::vector<EdLink> links;
};

/* Convenience lookup helpers used by UI and renderer. */
static inline EdFloor *ed_floor_by_index(EdProject &p, int idx) {
  if (idx < 0 || idx >= (int)p.floors.size()) return nullptr;
  return &p.floors[(size_t)idx];
}

static inline const EdFloor *ed_floor_by_index(const EdProject &p, int idx) {
  if (idx < 0 || idx >= (int)p.floors.size()) return nullptr;
  return &p.floors[(size_t)idx];
}

#endif
