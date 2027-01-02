#include "editor_io.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "world.h"

/* ------------------------------------------------------------------ */
/* Small utilities                                                     */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* JSON writer                                                         */
/* ------------------------------------------------------------------ */

static void jw_indent(FILE *f, int depth) {
  for (int i = 0; i < depth * 2; i++) {
    fputc(' ', f);
  }
}

static void jw_str(FILE *f, const std::string &s) {
  fputc('"', f);
  for (unsigned char c : s) {
    switch (c) {
      case '"': fputs("\\\"", f); break;
      case '\\': fputs("\\\\", f); break;
      case '\n': fputs("\\n", f); break;
      case '\r': fputs("\\r", f); break;
      case '\t': fputs("\\t", f); break;
      case '\b': fputs("\\b", f); break;
      case '\f': fputs("\\f", f); break;
      default:
        if (c < 0x20) {
          fprintf(f, "\\u%04x", (unsigned)c);
        } else {
          fputc((int)c, f);
        }
        break;
    }
  }
  fputc('"', f);
}

static void jw_num(FILE *f, float v) {
  if (!std::isfinite((double)v)) {
    fputs("0", f);
    return;
  }
  fprintf(f, "%.9g", (double)v);
}

static void jw_vec(FILE *f, const Vec2 &p) {
  fputc('[', f);
  jw_num(f, p.x);
  fputs(", ", f);
  jw_num(f, p.y);
  fputc(']', f);
}

static void jw_vec_array(FILE *f, const std::vector<Vec2> &pts) {
  fputc('[', f);
  for (size_t i = 0; i < pts.size(); i++) {
    if (i) fputs(", ", f);
    jw_vec(f, pts[i]);
  }
  fputc(']', f);
}

static void jw_key(FILE *f, const char *key, int depth) {
  jw_indent(f, depth);
  jw_str(f, std::string(key));
  fputs(": ", f);
}

static void jw_kv_str(FILE *f, const char *key, const std::string &v,
                      int depth, bool comma) {
  jw_key(f, key, depth);
  jw_str(f, v);
  fputs(comma ? ",\n" : "\n", f);
}

static void jw_kv_num(FILE *f, const char *key, float v, int depth,
                      bool comma) {
  jw_key(f, key, depth);
  jw_num(f, v);
  fputs(comma ? ",\n" : "\n", f);
}

static void jw_kv_int(FILE *f, const char *key, long long v, int depth,
                      bool comma) {
  jw_key(f, key, depth);
  fprintf(f, "%lld", v);
  fputs(comma ? ",\n" : "\n", f);
}

static void jw_kv_bool(FILE *f, const char *key, bool v, int depth,
                       bool comma) {
  jw_key(f, key, depth);
  fputs(v ? "true" : "false", f);
  fputs(comma ? ",\n" : "\n", f);
}

static void jw_kv_uid(FILE *f, const char *key, uint32_t v, int depth,
                      bool comma) {
  jw_key(f, key, depth);
  fprintf(f, "%u", (unsigned)v);
  fputs(comma ? ",\n" : "\n", f);
}

bool ed_save_json(const EdProject &proj, const char *path) {
  if (!path || !*path) {
    return false;
  }
  FILE *f = fopen(path, "wb");
  if (!f) {
    return false;
  }
  fputs("{\n", f);
  jw_kv_str(f, "format", "ink-ribbon-editor", 1, true);
  jw_kv_int(f, "version", 1, 1, true);
  jw_kv_uid(f, "next_uid", proj.next_uid, 1, true);

  jw_key(f, "player_start", 1);
  fputs("{\n", f);
  jw_kv_int(f, "floor", proj.player_start.floor, 2, true);
  jw_kv_num(f, "x", proj.player_start.x, 2, true);
  jw_kv_num(f, "y", proj.player_start.y, 2, true);
  jw_kv_num(f, "angle", proj.player_start.angle, 2, false);
  fputs("  },\n", f);

  /* Floors */
  jw_key(f, "floors", 1);
  fputs("[\n", f);
  for (size_t i = 0; i < proj.floors.size(); i++) {
    const EdFloor &o = proj.floors[i];
    fputs("    {\n", f);
    jw_kv_int(f, "id", o.id, 3, true);
    jw_kv_str(f, "name", o.name, 3, true);
    jw_kv_int(f, "area", o.area, 3, true);
    jw_kv_num(f, "world_scale", o.world_scale, 3, true);
    jw_kv_str(f, "ref_path", o.ref_path, 3, true);
    jw_kv_bool(f, "ref_visible", o.ref_visible, 3, true);
    jw_kv_num(f, "ref_opacity", o.ref_opacity, 3, true);
    jw_kv_num(f, "ref_x", o.ref_x, 3, true);
    jw_kv_num(f, "ref_y", o.ref_y, 3, true);
    jw_kv_num(f, "ref_scale", o.ref_scale, 3, false);
    fprintf(f, "    }%s\n", i + 1 < proj.floors.size() ? "," : "");
  }
  fputs("  ],\n", f);

  /* Rooms */
  jw_key(f, "rooms", 1);
  fputs("[\n", f);
  for (size_t i = 0; i < proj.rooms.size(); i++) {
    const EdRoom &o = proj.rooms[i];
    fputs("    {\n", f);
    jw_kv_uid(f, "uid", o.uid, 3, true);
    jw_kv_int(f, "floor", o.floor, 3, true);
    jw_kv_str(f, "name", o.name, 3, true);
    jw_kv_str(f, "label", o.label, 3, true);
    jw_kv_num(f, "label_x", o.label_x, 3, true);
    jw_kv_num(f, "label_y", o.label_y, 3, true);
    jw_kv_num(f, "label_size", o.label_size, 3, true);
    jw_kv_bool(f, "initially_revealed", o.initially_revealed, 3, true);
    jw_kv_bool(f, "initially_outlined", o.initially_outlined, 3, true);
    jw_kv_str(f, "reveal_section", o.reveal_section, 3, true);
    jw_kv_int(f, "reveal_order", o.reveal_order, 3, true);
    jw_kv_bool(f, "outline_only", o.outline_only, 3, true);
    jw_kv_int(f, "color_mode", o.color_mode, 3, true);
    jw_kv_bool(f, "auto_walls", o.auto_walls, 3, true);
    jw_kv_bool(f, "from_walls", o.from_walls, 3, true);
    jw_key(f, "poly", 3);
    jw_vec_array(f, o.poly);
    fputs(",\n", f);
    jw_key(f, "holes", 3);
    fputs("[", f);
    for (size_t h = 0; h < o.holes.size(); h++) {
      if (h) fputs(", ", f);
      jw_vec_array(f, o.holes[h]);
    }
    bool any_curve = false;
    for (const auto &c : o.poly_curves) {
      if (c.active) {
        any_curve = true;
        break;
      }
    }
    if (any_curve) {
      fputs("],\n", f);
      jw_key(f, "poly_curves", 3);
      fputs("[", f);
      for (size_t k = 0; k < o.poly.size(); k++) {
        if (k) fputs(", ", f);
        if (k < o.poly_curves.size() && o.poly_curves[k].active) {
          fprintf(f, "[%.3f, %.3f]", (double)o.poly_curves[k].cx,
                  (double)o.poly_curves[k].cy);
        } else {
          fputs("null", f);
        }
      }
      fputs("]\n", f);
    } else {
      fputs("]\n", f);
    }
    fprintf(f, "    }%s\n", i + 1 < proj.rooms.size() ? "," : "");
  }
  fputs("  ],\n", f);

  /* Walls */
  jw_key(f, "walls", 1);
  fputs("[\n", f);
  for (size_t i = 0; i < proj.walls.size(); i++) {
    const EdWall &o = proj.walls[i];
    fputs("    {\n", f);
    jw_kv_uid(f, "uid", o.uid, 3, true);
    jw_kv_int(f, "floor", o.floor, 3, true);
    jw_kv_num(f, "x0", o.x0, 3, true);
    jw_kv_num(f, "y0", o.y0, 3, true);
    jw_kv_num(f, "x1", o.x1, 3, true);
    jw_kv_num(f, "y1", o.y1, 3, true);
    jw_kv_num(f, "cx", o.cx, 3, true);
    jw_kv_num(f, "cy", o.cy, 3, true);
    jw_kv_int(f, "kind", o.kind, 3, true);
    jw_kv_bool(f, "cast_shadow", o.cast_shadow, 3, false);
    fprintf(f, "    }%s\n", i + 1 < proj.walls.size() ? "," : "");
  }
  fputs("  ],\n", f);

  /* Doors */
  jw_key(f, "doors", 1);
  fputs("[\n", f);
  for (size_t i = 0; i < proj.doors.size(); i++) {
    const EdDoor &o = proj.doors[i];
    fputs("    {\n", f);
    jw_kv_uid(f, "uid", o.uid, 3, true);
    jw_kv_int(f, "floor", o.floor, 3, true);
    jw_kv_str(f, "name", o.name, 3, true);
    jw_kv_num(f, "x", o.x, 3, true);
    jw_kv_num(f, "y", o.y, 3, true);
    jw_kv_bool(f, "horizontal", o.horizontal, 3, true);
    jw_kv_num(f, "width", o.width, 3, true);
    jw_kv_num(f, "thickness", o.thickness, 3, true);
    jw_kv_int(f, "init_state", o.init_state, 3, true);
    jw_kv_int(f, "mark", o.mark, 3, true);
    jw_kv_num(f, "reveal_radius", o.reveal_radius, 3, true);
    jw_kv_bool(f, "auto_unlock", o.auto_unlock, 3, true);
    jw_kv_int(f, "required_item", o.required_item, 3, false);
    fprintf(f, "    }%s\n", i + 1 < proj.doors.size() ? "," : "");
  }
  fputs("  ],\n", f);

  /* Windows */
  jw_key(f, "windows", 1);
  fputs("[\n", f);
  for (size_t i = 0; i < proj.windows.size(); i++) {
    const EdWindow &o = proj.windows[i];
    fputs("    {\n", f);
    jw_kv_uid(f, "uid", o.uid, 3, true);
    jw_kv_int(f, "floor", o.floor, 3, true);
    jw_kv_num(f, "x", o.x, 3, true);
    jw_kv_num(f, "y", o.y, 3, true);
    jw_kv_bool(f, "horizontal", o.horizontal, 3, true);
    jw_kv_bool(f, "boarded", o.boarded, 3, false);
    fprintf(f, "    }%s\n", i + 1 < proj.windows.size() ? "," : "");
  }
  fputs("  ],\n", f);

  /* Stairs */
  jw_key(f, "stairs", 1);
  fputs("[\n", f);
  for (size_t i = 0; i < proj.stairs.size(); i++) {
    const EdStair &o = proj.stairs[i];
    fputs("    {\n", f);
    jw_kv_uid(f, "uid", o.uid, 3, true);
    jw_kv_int(f, "floor", o.floor, 3, true);
    jw_kv_str(f, "name", o.name, 3, true);
    jw_kv_num(f, "x0", o.x0, 3, true);
    jw_kv_num(f, "y0", o.y0, 3, true);
    jw_kv_num(f, "x1", o.x1, 3, true);
    jw_kv_num(f, "y1", o.y1, 3, true);
    jw_kv_bool(f, "vertical_run", o.vertical_run, 3, true);
    jw_kv_int(f, "step_count", o.step_count, 3, true);
    jw_kv_num(f, "step_size", o.step_size, 3, true);
    jw_kv_int(f, "fade_dir", o.fade_dir, 3, true);
    jw_kv_bool(f, "rail_l", o.rail_l, 3, true);
    jw_kv_bool(f, "rail_r", o.rail_r, 3, true);
    jw_kv_bool(f, "rail_t", o.rail_t, 3, true);
    jw_kv_bool(f, "rail_b", o.rail_b, 3, true);
    jw_kv_bool(f, "is_landing", o.is_landing, 3, true);
    jw_kv_bool(f, "has_transition", o.has_transition, 3, true);
    jw_kv_int(f, "target_floor", o.target_floor, 3, true);
    jw_kv_int(f, "trans_dir", o.trans_dir, 3, true);
    jw_kv_bool(f, "keep_pos", o.keep_pos, 3, true);
    jw_kv_num(f, "dest_x", o.dest_x, 3, true);
    jw_kv_num(f, "dest_y", o.dest_y, 3, false);
    fprintf(f, "    }%s\n", i + 1 < proj.stairs.size() ? "," : "");
  }
  fputs("  ],\n", f);

  /* Portals */
  jw_key(f, "portals", 1);
  fputs("[\n", f);
  for (size_t i = 0; i < proj.portals.size(); i++) {
    const EdPortal &o = proj.portals[i];
    fputs("    {\n", f);
    jw_kv_uid(f, "uid", o.uid, 3, true);
    jw_kv_int(f, "floor", o.floor, 3, true);
    jw_kv_int(f, "kind", o.kind, 3, true);
    jw_kv_str(f, "label", o.label, 3, true);
    jw_kv_num(f, "x", o.x, 3, true);
    jw_kv_num(f, "y", o.y, 3, true);
    jw_kv_num(f, "w", o.w, 3, true);
    jw_kv_num(f, "h", o.h, 3, true);
    jw_kv_int(f, "dest_floor", o.dest_floor, 3, true);
    jw_kv_num(f, "dest_x", o.dest_x, 3, true);
    jw_kv_num(f, "dest_y", o.dest_y, 3, true);
    jw_kv_int(f, "lock_flag", o.lock_flag, 3, false);
    fprintf(f, "    }%s\n", i + 1 < proj.portals.size() ? "," : "");
  }
  fputs("  ],\n", f);

  /* Facilities */
  jw_key(f, "facilities", 1);
  fputs("[\n", f);
  for (size_t i = 0; i < proj.facilities.size(); i++) {
    const EdFacility &o = proj.facilities[i];
    fputs("    {\n", f);
    jw_kv_uid(f, "uid", o.uid, 3, true);
    jw_kv_int(f, "floor", o.floor, 3, true);
    jw_kv_int(f, "type", o.type, 3, true);
    jw_kv_str(f, "name", o.name, 3, true);
    jw_kv_num(f, "x", o.x, 3, true);
    jw_kv_num(f, "y", o.y, 3, false);
    fprintf(f, "    }%s\n", i + 1 < proj.facilities.size() ? "," : "");
  }
  fputs("  ],\n", f);

  /* Containers */
  jw_key(f, "containers", 1);
  fputs("[\n", f);
  for (size_t i = 0; i < proj.containers.size(); i++) {
    const EdContainer &o = proj.containers[i];
    fputs("    {\n", f);
    jw_kv_uid(f, "uid", o.uid, 3, true);
    jw_kv_int(f, "floor", o.floor, 3, true);
    jw_kv_int(f, "kind", o.kind, 3, true);
    jw_kv_str(f, "name", o.name, 3, true);
    jw_kv_num(f, "x", o.x, 3, true);
    jw_kv_num(f, "y", o.y, 3, true);
    jw_kv_num(f, "w", o.w, 3, true);
    jw_kv_num(f, "h", o.h, 3, true);
    jw_kv_int(f, "required_item", o.required_item, 3, true);
    jw_kv_bool(f, "initially_open", o.initially_open, 3, false);
    fprintf(f, "    }%s\n", i + 1 < proj.containers.size() ? "," : "");
  }
  fputs("  ],\n", f);

  /* Puzzles */
  jw_key(f, "puzzles", 1);
  fputs("[\n", f);
  for (size_t i = 0; i < proj.puzzles.size(); i++) {
    const EdPuzzle &o = proj.puzzles[i];
    fputs("    {\n", f);
    jw_kv_uid(f, "uid", o.uid, 3, true);
    jw_kv_int(f, "floor", o.floor, 3, true);
    jw_kv_int(f, "kind", o.kind, 3, true);
    jw_kv_str(f, "label", o.label, 3, true);
    jw_kv_num(f, "x", o.x, 3, true);
    jw_kv_num(f, "y", o.y, 3, true);
    jw_kv_str(f, "code", o.code, 3, true);
    jw_key(f, "steps", 3);
    fprintf(f, "[%d, %d, %d],\n", o.steps[0], o.steps[1], o.steps[2]);
    jw_kv_str(f, "info_msg", o.info_msg, 3, false);
    fprintf(f, "    }%s\n", i + 1 < proj.puzzles.size() ? "," : "");
  }
  fputs("  ],\n", f);

  /* Items */
  jw_key(f, "items", 1);
  fputs("[\n", f);
  for (size_t i = 0; i < proj.items.size(); i++) {
    const EdItem &o = proj.items[i];
    fputs("    {\n", f);
    jw_kv_uid(f, "uid", o.uid, 3, true);
    jw_kv_int(f, "floor", o.floor, 3, true);
    jw_kv_int(f, "item_id", o.item_id, 3, true);
    jw_kv_int(f, "count", o.count, 3, true);
    jw_kv_num(f, "x", o.x, 3, true);
    jw_kv_num(f, "y", o.y, 3, true);
    jw_kv_str(f, "note", o.note, 3, false);
    fprintf(f, "    }%s\n", i + 1 < proj.items.size() ? "," : "");
  }
  fputs("  ],\n", f);

  /* Files */
  jw_key(f, "files", 1);
  fputs("[\n", f);
  for (size_t i = 0; i < proj.files.size(); i++) {
    const EdFile &o = proj.files[i];
    fputs("    {\n", f);
    jw_kv_uid(f, "uid", o.uid, 3, true);
    jw_kv_int(f, "floor", o.floor, 3, true);
    jw_kv_int(f, "file_id", o.file_id, 3, true);
    jw_kv_num(f, "x", o.x, 3, true);
    jw_kv_num(f, "y", o.y, 3, true);
    jw_kv_str(f, "title", o.title, 3, true);
    jw_kv_str(f, "body", o.body, 3, false);
    fprintf(f, "    }%s\n", i + 1 < proj.files.size() ? "," : "");
  }
  fputs("  ],\n", f);

  /* Links */
  jw_key(f, "links", 1);
  fputs("[\n", f);
  for (size_t i = 0; i < proj.links.size(); i++) {
    const EdLink &o = proj.links[i];
    fputs("    {\n", f);
    jw_kv_uid(f, "uid", o.uid, 3, true);
    jw_kv_uid(f, "from_uid", o.from_uid, 3, true);
    jw_kv_uid(f, "to_uid", o.to_uid, 3, true);
    jw_kv_int(f, "kind", o.kind, 3, true);
    jw_kv_str(f, "note", o.note, 3, false);
    fprintf(f, "    }%s\n", i + 1 < proj.links.size() ? "," : "");
  }
  fputs("  ]\n", f);
  fputs("}\n", f);
  fclose(f);
  return true;
}

/* ------------------------------------------------------------------ */
/* JSON parser                                                         */
/* ------------------------------------------------------------------ */

struct JVal {
  enum Type { J_NULL, J_BOOL, J_NUM, J_STR, J_ARR, J_OBJ } type = J_NULL;
  bool b = false;
  double num = 0.0;
  std::string str;
  std::vector<JVal> arr;
  std::vector<std::pair<std::string, JVal>> obj;

  const JVal *get(const char *key) const {
    if (type != J_OBJ) return nullptr;
    for (const auto &kv : obj) {
      if (kv.first == key) return &kv.second;
    }
    return nullptr;
  }
};

struct JParser {
  const char *s = nullptr;
  size_t len = 0;
  size_t pos = 0;
  bool ok = true;
  int depth = 0;

  void ws(void) {
    while (pos < len) {
      char c = s[pos];
      if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
        pos++;
      } else {
        break;
      }
    }
  }

  bool consume(char c) {
    ws();
    if (pos < len && s[pos] == c) {
      pos++;
      return true;
    }
    ok = false;
    return false;
  }

  static void append_utf8(std::string &out, unsigned cp) {
    if (cp < 0x80) {
      out.push_back((char)cp);
    } else if (cp < 0x800) {
      out.push_back((char)(0xC0 | (cp >> 6)));
      out.push_back((char)(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
      out.push_back((char)(0xE0 | (cp >> 12)));
      out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back((char)(0x80 | (cp & 0x3F)));
    } else {
      out.push_back((char)(0xF0 | (cp >> 18)));
      out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
      out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back((char)(0x80 | (cp & 0x3F)));
    }
  }

  bool parse_hex4(unsigned &out) {
    if (pos + 4 > len) return false;
    unsigned v = 0;
    for (int i = 0; i < 4; i++) {
      char c = s[pos++];
      v <<= 4;
      if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
      else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
      else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
      else return false;
    }
    out = v;
    return true;
  }

  bool parse_string(std::string &out) {
    ws();
    if (pos >= len || s[pos] != '"') {
      ok = false;
      return false;
    }
    pos++;
    out.clear();
    while (pos < len) {
      char c = s[pos++];
      if (c == '"') {
        return true;
      }
      if (c == '\\') {
        if (pos >= len) { ok = false; return false; }
        char e = s[pos++];
        switch (e) {
          case '"': out.push_back('"'); break;
          case '\\': out.push_back('\\'); break;
          case '/': out.push_back('/'); break;
          case 'b': out.push_back('\b'); break;
          case 'f': out.push_back('\f'); break;
          case 'n': out.push_back('\n'); break;
          case 'r': out.push_back('\r'); break;
          case 't': out.push_back('\t'); break;
          case 'u': {
            unsigned cp = 0;
            if (!parse_hex4(cp)) { ok = false; return false; }
            if (cp >= 0xD800 && cp <= 0xDBFF && pos + 6 <= len &&
                s[pos] == '\\' && s[pos + 1] == 'u') {
              pos += 2;
              unsigned lo = 0;
              if (!parse_hex4(lo)) { ok = false; return false; }
              if (lo >= 0xDC00 && lo <= 0xDFFF) {
                cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
              }
            }
            append_utf8(out, cp);
            break;
          }
          default: ok = false; return false;
        }
      } else {
        out.push_back(c);
      }
    }
    ok = false;
    return false;
  }

  bool parse_value(JVal &out) {
    if (++depth > 256) { ok = false; return false; }
    ws();
    if (pos >= len) { ok = false; depth--; return false; }
    char c = s[pos];
    if (c == '{') {
      pos++;
      out.type = JVal::J_OBJ;
      ws();
      if (pos < len && s[pos] == '}') {
        pos++;
        depth--;
        return true;
      }
      while (ok) {
        std::string key;
        if (!parse_string(key)) break;
        if (!consume(':')) break;
        JVal v;
        if (!parse_value(v)) break;
        out.obj.push_back(std::make_pair(std::move(key), std::move(v)));
        ws();
        if (pos < len && s[pos] == ',') { pos++; continue; }
        if (pos < len && s[pos] == '}') { pos++; depth--; return true; }
        ok = false;
        break;
      }
      depth--;
      ok = false;
      return false;
    }
    if (c == '[') {
      pos++;
      out.type = JVal::J_ARR;
      ws();
      if (pos < len && s[pos] == ']') {
        pos++;
        depth--;
        return true;
      }
      while (ok) {
        JVal v;
        if (!parse_value(v)) break;
        out.arr.push_back(std::move(v));
        ws();
        if (pos < len && s[pos] == ',') { pos++; continue; }
        if (pos < len && s[pos] == ']') { pos++; depth--; return true; }
        ok = false;
        break;
      }
      depth--;
      ok = false;
      return false;
    }
    if (c == '"') {
      out.type = JVal::J_STR;
      bool r = parse_string(out.str);
      depth--;
      return r;
    }
    if (c == 't') {
      if (pos + 4 <= len && memcmp(s + pos, "true", 4) == 0) {
        pos += 4;
        out.type = JVal::J_BOOL;
        out.b = true;
        depth--;
        return true;
      }
      ok = false; depth--; return false;
    }
    if (c == 'f') {
      if (pos + 5 <= len && memcmp(s + pos, "false", 5) == 0) {
        pos += 5;
        out.type = JVal::J_BOOL;
        out.b = false;
        depth--;
        return true;
      }
      ok = false; depth--; return false;
    }
    if (c == 'n') {
      if (pos + 4 <= len && memcmp(s + pos, "null", 4) == 0) {
        pos += 4;
        out.type = JVal::J_NULL;
        depth--;
        return true;
      }
      ok = false; depth--; return false;
    }
    if (c == '-' || (c >= '0' && c <= '9')) {
      const char *start = s + pos;
      char *end = nullptr;
      out.num = strtod(start, &end);
      if (end == start) { ok = false; depth--; return false; }
      pos += (size_t)(end - start);
      out.type = JVal::J_NUM;
      depth--;
      return true;
    }
    ok = false;
    depth--;
    return false;
  }
};

static double j_num(const JVal *o, const char *k, double def) {
  const JVal *v = o ? o->get(k) : nullptr;
  if (!v) return def;
  if (v->type == JVal::J_NUM) return v->num;
  if (v->type == JVal::J_BOOL) return v->b ? 1.0 : 0.0;
  return def;
}

static int j_int(const JVal *o, const char *k, int def) {
  return (int)std::llround(j_num(o, k, (double)def));
}

static bool j_bool(const JVal *o, const char *k, bool def) {
  const JVal *v = o ? o->get(k) : nullptr;
  if (!v) return def;
  if (v->type == JVal::J_BOOL) return v->b;
  if (v->type == JVal::J_NUM) return v->num != 0.0;
  return def;
}

static std::string j_str(const JVal *o, const char *k,
                         const std::string &def = std::string()) {
  const JVal *v = o ? o->get(k) : nullptr;
  if (!v) return def;
  if (v->type == JVal::J_STR) return v->str;
  return def;
}

static uint32_t j_uid(const JVal *o, const char *k, uint32_t def) {
  const JVal *v = o ? o->get(k) : nullptr;
  if (!v) return def;
  if (v->type == JVal::J_NUM) {
    if (v->num < 0.0) return 0;
    return (uint32_t)v->num;
  }
  return def;
}

static std::vector<Vec2> j_poly(const JVal *v) {
  std::vector<Vec2> out;
  if (!v || v->type != JVal::J_ARR) return out;
  for (const JVal &pt : v->arr) {
    if (pt.type == JVal::J_ARR && pt.arr.size() >= 2 &&
        pt.arr[0].type == JVal::J_NUM && pt.arr[1].type == JVal::J_NUM) {
      out.push_back(Vec2{ (float)pt.arr[0].num, (float)pt.arr[1].num });
    }
  }
  return out;
}

bool ed_load_json(EdProject &proj, const char *path) {
  if (!path || !*path) return false;
  FILE *f = fopen(path, "rb");
  if (!f) return false;
  fseek(f, 0, SEEK_END);
  long sz = ftell(f);
  if (sz < 0) {
    fclose(f);
    return false;
  }
  fseek(f, 0, SEEK_SET);
  std::vector<char> buf((size_t)sz + 1);
  size_t got = fread(buf.data(), 1, (size_t)sz, f);
  fclose(f);
  buf[got] = '\0';

  JParser p;
  p.s = buf.data();
  p.len = got;
  p.pos = 0;
  p.ok = true;
  JVal root;
  if (!p.parse_value(root) || !p.ok || root.type != JVal::J_OBJ) {
    return false;
  }

  EdProject staged;
  staged.player_start = EdPlayerStart{};

  if (const JVal *ps = root.get("player_start")) {
    staged.player_start.floor = j_int(ps, "floor", 1);
    staged.player_start.x = (float)j_num(ps, "x", 1840.0);
    staged.player_start.y = (float)j_num(ps, "y", 1520.0);
    staged.player_start.angle = (float)j_num(ps, "angle", 0.0);
  }

  if (const JVal *arr = root.get("floors")) {
    if (arr->type == JVal::J_ARR) {
      for (const JVal &v : arr->arr) {
        if (v.type != JVal::J_OBJ) continue;
        EdFloor o;
        o.id = j_int(&v, "id", (int)staged.floors.size());
        o.name = j_str(&v, "name", "Floor");
        o.area = j_int(&v, "area", 0);
        o.world_scale = (float)j_num(&v, "world_scale", ed_area_scale(o.area));
        o.ref_path = j_str(&v, "ref_path", "");
        o.ref_visible = j_bool(&v, "ref_visible", true);
        o.ref_opacity = (float)j_num(&v, "ref_opacity", 0.45);
        o.ref_x = (float)j_num(&v, "ref_x", 0.0);
        o.ref_y = (float)j_num(&v, "ref_y", 0.0);
        o.ref_scale = (float)j_num(&v, "ref_scale", 1.0);
        if (o.world_scale <= 0.01f) o.world_scale = ed_area_scale(o.area);
        if (o.ref_scale <= 0.01f) o.ref_scale = 1.0f;
        staged.floors.push_back(o);
      }
    }
  }

  if (const JVal *arr = root.get("rooms")) {
    if (arr->type == JVal::J_ARR) {
      for (const JVal &v : arr->arr) {
        if (v.type != JVal::J_OBJ) continue;
        EdRoom o;
        o.uid = j_uid(&v, "uid", 0);
        o.floor = j_int(&v, "floor", 0);
        o.name = j_str(&v, "name", "Room");
        o.label = j_str(&v, "label", "");
        o.label_x = (float)j_num(&v, "label_x", 0.0);
        o.label_y = (float)j_num(&v, "label_y", 0.0);
        o.label_size = (float)j_num(&v, "label_size", 0.0);
        if (o.label_size <= 0.5f) o.label_size = ED_DEFAULT_ROOM_LABEL_SIZE;
        o.initially_revealed = j_bool(&v, "initially_revealed", true);
        o.initially_outlined = j_bool(&v, "initially_outlined", false);
        o.reveal_section = j_str(&v, "reveal_section", "");
        o.reveal_order = j_int(&v, "reveal_order", 0);
        if (o.reveal_order < 0) o.reveal_order = 0;
        o.outline_only = j_bool(&v, "outline_only", false);
        o.color_mode = j_int(&v, "color_mode", 0);
        o.auto_walls = j_bool(&v, "auto_walls", true);
        o.from_walls = j_bool(&v, "from_walls", false);
        o.poly = j_poly(v.get("poly"));
        if (const JVal *curves = v.get("poly_curves")) {
          if (curves->type == JVal::J_ARR) {
            o.poly_curves.resize(o.poly.size());
            size_t lim = std::min(o.poly.size(), curves->arr.size());
            for (size_t k = 0; k < lim; k++) {
              const JVal &cv = curves->arr[k];
              if (cv.type == JVal::J_ARR && cv.arr.size() >= 2 &&
                  cv.arr[0].type == JVal::J_NUM &&
                  cv.arr[1].type == JVal::J_NUM) {
                o.poly_curves[k].active = true;
                o.poly_curves[k].cx = (float)cv.arr[0].num;
                o.poly_curves[k].cy = (float)cv.arr[1].num;
              }
            }
          }
        }
        if (const JVal *holes = v.get("holes")) {
          if (holes->type == JVal::J_ARR) {
            for (const JVal &h : holes->arr) {
              std::vector<Vec2> hp = j_poly(&h);
              if (!hp.empty()) o.holes.push_back(std::move(hp));
            }
          }
        }
        staged.rooms.push_back(std::move(o));
      }
    }
  }

  if (const JVal *arr = root.get("walls")) {
    if (arr->type == JVal::J_ARR) {
      for (const JVal &v : arr->arr) {
        if (v.type != JVal::J_OBJ) continue;
        EdWall o;
        o.uid = j_uid(&v, "uid", 0);
        o.floor = j_int(&v, "floor", 0);
        o.x0 = (float)j_num(&v, "x0", 0.0);
        o.y0 = (float)j_num(&v, "y0", 0.0);
        o.x1 = (float)j_num(&v, "x1", 0.0);
        o.y1 = (float)j_num(&v, "y1", 0.0);
        o.cx = (float)j_num(&v, "cx", 0.0);
        o.cy = (float)j_num(&v, "cy", 0.0);
        o.kind = j_int(&v, "kind", 0);
        o.cast_shadow = j_bool(&v, "cast_shadow", true);
        staged.walls.push_back(o);
      }
    }
  }

  if (const JVal *arr = root.get("doors")) {
    if (arr->type == JVal::J_ARR) {
      for (const JVal &v : arr->arr) {
        if (v.type != JVal::J_OBJ) continue;
        EdDoor o;
        o.uid = j_uid(&v, "uid", 0);
        o.floor = j_int(&v, "floor", 0);
        o.name = j_str(&v, "name", "Door");
        o.x = (float)j_num(&v, "x", 0.0);
        o.y = (float)j_num(&v, "y", 0.0);
        o.horizontal = j_bool(&v, "horizontal", true);
        o.width = (float)j_num(&v, "width", ED_DEFAULT_DOOR_WIDTH);
        o.thickness = (float)j_num(&v, "thickness", ED_DEFAULT_DOOR_THICKNESS);
        o.init_state = j_int(&v, "init_state", 0);
        o.mark = j_int(&v, "mark", 0);
        o.reveal_radius = (float)j_num(&v, "reveal_radius",
                                       ED_DEFAULT_DOOR_REVEAL_R);
        o.auto_unlock = j_bool(&v, "auto_unlock", false);
        o.required_item = j_int(&v, "required_item", ITEM_NONE);
        if (o.width <= 0.5f) o.width = ED_DEFAULT_DOOR_WIDTH;
        if (o.thickness <= 0.5f) o.thickness = ED_DEFAULT_DOOR_THICKNESS;
        if (o.reveal_radius <= 0.5f) {
          o.reveal_radius = ED_DEFAULT_DOOR_REVEAL_R;
        }
        staged.doors.push_back(std::move(o));
      }
    }
  }

  if (const JVal *arr = root.get("windows")) {
    if (arr->type == JVal::J_ARR) {
      for (const JVal &v : arr->arr) {
        if (v.type != JVal::J_OBJ) continue;
        EdWindow o;
        o.uid = j_uid(&v, "uid", 0);
        o.floor = j_int(&v, "floor", 0);
        o.x = (float)j_num(&v, "x", 0.0);
        o.y = (float)j_num(&v, "y", 0.0);
        o.horizontal = j_bool(&v, "horizontal", true);
        o.boarded = j_bool(&v, "boarded", false);
        staged.windows.push_back(o);
      }
    }
  }

  if (const JVal *arr = root.get("stairs")) {
    if (arr->type == JVal::J_ARR) {
      for (const JVal &v : arr->arr) {
        if (v.type != JVal::J_OBJ) continue;
        EdStair o;
        o.uid = j_uid(&v, "uid", 0);
        o.floor = j_int(&v, "floor", 0);
        o.name = j_str(&v, "name", "Stair");
        o.x0 = (float)j_num(&v, "x0", 0.0);
        o.y0 = (float)j_num(&v, "y0", 0.0);
        o.x1 = (float)j_num(&v, "x1", 0.0);
        o.y1 = (float)j_num(&v, "y1", 0.0);
        o.vertical_run = j_bool(&v, "vertical_run", true);
        o.step_count = j_int(&v, "step_count", 12);
        o.step_size = (float)j_num(&v, "step_size", 0.0);
        o.fade_dir = j_int(&v, "fade_dir", 1);
        o.rail_l = j_bool(&v, "rail_l", false);
        o.rail_r = j_bool(&v, "rail_r", false);
        o.rail_t = j_bool(&v, "rail_t", false);
        o.rail_b = j_bool(&v, "rail_b", false);
        o.is_landing = j_bool(&v, "is_landing", false);
        o.has_transition = j_bool(&v, "has_transition", false);
        o.target_floor = j_int(&v, "target_floor", 0);
        o.trans_dir = j_int(&v, "trans_dir", 0);
        o.keep_pos = j_bool(&v, "keep_pos", true);
        o.dest_x = (float)j_num(&v, "dest_x", 0.0);
        o.dest_y = (float)j_num(&v, "dest_y", 0.0);
        ed_stair_normalize_step_size(o);
        staged.stairs.push_back(std::move(o));
      }
    }
  }

  if (const JVal *arr = root.get("portals")) {
    if (arr->type == JVal::J_ARR) {
      for (const JVal &v : arr->arr) {
        if (v.type != JVal::J_OBJ) continue;
        EdPortal o;
        o.uid = j_uid(&v, "uid", 0);
        o.floor = j_int(&v, "floor", 0);
        o.kind = j_int(&v, "kind", 0);
        o.label = j_str(&v, "label", "");
        o.x = (float)j_num(&v, "x", 0.0);
        o.y = (float)j_num(&v, "y", 0.0);
        float default_w = o.kind == 1 ? ED_DEFAULT_ELEVATOR_W
                                      : ED_DEFAULT_PORTAL_W;
        float default_h = o.kind == 1 ? ED_DEFAULT_ELEVATOR_H
                                      : ED_DEFAULT_PORTAL_H;
        o.w = (float)j_num(&v, "w", default_w);
        o.h = (float)j_num(&v, "h", default_h);
        if (o.w <= 0.5f) o.w = default_w;
        if (o.h <= 0.5f) o.h = default_h;
        o.dest_floor = j_int(&v, "dest_floor", 0);
        o.dest_x = (float)j_num(&v, "dest_x", 0.0);
        o.dest_y = (float)j_num(&v, "dest_y", 0.0);
        o.lock_flag = j_int(&v, "lock_flag", 0);
        staged.portals.push_back(std::move(o));
      }
    }
  }

  if (const JVal *arr = root.get("facilities")) {
    if (arr->type == JVal::J_ARR) {
      for (const JVal &v : arr->arr) {
        if (v.type != JVal::J_OBJ) continue;
        EdFacility o;
        o.uid = j_uid(&v, "uid", 0);
        o.floor = j_int(&v, "floor", 0);
        o.type = j_int(&v, "type", 0);
        o.name = j_str(&v, "name", "");
        o.x = (float)j_num(&v, "x", 0.0);
        o.y = (float)j_num(&v, "y", 0.0);
        staged.facilities.push_back(std::move(o));
      }
    }
  }

  if (const JVal *arr = root.get("containers")) {
    if (arr->type == JVal::J_ARR) {
      for (const JVal &v : arr->arr) {
        if (v.type != JVal::J_OBJ) continue;
        EdContainer o;
        o.uid = j_uid(&v, "uid", 0);
        o.floor = j_int(&v, "floor", 0);
        o.kind = j_int(&v, "kind", 0);
        o.name = j_str(&v, "name", "Locker");
        o.x = (float)j_num(&v, "x", 0.0);
        o.y = (float)j_num(&v, "y", 0.0);
        o.w = (float)j_num(&v, "w", ED_DEFAULT_CONTAINER_W);
        o.h = (float)j_num(&v, "h", ED_DEFAULT_CONTAINER_H);
        if (o.w <= 0.5f) o.w = ED_DEFAULT_CONTAINER_W;
        if (o.h <= 0.5f) o.h = ED_DEFAULT_CONTAINER_H;
        o.required_item = j_int(&v, "required_item", ITEM_NONE);
        o.initially_open = j_bool(&v, "initially_open", false);
        staged.containers.push_back(std::move(o));
      }
    }
  }

  if (const JVal *arr = root.get("puzzles")) {
    if (arr->type == JVal::J_ARR) {
      for (const JVal &v : arr->arr) {
        if (v.type != JVal::J_OBJ) continue;
        EdPuzzle o;
        o.uid = j_uid(&v, "uid", 0);
        o.floor = j_int(&v, "floor", 0);
        o.kind = j_int(&v, "kind", 0);
        o.label = j_str(&v, "label", "Puzzle");
        o.x = (float)j_num(&v, "x", 0.0);
        o.y = (float)j_num(&v, "y", 0.0);
        o.code = j_str(&v, "code", "");
        if (const JVal *st = v.get("steps")) {
          if (st->type == JVal::J_ARR) {
            for (int k = 0; k < 3 && k < (int)st->arr.size(); k++) {
              if (st->arr[(size_t)k].type == JVal::J_NUM) {
                o.steps[k] = (int)std::llround(st->arr[(size_t)k].num);
              }
            }
          }
        }
        o.info_msg = j_str(&v, "info_msg", "");
        staged.puzzles.push_back(std::move(o));
      }
    }
  }

  if (const JVal *arr = root.get("items")) {
    if (arr->type == JVal::J_ARR) {
      for (const JVal &v : arr->arr) {
        if (v.type != JVal::J_OBJ) continue;
        EdItem o;
        o.uid = j_uid(&v, "uid", 0);
        o.floor = j_int(&v, "floor", 0);
        o.item_id = j_int(&v, "item_id", 0);
        o.count = j_int(&v, "count", 1);
        o.x = (float)j_num(&v, "x", 0.0);
        o.y = (float)j_num(&v, "y", 0.0);
        o.note = j_str(&v, "note", "");
        staged.items.push_back(std::move(o));
      }
    }
  }

  if (const JVal *arr = root.get("files")) {
    if (arr->type == JVal::J_ARR) {
      for (const JVal &v : arr->arr) {
        if (v.type != JVal::J_OBJ) continue;
        EdFile o;
        o.uid = j_uid(&v, "uid", 0);
        o.floor = j_int(&v, "floor", 0);
        o.file_id = j_int(&v, "file_id", 0);
        o.x = (float)j_num(&v, "x", 0.0);
        o.y = (float)j_num(&v, "y", 0.0);
        o.title = j_str(&v, "title", "");
        o.body = j_str(&v, "body", "");
        staged.files.push_back(std::move(o));
      }
    }
  }

  if (const JVal *arr = root.get("links")) {
    if (arr->type == JVal::J_ARR) {
      for (const JVal &v : arr->arr) {
        if (v.type != JVal::J_OBJ) continue;
        EdLink o;
        o.uid = j_uid(&v, "uid", 0);
        o.from_uid = j_uid(&v, "from_uid", 0);
        o.to_uid = j_uid(&v, "to_uid", 0);
        o.kind = j_int(&v, "kind", 0);
        o.note = j_str(&v, "note", "");
        staged.links.push_back(std::move(o));
      }
    }
  }

  /* Repair uid zero / duplicate-ish gaps by assigning fresh uids where needed
   * and making sure next_uid is strictly greater than every existing uid. */
  uint32_t max_uid = 0;
  auto track = [&](uint32_t u) { if (u > max_uid) max_uid = u; };
  for (const auto &o : staged.rooms) { track(o.uid); }
  for (const auto &o : staged.walls) { track(o.uid); }
  for (const auto &o : staged.doors) { track(o.uid); }
  for (const auto &o : staged.windows) { track(o.uid); }
  for (const auto &o : staged.stairs) { track(o.uid); }
  for (const auto &o : staged.portals) { track(o.uid); }
  for (const auto &o : staged.facilities) { track(o.uid); }
  for (const auto &o : staged.containers) { track(o.uid); }
  for (const auto &o : staged.puzzles) { track(o.uid); }
  for (const auto &o : staged.items) { track(o.uid); }
  for (const auto &o : staged.files) { track(o.uid); }
  for (const auto &o : staged.links) { track(o.uid); }
  uint32_t next_uid = j_uid(&root, "next_uid", max_uid + 1);
  if (next_uid <= max_uid) next_uid = max_uid + 1;
  if (next_uid == 0) next_uid = 1;
  staged.next_uid = next_uid;

  if (staged.floors.empty()) {
    /* keep at least one floor for a usable project */
    EdFloor f;
    f.id = 0;
    f.name = "1F";
    f.area = 0;
    f.world_scale = 2.75f;
    staged.floors.push_back(f);
  }
  staged.current_path = path;
  proj = std::move(staged);
  proj.undo_stack.clear();
  proj.redo_stack.clear();
  return true;
}

/* ------------------------------------------------------------------ */
/* Default project                                                     */
/* ------------------------------------------------------------------ */

void ed_init_default_project(EdProject &proj) {
  proj = EdProject();
  static const char *names[FLOOR_COUNT] = {
    "B1", "1F", "2F", "3F", "4F", "UG Lower", "UG Middle", "UG Upper"
  };
  /* FloorOrder = world FloorId order; reference files mapped to matching map. */
  static const char *refs[FLOOR_COUNT] = {
    "RESIDENT EVIL 2_20270101101044.png", /* B1 */
    "RESIDENT EVIL 2_20270101101035.png", /* 1F */
    "RESIDENT EVIL 2_20270101101051.png", /* 2F */
    "RESIDENT EVIL 2_20270101101056.png", /* 3F */
    "RESIDENT EVIL 2_20270101101102.png", /* 4F */
    "RESIDENT EVIL 2_20270101101130.png", /* UG Lower */
    "RESIDENT EVIL 2_20270101101121.png", /* UG Middle */
    "RESIDENT EVIL 2_20270101101126.png"  /* UG Upper */
  };
  for (int i = 0; i < FLOOR_COUNT; i++) {
    EdFloor f;
    f.id = i;
    f.name = names[i];
    f.area = i >= FLOOR_UG_LOWER ? 1 : 0;
    f.world_scale = ed_area_scale(f.area);
    f.ref_path = std::string(
        "reference/claire-2nd-run-hardcore/all-floors/") + refs[i];
    f.ref_visible = true;
    f.ref_opacity = 0.45f;
    ed_default_ref_offset(f.ref_path, &f.ref_x, &f.ref_y);
    f.ref_scale = 1.0f;
    proj.floors.push_back(f);
  }
  Vec2 ps = ed_world_to_px4(0, PLAYER_START_X, PLAYER_START_Y);
  proj.player_start.floor = FLOOR_1F;
  proj.player_start.x = ps.x;
  proj.player_start.y = ps.y;
  proj.player_start.angle = 0.0f;
  proj.next_uid = 1;
}

/* ------------------------------------------------------------------ */
/* Blueprint contour tracing                                           */
/* ------------------------------------------------------------------ */

struct EdLoop {
  std::vector<Vec2> pts;
  float area = 0.0f;
};

static float poly_signed_area(const std::vector<Vec2> &p) {
  double a = 0.0;
  for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
    a += (double)p[j].x * (double)p[i].y -
         (double)p[i].x * (double)p[j].y;
  }
  return (float)(a * 0.5);
}

static float point_seg_dist_sq(const Vec2 &p, const Vec2 &a, const Vec2 &b) {
  float dx = b.x - a.x;
  float dy = b.y - a.y;
  float l2 = dx * dx + dy * dy;
  if (l2 <= 1e-9f) {
    float ex = p.x - a.x, ey = p.y - a.y;
    return ex * ex + ey * ey;
  }
  float t = ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2;
  if (t < 0.0f) t = 0.0f;
  if (t > 1.0f) t = 1.0f;
  float qx = a.x + dx * t;
  float qy = a.y + dy * t;
  float ex = p.x - qx, ey = p.y - qy;
  return ex * ex + ey * ey;
}

static void rdp_mark(const std::vector<Vec2> &p, std::vector<char> &keep,
                     int i0, int i1, float eps) {
  if (i1 <= i0 + 1) return;
  float maxd = -1.0f;
  int idx = -1;
  for (int i = i0 + 1; i < i1; i++) {
    float d = point_seg_dist_sq(p[(size_t)i], p[(size_t)i0], p[(size_t)i1]);
    if (d > maxd) {
      maxd = d;
      idx = i;
    }
  }
  if (idx >= 0 && maxd > eps * eps) {
    keep[(size_t)idx] = 1;
    rdp_mark(p, keep, i0, idx, eps);
    rdp_mark(p, keep, idx, i1, eps);
  }
}

static std::vector<Vec2> simplify_closed_loop(const std::vector<Vec2> &raw,
                                               float eps) {
  std::vector<Vec2> pts = raw;
  if (pts.size() < 3) return pts;
  /* Find a real corner to rotate the loop to, so collinear compression does
   * not leave a redundant start point in the middle of a straight edge. */
  int n = (int)pts.size();
  int start = -1;
  for (int i = 0; i < n; i++) {
    Vec2 a = pts[(size_t)((i + n - 1) % n)];
    Vec2 b = pts[(size_t)i];
    Vec2 c = pts[(size_t)((i + 1) % n)];
    long long d0x = std::llround(b.x - a.x);
    long long d0y = std::llround(b.y - a.y);
    long long d1x = std::llround(c.x - b.x);
    long long d1y = std::llround(c.y - b.y);
    if (d0x != d1x || d0y != d1y) {
      start = i;
      break;
    }
  }
  if (start < 0) return pts;
  std::vector<Vec2> rot;
  rot.reserve(pts.size());
  for (int i = 0; i < n; i++) {
    rot.push_back(pts[(size_t)((start + i) % n)]);
  }
  /* Compress collinear vertices. */
  std::vector<Vec2> comp;
  comp.push_back(rot[0]);
  for (int i = 1; i < n; i++) {
    Vec2 a = comp.empty() ? rot[0] : comp.back();
    Vec2 b = rot[(size_t)i];
    Vec2 c = rot[(size_t)((i + 1) % n)];
    long long d0x = std::llround(b.x - a.x);
    long long d0y = std::llround(b.y - a.y);
    long long d1x = std::llround(c.x - b.x);
    long long d1y = std::llround(c.y - b.y);
    if (d0x != d1x || d0y != d1y) {
      comp.push_back(b);
    }
  }
  if (comp.size() < 3) return comp;
  /* Closed-loop RDP: split at the vertex farthest from comp[0]. */
  int m = (int)comp.size();
  int far_idx = 0;
  float best = -1.0f;
  for (int i = 1; i < m; i++) {
    float dx = comp[(size_t)i].x - comp[0].x;
    float dy = comp[(size_t)i].y - comp[0].y;
    float d = dx * dx + dy * dy;
    if (d > best) {
      best = d;
      far_idx = i;
    }
  }
  std::vector<Vec2> dup;
  dup.reserve((size_t)m + 1);
  for (int i = 0; i <= m; i++) dup.push_back(comp[(size_t)(i % m)]);
  std::vector<char> keep(dup.size(), 0);
  keep[0] = 1;
  keep[(size_t)far_idx] = 1;
  keep[(size_t)m] = 1;
  rdp_mark(dup, keep, 0, far_idx, eps);
  rdp_mark(dup, keep, far_idx, m, eps);
  std::vector<Vec2> out;
  for (int i = 0; i < m; i++) {
    if (keep[(size_t)i]) out.push_back(comp[(size_t)i]);
  }
  return out;
}

struct TraceEdge {
  int x0, y0, x1, y1;
  bool used;
};

static void trace_room_loops(const uint8_t *mask, int mw, int mh, int rid,
                             int bx0, int by0, int bx1, int by1,
                             std::vector<EdLoop> &out) {
  int ox = bx0 - 1;
  int oy = by0 - 1;
  int gw = bx1 - bx0 + 3;
  int gh = by1 - by0 + 3;
  if (gw <= 2 || gh <= 2 || gw > 4096 || gh > 4096) return;
  std::vector<uint8_t> inside((size_t)gw * (size_t)gh, 0);
  for (int gy = 0; gy < gh; gy++) {
    int y = oy + gy;
    if (y < 0 || y >= mh) continue;
    for (int gx = 0; gx < gw; gx++) {
      int x = ox + gx;
      if (x < 0 || x >= mw) continue;
      if (mask[(size_t)y * (size_t)mw + (size_t)x] == (uint8_t)rid) {
        inside[(size_t)gy * (size_t)gw + (size_t)gx] = 1;
      }
    }
  }
  auto is_in = [&](int x, int y) -> bool {
    if (x < 0 || y < 0 || x >= gw || y >= gh) return false;
    return inside[(size_t)y * (size_t)gw + (size_t)x] != 0;
  };
  std::vector<TraceEdge> edges;
  edges.reserve(512);
  std::unordered_map<uint64_t, std::vector<int>> starts;
  auto vkey = [](int x, int y) -> uint64_t {
    return ((uint64_t)(uint32_t)x << 32) | (uint64_t)(uint32_t)y;
  };
  auto add_edge = [&](int x0, int y0, int x1, int y1) {
    int idx = (int)edges.size();
    edges.push_back(TraceEdge{ x0, y0, x1, y1, false });
    starts[vkey(x0, y0)].push_back(idx);
  };
  for (int y = 0; y < gh; y++) {
    for (int x = 0; x < gw; x++) {
      if (!is_in(x, y)) continue;
      if (!is_in(x, y - 1)) add_edge(x, y, x + 1, y);
      if (!is_in(x + 1, y)) add_edge(x + 1, y, x + 1, y + 1);
      if (!is_in(x, y + 1)) add_edge(x + 1, y + 1, x, y + 1);
      if (!is_in(x - 1, y)) add_edge(x, y + 1, x, y);
    }
  }
  if (edges.empty()) return;
  auto pick_next = [&](int curx, int cury, int px, int py) -> int {
    auto it = starts.find(vkey(curx, cury));
    if (it == starts.end()) return -1;
    /* incoming direction normalized */
    int inx = (curx - px);
    int iny = (cury - py);
    if (inx) inx = inx > 0 ? 1 : -1;
    if (iny) iny = iny > 0 ? 1 : -1;
    int prefs[4][2] = {
      { -iny, inx }, /* right turn */
      { inx, iny },  /* straight */
      { iny, -inx }, /* left turn */
      { -inx, -iny } /* back */
    };
    for (int p = 0; p < 4; p++) {
      for (int idx : it->second) {
        if (edges[(size_t)idx].used) continue;
        int edx = edges[(size_t)idx].x1 - edges[(size_t)idx].x0;
        int edy = edges[(size_t)idx].y1 - edges[(size_t)idx].y0;
        if (edx == prefs[p][0] && edy == prefs[p][1]) {
          return idx;
        }
      }
    }
    for (int idx : it->second) {
      if (!edges[(size_t)idx].used) return idx;
    }
    return -1;
  };

  for (size_t e0 = 0; e0 < edges.size(); e0++) {
    if (edges[e0].used) continue;
    std::vector<Vec2> raw;
    TraceEdge &first = edges[e0];
    first.used = true;
    int startx = first.x0, starty = first.y0;
    int prevx = startx, prevy = starty;
    int curx = first.x1, cury = first.y1;
    raw.push_back(Vec2{ (float)startx, (float)starty });
    raw.push_back(Vec2{ (float)curx, (float)cury });
    int guard = 0;
    while ((curx != startx || cury != starty) && guard++ < 200000) {
      int next = pick_next(curx, cury, prevx, prevy);
      if (next < 0) break;
      edges[(size_t)next].used = true;
      prevx = curx;
      prevy = cury;
      curx = edges[(size_t)next].x1;
      cury = edges[(size_t)next].y1;
      if (curx != startx || cury != starty) {
        raw.push_back(Vec2{ (float)curx, (float)cury });
      }
    }
    if (curx != startx || cury != starty) continue;
    if (raw.size() < 4) continue;
    std::vector<Vec2> simp = simplify_closed_loop(raw, 1.35f);
    if (simp.size() < 3) continue;
    /* Convert from local corner grid to 4K pixels. Blueprint cell centers sit
     * on integer coordinates, so a cell edge is at index - 0.5. */
    for (Vec2 &p : simp) {
      p.x = p.x + (float)ox - 0.5f + (float)BP_X0;
      p.y = p.y + (float)oy - 0.5f + (float)BP_Y0;
    }
    EdLoop loop;
    loop.pts = std::move(simp);
    loop.area = poly_signed_area(loop.pts);
    if (std::fabs(loop.area) < 20.0f) continue;
    out.push_back(std::move(loop));
  }
}

/* ------------------------------------------------------------------ */
/* Game world import                                                   */
/* ------------------------------------------------------------------ */

static float rect_overlap_area(float ax0, float ay0, float ax1, float ay1,
                               float bx0, float by0, float bx1, float by1) {
  float x0 = std::max(ax0, bx0);
  float y0 = std::max(ay0, by0);
  float x1 = std::min(ax1, bx1);
  float y1 = std::min(ay1, by1);
  if (x1 <= x0 || y1 <= y0) return 0.0f;
  return (x1 - x0) * (y1 - y0);
}

void ed_import_game_world(EdProject &proj) {
  ed_init_default_project(proj);
  World w;
  world_init(&w);

  auto floor_area_of = [](int f) -> int {
    return f >= (int)FLOOR_UG_LOWER ? 1 : 0;
  };
  auto to4k = [&](int f, float wx, float wy) -> Vec2 {
    return ed_world_to_px4(floor_area_of(f), wx, wy);
  };
  auto scale_of = [&](int f) -> float {
    return ed_area_scale(floor_area_of(f));
  };

  /* ---------------- Rooms from exact 4K blueprint masks ---------------- */
  for (int f = 0; f < FLOOR_COUNT; f++) {
    int bw = 0, bh = 0;
    const uint8_t *room_mask = nullptr;
    const uint8_t *flags = nullptr;
    bool has_bp = world_floor_blueprint((FloorId)f, &bw, &bh, &room_mask,
                                        &flags);
    (void)flags;
    struct BB { int x0, y0, x1, y1; bool any; };
    std::vector<BB> bbox((size_t)ROOM_COUNT);
    for (int i = 0; i < ROOM_COUNT; i++) {
      bbox[(size_t)i] = BB{ bw, bh, -1, -1, false };
    }
    if (has_bp && room_mask) {
      for (int y = 0; y < bh; y++) {
        const uint8_t *row = room_mask + (size_t)y * (size_t)bw;
        for (int x = 0; x < bw; x++) {
          int rid = (int)row[x];
          if (rid <= 0 || rid > ROOM_COUNT) continue;
          BB &b = bbox[(size_t)(rid - 1)];
          if (!b.any) {
            b = BB{ x, y, x, y, true };
          } else {
            if (x < b.x0) b.x0 = x;
            if (x > b.x1) b.x1 = x;
            if (y < b.y0) b.y0 = y;
            if (y > b.y1) b.y1 = y;
          }
        }
      }
    }

    for (int i = 0; i < ROOM_COUNT; i++) {
      const Room &r = w.rooms[i];
      if ((int)r.floor != f) continue;
      std::vector<EdLoop> loops;
      if (has_bp && room_mask && bbox[(size_t)i].any) {
        const BB &b = bbox[(size_t)i];
        trace_room_loops(room_mask, bw, bh, i + 1, b.x0, b.y0, b.x1, b.y1,
                         loops);
      }
      if (loops.empty()) {
        /* Fallback to the room bounding box from the world metadata. */
        Vec2 p0 = to4k(f, r.bx0, r.by0);
        Vec2 p1 = to4k(f, r.bx1, r.by1);
        EdLoop fallback;
        fallback.pts = { Vec2{ p0.x, p0.y }, Vec2{ p1.x, p0.y },
                         Vec2{ p1.x, p1.y }, Vec2{ p0.x, p1.y } };
        fallback.area = std::fabs(poly_signed_area(fallback.pts));
        if (fallback.area > 0.0f) loops.push_back(std::move(fallback));
      }
      if (loops.empty()) continue;

      std::vector<int> outer_idx;
      std::vector<int> hole_idx;
      for (int li = 0; li < (int)loops.size(); li++) {
        if (loops[(size_t)li].area >= 0.0f) outer_idx.push_back(li);
        else hole_idx.push_back(li);
      }
      if (outer_idx.empty()) {
        for (int li = 0; li < (int)loops.size(); li++) {
          loops[(size_t)li].area = std::fabs(loops[(size_t)li].area);
          outer_idx.push_back(li);
        }
        hole_idx.clear();
      }
      std::sort(outer_idx.begin(), outer_idx.end(), [&](int a, int b) {
        return loops[(size_t)a].area > loops[(size_t)b].area;
      });
      Vec2 label_px = to4k(f, r.label_x, r.label_y);
      bool first_component = true;
      for (int oi : outer_idx) {
        EdLoop &outer = loops[(size_t)oi];
        EdRoom er;
        er.uid = proj.alloc_uid();
        er.floor = f;
        er.name = r.name ? r.name : "Room";
        if (first_component && r.label && r.label[0]) {
          er.label = r.label;
          er.label_x = label_px.x;
          er.label_y = label_px.y;
        } else {
          er.label.clear();
          er.label_x = label_px.x;
          er.label_y = label_px.y;
        }
        er.label_size = r.label_size > 0.5f ? r.label_size
                                            : ED_DEFAULT_ROOM_LABEL_SIZE;
        if (er.label_size <= 0.5f) {
          er.label_size = ED_DEFAULT_ROOM_LABEL_SIZE;
        }
        er.initially_revealed = r.initially_revealed;
        er.outline_only = r.outline_only;
        /* Imported rooms default to completed blue like the reference maps;
         * the one reference room shown as "Currently Searching" is red. */
        er.color_mode = 1;
        if (r.name && strcmp(r.name, "Private Collection Room") == 0) {
          er.color_mode = 2;
        }
        er.auto_walls = true;
        er.poly = outer.pts;
        for (int hi : hole_idx) {
          const EdLoop &hole = loops[(size_t)hi];
          if (!hole.pts.empty() &&
              ed_point_in_poly(outer.pts, hole.pts[0].x, hole.pts[0].y)) {
            er.holes.push_back(hole.pts);
          }
        }
        proj.rooms.push_back(std::move(er));
        first_component = false;
      }
      (void)r;
    }
  }

  /* ---------------- Doors ---------------- */
  std::vector<uint32_t> door_uid((size_t)DOOR_COUNT, 0);
  for (int i = 0; i < DOOR_COUNT; i++) {
    const Door &d = w.doors[i];
    EdDoor ed;
    ed.uid = proj.alloc_uid();
    door_uid[(size_t)i] = ed.uid;
    ed.floor = (int)d.floor;
    ed.name = d.name ? d.name : "Door";
    Vec2 p = to4k(ed.floor, d.x, d.y);
    ed.x = p.x;
    ed.y = p.y;
    ed.horizontal = d.horizontal;
    ed.width = d.width * scale_of(ed.floor);
    if (ed.width <= 0.5f) ed.width = ED_DEFAULT_DOOR_WIDTH;
    ed.thickness = ED_DEFAULT_DOOR_THICKNESS;
    if (ed.thickness <= 0.5f) ed.thickness = ED_DEFAULT_DOOR_THICKNESS;
    ed.init_state = (int)d.state;
    ed.mark = (int)d.mark;
    ed.reveal_radius = d.reveal_radius * scale_of(ed.floor);
    if (ed.reveal_radius <= 0.5f) {
      ed.reveal_radius = ED_DEFAULT_DOOR_REVEAL_R;
    }
    ed.auto_unlock = d.auto_unlock;
    ed.required_item = (int)d.required_item;
    proj.doors.push_back(std::move(ed));
  }

  /* ---------------- Windows ---------------- */
  for (int i = 0; i < WINDOW_COUNT; i++) {
    const WindowSpot &wn = w.windows[i];
    EdWindow ed;
    ed.uid = proj.alloc_uid();
    ed.floor = (int)wn.floor;
    Vec2 p = to4k(ed.floor, wn.x, wn.y);
    ed.x = p.x;
    ed.y = p.y;
    ed.horizontal = wn.horizontal;
    ed.boarded = wn.boarded;
    proj.windows.push_back(ed);
  }

  /* ---------------- Stairs (match StairLinks for transitions) ---------------- */
  std::vector<uint32_t> stair_uid((size_t)STAIR_COUNT, 0);
  for (int i = 0; i < STAIR_COUNT; i++) {
    const StairGraphic &s = w.stairs[i];
    EdStair es;
    es.uid = proj.alloc_uid();
    stair_uid[(size_t)i] = es.uid;
    es.floor = (int)s.floor;
    if (s.room_id >= 0 && s.room_id < ROOM_COUNT && w.rooms[s.room_id].name) {
      es.name = std::string(w.rooms[s.room_id].name) + " Stair";
    } else {
      es.name = "Stair";
    }
    Vec2 p0 = to4k(es.floor, s.x0, s.y0);
    Vec2 p1 = to4k(es.floor, s.x1, s.y1);
    es.x0 = std::min(p0.x, p1.x);
    es.y0 = std::min(p0.y, p1.y);
    es.x1 = std::max(p0.x, p1.x);
    es.y1 = std::max(p0.y, p1.y);
    es.vertical_run = s.vertical_run;
    es.step_count = s.lines > 0 ? s.lines : 12;
    if (s.step_size > 0.05f) {
      es.step_size = s.step_size * scale_of(es.floor);
    } else {
      es.step_size = 0.0f;
    }
    es.fade_dir = s.fade_dir;
    if (s.handrail) {
      if (es.vertical_run) {
        es.rail_l = true;
        es.rail_r = true;
      } else {
        es.rail_t = true;
        es.rail_b = true;
      }
    }
    es.has_transition = false;
    es.target_floor = (int)s.floor;
    es.trans_dir = 0;
    es.keep_pos = true;
    Vec2 mid{ (s.x0 + s.x1) * 0.5f, (s.y0 + s.y1) * 0.5f };
    Vec2 mid4 = to4k(es.floor, mid.x, mid.y);
    es.dest_x = mid4.x;
    es.dest_y = mid4.y;

    int best_link = -1;
    float best_overlap = 0.0f;
    int want_axis = s.vertical_run ? 1 : 0;
    for (int li = 0; li < STAIR_LINK_COUNT; li++) {
      const StairLink &lk = w.stair_links[li];
      if ((int)lk.from_floor != (int)s.floor) continue;
      if (lk.from_room >= 0 && lk.from_room != s.room_id) continue;
      if (lk.axis != want_axis) continue;
      float ov = rect_overlap_area(s.x0, s.y0, s.x1, s.y1,
                                   lk.x0, lk.y0, lk.x1, lk.y1);
      if (ov > best_overlap) {
        best_overlap = ov;
        best_link = li;
      }
    }
    if (best_link >= 0) {
      const StairLink &lk = w.stair_links[best_link];
      es.has_transition = true;
      es.target_floor = (int)lk.to_floor;
      es.trans_dir = lk.dir;
      es.keep_pos = lk.keep_pos;
      Vec2 dp = to4k(es.target_floor, lk.dest_x, lk.dest_y);
      es.dest_x = dp.x;
      es.dest_y = dp.y;
    }
    ed_stair_normalize_step_size(es);
    proj.stairs.push_back(std::move(es));
  }

  /* ---------------- Portals ---------------- */
  std::vector<uint32_t> portal_uid((size_t)PORTAL_COUNT, 0);
  for (int i = 0; i < PORTAL_COUNT; i++) {
    const PortalSpot &p = w.portals[i];
    EdPortal ep;
    ep.uid = proj.alloc_uid();
    portal_uid[(size_t)i] = ep.uid;
    ep.floor = (int)p.floor;
    ep.kind = (int)p.kind;
    ep.label = p.label ? p.label : "";
    Vec2 pos = to4k(ep.floor, p.x, p.y);
    ep.x = pos.x;
    ep.y = pos.y;
    if (ep.kind == PORTAL_ELEVATOR) {
      ep.w = ED_DEFAULT_ELEVATOR_W;
      ep.h = ED_DEFAULT_ELEVATOR_H;
    } else {
      ep.w = ED_DEFAULT_PORTAL_W;
      ep.h = ED_DEFAULT_PORTAL_H;
    }
    if (ep.w <= 0.5f) {
      ep.w = ep.kind == PORTAL_ELEVATOR ? ED_DEFAULT_ELEVATOR_W
                                        : ED_DEFAULT_PORTAL_W;
    }
    if (ep.h <= 0.5f) {
      ep.h = ep.kind == PORTAL_ELEVATOR ? ED_DEFAULT_ELEVATOR_H
                                        : ED_DEFAULT_PORTAL_H;
    }
    ep.dest_floor = (int)p.dest_floor;
    Vec2 dp = to4k(ep.dest_floor, p.dest_x, p.dest_y);
    ep.dest_x = dp.x;
    ep.dest_y = dp.y;
    ep.lock_flag = p.lock_flag;
    proj.portals.push_back(std::move(ep));
  }

  /* ---------------- Facilities ---------------- */
  for (int i = 0; i < FACILITY_COUNT; i++) {
    const Facility &fc = w.facilities[i];
    EdFacility ef;
    ef.uid = proj.alloc_uid();
    ef.floor = (int)fc.floor;
    ef.type = (int)fc.type;
    ef.name = fc.type == FAC_ITEMBOX ? "Item Box" : "Typewriter";
    Vec2 pos = to4k(ef.floor, fc.x, fc.y);
    ef.x = pos.x;
    ef.y = pos.y;
    proj.facilities.push_back(std::move(ef));
  }

  /* ---------------- Containers ---------------- */
  std::vector<uint32_t> container_uid((size_t)CONTAINER_COUNT, 0);
  for (int i = 0; i < CONTAINER_COUNT; i++) {
    const Container &c = w.containers[i];
    EdContainer ec;
    ec.uid = proj.alloc_uid();
    container_uid[(size_t)i] = ec.uid;
    ec.floor = (int)c.floor;
    ec.kind = (int)c.kind;
    ec.name = c.name ? c.name : "Container";
    Vec2 p0 = to4k(ec.floor, c.x0, c.y0);
    Vec2 p1 = to4k(ec.floor, c.x1, c.y1);
    ec.x = (p0.x + p1.x) * 0.5f;
    ec.y = (p0.y + p1.y) * 0.5f;
    ec.w = std::fabs(p1.x - p0.x);
    ec.h = std::fabs(p1.y - p0.y);
    if (ec.w <= 0.5f) ec.w = ED_DEFAULT_CONTAINER_W;
    if (ec.h <= 0.5f) ec.h = ED_DEFAULT_CONTAINER_H;
    ec.required_item = (int)c.required_item;
    ec.initially_open = c.opened;
    proj.containers.push_back(std::move(ec));
  }

  /* ---------------- Puzzles ---------------- */
  std::vector<uint32_t> puzzle_uid((size_t)PUZZLE_COUNT, 0);
  for (int i = 0; i < PUZZLE_COUNT; i++) {
    const PuzzleSpot &p = w.puzzles[i];
    EdPuzzle ep;
    ep.uid = proj.alloc_uid();
    puzzle_uid[(size_t)i] = ep.uid;
    ep.floor = (int)p.floor;
    ep.kind = (int)p.kind;
    ep.label = p.label ? p.label : "Puzzle";
    Vec2 pos = to4k(ep.floor, p.x, p.y);
    ep.x = pos.x;
    ep.y = pos.y;
    ep.code = p.code;
    ep.steps[0] = p.steps[0];
    ep.steps[1] = p.steps[1];
    ep.steps[2] = p.steps[2];
    ep.info_msg = p.info_msg ? p.info_msg : "";
    proj.puzzles.push_back(std::move(ep));
  }

  /* ---------------- World items (137) ---------------- */
  std::vector<uint32_t> item_uid((size_t)WORLD_ITEM_COUNT, 0);
  for (int i = 0; i < WORLD_ITEM_COUNT; i++) {
    const WorldItem &wi = w.items[i];
    EdItem ei;
    ei.uid = proj.alloc_uid();
    item_uid[(size_t)i] = ei.uid;
    ei.floor = (int)wi.floor;
    ei.item_id = (int)wi.item;
    ei.count = wi.count;
    Vec2 pos = to4k(ei.floor, wi.x, wi.y);
    ei.x = pos.x;
    ei.y = pos.y;
    if (wi.container_id >= 0) {
      ei.note = "In container #" + std::to_string(wi.container_id);
    }
    proj.items.push_back(std::move(ei));
  }

  /* ---------------- Files (15) ---------------- */
  std::vector<uint32_t> file_by_id(32, 0);
  for (int i = 0; i < WORLD_FILE_COUNT; i++) {
    const WorldFile &wf = w.world_files[i];
    EdFile ef;
    ef.uid = proj.alloc_uid();
    ef.floor = (int)wf.floor;
    ef.file_id = wf.file_id;
    Vec2 pos = to4k(ef.floor, wf.x, wf.y);
    ef.x = pos.x;
    ef.y = pos.y;
    const FileDef *fd = file_def(wf.file_id);
    if (fd) {
      ef.title = fd->title ? fd->title : "";
      ef.body = fd->body ? fd->body : "";
    } else {
      ef.title = "File " + std::to_string(wf.file_id);
    }
    if (ef.file_id >= 0 && ef.file_id < (int)file_by_id.size()) {
      file_by_id[(size_t)ef.file_id] = ef.uid;
    }
    proj.files.push_back(std::move(ef));
  }

  /* ---------------- Puzzle reward items + links ---------------- */
  for (int i = 0; i < PUZZLE_COUNT; i++) {
    const PuzzleSpot &p = w.puzzles[i];
    const uint32_t puid = puzzle_uid[(size_t)i];
    const int floor = (int)p.floor;
    Vec2 ppos = to4k(floor, p.x, p.y);
    for (int r = 0; r < 2; r++) {
      ItemId rid = r == 0 ? p.reward1 : p.reward2;
      int rcount = r == 0 ? p.reward1_count : p.reward2_count;
      if (rid == ITEM_NONE || rid < 0 || rid >= ITEM_COUNT) continue;
      if (rcount <= 0) rcount = 1;
      EdItem ei;
      ei.uid = proj.alloc_uid();
      ei.floor = floor;
      ei.item_id = (int)rid;
      ei.count = rcount;
      ei.x = ppos.x + (r == 0 ? 26.0f : 44.0f);
      ei.y = ppos.y + 24.0f;
      ei.note = "Puzzle reward";
      proj.items.push_back(ei);
      proj.add_link(puid, ei.uid, ELINK_CONTAINS,
                    std::string("Reward from ") + (p.label ? p.label : "puzzle"));
    }
  }

  /* Some key/quest items consumed by doors, containers and puzzles are not
   * present in the world item table (e.g. Heart Key, Detonator). Create a
   * canonical item node for each missing requirement so the logic graph is
   * complete and the links below have real endpoints. */
  auto add_synth_item = [&](int item_id, int count, int floor, Vec2 pos,
                            const char *note) {
    if (item_id < 0 || item_id >= ITEM_COUNT) return;
    for (const auto &it : proj.items) {
      if (it.item_id == item_id) return;
    }
    EdItem ei;
    ei.uid = proj.alloc_uid();
    ei.floor = floor;
    ei.item_id = item_id;
    ei.count = count > 0 ? count : 1;
    ei.x = pos.x;
    ei.y = pos.y;
    ei.note = note ? note : "";
    proj.items.push_back(std::move(ei));
  };
  {
    Vec2 p = to4k(FLOOR_1F, w.doors[11].x, w.doors[11].y);
    add_synth_item(ITEM_HEART_KEY, 1, FLOOR_1F, Vec2{ p.x, p.y + 34.0f },
                   "Key item (unlocks Heart-keyed doors)");
    p = to4k(FLOOR_2F, w.puzzles[9].x, w.puzzles[9].y);
    add_synth_item(ITEM_LEFT_ARM_BOOK, 1, FLOOR_2F,
                   Vec2{ p.x + 28.0f, p.y + 24.0f }, "Quest item for Art Statue");
    p = to4k(FLOOR_2F, w.puzzles[17].x, w.puzzles[17].y);
    add_synth_item(ITEM_USB_DONGLE, 1, FLOOR_2F,
                   Vec2{ p.x + 28.0f, p.y + 24.0f }, "Key item for S.T.A.R.S. PC");
    p = to4k(FLOOR_3F, w.puzzles[16].x, w.puzzles[16].y);
    add_synth_item(ITEM_DETONATOR, 1, FLOOR_3F,
                   Vec2{ p.x + 28.0f, p.y + 24.0f }, "Quest item for C4 Barricade");
    p = to4k(FLOOR_2F, w.puzzles[22].x, w.puzzles[22].y);
    add_synth_item(ITEM_POWER_PART, 2, FLOOR_2F,
                   Vec2{ p.x + 28.0f, p.y + 24.0f },
                   "Electronic parts for Power Panel");
  }

  /* ---------------- Canonical links ---------------- */
  auto find_items_of = [&](int item_id) {
    std::vector<uint32_t> out;
    for (const auto &it : proj.items) {
      if (it.item_id == item_id) out.push_back(it.uid);
    }
    return out;
  };
  auto add_links_item_to = [&](int item_id, uint32_t target, int kind,
                               const std::string &note) {
    std::vector<uint32_t> srcs = find_items_of(item_id);
    for (uint32_t src : srcs) {
      proj.add_link(src, target, kind, note);
    }
  };

  /* Item -> Door / Container unlocks */
  for (int i = 0; i < DOOR_COUNT; i++) {
    const Door &d = w.doors[i];
    if ((int)d.required_item >= 0) {
      add_links_item_to((int)d.required_item, door_uid[(size_t)i],
                        ELINK_UNLOCKS,
                        std::string("Unlocks ") + (d.name ? d.name : "door"));
    }
  }
  for (int i = 0; i < CONTAINER_COUNT; i++) {
    const Container &c = w.containers[i];
    if ((int)c.required_item >= 0) {
      add_links_item_to((int)c.required_item, container_uid[(size_t)i],
                        ELINK_UNLOCKS,
                        std::string("Unlocks ") + (c.name ? c.name : "container"));
    }
  }

  /* Container -> contained items */
  for (int i = 0; i < WORLD_ITEM_COUNT; i++) {
    const WorldItem &wi = w.items[i];
    if (wi.container_id < 0 || wi.container_id >= CONTAINER_COUNT) continue;
    proj.add_link(container_uid[(size_t)wi.container_id],
                  item_uid[(size_t)i], ELINK_CONTAINS,
                  wi.container_id >= 0 && w.containers[wi.container_id].name
                      ? std::string("Inside ") + w.containers[wi.container_id].name
                      : std::string("Contained item"));
  }

  /* Files -> hinted puzzles */
  for (int i = 0; i < PUZZLE_COUNT; i++) {
    const PuzzleSpot &p = w.puzzles[i];
    if (p.required_file < 0) continue;
    uint32_t fuid = 0;
    if (p.required_file < (int)file_by_id.size()) {
      fuid = file_by_id[(size_t)p.required_file];
    }
    if (fuid) {
      const FileDef *fd = file_def(p.required_file);
      proj.add_link(fuid, puzzle_uid[(size_t)i], ELINK_SOLVES,
                    fd && fd->title ? std::string("Hints ") + fd->title
                                    : std::string("Puzzle clue"));
    }
  }

  /* Item requirements for puzzles (Key/Item -> Puzzle unlocks) */
  static const ItemId kFuseboxReq[] = { ITEM_ELECTRICAL_PART };
  static const ItemId kKeycardReq[] = { ITEM_KEY_CARD };
  static const ItemId kGoddessReq[] = {
    ITEM_LION_MEDALLION, ITEM_UNICORN_MEDALLION, ITEM_MAIDEN_MEDALLION
  };
  static const ItemId kArtReq[] = { ITEM_LEFT_ARM_BOOK };
  static const ItemId kStarsReq[] = { ITEM_USB_DONGLE };
  static const ItemId kC4Req[] = { ITEM_DETONATOR };
  static const ItemId kJackReq[] = { ITEM_JACK_HANDLE };
  static const ItemId kValveReq[] = { ITEM_VALVE_HANDLE };
  static const ItemId kClockReq[] = { ITEM_LARGE_GEAR };
  static const ItemId kPanelReq[] = { ITEM_POWER_PART };
  static const ItemId kCardReq[] = { ITEM_GARAGE_CARD };
  for (int i = 0; i < PUZZLE_COUNT; i++) {
    const PuzzleSpot &p = w.puzzles[i];
    const ItemId *reqs = nullptr;
    int nreq = 0;
    switch (p.kind) {
      case PUZ_FUSEBOX:
        reqs = kFuseboxReq; nreq = 1; break;
      case PUZ_KEYCARD:
        reqs = kKeycardReq; nreq = 1; break;
      case PUZ_GODDESS:
        reqs = kGoddessReq; nreq = 3; break;
      case PUZ_ART_STATUE:
        reqs = kArtReq; nreq = 1; break;
      case PUZ_STARS_PC:
        reqs = kStarsReq; nreq = 1; break;
      case PUZ_C4:
        reqs = kC4Req; nreq = 1; break;
      case PUZ_JACK:
        reqs = kJackReq; nreq = 1; break;
      case PUZ_VALVE:
        reqs = kValveReq; nreq = 1; break;
      case PUZ_CLOCK:
        reqs = kClockReq; nreq = 1; break;
      case PUZ_POWER_PANEL:
        reqs = kPanelReq; nreq = 1; break;
      case PUZ_CARD_READER:
        reqs = kCardReq; nreq = 1; break;
      default:
        break;
    }
    for (int r = 0; r < nreq; r++) {
      add_links_item_to((int)reqs[r], puzzle_uid[(size_t)i], ELINK_UNLOCKS,
                        std::string("Required for ") +
                            (p.label ? p.label : "puzzle"));
    }
  }

  /* Puzzle -> unlocked doors / portals */
  for (int i = 0; i < PUZZLE_COUNT; i++) {
    const PuzzleSpot &p = w.puzzles[i];
    uint32_t puid = puzzle_uid[(size_t)i];
    const char *note = p.label ? p.label : "Puzzle";
    switch (p.kind) {
      case PUZ_FUSEBOX:
        for (int di = 0; di < DOOR_COUNT; di++) {
          if (w.doors[di].mark == DMARK_SHUTTER) {
            proj.add_link(puid, door_uid[(size_t)di], ELINK_TRIGGERS,
                          std::string(note) + " opens shutter");
          }
        }
        break;
      case PUZ_STARS_PC:
        proj.add_link(puid, door_uid[DOOR_ARMORY], ELINK_TRIGGERS,
                      "Unlocks Armory");
        break;
      case PUZ_C4:
        proj.add_link(puid, door_uid[DOOR_C4_MAIDEN], ELINK_TRIGGERS,
                      "Destroys barricade");
        break;
      case PUZ_JACK:
        proj.add_link(puid, door_uid[DOOR_LIBRARY_BRIDGE], ELINK_TRIGGERS,
                      "Unlocks library bridge");
        break;
      case PUZ_FIRE_VALVE:
        proj.add_link(puid, door_uid[DOOR_ROOF_FIRE], ELINK_TRIGGERS,
                      "Extinguishes fire");
        break;
      case PUZ_VALVE:
        proj.add_link(puid, door_uid[DOOR_STEAM_BARRIER], ELINK_TRIGGERS,
                      "Shuts off steam");
        break;
      case PUZ_POWER_PANEL:
        proj.add_link(puid, door_uid[DOOR_POWER_PANEL_GATE], ELINK_TRIGGERS,
                      "Restores power");
        break;
      case PUZ_CARD_READER:
        proj.add_link(puid, door_uid[DOOR_GARAGE_EXIT], ELINK_TRIGGERS,
                      "Opens garage gate");
        break;
      case PUZ_GODDESS:
        for (int pi = 0; pi < PORTAL_COUNT; pi++) {
          if (w.portals[pi].lock_flag == 1) {
            proj.add_link(puid, portal_uid[(size_t)pi], ELINK_TRIGGERS,
                          "Opens secret passage");
          }
        }
        break;
      case PUZ_ELEV_POWER:
        for (int pi = 0; pi < PORTAL_COUNT; pi++) {
          if (w.portals[pi].lock_flag == 2) {
            proj.add_link(puid, portal_uid[(size_t)pi], ELINK_TRIGGERS,
                          "Powers express elevator");
          }
        }
        break;
      default:
        break;
    }
  }

  /* Paired portals -> ELINK_CONNECTS */
  for (int i = 0; i < PORTAL_COUNT; i++) {
    const PortalSpot &a = w.portals[i];
    for (int j = i + 1; j < PORTAL_COUNT; j++) {
      const PortalSpot &b = w.portals[j];
      if (a.floor != b.dest_floor || b.floor != a.dest_floor) continue;
      if (a.kind != b.kind) continue;
      float d1 = std::fabs(a.dest_x - b.x) + std::fabs(a.dest_y - b.y);
      float d2 = std::fabs(b.dest_x - a.x) + std::fabs(b.dest_y - a.y);
      if (d1 < 0.25f && d2 < 0.25f) {
        proj.add_link(portal_uid[(size_t)i], portal_uid[(size_t)j],
                      ELINK_CONNECTS, "Paired portal");
      }
    }
  }

  /* Paired stairs (transitions) -> ELINK_CONNECTS */
  for (int i = 0; i < STAIR_COUNT; i++) {
    if (!proj.stairs[(size_t)i].has_transition) continue;
    const EdStair &a = proj.stairs[(size_t)i];
    const EdStair &b = a; /* alias to keep reads explicit */
    float dest_x = b.dest_x;
    float dest_y = b.dest_y;
    for (int j = i + 1; j < STAIR_COUNT; j++) {
      const EdStair &sj = proj.stairs[(size_t)j];
      if (sj.floor != a.target_floor) continue;
      bool inside = dest_x >= sj.x0 - 20.0f && dest_x <= sj.x1 + 20.0f &&
                    dest_y >= sj.y0 - 20.0f && dest_y <= sj.y1 + 20.0f;
      if (!inside) continue;
      if (sj.has_transition && sj.target_floor != a.floor) continue;
      proj.add_link(a.uid, sj.uid, ELINK_CONNECTS, "Stair transition");
      break;
    }
  }

  /* Player start conversion. */
  Vec2 ps = ed_world_to_px4(0, PLAYER_START_X, PLAYER_START_Y);
  proj.player_start.floor = FLOOR_1F;
  proj.player_start.x = ps.x;
  proj.player_start.y = ps.y;
  proj.player_start.angle = 0.0f;

  proj.undo_stack.clear();
  proj.redo_stack.clear();
  proj.current_path.clear();
}

/* ------------------------------------------------------------------ */
/* C header export                                                     */
/* ------------------------------------------------------------------ */

static std::string c_escape(const std::string &s) {
  std::string out;
  for (unsigned char c : s) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (c < 0x20) {
          char buf[8];
          snprintf(buf, sizeof(buf), "\\x%02x", (unsigned)c);
          out += buf;
        } else {
          out.push_back((char)c);
        }
        break;
    }
  }
  return out;
}

static void h_str(FILE *f, const std::string &s) {
  fprintf(f, "\"%s\"", c_escape(s).c_str());
}

static int room_vertex_count(const EdRoom &r) {
  int n = (int)r.poly.size();
  for (const auto &h : r.holes) n += (int)h.size();
  return n;
}

bool ed_export_c_header(const EdProject &proj, const char *path) {
  if (!path || !*path) return false;
  FILE *f = fopen(path, "wb");
  if (!f) return false;
  fputs("/* Auto-generated by ink-ribbon-editor. Do not edit by hand. */\n", f);
  fputs("#ifndef INK_RIBBON_EDITOR_EXPORT_H\n", f);
  fputs("#define INK_RIBBON_EDITOR_EXPORT_H\n\n", f);
  fputs("/* Summary of rooms, walls, entities, player start and links. */\n", f);
  fprintf(f, "#define EDX_FLOOR_COUNT %d\n", (int)proj.floors.size());
  fprintf(f, "#define EDX_ROOM_COUNT %d\n", (int)proj.rooms.size());
  fprintf(f, "#define EDX_WALL_COUNT %d\n", (int)proj.walls.size());
  fprintf(f, "#define EDX_DOOR_COUNT %d\n", (int)proj.doors.size());
  fprintf(f, "#define EDX_WINDOW_COUNT %d\n", (int)proj.windows.size());
  fprintf(f, "#define EDX_STAIR_COUNT %d\n", (int)proj.stairs.size());
  fprintf(f, "#define EDX_PORTAL_COUNT %d\n", (int)proj.portals.size());
  fprintf(f, "#define EDX_FACILITY_COUNT %d\n", (int)proj.facilities.size());
  fprintf(f, "#define EDX_CONTAINER_COUNT %d\n", (int)proj.containers.size());
  fprintf(f, "#define EDX_PUZZLE_COUNT %d\n", (int)proj.puzzles.size());
  fprintf(f, "#define EDX_ITEM_COUNT %d\n", (int)proj.items.size());
  fprintf(f, "#define EDX_FILE_COUNT %d\n", (int)proj.files.size());
  fprintf(f, "#define EDX_LINK_COUNT %d\n\n", (int)proj.links.size());

  fputs("typedef struct EdxFloor {\n"
        "  int id;\n"
        "  const char *name;\n"
        "  int area;\n"
        "  float world_scale;\n"
        "  const char *ref_path;\n"
        "} EdxFloor;\n\n", f);
  fputs("typedef struct EdxRoom {\n"
        "  unsigned uid;\n"
        "  int floor;\n"
        "  const char *name;\n"
        "  const char *label;\n"
        "  float label_x, label_y;\n"
        "  int outline_only;\n"
        "  int color_mode;\n"
        "  int auto_walls;\n"
        "  int vertex_count;\n"
        "  float min_x, min_y, max_x, max_y;\n"
        "} EdxRoom;\n\n", f);
  fputs("typedef struct EdxWall {\n"
        "  unsigned uid;\n"
        "  int floor;\n"
        "  float x0, y0, x1, y1, cx, cy;\n"
        "  int kind;\n"
        "  int cast_shadow;\n"
        "} EdxWall;\n\n", f);
  fputs("typedef struct EdxDoor {\n"
        "  unsigned uid;\n"
        "  int floor;\n"
        "  const char *name;\n"
        "  float x, y, width;\n"
        "  int horizontal, init_state, mark, required_item;\n"
        "} EdxDoor;\n\n", f);
  fputs("typedef struct EdxStair {\n"
        "  unsigned uid;\n"
        "  int floor;\n"
        "  float x0, y0, x1, y1, dest_x, dest_y, step_size;\n"
        "  int target_floor, trans_dir, has_transition, step_count, fade_dir;\n"
        "} EdxStair;\n\n", f);
  fputs("typedef struct EdxPortal {\n"
        "  unsigned uid;\n"
        "  int floor, kind, dest_floor, lock_flag;\n"
        "  float x, y, w, h, dest_x, dest_y;\n"
        "  const char *label;\n"
        "} EdxPortal;\n\n", f);
  fputs("typedef struct EdxEntity {\n"
        "  unsigned uid;\n"
        "  int floor;\n"
        "  int kind; /* facility type / container kind / puzzle kind / item id / file id */\n"
        "  const char *name;\n"
        "  float x, y, w, h;\n"
        "  int count_or_state;\n"
        "} EdxEntity;\n\n", f);
  fputs("typedef struct EdxLink {\n"
        "  unsigned uid;\n"
        "  unsigned from_uid, to_uid;\n"
        "  int kind;\n"
        "  const char *note;\n"
        "} EdxLink;\n\n", f);

  fputs("static const EdxFloor g_edx_floors[] = {\n", f);
  if (proj.floors.empty()) {
    fputs("  { 0, \"\", 0, 0.0f, \"\" }\n", f);
  } else {
    for (size_t i = 0; i < proj.floors.size(); i++) {
      const EdFloor &o = proj.floors[i];
      fprintf(f, "  { %d, ", o.id);
      h_str(f, o.name);
      fprintf(f, ", %d, %.6gf, ", o.area, (double)o.world_scale);
      h_str(f, o.ref_path);
      fprintf(f, " }%s\n", i + 1 < proj.floors.size() ? "," : "");
    }
  }
  fputs("};\n\n", f);

  fputs("static const EdxRoom g_edx_rooms[] = {\n", f);
  if (proj.rooms.empty()) {
    fputs("  { 0, 0, \"\", \"\", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }\n", f);
  } else {
    for (size_t i = 0; i < proj.rooms.size(); i++) {
      const EdRoom &o = proj.rooms[i];
      float minx = 0.0f, miny = 0.0f, maxx = 0.0f, maxy = 0.0f;
      if (!o.poly.empty()) {
        minx = maxx = o.poly[0].x;
        miny = maxy = o.poly[0].y;
        for (const auto &p : o.poly) {
          if (p.x < minx) minx = p.x;
          if (p.y < miny) miny = p.y;
          if (p.x > maxx) maxx = p.x;
          if (p.y > maxy) maxy = p.y;
        }
      }
      fprintf(f, "  { %u, %d, ", (unsigned)o.uid, o.floor);
      h_str(f, o.name);
      fputs(", ", f);
      h_str(f, o.label);
      fprintf(f, ", %.3ff, %.3ff, %d, %d, %d, %d, %.3ff, %.3ff, %.3ff, %.3ff }%s\n",
              (double)o.label_x, (double)o.label_y,
              o.outline_only ? 1 : 0, o.color_mode, o.auto_walls ? 1 : 0,
              room_vertex_count(o),
              (double)minx, (double)miny, (double)maxx, (double)maxy,
              i + 1 < proj.rooms.size() ? "," : "");
    }
  }
  fputs("};\n\n", f);

  fputs("static const EdxWall g_edx_walls[] = {\n", f);
  if (proj.walls.empty()) {
    fputs("  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }\n", f);
  } else {
    for (size_t i = 0; i < proj.walls.size(); i++) {
      const EdWall &o = proj.walls[i];
      fprintf(f, "  { %u, %d, %.3ff, %.3ff, %.3ff, %.3ff, %.3ff, %.3ff, %d, %d }%s\n",
              (unsigned)o.uid, o.floor,
              (double)o.x0, (double)o.y0, (double)o.x1, (double)o.y1,
              (double)o.cx, (double)o.cy, o.kind, o.cast_shadow ? 1 : 0,
              i + 1 < proj.walls.size() ? "," : "");
    }
  }
  fputs("};\n\n", f);

  fputs("static const EdxDoor g_edx_doors[] = {\n", f);
  if (proj.doors.empty()) {
    fputs("  { 0, 0, \"\", 0, 0, 0, 0, 0, 0, -1 }\n", f);
  } else {
    for (size_t i = 0; i < proj.doors.size(); i++) {
      const EdDoor &o = proj.doors[i];
      fprintf(f, "  { %u, %d, ", (unsigned)o.uid, o.floor);
      h_str(f, o.name);
      fprintf(f, ", %.3ff, %.3ff, %.3ff, %d, %d, %d, %d }%s\n",
              (double)o.x, (double)o.y, (double)o.width,
              o.horizontal ? 1 : 0, o.init_state, o.mark, o.required_item,
              i + 1 < proj.doors.size() ? "," : "");
    }
  }
  fputs("};\n\n", f);

  fputs("static const EdxStair g_edx_stairs[] = {\n", f);
  if (proj.stairs.empty()) {
    fputs("  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }\n", f);
  } else {
    for (size_t i = 0; i < proj.stairs.size(); i++) {
      const EdStair &o = proj.stairs[i];
      fprintf(f, "  { %u, %d, %.3ff, %.3ff, %.3ff, %.3ff, %.3ff, %.3ff, %.3ff, %d, %d, %d, %d, %d }%s\n",
              (unsigned)o.uid, o.floor,
              (double)o.x0, (double)o.y0, (double)o.x1, (double)o.y1,
              (double)o.dest_x, (double)o.dest_y, (double)o.step_size,
              o.target_floor, o.trans_dir, o.has_transition ? 1 : 0,
              o.step_count, o.fade_dir,
              i + 1 < proj.stairs.size() ? "," : "");
    }
  }
  fputs("};\n\n", f);

  fputs("static const EdxPortal g_edx_portals[] = {\n", f);
  if (proj.portals.empty()) {
    fputs("  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, \"\" }\n", f);
  } else {
    for (size_t i = 0; i < proj.portals.size(); i++) {
      const EdPortal &o = proj.portals[i];
      fprintf(f, "  { %u, %d, %d, %d, %d, %.3ff, %.3ff, %.3ff, %.3ff, %.3ff, %.3ff, ",
              (unsigned)o.uid, o.floor, o.kind, o.dest_floor, o.lock_flag,
              (double)o.x, (double)o.y, (double)o.w, (double)o.h,
              (double)o.dest_x, (double)o.dest_y);
      h_str(f, o.label);
      fprintf(f, " }%s\n", i + 1 < proj.portals.size() ? "," : "");
    }
  }
  fputs("};\n\n", f);

  fputs("static const EdxEntity g_edx_entities[] = {\n", f);
  size_t ent_total = proj.facilities.size() + proj.containers.size() +
                     proj.puzzles.size() + proj.items.size() +
                     proj.files.size() + proj.windows.size();
  if (ent_total == 0) {
    fputs("  { 0, 0, 0, \"\", 0, 0, 0, 0, 0 }\n", f);
  } else {
    size_t emitted = 0;
    auto sep = [&]() -> const char * {
      emitted++;
      return emitted < ent_total ? "," : "";
    };
    for (const auto &o : proj.facilities) {
      fprintf(f, "  { %u, %d, %d, ", (unsigned)o.uid, o.floor, o.type);
      h_str(f, o.name);
      fprintf(f, ", %.3ff, %.3ff, 0.0f, 0.0f, 0 }%s\n",
              (double)o.x, (double)o.y, sep());
    }
    for (const auto &o : proj.containers) {
      fprintf(f, "  { %u, %d, %d, ", (unsigned)o.uid, o.floor, o.kind);
      h_str(f, o.name);
      fprintf(f, ", %.3ff, %.3ff, %.3ff, %.3ff, %d }%s\n",
              (double)o.x, (double)o.y, (double)o.w, (double)o.h,
              o.required_item, sep());
    }
    for (const auto &o : proj.puzzles) {
      fprintf(f, "  { %u, %d, %d, ", (unsigned)o.uid, o.floor, o.kind);
      h_str(f, o.label);
      fprintf(f, ", %.3ff, %.3ff, 0.0f, 0.0f, 0 }%s\n",
              (double)o.x, (double)o.y, sep());
    }
    for (const auto &o : proj.items) {
      const ItemDef *d = item_def((ItemId)o.item_id);
      fprintf(f, "  { %u, %d, %d, ", (unsigned)o.uid, o.floor, o.item_id);
      h_str(f, d && d->name ? std::string(d->name) : std::string("Item"));
      fprintf(f, ", %.3ff, %.3ff, 0.0f, 0.0f, %d }%s\n",
              (double)o.x, (double)o.y, o.count, sep());
    }
    for (const auto &o : proj.files) {
      fprintf(f, "  { %u, %d, %d, ", (unsigned)o.uid, o.floor, o.file_id);
      h_str(f, o.title);
      fprintf(f, ", %.3ff, %.3ff, 0.0f, 0.0f, 0 }%s\n",
              (double)o.x, (double)o.y, sep());
    }
    for (const auto &o : proj.windows) {
      fputs("  { ", f);
      fprintf(f, "%u, %d, %d, \"Window\", %.3ff, %.3ff, 0.0f, 0.0f, %d }%s\n",
              (unsigned)o.uid, o.floor, o.horizontal ? 1 : 0,
              (double)o.x, (double)o.y, o.boarded ? 1 : 0, sep());
    }
  }
  fputs("};\n\n", f);

  fputs("static const EdxLink g_edx_links[] = {\n", f);
  if (proj.links.empty()) {
    fputs("  { 0, 0, 0, 0, \"\" }\n", f);
  } else {
    for (size_t i = 0; i < proj.links.size(); i++) {
      const EdLink &o = proj.links[i];
      fprintf(f, "  { %u, %u, %u, %d, ",
              (unsigned)o.uid, (unsigned)o.from_uid, (unsigned)o.to_uid,
              o.kind);
      h_str(f, o.note);
      fprintf(f, " }%s\n", i + 1 < proj.links.size() ? "," : "");
    }
  }
  fputs("};\n\n", f);

  fprintf(f, "static const float g_edx_player_start[4] = { %d, %.3ff, %.3ff, %.5ff };\n",
          proj.player_start.floor, (double)proj.player_start.x,
          (double)proj.player_start.y, (double)proj.player_start.angle);
  fputs("\n#endif /* INK_RIBBON_EDITOR_EXPORT_H */\n", f);
  fclose(f);
  return true;
}
