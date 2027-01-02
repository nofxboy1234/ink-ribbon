#include "world.h"
#include "world_internal.h"

#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static const float kPxOx = 1768.0f;
static const float kPxOy = 460.0f;

/* ------------------------------------------------------------------ */
/* String arena (freed/rebuilt on every custom level load)             */
/* ------------------------------------------------------------------ */

static char **s_arena = NULL;
static int s_arena_count = 0;
static int s_arena_cap = 0;

static void arena_reset(void) {
  for (int i = 0; i < s_arena_count; i++) {
    free(s_arena[i]);
  }
  free(s_arena);
  s_arena = NULL;
  s_arena_count = 0;
  s_arena_cap = 0;
}

static char *arena_strdup(const char *src) {
  if (!src) {
    src = "";
  }
  size_t n = strlen(src);
  char *copy = (char *)malloc(n + 1u);
  if (!copy) {
    return NULL;
  }
  memcpy(copy, src, n + 1u);
  if (s_arena_count >= s_arena_cap) {
    int new_cap = s_arena_cap ? s_arena_cap * 2 : 64;
    char **na = (char **)realloc(s_arena, (size_t)new_cap * sizeof(char *));
    if (!na) {
      free(copy);
      return NULL;
    }
    s_arena = na;
    s_arena_cap = new_cap;
  }
  s_arena[s_arena_count++] = copy;
  return copy;
}

/* ------------------------------------------------------------------ */
/* Minimal C11 JSON DOM parser                                         */
/* ------------------------------------------------------------------ */

typedef enum JType {
  J_NULL = 0,
  J_BOOL,
  J_NUM,
  J_STR,
  J_ARR,
  J_OBJ
} JType;

typedef struct JVal JVal;
typedef struct JMember {
  char *key;
  JVal *val;
} JMember;

struct JVal {
  JType type;
  bool b;
  double num;
  char *str;
  JVal **items;
  int nitem;
  JMember *members;
  int nmembers;
};

static void jval_free(JVal *v) {
  if (!v) {
    return;
  }
  if (v->type == J_STR) {
    free(v->str);
  } else if (v->type == J_ARR) {
    for (int i = 0; i < v->nitem; i++) {
      jval_free(v->items[i]);
    }
    free(v->items);
  } else if (v->type == J_OBJ) {
    for (int i = 0; i < v->nmembers; i++) {
      free(v->members[i].key);
      jval_free(v->members[i].val);
    }
    free(v->members);
  }
  free(v);
}

typedef struct JParser {
  const char *s;
  size_t len;
  size_t pos;
  bool ok;
  int depth;
} JParser;

static void jp_ws(JParser *p) {
  while (p->pos < p->len) {
    char c = p->s[p->pos];
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
      p->pos++;
    } else {
      break;
    }
  }
}

static bool jp_consume(JParser *p, char c) {
  jp_ws(p);
  if (p->pos < p->len && p->s[p->pos] == c) {
    p->pos++;
    return true;
  }
  p->ok = false;
  return false;
}

static bool jp_hex4(JParser *p, unsigned *out) {
  if (p->pos + 4 > p->len) {
    return false;
  }
  unsigned v = 0;
  for (int i = 0; i < 4; i++) {
    char c = p->s[p->pos++];
    v <<= 4;
    if (c >= '0' && c <= '9') {
      v |= (unsigned)(c - '0');
    } else if (c >= 'a' && c <= 'f') {
      v |= (unsigned)(c - 'a' + 10);
    } else if (c >= 'A' && c <= 'F') {
      v |= (unsigned)(c - 'A' + 10);
    } else {
      return false;
    }
  }
  *out = v;
  return true;
}

static void jp_utf8(char **buf, size_t *len, size_t *cap, unsigned cp) {
  char tmp[4];
  size_t n = 0;
  if (cp < 0x80u) {
    tmp[0] = (char)cp;
    n = 1;
  } else if (cp < 0x800u) {
    tmp[0] = (char)(0xC0u | (cp >> 6));
    tmp[1] = (char)(0x80u | (cp & 0x3Fu));
    n = 2;
  } else if (cp < 0x10000u) {
    tmp[0] = (char)(0xE0u | (cp >> 12));
    tmp[1] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
    tmp[2] = (char)(0x80u | (cp & 0x3Fu));
    n = 3;
  } else {
    tmp[0] = (char)(0xF0u | (cp >> 18));
    tmp[1] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
    tmp[2] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
    tmp[3] = (char)(0x80u | (cp & 0x3Fu));
    n = 4;
  }
  if (*len + n + 1u > *cap) {
    size_t nc = *cap ? *cap * 2u : 64u;
    while (nc < *len + n + 1u) {
      nc *= 2u;
    }
    char *nb = (char *)realloc(*buf, nc);
    if (!nb) {
      return;
    }
    *buf = nb;
    *cap = nc;
  }
  memcpy(*buf + *len, tmp, n);
  *len += n;
}

static bool jp_string(JParser *p, char **out) {
  jp_ws(p);
  if (p->pos >= p->len || p->s[p->pos] != '"') {
    p->ok = false;
    return false;
  }
  p->pos++;
  char *buf = NULL;
  size_t len = 0;
  size_t cap = 0;
  while (p->pos < p->len) {
    char c = p->s[p->pos++];
    if (c == '"') {
      if (!buf) {
        buf = (char *)malloc(1u);
        if (!buf) {
          p->ok = false;
          return false;
        }
      }
      buf[len] = '\0';
      *out = buf;
      return true;
    }
    if (c == '\\') {
      if (p->pos >= p->len) {
        free(buf);
        p->ok = false;
        return false;
      }
      char e = p->s[p->pos++];
      char lit = 0;
      switch (e) {
        case '"': lit = '"'; break;
        case '\\': lit = '\\'; break;
        case '/': lit = '/'; break;
        case 'b': lit = '\b'; break;
        case 'f': lit = '\f'; break;
        case 'n': lit = '\n'; break;
        case 'r': lit = '\r'; break;
        case 't': lit = '\t'; break;
        case 'u': {
          unsigned cp = 0;
          if (!jp_hex4(p, &cp)) {
            free(buf);
            p->ok = false;
            return false;
          }
          if (cp >= 0xD800u && cp <= 0xDBFFu && p->pos + 6 <= p->len &&
              p->s[p->pos] == '\\' && p->s[p->pos + 1] == 'u') {
            p->pos += 2;
            unsigned lo = 0;
            if (!jp_hex4(p, &lo)) {
              free(buf);
              p->ok = false;
              return false;
            }
            if (lo >= 0xDC00u && lo <= 0xDFFFu) {
              cp = 0x10000u + ((cp - 0xD800u) << 10) + (lo - 0xDC00u);
            }
          }
          jp_utf8(&buf, &len, &cap, cp);
          if (!buf) {
            p->ok = false;
            return false;
          }
          continue;
        }
        default:
          free(buf);
          p->ok = false;
          return false;
      }
      if (len + 2u > cap) {
        size_t nc = cap ? cap * 2u : 64u;
        char *nb = (char *)realloc(buf, nc);
        if (!nb) {
          free(buf);
          p->ok = false;
          return false;
        }
        buf = nb;
        cap = nc;
      }
      buf[len++] = lit;
    } else {
      if (len + 2u > cap) {
        size_t nc = cap ? cap * 2u : 64u;
        char *nb = (char *)realloc(buf, nc);
        if (!nb) {
          free(buf);
          p->ok = false;
          return false;
        }
        buf = nb;
        cap = nc;
      }
      buf[len++] = c;
    }
  }
  free(buf);
  p->ok = false;
  return false;
}

static JVal *jp_value(JParser *p) {
  if (++p->depth > 256) {
    p->ok = false;
    p->depth--;
    return NULL;
  }
  jp_ws(p);
  if (p->pos >= p->len) {
    p->ok = false;
    p->depth--;
    return NULL;
  }
  char c = p->s[p->pos];
  JVal *v = (JVal *)calloc(1, sizeof(JVal));
  if (!v) {
    p->ok = false;
    p->depth--;
    return NULL;
  }
  if (c == '{') {
    p->pos++;
    v->type = J_OBJ;
    jp_ws(p);
    if (p->pos < p->len && p->s[p->pos] == '}') {
      p->pos++;
      p->depth--;
      return v;
    }
    while (p->ok) {
      char *key = NULL;
      if (!jp_string(p, &key)) {
        break;
      }
      if (!jp_consume(p, ':')) {
        free(key);
        break;
      }
      JVal *child = jp_value(p);
      if (!child) {
        free(key);
        break;
      }
      JMember *nm = (JMember *)realloc(
          v->members, (size_t)(v->nmembers + 1) * sizeof(JMember));
      if (!nm) {
        free(key);
        jval_free(child);
        break;
      }
      v->members = nm;
      v->members[v->nmembers].key = key;
      v->members[v->nmembers].val = child;
      v->nmembers++;
      jp_ws(p);
      if (p->pos < p->len && p->s[p->pos] == ',') {
        p->pos++;
        continue;
      }
      if (p->pos < p->len && p->s[p->pos] == '}') {
        p->pos++;
        p->depth--;
        return v;
      }
      p->ok = false;
      break;
    }
    jval_free(v);
    p->ok = false;
    p->depth--;
    return NULL;
  }
  if (c == '[') {
    p->pos++;
    v->type = J_ARR;
    jp_ws(p);
    if (p->pos < p->len && p->s[p->pos] == ']') {
      p->pos++;
      p->depth--;
      return v;
    }
    while (p->ok) {
      JVal *child = jp_value(p);
      if (!child) {
        break;
      }
      JVal **ni = (JVal **)realloc(
          v->items, (size_t)(v->nitem + 1) * sizeof(JVal *));
      if (!ni) {
        jval_free(child);
        break;
      }
      v->items = ni;
      v->items[v->nitem++] = child;
      jp_ws(p);
      if (p->pos < p->len && p->s[p->pos] == ',') {
        p->pos++;
        continue;
      }
      if (p->pos < p->len && p->s[p->pos] == ']') {
        p->pos++;
        p->depth--;
        return v;
      }
      p->ok = false;
      break;
    }
    jval_free(v);
    p->ok = false;
    p->depth--;
    return NULL;
  }
  if (c == '"') {
    v->type = J_STR;
    if (!jp_string(p, &v->str)) {
      jval_free(v);
      p->depth--;
      return NULL;
    }
    p->depth--;
    return v;
  }
  if (c == 't') {
    if (p->pos + 4 <= p->len && memcmp(p->s + p->pos, "true", 4) == 0) {
      p->pos += 4;
      v->type = J_BOOL;
      v->b = true;
      p->depth--;
      return v;
    }
    jval_free(v);
    p->ok = false;
    p->depth--;
    return NULL;
  }
  if (c == 'f') {
    if (p->pos + 5 <= p->len && memcmp(p->s + p->pos, "false", 5) == 0) {
      p->pos += 5;
      v->type = J_BOOL;
      v->b = false;
      p->depth--;
      return v;
    }
    jval_free(v);
    p->ok = false;
    p->depth--;
    return NULL;
  }
  if (c == 'n') {
    if (p->pos + 4 <= p->len && memcmp(p->s + p->pos, "null", 4) == 0) {
      p->pos += 4;
      v->type = J_NULL;
      p->depth--;
      return v;
    }
    jval_free(v);
    p->ok = false;
    p->depth--;
    return NULL;
  }
  if (c == '-' || (c >= '0' && c <= '9')) {
    const char *start = p->s + p->pos;
    char *end = NULL;
    double num = strtod(start, &end);
    if (end == start) {
      jval_free(v);
      p->ok = false;
      p->depth--;
      return NULL;
    }
    p->pos += (size_t)(end - start);
    v->type = J_NUM;
    v->num = num;
    p->depth--;
    return v;
  }
  jval_free(v);
  p->ok = false;
  p->depth--;
  return NULL;
}

static const JVal *jv_get(const JVal *o, const char *key) {
  if (!o || o->type != J_OBJ) {
    return NULL;
  }
  for (int i = 0; i < o->nmembers; i++) {
    if (strcmp(o->members[i].key, key) == 0) {
      return o->members[i].val;
    }
  }
  return NULL;
}

static double jv_num(const JVal *o, const char *key, double def) {
  const JVal *v = jv_get(o, key);
  if (!v) {
    return def;
  }
  if (v->type == J_NUM) {
    return v->num;
  }
  if (v->type == J_BOOL) {
    return v->b ? 1.0 : 0.0;
  }
  return def;
}

static int jv_int(const JVal *o, const char *key, int def) {
  return (int)llround(jv_num(o, key, (double)def));
}

static bool jv_bool(const JVal *o, const char *key, bool def) {
  const JVal *v = jv_get(o, key);
  if (!v) {
    return def;
  }
  if (v->type == J_BOOL) {
    return v->b;
  }
  if (v->type == J_NUM) {
    return v->num != 0.0;
  }
  return def;
}

static const char *jv_str(const JVal *o, const char *key,
                          const char *def) {
  const JVal *v = jv_get(o, key);
  if (!v) {
    return def;
  }
  if (v->type == J_STR && v->str) {
    return v->str;
  }
  return def;
}

static uint32_t jv_uid(const JVal *o, const char *key, uint32_t def) {
  const JVal *v = jv_get(o, key);
  if (!v) {
    return def;
  }
  if (v->type == J_NUM) {
    if (v->num < 0.0) {
      return 0;
    }
    return (uint32_t)v->num;
  }
  return def;
}

/* ------------------------------------------------------------------ */
/* Temporary parse structures                                          */
/* ------------------------------------------------------------------ */

typedef struct CPt {
  float x, y;
} CPt;

typedef struct CHole {
  CPt *pts;
  int n;
} CHole;

typedef struct CRoom {
  int floor;
  int widx;
  bool auto_walls;
  bool outline_only;
  int color_mode;
  CPt *poly;
  int npoly;
  CHole *holes;
  int nholes;
  float minx, miny, maxx, maxy;
} CRoom;

typedef struct CWall {
  int floor;
  float x0, y0, x1, y1;
  float cx, cy;
  int kind;
  bool cast_shadow;
} CWall;

typedef struct CStair {
  int floor;
  int widx;
  uint32_t uid;
  float x0, y0, x1, y1; /* 4K px */
  bool vertical_run;
  bool rail_l, rail_r, rail_t, rail_b;
  bool is_landing;
  bool has_transition;
  int target_floor;
  int trans_dir;
  bool keep_pos;
  float dest_wx, dest_wy;
} CStair;

typedef struct UidReg {
  uint32_t uid;
  WorldObjType type;
  int idx;
} UidReg;

typedef struct Ctx {
  World *w;
  CRoom *rooms;
  int nrooms;
  int cap_rooms;
  CWall *walls;
  int nwalls;
  int cap_walls;
  CStair *stairs;
  int nstairs;
  int cap_stairs;
  UidReg *uids;
  int nuids;
  int cap_uids;
  bool floor_seen[FLOOR_COUNT];
  float fminx[FLOOR_COUNT], fminy[FLOOR_COUNT];
  float fmaxx[FLOOR_COUNT], fmaxy[FLOOR_COUNT];
  int floor_lut[FLOOR_COUNT];
  bool file_used[MAX_WORLD_FILES];
  char section_names[MAX_ROOMS][64];
  int section_count;
} Ctx;

static int intern_reveal_section(Ctx *c, const char *name) {
  if (!name || !name[0]) {
    return 0;
  }
  for (int i = 0; i < c->section_count; i++) {
    if (strcmp(c->section_names[i], name) == 0) {
      return i + 1;
    }
  }
  if (c->section_count >= MAX_ROOMS) {
    return 0;
  }
  int idx = c->section_count++;
  snprintf(c->section_names[idx], sizeof(c->section_names[idx]), "%s", name);
  return idx + 1;
}

static void ctx_free(Ctx *c) {
  for (int i = 0; i < c->nrooms; i++) {
    free(c->rooms[i].poly);
    for (int h = 0; h < c->rooms[i].nholes; h++) {
      free(c->rooms[i].holes[h].pts);
    }
    free(c->rooms[i].holes);
  }
  free(c->rooms);
  free(c->walls);
  free(c->stairs);
  free(c->uids);
  memset(c, 0, sizeof(*c));
}

static float floor_scale_of(const World *w, int fl) {
  if (fl < 0 || fl >= FLOOR_COUNT) {
    return 2.75f;
  }
  return w->floor_scales[fl] > 0.001f ? w->floor_scales[fl] : 2.75f;
}

static int map_floor(const Ctx *c, int raw) {
  if (raw < 0 || raw >= FLOOR_COUNT) {
    return -1;
  }
  if (c->floor_lut[raw] >= 0) {
    return c->floor_lut[raw];
  }
  return raw;
}

static void track_pt(Ctx *c, int fl, float x, float y) {
  if (fl < 0 || fl >= FLOOR_COUNT) {
    return;
  }
  if (!c->floor_seen[fl]) {
    c->floor_seen[fl] = true;
    c->fminx[fl] = c->fmaxx[fl] = x;
    c->fminy[fl] = c->fmaxy[fl] = y;
  } else {
    if (x < c->fminx[fl]) c->fminx[fl] = x;
    if (x > c->fmaxx[fl]) c->fmaxx[fl] = x;
    if (y < c->fminy[fl]) c->fminy[fl] = y;
    if (y > c->fmaxy[fl]) c->fmaxy[fl] = y;
  }
}

static void track_rect(Ctx *c, int fl, float x0, float y0, float x1, float y1) {
  track_pt(c, fl, x0, y0);
  track_pt(c, fl, x1, y1);
  track_pt(c, fl, x0, y1);
  track_pt(c, fl, x1, y0);
}

static void reg_uid(Ctx *c, uint32_t uid, WorldObjType type, int idx) {
  if (uid == 0) {
    return;
  }
  if (c->nuids >= c->cap_uids) {
    int nc = c->cap_uids ? c->cap_uids * 2 : 64;
    UidReg *nu = (UidReg *)realloc(c->uids, (size_t)nc * sizeof(UidReg));
    if (!nu) {
      return;
    }
    c->uids = nu;
    c->cap_uids = nc;
  }
  c->uids[c->nuids].uid = uid;
  c->uids[c->nuids].type = type;
  c->uids[c->nuids].idx = idx;
  c->nuids++;
}

static const UidReg *find_uid(const Ctx *c, uint32_t uid) {
  for (int i = 0; i < c->nuids; i++) {
    if (c->uids[i].uid == uid) {
      return &c->uids[i];
    }
  }
  return NULL;
}

/* ------------------------------------------------------------------ */
/* Parsing helpers                                                     */
/* ------------------------------------------------------------------ */

static bool parse_poly(const JVal *arr, CPt **out_pts, int *out_n) {
  *out_pts = NULL;
  *out_n = 0;
  if (!arr || arr->type != J_ARR || arr->nitem <= 0) {
    return false;
  }
  CPt *pts = (CPt *)calloc((size_t)arr->nitem, sizeof(CPt));
  if (!pts) {
    return false;
  }
  int n = 0;
  for (int i = 0; i < arr->nitem; i++) {
    const JVal *pt = arr->items[i];
    if (!pt || pt->type != J_ARR || pt->nitem < 2 ||
        pt->items[0]->type != J_NUM || pt->items[1]->type != J_NUM) {
      continue;
    }
    pts[n].x = (float)pt->items[0]->num;
    pts[n].y = (float)pt->items[1]->num;
    n++;
  }
  if (n <= 0) {
    free(pts);
    return false;
  }
  *out_pts = pts;
  *out_n = n;
  return true;
}

static void parse_floors(Ctx *c, const JVal *root) {
  World *w = c->w;
  for (int i = 0; i < FLOOR_COUNT; i++) {
    c->floor_lut[i] = -1;
  }
  const JVal *arr = jv_get(root, "floors");
  if (!arr || arr->type != J_ARR) {
    return;
  }
  bool used[FLOOR_COUNT] = { false };
  int limit = arr->nitem < FLOOR_COUNT ? arr->nitem : FLOOR_COUNT;
  for (int i = 0; i < limit; i++) {
    const JVal *v = arr->items[i];
    if (!v || v->type != J_OBJ) {
      continue;
    }
    int fid = jv_int(v, "id", i);
    if (fid < 0 || fid >= FLOOR_COUNT || used[fid]) {
      fid = i;
      while (fid < FLOOR_COUNT && used[fid]) {
        fid++;
      }
      if (fid >= FLOOR_COUNT) {
        continue;
      }
    }
    used[fid] = true;
    c->floor_lut[i] = fid;
    const char *name = jv_str(v, "name", "Floor");
    snprintf(w->floor_names[fid], sizeof(w->floor_names[fid]), "%s", name);
    int area = jv_int(v, "area", fid >= FLOOR_UG_LOWER ? 1 : 0);
    if (area < 0) area = 0;
    if (area > 1) area = 1;
    w->floor_areas[fid] = area;
    float def_sc = area == 1 ? 3.4375f : 2.75f;
    float sc = (float)jv_num(v, "world_scale", (double)def_sc);
    if (sc <= 0.001f) {
      sc = def_sc;
    }
    w->floor_scales[fid] = sc;
  }
}

static int parse_rooms(Ctx *c, const JVal *root) {
  World *w = c->w;
  const JVal *arr = jv_get(root, "rooms");
  if (!arr || arr->type != J_ARR) {
    return 0;
  }
  for (int i = 0; i < arr->nitem; i++) {
    const JVal *v = arr->items[i];
    if (!v || v->type != J_OBJ) {
      continue;
    }
    if (w->room_count >= MAX_ROOMS) {
      break;
    }
    int fl = map_floor(c, jv_int(v, "floor", 0));
    if (fl < 0) {
      continue;
    }
    CPt *poly = NULL;
    int npoly = 0;
    if (!parse_poly(jv_get(v, "poly"), &poly, &npoly) || npoly < 3) {
      free(poly);
      continue;
    }
    const JVal *curves = jv_get(v, "poly_curves");
    if (curves && curves->type == J_ARR && curves->nitem > 0) {
      bool *cactive = (bool *)calloc((size_t)npoly, sizeof(bool));
      CPt *cctrl = (CPt *)calloc((size_t)npoly, sizeof(CPt));
      bool any = false;
      if (cactive && cctrl) {
        int lim = curves->nitem < npoly ? curves->nitem : npoly;
        for (int ci = 0; ci < lim; ci++) {
          const JVal *cv = curves->items[ci];
          if (cv && cv->type == J_ARR && cv->nitem >= 2 &&
              cv->items[0] && cv->items[1] &&
              cv->items[0]->type == J_NUM &&
              cv->items[1]->type == J_NUM) {
            cactive[ci] = true;
            cctrl[ci].x = (float)cv->items[0]->num;
            cctrl[ci].y = (float)cv->items[1]->num;
            any = true;
          }
        }
        if (any) {
          CPt *flat = (CPt *)malloc((size_t)npoly * 16u * sizeof(CPt));
          if (flat) {
            int fn = 0;
            for (int pi = 0; pi < npoly; pi++) {
              CPt p0 = poly[pi];
              CPt p1 = poly[(pi + 1) % npoly];
              if (cactive[pi]) {
                CPt c = cctrl[pi];
                for (int si = 0; si < 16; si++) {
                  float t = (float)si / 16.0f;
                  float u = 1.0f - t;
                  flat[fn].x = u * u * p0.x + 2.0f * u * t * c.x +
                               t * t * p1.x;
                  flat[fn].y = u * u * p0.y + 2.0f * u * t * c.y +
                               t * t * p1.y;
                  fn++;
                }
              } else {
                flat[fn++] = p0;
              }
            }
            if (fn >= 3) {
              free(poly);
              poly = flat;
              npoly = fn;
              flat = NULL;
            }
            free(flat);
          }
        }
      }
      free(cactive);
      free(cctrl);
    }
    int widx = w->room_count;
    Room *r = &w->rooms[widx];
    memset(r, 0, sizeof(*r));
    r->id = widx;
    r->name = arena_strdup(jv_str(v, "name", "Room"));
    r->label = arena_strdup(jv_str(v, "label", ""));
    float lx = (float)jv_num(v, "label_x", 0.0);
    float ly = (float)jv_num(v, "label_y", 0.0);
    float sc = floor_scale_of(w, fl);
    r->label_x = (lx - kPxOx) / sc;
    r->label_y = (ly - kPxOy) / sc;
    float lsize = (float)jv_num(v, "label_size", 15.0);
    if (lsize <= 0.5f) {
      lsize = 15.0f;
    }
    r->label_size = lsize;
    r->floor = (FloorId)fl;
    r->initially_revealed = jv_bool(v, "initially_revealed", true);
    r->initially_outlined = jv_bool(v, "initially_outlined", false);
    r->reveal_group = intern_reveal_section(c, jv_str(v, "reveal_section", ""));
    r->outline_only = jv_bool(v, "outline_only", false);
    r->color_mode = jv_int(v, "color_mode", 0);
    if (r->color_mode < 0 || r->color_mode > 2) {
      r->color_mode = 0;
    }
    r->revealed = r->initially_revealed;
    r->reveal = r->revealed ? 1.0f : 0.0f;
    r->outlined = r->initially_outlined;
    r->search_mix = r->color_mode == 2 ? 1.0f : 0.0f;

    CRoom cr;
    memset(&cr, 0, sizeof(cr));
    cr.floor = fl;
    cr.widx = widx;
    cr.auto_walls = jv_bool(v, "auto_walls", true);
    cr.outline_only = r->outline_only;
    cr.color_mode = r->color_mode;
    cr.poly = poly;
    cr.npoly = npoly;
    cr.minx = cr.maxx = poly[0].x;
    cr.miny = cr.maxy = poly[0].y;
    for (int p = 0; p < npoly; p++) {
      track_pt(c, fl, poly[p].x, poly[p].y);
      if (poly[p].x < cr.minx) cr.minx = poly[p].x;
      if (poly[p].x > cr.maxx) cr.maxx = poly[p].x;
      if (poly[p].y < cr.miny) cr.miny = poly[p].y;
      if (poly[p].y > cr.maxy) cr.maxy = poly[p].y;
    }
    const JVal *holes = jv_get(v, "holes");
    if (holes && holes->type == J_ARR && holes->nitem > 0) {
      cr.holes = (CHole *)calloc((size_t)holes->nitem, sizeof(CHole));
      if (cr.holes) {
        for (int h = 0; h < holes->nitem; h++) {
          CPt *hp = NULL;
          int hn = 0;
          if (!parse_poly(holes->items[h], &hp, &hn) || hn < 3) {
            free(hp);
            continue;
          }
          for (int p = 0; p < hn; p++) {
            track_pt(c, fl, hp[p].x, hp[p].y);
          }
          cr.holes[cr.nholes].pts = hp;
          cr.holes[cr.nholes].n = hn;
          cr.nholes++;
        }
      }
    }
    r->bx0 = (cr.minx - kPxOx) / sc;
    r->by0 = (cr.miny - kPxOy) / sc;
    r->bx1 = (cr.maxx - kPxOx) / sc;
    r->by1 = (cr.maxy - kPxOy) / sc;
    w->room_count++;

    if (c->nrooms >= c->cap_rooms) {
      int nc = c->cap_rooms ? c->cap_rooms * 2 : 32;
      CRoom *nr = (CRoom *)realloc(c->rooms, (size_t)nc * sizeof(CRoom));
      if (!nr) {
        free(poly);
        for (int h = 0; h < cr.nholes; h++) {
          free(cr.holes[h].pts);
        }
        free(cr.holes);
        continue;
      }
      c->rooms = nr;
      c->cap_rooms = nc;
    }
    c->rooms[c->nrooms++] = cr;

    const JVal *uv = jv_get(v, "uid");
    uint32_t uid = uv ? jv_uid(v, "uid", 0) : 0;
    reg_uid(c, uid, WOBJ_ROOM, widx);
  }
  return 0;
}

static void parse_walls(Ctx *c, const JVal *root) {
  const JVal *arr = jv_get(root, "walls");
  if (!arr || arr->type != J_ARR) {
    return;
  }
  for (int i = 0; i < arr->nitem; i++) {
    const JVal *v = arr->items[i];
    if (!v || v->type != J_OBJ) {
      continue;
    }
    int fl = map_floor(c, jv_int(v, "floor", 0));
    if (fl < 0) {
      continue;
    }
    CWall wl;
    memset(&wl, 0, sizeof(wl));
    wl.floor = fl;
    wl.x0 = (float)jv_num(v, "x0", 0.0);
    wl.y0 = (float)jv_num(v, "y0", 0.0);
    wl.x1 = (float)jv_num(v, "x1", 0.0);
    wl.y1 = (float)jv_num(v, "y1", 0.0);
    wl.cx = (float)jv_num(v, "cx", 0.0);
    wl.cy = (float)jv_num(v, "cy", 0.0);
    wl.kind = jv_int(v, "kind", 0);
    wl.cast_shadow = jv_bool(v, "cast_shadow", true);
    track_pt(c, fl, wl.x0, wl.y0);
    track_pt(c, fl, wl.x1, wl.y1);
    if (wl.kind == 3) {
      track_pt(c, fl, wl.cx, wl.cy);
    }
    if (c->nwalls >= c->cap_walls) {
      int nc = c->cap_walls ? c->cap_walls * 2 : 64;
      CWall *nw = (CWall *)realloc(c->walls, (size_t)nc * sizeof(CWall));
      if (!nw) {
        return;
      }
      c->walls = nw;
      c->cap_walls = nc;
    }
    c->walls[c->nwalls++] = wl;
  }
}

static void parse_doors(Ctx *c, const JVal *root) {
  World *w = c->w;
  const JVal *arr = jv_get(root, "doors");
  if (!arr || arr->type != J_ARR) {
    return;
  }
  for (int i = 0; i < arr->nitem; i++) {
    const JVal *v = arr->items[i];
    if (!v || v->type != J_OBJ) {
      continue;
    }
    if (w->door_count >= MAX_DOORS) {
      break;
    }
    int fl = map_floor(c, jv_int(v, "floor", 0));
    if (fl < 0) {
      continue;
    }
    float sc = floor_scale_of(w, fl);
    int idx = w->door_count;
    Door *d = &w->doors[idx];
    memset(d, 0, sizeof(*d));
    d->id = idx;
    d->name = arena_strdup(jv_str(v, "name", "Door"));
    float px = (float)jv_num(v, "x", 0.0);
    float py = (float)jv_num(v, "y", 0.0);
    d->x = (px - kPxOx) / sc;
    d->y = (py - kPxOy) / sc;
    d->horizontal = jv_bool(v, "horizontal", true);
    float wpx = (float)jv_num(v, "width", 23.0);
    if (wpx <= 0.5f) {
      wpx = 23.0f;
    }
    d->width = wpx / sc;
    float thpx = (float)jv_num(v, "thickness", 8.0);
    if (thpx <= 0.5f) {
      thpx = 8.0f;
    }
    d->thickness = thpx / sc;
    int st = jv_int(v, "init_state", 0);
    if (st < 0) st = 0;
    if (st > 2) st = 2;
    d->state = (DoorState)st;
    int mk = jv_int(v, "mark", 0);
    if (mk < 0) mk = 0;
    if (mk > 9) mk = 9;
    d->mark = (DoorMark)mk;
    float rr = (float)jv_num(v, "reveal_radius", 50.0);
    if (rr <= 0.5f) {
      rr = 50.0f;
    }
    d->reveal_radius = rr / sc;
    d->auto_unlock = jv_bool(v, "auto_unlock", false);
    int req = jv_int(v, "required_item", ITEM_NONE);
    d->required_item =
        (req >= 0 && req < ITEM_COUNT) ? (ItemId)req : ITEM_NONE;
    d->floor = (FloorId)fl;
    d->room_a = -1;
    d->room_b = -1;
    d->has_gap = true;
    d->ngaps = 1;
    if (d->horizontal) {
      d->gaps[0] = (Gap){ true, d->y, d->x - d->width * 0.5f,
                         d->x + d->width * 0.5f };
      track_rect(c, fl, px - wpx * 0.5f, py - 2.0f, px + wpx * 0.5f, py + 2.0f);
    } else {
      d->gaps[0] = (Gap){ false, d->x, d->y - d->width * 0.5f,
                         d->y + d->width * 0.5f };
      track_rect(c, fl, px - 2.0f, py - wpx * 0.5f, px + 2.0f, py + wpx * 0.5f);
    }
    d->passable = false;
    w->door_count++;
    const JVal *uv = jv_get(v, "uid");
    uint32_t uid = uv ? jv_uid(v, "uid", 0) : 0;
    reg_uid(c, uid, WOBJ_DOOR, idx);
  }
}

static void parse_windows(Ctx *c, const JVal *root) {
  World *w = c->w;
  const JVal *arr = jv_get(root, "windows");
  if (!arr || arr->type != J_ARR) {
    return;
  }
  for (int i = 0; i < arr->nitem; i++) {
    const JVal *v = arr->items[i];
    if (!v || v->type != J_OBJ) {
      continue;
    }
    if (w->window_count >= MAX_WINDOWS) {
      break;
    }
    int fl = map_floor(c, jv_int(v, "floor", 0));
    if (fl < 0) {
      continue;
    }
    float sc = floor_scale_of(w, fl);
    int idx = w->window_count;
    WindowSpot *win = &w->windows[idx];
    memset(win, 0, sizeof(*win));
    float px = (float)jv_num(v, "x", 0.0);
    float py = (float)jv_num(v, "y", 0.0);
    win->x = (px - kPxOx) / sc;
    win->y = (py - kPxOy) / sc;
    win->floor = (FloorId)fl;
    win->room_id = -1;
    win->horizontal = jv_bool(v, "horizontal", true);
    win->boarded = jv_bool(v, "boarded", false);
    w->window_count++;
    track_rect(c, fl, px - 12.0f, py - 12.0f, px + 12.0f, py + 12.0f);
    const JVal *uv = jv_get(v, "uid");
    uint32_t uid = uv ? jv_uid(v, "uid", 0) : 0;
    reg_uid(c, uid, WOBJ_WINDOW, idx);
  }
}

static void parse_stairs(Ctx *c, const JVal *root) {
  World *w = c->w;
  const JVal *arr = jv_get(root, "stairs");
  if (!arr || arr->type != J_ARR) {
    return;
  }
  for (int i = 0; i < arr->nitem; i++) {
    const JVal *v = arr->items[i];
    if (!v || v->type != J_OBJ) {
      continue;
    }
    if (w->stair_count >= MAX_STAIRS) {
      break;
    }
    int fl = map_floor(c, jv_int(v, "floor", 0));
    if (fl < 0) {
      continue;
    }
    float sc = floor_scale_of(w, fl);
    int idx = w->stair_count;
    StairGraphic *s = &w->stairs[idx];
    memset(s, 0, sizeof(*s));
    s->floor = (FloorId)fl;
    s->room_id = -1;
    float x0 = (float)jv_num(v, "x0", 0.0);
    float y0 = (float)jv_num(v, "y0", 0.0);
    float x1 = (float)jv_num(v, "x1", 0.0);
    float y1 = (float)jv_num(v, "y1", 0.0);
    if (x1 < x0) { float t = x0; x0 = x1; x1 = t; }
    if (y1 < y0) { float t = y0; y0 = y1; y1 = t; }
    s->x0 = (x0 - kPxOx) / sc;
    s->y0 = (y0 - kPxOy) / sc;
    s->x1 = (x1 - kPxOx) / sc;
    s->y1 = (y1 - kPxOy) / sc;
    s->vertical_run = jv_bool(v, "vertical_run", true);
    s->lines = jv_int(v, "step_count", 12);
    if (s->lines <= 0) s->lines = 12;
    if (s->lines > 128) s->lines = 128;
    float step_px = (float)jv_num(v, "step_size", 0.0);
    if (step_px <= 0.5f) {
      float span_px = s->vertical_run ? fabsf(y1 - y0) : fabsf(x1 - x0);
      if (span_px > 0.5f && s->lines > 0) {
        step_px = span_px / (float)s->lines;
        if (step_px < 2.0f) step_px = 2.0f;
        if (step_px > 64.0f) step_px = 64.0f;
      } else {
        step_px = 7.0f;
      }
    }
    s->step_size = step_px / sc;
    s->fade_dir = jv_int(v, "fade_dir", 1);
    s->rail_l = jv_bool(v, "rail_l", false);
    s->rail_r = jv_bool(v, "rail_r", false);
    s->rail_t = jv_bool(v, "rail_t", false);
    s->rail_b = jv_bool(v, "rail_b", false);
    s->is_landing = jv_bool(v, "is_landing", false);
    s->handrail = s->rail_l || s->rail_r || s->rail_t || s->rail_b;
    w->stair_count++;

    bool has_trans = jv_bool(v, "has_transition", false);
    int target_raw = jv_int(v, "target_floor", fl);
    int target = map_floor(c, target_raw);
    if (target < 0) target = 0;
    int tdir = jv_int(v, "trans_dir", 0);
    bool keep_pos = jv_bool(v, "keep_pos", true);
    float dpx = (float)jv_num(v, "dest_x", 0.0);
    float dpy = (float)jv_num(v, "dest_y", 0.0);
    float tsc = floor_scale_of(w, target);
    float dest_wx = (dpx - kPxOx) / tsc;
    float dest_wy = (dpy - kPxOy) / tsc;

    if (has_trans && w->stair_link_count < MAX_STAIR_LINKS) {
      StairLink *sl = &w->stair_links[w->stair_link_count++];
      sl->from_floor = (FloorId)fl;
      sl->from_room = -1;
      sl->x0 = s->x0;
      sl->y0 = s->y0;
      sl->x1 = s->x1;
      sl->y1 = s->y1;
      sl->axis = s->vertical_run ? 1 : 0;
      sl->dir = tdir;
      sl->to_floor = (FloorId)target;
      sl->keep_pos = keep_pos;
      sl->dest_x = dest_wx;
      sl->dest_y = dest_wy;
    }

    track_rect(c, fl, x0, y0, x1, y1);
    const JVal *uv = jv_get(v, "uid");
    uint32_t uid = uv ? jv_uid(v, "uid", 0) : 0;
    reg_uid(c, uid, WOBJ_STAIR, idx);

    if (c->nstairs >= c->cap_stairs) {
      int nc = c->cap_stairs ? c->cap_stairs * 2 : 32;
      CStair *ns = (CStair *)realloc(c->stairs, (size_t)nc * sizeof(CStair));
      if (!ns) {
        return;
      }
      c->stairs = ns;
      c->cap_stairs = nc;
    }
    CStair cs;
    memset(&cs, 0, sizeof(cs));
    cs.floor = fl;
    cs.widx = idx;
    cs.uid = uid;
    cs.x0 = x0; cs.y0 = y0; cs.x1 = x1; cs.y1 = y1;
    cs.vertical_run = s->vertical_run;
    cs.rail_l = s->rail_l;
    cs.rail_r = s->rail_r;
    cs.rail_t = s->rail_t;
    cs.rail_b = s->rail_b;
    cs.is_landing = s->is_landing;
    cs.has_transition = has_trans;
    cs.target_floor = target;
    cs.trans_dir = tdir;
    cs.keep_pos = keep_pos;
    cs.dest_wx = dest_wx;
    cs.dest_wy = dest_wy;
    c->stairs[c->nstairs++] = cs;
  }
}

static void parse_portals(Ctx *c, const JVal *root) {
  World *w = c->w;
  const JVal *arr = jv_get(root, "portals");
  if (!arr || arr->type != J_ARR) {
    return;
  }
  for (int i = 0; i < arr->nitem; i++) {
    const JVal *v = arr->items[i];
    if (!v || v->type != J_OBJ) {
      continue;
    }
    if (w->portal_count >= MAX_PORTALS) {
      break;
    }
    int fl = map_floor(c, jv_int(v, "floor", 0));
    if (fl < 0) {
      continue;
    }
    float sc = floor_scale_of(w, fl);
    int idx = w->portal_count;
    PortalSpot *pt = &w->portals[idx];
    memset(pt, 0, sizeof(*pt));
    pt->id = idx;
    int kind = jv_int(v, "kind", 0);
    if (kind < 0) kind = 0;
    if (kind > 2) kind = 2;
    pt->kind = (PortalKind)kind;
    pt->floor = (FloorId)fl;
    pt->room_id = -1;
    pt->label = arena_strdup(jv_str(v, "label", "Portal"));
    float px = (float)jv_num(v, "x", 0.0);
    float py = (float)jv_num(v, "y", 0.0);
    pt->x = (px - kPxOx) / sc;
    pt->y = (py - kPxOy) / sc;
    float def_wpx = kind == PORTAL_ELEVATOR ? 78.0f : 40.0f;
    float def_hpx = kind == PORTAL_ELEVATOR ? 70.0f : 40.0f;
    float wpx = (float)jv_num(v, "w", def_wpx);
    float hpx = (float)jv_num(v, "h", def_hpx);
    if (wpx <= 0.5f) wpx = def_wpx;
    if (hpx <= 0.5f) hpx = def_hpx;
    pt->w = wpx / sc;
    pt->h = hpx / sc;
    int dest_raw = jv_int(v, "dest_floor", fl);
    int dest = map_floor(c, dest_raw);
    if (dest < 0) dest = fl;
    pt->dest_floor = (FloorId)dest;
    float dpx = (float)jv_num(v, "dest_x", 0.0);
    float dpy = (float)jv_num(v, "dest_y", 0.0);
    if (dpx == 0.0f && dpy == 0.0f) {
      pt->dest_x = 0.0f;
      pt->dest_y = 0.0f;
    } else {
      float dsc = floor_scale_of(w, dest);
      pt->dest_x = (dpx - kPxOx) / dsc;
      pt->dest_y = (dpy - kPxOy) / dsc;
    }
    pt->lock_flag = jv_int(v, "lock_flag", 0);
    w->portal_count++;
    track_rect(c, fl, px - wpx * 0.5f, py - hpx * 0.5f,
               px + wpx * 0.5f, py + hpx * 0.5f);
    const JVal *uv = jv_get(v, "uid");
    uint32_t uid = uv ? jv_uid(v, "uid", 0) : 0;
    reg_uid(c, uid, WOBJ_PORTAL, idx);
  }
}

static void parse_facilities(Ctx *c, const JVal *root) {
  World *w = c->w;
  const JVal *arr = jv_get(root, "facilities");
  if (!arr || arr->type != J_ARR) {
    return;
  }
  for (int i = 0; i < arr->nitem; i++) {
    const JVal *v = arr->items[i];
    if (!v || v->type != J_OBJ) {
      continue;
    }
    if (w->facility_count >= MAX_FACILITIES) {
      break;
    }
    int fl = map_floor(c, jv_int(v, "floor", 0));
    if (fl < 0) {
      continue;
    }
    float sc = floor_scale_of(w, fl);
    int idx = w->facility_count;
    Facility *fac = &w->facilities[idx];
    memset(fac, 0, sizeof(*fac));
    int type = jv_int(v, "type", 0);
    fac->type = type == 1 ? FAC_TYPEWRITER : FAC_ITEMBOX;
    float px = (float)jv_num(v, "x", 0.0);
    float py = (float)jv_num(v, "y", 0.0);
    fac->x = (px - kPxOx) / sc;
    fac->y = (py - kPxOy) / sc;
    fac->floor = (FloorId)fl;
    fac->room_id = -1;
    w->facility_count++;
    track_rect(c, fl, px - 12.0f, py - 12.0f, px + 12.0f, py + 12.0f);
    const JVal *uv = jv_get(v, "uid");
    uint32_t uid = uv ? jv_uid(v, "uid", 0) : 0;
    reg_uid(c, uid, WOBJ_FACILITY, idx);
  }
}

static void parse_containers(Ctx *c, const JVal *root) {
  World *w = c->w;
  const JVal *arr = jv_get(root, "containers");
  if (!arr || arr->type != J_ARR) {
    return;
  }
  for (int i = 0; i < arr->nitem; i++) {
    const JVal *v = arr->items[i];
    if (!v || v->type != J_OBJ) {
      continue;
    }
    if (w->container_count >= MAX_CONTAINERS) {
      break;
    }
    int fl = map_floor(c, jv_int(v, "floor", 0));
    if (fl < 0) {
      continue;
    }
    float sc = floor_scale_of(w, fl);
    int idx = w->container_count;
    Container *ct = &w->containers[idx];
    memset(ct, 0, sizeof(*ct));
    ct->id = idx;
    int kind = jv_int(v, "kind", 0);
    if (kind < 0) kind = 0;
    if (kind > WLINK_REVEALS) kind = WLINK_REVEALS;
    ct->kind = (ContainerKind)kind;
    ct->name = arena_strdup(jv_str(v, "name", "Container"));
    float px = (float)jv_num(v, "x", 0.0);
    float py = (float)jv_num(v, "y", 0.0);
    float wpx = (float)jv_num(v, "w", 18.0);
    float hpx = (float)jv_num(v, "h", 18.0);
    if (wpx <= 0.1f) wpx = 18.0f;
    if (hpx <= 0.1f) hpx = 18.0f;
    float cx = (px - kPxOx) / sc;
    float cy = (py - kPxOy) / sc;
    float hw = wpx / (2.0f * sc);
    float hh = hpx / (2.0f * sc);
    ct->x0 = cx - hw;
    ct->y0 = cy - hh;
    ct->x1 = cx + hw;
    ct->y1 = cy + hh;
    ct->floor = (FloorId)fl;
    ct->room_id = -1;
    int req = jv_int(v, "required_item", ITEM_NONE);
    ct->required_item =
        (req >= 0 && req < ITEM_COUNT) ? (ItemId)req : ITEM_NONE;
    ct->opened = jv_bool(v, "initially_open", false);
    w->container_count++;
    track_rect(c, fl, px - wpx * 0.5f, py - hpx * 0.5f,
               px + wpx * 0.5f, py + hpx * 0.5f);
    const JVal *uv = jv_get(v, "uid");
    uint32_t uid = uv ? jv_uid(v, "uid", 0) : 0;
    reg_uid(c, uid, WOBJ_CONTAINER, idx);
  }
}

static void parse_puzzles(Ctx *c, const JVal *root) {
  World *w = c->w;
  const JVal *arr = jv_get(root, "puzzles");
  if (!arr || arr->type != J_ARR) {
    return;
  }
  for (int i = 0; i < arr->nitem; i++) {
    const JVal *v = arr->items[i];
    if (!v || v->type != J_OBJ) {
      continue;
    }
    if (w->puzzle_count >= MAX_PUZZLES) {
      break;
    }
    int fl = map_floor(c, jv_int(v, "floor", 0));
    if (fl < 0) {
      continue;
    }
    float sc = floor_scale_of(w, fl);
    int idx = w->puzzle_count;
    PuzzleSpot *p = &w->puzzles[idx];
    memset(p, 0, sizeof(*p));
    p->id = idx;
    int kind = jv_int(v, "kind", 0);
    if (kind < 0) kind = 0;
    if (kind > 15) kind = 15;
    p->kind = (PuzzleKind)kind;
    p->label = arena_strdup(jv_str(v, "label", "Puzzle"));
    float px = (float)jv_num(v, "x", 0.0);
    float py = (float)jv_num(v, "y", 0.0);
    p->x = (px - kPxOx) / sc;
    p->y = (py - kPxOy) / sc;
    p->floor = (FloorId)fl;
    p->room_id = -1;
    const char *code = jv_str(v, "code", "");
    memset(p->code, 0, sizeof(p->code));
    size_t cl = strlen(code);
    if (cl > 3) cl = 3;
    memcpy(p->code, code, cl);
    const JVal *steps = jv_get(v, "steps");
    if (steps && steps->type == J_ARR) {
      for (int k = 0; k < 3 && k < steps->nitem; k++) {
        if (steps->items[k] && steps->items[k]->type == J_NUM) {
          p->steps[k] = (int)llround(steps->items[k]->num);
        }
      }
    }
    const char *im = jv_str(v, "info_msg", "");
    p->info_msg = im[0] ? arena_strdup(im) : NULL;
    p->required_file = -1;
    p->required_item = ITEM_NONE;
    p->solved = false;
    p->reward1 = ITEM_NONE;
    p->reward1_count = 0;
    p->reward2 = ITEM_NONE;
    p->reward2_count = 0;
    w->puzzle_count++;
    track_rect(c, fl, px - 12.0f, py - 12.0f, px + 12.0f, py + 12.0f);
    const JVal *uv = jv_get(v, "uid");
    uint32_t uid = uv ? jv_uid(v, "uid", 0) : 0;
    reg_uid(c, uid, WOBJ_PUZZLE, idx);
  }
}

static void parse_items(Ctx *c, const JVal *root) {
  World *w = c->w;
  const JVal *arr = jv_get(root, "items");
  if (!arr || arr->type != J_ARR) {
    return;
  }
  for (int i = 0; i < arr->nitem; i++) {
    const JVal *v = arr->items[i];
    if (!v || v->type != J_OBJ) {
      continue;
    }
    if (w->item_count >= MAX_WORLD_ITEMS) {
      break;
    }
    int item_raw = jv_int(v, "item_id", -1);
    if (item_raw < 0 || item_raw >= ITEM_COUNT) {
      continue;
    }
    int fl = map_floor(c, jv_int(v, "floor", 0));
    if (fl < 0) {
      continue;
    }
    float sc = floor_scale_of(w, fl);
    int idx = w->item_count;
    WorldItem *it = &w->items[idx];
    memset(it, 0, sizeof(*it));
    it->id = idx;
    it->item = (ItemId)item_raw;
    it->count = jv_int(v, "count", 1);
    if (it->count < 1) it->count = 1;
    float px = (float)jv_num(v, "x", 0.0);
    float py = (float)jv_num(v, "y", 0.0);
    it->x = (px - kPxOx) / sc;
    it->y = (py - kPxOy) / sc;
    it->floor = (FloorId)fl;
    it->room_id = -1;
    it->container_id = -1;
    it->collected = false;
    w->item_count++;
    track_rect(c, fl, px - 8.0f, py - 8.0f, px + 8.0f, py + 8.0f);
    const JVal *uv = jv_get(v, "uid");
    uint32_t uid = uv ? jv_uid(v, "uid", 0) : 0;
    reg_uid(c, uid, WOBJ_ITEM, idx);
  }
}

static void parse_files(Ctx *c, const JVal *root) {
  World *w = c->w;
  const JVal *arr = jv_get(root, "files");
  if (!arr || arr->type != J_ARR) {
    return;
  }
  for (int i = 0; i < arr->nitem; i++) {
    const JVal *v = arr->items[i];
    if (!v || v->type != J_OBJ) {
      continue;
    }
    if (w->file_count >= MAX_WORLD_FILES) {
      break;
    }
    int fl = map_floor(c, jv_int(v, "floor", 0));
    if (fl < 0) {
      continue;
    }
    float sc = floor_scale_of(w, fl);
    int raw_fid = jv_int(v, "file_id", 0);
    int runtime_fid = -1;
    if (raw_fid >= 0 && raw_fid < MAX_WORLD_FILES && !c->file_used[raw_fid]) {
      runtime_fid = raw_fid;
    } else {
      for (int k = 0; k < MAX_WORLD_FILES; k++) {
        if (!c->file_used[k]) {
          runtime_fid = k;
          break;
        }
      }
    }
    if (runtime_fid < 0) {
      continue;
    }
    c->file_used[runtime_fid] = true;
    const FileDef *bfd = file_def(raw_fid);
    const char *jt = jv_str(v, "title", "");
    const char *jb = jv_str(v, "body", "");
    const char *title = jt[0] ? jt : (bfd && bfd->title ? bfd->title : "Note");
    const char *body = jb[0] ? jb : (bfd && bfd->body ? bfd->body : "");
    char locbuf[96];
    const char *loc = NULL;
    if (!jt[0] && !jb[0] && bfd && bfd->location && bfd->location[0]) {
      loc = bfd->location;
    } else {
      snprintf(locbuf, sizeof(locbuf), "Custom - %s", w->floor_names[fl]);
      loc = locbuf;
    }
    w->custom_files[runtime_fid].title = arena_strdup(title);
    w->custom_files[runtime_fid].location = arena_strdup(loc);
    w->custom_files[runtime_fid].body = arena_strdup(body);
    if (runtime_fid + 1 > w->custom_file_count) {
      w->custom_file_count = runtime_fid + 1;
    }
    int idx = w->file_count;
    WorldFile *wf = &w->world_files[idx];
    memset(wf, 0, sizeof(*wf));
    wf->file_id = runtime_fid;
    float px = (float)jv_num(v, "x", 0.0);
    float py = (float)jv_num(v, "y", 0.0);
    wf->x = (px - kPxOx) / sc;
    wf->y = (py - kPxOy) / sc;
    wf->floor = (FloorId)fl;
    wf->room_id = -1;
    wf->collected = false;
    w->file_count++;
    track_rect(c, fl, px - 8.0f, py - 8.0f, px + 8.0f, py + 8.0f);
    const JVal *uv = jv_get(v, "uid");
    uint32_t uid = uv ? jv_uid(v, "uid", 0) : 0;
    reg_uid(c, uid, WOBJ_FILE, idx);
  }
}

static void parse_player_start(Ctx *c, const JVal *root) {
  World *w = c->w;
  const JVal *ps = jv_get(root, "player_start");
  int fl = 1;
  float px = 1840.0f;
  float py = 1520.0f;
  float angle = 0.0f;
  if (ps && ps->type == J_OBJ) {
    fl = jv_int(ps, "floor", 1);
    px = (float)jv_num(ps, "x", 1840.0);
    py = (float)jv_num(ps, "y", 1520.0);
    angle = (float)jv_num(ps, "angle", 0.0);
  }
  int rfl = map_floor(c, fl);
  if (rfl < 0) {
    rfl = fl >= 0 && fl < FLOOR_COUNT ? fl : 0;
  }
  float sc = floor_scale_of(w, rfl);
  w->start_floor = (FloorId)rfl;
  w->start_x = (px - kPxOx) / sc;
  w->start_y = (py - kPxOy) / sc;
  w->start_angle = angle;
  track_pt(c, rfl, px, py);
}

static void apply_links(Ctx *c, const JVal *root) {
  World *w = c->w;
  const JVal *arr = jv_get(root, "links");
  if (!arr || arr->type != J_ARR) {
    return;
  }
  for (int i = 0; i < arr->nitem; i++) {
    const JVal *v = arr->items[i];
    if (!v || v->type != J_OBJ) {
      continue;
    }
    uint32_t from_uid = jv_uid(v, "from_uid", 0);
    uint32_t to_uid = jv_uid(v, "to_uid", 0);
    int kind = jv_int(v, "kind", 0);
    if (kind < 0) kind = 0;
    if (kind > WLINK_REVEALS) kind = WLINK_REVEALS;
    const UidReg *fr = find_uid(c, from_uid);
    const UidReg *to = find_uid(c, to_uid);
    if (!fr || !to) {
      continue;
    }
    if (w->link_count < MAX_WORLD_LINKS) {
      WorldLink *wl = &w->links[w->link_count++];
      wl->kind = (WorldLinkKind)kind;
      wl->from_type = fr->type;
      wl->from_idx = fr->idx;
      wl->to_type = to->type;
      wl->to_idx = to->idx;
    }
    if (kind == WLINK_UNLOCKS && fr->type == WOBJ_ITEM) {
      ItemId iid = w->items[fr->idx].item;
      if (iid == ITEM_NONE) {
        continue;
      }
      if (to->type == WOBJ_DOOR) {
        Door *d = &w->doors[to->idx];
        d->required_item = iid;
        if (d->state == DOOR_UNLOCKED) {
          d->state = DOOR_LOCKED;
        }
      } else if (to->type == WOBJ_CONTAINER) {
        w->containers[to->idx].required_item = iid;
      } else if (to->type == WOBJ_PUZZLE) {
        w->puzzles[to->idx].required_item = iid;
      }
    } else if (kind == WLINK_CONTAINS) {
      if (fr->type == WOBJ_CONTAINER && to->type == WOBJ_ITEM) {
        w->items[to->idx].container_id = fr->idx;
      } else if (fr->type == WOBJ_PUZZLE && to->type == WOBJ_ITEM) {
        PuzzleSpot *p = &w->puzzles[fr->idx];
        WorldItem *it = &w->items[to->idx];
        if (it->item != ITEM_NONE) {
          if (p->reward1 == ITEM_NONE) {
            p->reward1 = it->item;
            p->reward1_count = it->count > 0 ? it->count : 1;
            it->collected = true;
          } else if (p->reward2 == ITEM_NONE) {
            p->reward2 = it->item;
            p->reward2_count = it->count > 0 ? it->count : 1;
            it->collected = true;
          }
        }
      }
    } else if (kind == WLINK_SOLVES) {
      if (fr->type == WOBJ_FILE && to->type == WOBJ_PUZZLE) {
        w->puzzles[to->idx].required_file = w->world_files[fr->idx].file_id;
      } else if (fr->type == WOBJ_ITEM && to->type == WOBJ_PUZZLE) {
        ItemId iid = w->items[fr->idx].item;
        if (iid != ITEM_NONE) {
          w->puzzles[to->idx].required_item = iid;
        }
      }
    } else if (kind == WLINK_CONNECTS) {
      if (fr->type == WOBJ_PORTAL && to->type == WOBJ_PORTAL) {
        PortalSpot *from = &w->portals[fr->idx];
        PortalSpot *dst = &w->portals[to->idx];
        bool dst_unwired = (dst->dest_x == 0.0f && dst->dest_y == 0.0f);
        from->dest_floor = dst->floor;
        from->dest_x = dst->x;
        from->dest_y = dst->y;
        if (dst_unwired) {
          dst->dest_floor = from->floor;
          dst->dest_x = from->x;
          dst->dest_y = from->y;
        }
      }
    }
  }
}

/* ------------------------------------------------------------------ */
/* 4K blueprint rasterization                                          */
/* ------------------------------------------------------------------ */

static int cmp_float(const void *a, const void *b) {
  float fa = *(const float *)a;
  float fb = *(const float *)b;
  return (fa > fb) - (fa < fb);
}

static void fill_poly(FloorBlueprint *bp, const CPt *pts, int n,
                      uint8_t *dst, uint8_t val) {
  if (n < 3) {
    return;
  }
  float *xs = (float *)malloc((size_t)n * sizeof(float));
  if (!xs) {
    return;
  }
  float miny = pts[0].y;
  float maxy = pts[0].y;
  for (int i = 1; i < n; i++) {
    if (pts[i].y < miny) miny = pts[i].y;
    if (pts[i].y > maxy) maxy = pts[i].y;
  }
  int y0 = (int)floorf(miny - bp->bp_y0);
  int y1 = (int)ceilf(maxy - bp->bp_y0);
  if (y0 < 0) y0 = 0;
  if (y1 >= BP_MAP_H) y1 = BP_MAP_H - 1;
  for (int y = y0; y <= y1; y++) {
    float sy = (float)y + 0.5f + (float)bp->bp_y0;
    int nx = 0;
    for (int i = 0, j = n - 1; i < n; j = i++) {
      float yi = pts[i].y;
      float yj = pts[j].y;
      if ((yi <= sy && yj > sy) || (yj <= sy && yi > sy)) {
        float t = (sy - yi) / (yj - yi);
        float x = pts[i].x + t * (pts[j].x - pts[i].x) -
                  (float)bp->bp_x0;
        xs[nx++] = x;
      }
    }
    if (nx < 2) {
      continue;
    }
    qsort(xs, (size_t)nx, sizeof(float), cmp_float);
    uint8_t *row = dst + (size_t)y * (size_t)BP_MAP_W;
    for (int k = 0; k + 1 < nx; k += 2) {
      float xa = xs[k];
      float xb = xs[k + 1];
      if (xb < xa) {
        float t = xa; xa = xb; xb = t;
      }
      int sx = (int)ceilf(xa - 0.5f);
      int ex = (int)floorf(xb - 0.5f);
      if (sx < 0) sx = 0;
      if (ex >= BP_MAP_W) ex = BP_MAP_W - 1;
      if (sx <= ex) {
        memset(row + sx, val, (size_t)(ex - sx + 1));
      }
    }
  }
  free(xs);
}

static void stroke_segment(FloorBlueprint *bp, float x0, float y0,
                           float x1, float y1, uint8_t bit) {
  x0 -= (float)bp->bp_x0;
  x1 -= (float)bp->bp_x0;
  y0 -= (float)bp->bp_y0;
  y1 -= (float)bp->bp_y0;
  const float r = 1.0f;
  float minx = fminf(x0, x1) - r - 1.0f;
  float maxx = fmaxf(x0, x1) + r + 1.0f;
  float miny = fminf(y0, y1) - r - 1.0f;
  float maxy = fmaxf(y0, y1) + r + 1.0f;
  int ix0 = (int)floorf(minx);
  int ix1 = (int)ceilf(maxx);
  int iy0 = (int)floorf(miny);
  int iy1 = (int)ceilf(maxy);
  if (ix0 < 0) ix0 = 0;
  if (iy0 < 0) iy0 = 0;
  if (ix1 >= BP_MAP_W) ix1 = BP_MAP_W - 1;
  if (iy1 >= BP_MAP_H) iy1 = BP_MAP_H - 1;
  float vx = x1 - x0;
  float vy = y1 - y0;
  float len2 = vx * vx + vy * vy;
  float r2 = r * r;
  for (int y = iy0; y <= iy1; y++) {
    float py = (float)y + 0.5f;
    uint8_t *row = bp->flags + (size_t)y * (size_t)BP_MAP_W;
    for (int x = ix0; x <= ix1; x++) {
      float px = (float)x + 0.5f;
      float t = len2 > 1e-8f
                    ? (px - x0) * vx + (py - y0) * vy
                    : 0.0f;
      if (len2 > 1e-8f) {
        t /= len2;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
      }
      float qx = x0 + vx * t;
      float qy = y0 + vy * t;
      float dx = px - qx;
      float dy = py - qy;
      if (dx * dx + dy * dy <= r2) {
        row[x] |= bit;
      }
    }
  }
}

static void stroke_poly_edges(FloorBlueprint *bp, const CPt *pts, int n,
                              uint8_t bit) {
  for (int i = 0, j = n - 1; i < n; j = i++) {
    stroke_segment(bp, pts[j].x, pts[j].y, pts[i].x, pts[i].y, bit);
  }
}

static void rasterize_floor(Ctx *c, int fl) {
  World *w = c->w;
  int bp_x0 = BP_X0;
  int bp_y0 = BP_Y0;
  if (c->floor_seen[fl]) {
    float minx = c->fminx[fl];
    float maxx = c->fmaxx[fl];
    float miny = c->fminy[fl];
    float maxy = c->fmaxy[fl];
    bool fits = minx >= (float)BP_X0 + 16.0f &&
                maxx <= (float)(BP_X0 + BP_MAP_W - 16) &&
                miny >= (float)BP_Y0 + 16.0f &&
                maxy <= (float)(BP_Y0 + BP_MAP_H - 16);
    if (!fits) {
      float cx = (minx + maxx) * 0.5f;
      float cy = (miny + maxy) * 0.5f;
      bp_x0 = (int)floorf(cx - (float)BP_MAP_W * 0.5f + 0.5f);
      bp_y0 = (int)floorf(cy - (float)BP_MAP_H * 0.5f + 0.5f);
    }
  }
  if (!world_bp_prepare_custom_floor((FloorId)fl, bp_x0, bp_y0,
                                     w->floor_scales[fl])) {
    return;
  }
  FloorBlueprint *bp = world_bp_get((FloorId)fl);
  if (!bp) {
    return;
  }
  for (int i = 0; i < c->nrooms; i++) {
    const CRoom *cr = &c->rooms[i];
    if (cr->floor != fl) {
      continue;
    }
    if (cr->widx < 0 || cr->widx >= MAX_ROOMS) {
      continue;
    }
    uint8_t rv = (uint8_t)(cr->widx + 1);
    fill_poly(bp, cr->poly, cr->npoly, bp->room_id, rv);
    for (int h = 0; h < cr->nholes; h++) {
      fill_poly(bp, cr->holes[h].pts, cr->holes[h].n, bp->room_id, 0u);
    }
  }
  for (int i = 0; i < c->nrooms; i++) {
    const CRoom *cr = &c->rooms[i];
    if (cr->floor != fl) {
      continue;
    }
    if (!cr->auto_walls) {
      continue;
    }
    uint8_t bit = cr->outline_only ? BP_WALL_OUTLINE : BP_WALL_SOLID;
    stroke_poly_edges(bp, cr->poly, cr->npoly, bit);
    for (int h = 0; h < cr->nholes; h++) {
      stroke_poly_edges(bp, cr->holes[h].pts, cr->holes[h].n, bit);
    }
  }
  for (int i = 0; i < c->nwalls; i++) {
    const CWall *wl = &c->walls[i];
    if (wl->floor != fl) {
      continue;
    }
    if (wl->kind == 4) {
      /* Open boundary: room-only edge, draw nothing and block nothing. */
      continue;
    }
    if (wl->kind == 3) {
      CPt prev = { wl->x0, wl->y0 };
      for (int s = 1; s <= 32; s++) {
        float t = (float)s / 32.0f;
        float u = 1.0f - t;
        CPt p;
        p.x = u * u * wl->x0 + 2.0f * u * t * wl->cx + t * t * wl->x1;
        p.y = u * u * wl->y0 + 2.0f * u * t * wl->cy + t * t * wl->y1;
        stroke_segment(bp, prev.x, prev.y, p.x, p.y, BP_WALL_SOLID);
        prev = p;
      }
    } else {
      uint8_t bit = BP_WALL_SOLID;
      if (wl->kind == 1) {
        bit = BP_WALL_DECOR;
      } else if (wl->kind == 2) {
        bit = BP_WALL_OUTLINE;
      }
      stroke_segment(bp, wl->x0, wl->y0, wl->x1, wl->y1, bit);
    }
  }
  for (int i = 0; i < c->nstairs; i++) {
    const CStair *cs = &c->stairs[i];
    if (cs->floor != fl) {
      continue;
    }
    if (cs->rail_l) {
      stroke_segment(bp, cs->x0, cs->y0, cs->x0, cs->y1, BP_WALL_SOLID);
    }
    if (cs->rail_r) {
      stroke_segment(bp, cs->x1, cs->y0, cs->x1, cs->y1, BP_WALL_SOLID);
    }
    if (cs->rail_t) {
      stroke_segment(bp, cs->x0, cs->y0, cs->x1, cs->y0, BP_WALL_SOLID);
    }
    if (cs->rail_b) {
      stroke_segment(bp, cs->x0, cs->y1, cs->x1, cs->y1, BP_WALL_SOLID);
    }
    float sc = floor_scale_of(w, fl);
    float swx = ((cs->x0 + cs->x1) * 0.5f - kPxOx) / sc;
    float swy = ((cs->y0 + cs->y1) * 0.5f - kPxOy) / sc;
    int best_room = -1;
    float best_d2 = 1e30f;
    for (int pass = 0; pass < 2 && best_room < 0; pass++) {
      for (int r = 0; r < w->room_count; r++) {
        const Room *rm = &w->rooms[r];
        if (rm->floor != (FloorId)fl) {
          continue;
        }
        if (pass == 0 && rm->outline_only) {
          continue;
        }
        float qx = ir_clampf(swx, rm->bx0, rm->bx1);
        float qy = ir_clampf(swy, rm->by0, rm->by1);
        float dx = swx - qx;
        float dy = swy - qy;
        float d2 = dx * dx + dy * dy;
        if (d2 < best_d2) {
          best_d2 = d2;
          best_room = r;
        }
      }
    }
    if (best_room >= 0) {
      uint8_t rv = (uint8_t)(best_room + 1);
      int x0 = (int)floorf(cs->x0 - (float)bp->bp_x0);
      int x1 = (int)ceilf(cs->x1 - (float)bp->bp_x0);
      int y0 = (int)floorf(cs->y0 - (float)bp->bp_y0);
      int y1 = (int)ceilf(cs->y1 - (float)bp->bp_y0);
      if (x0 < 0) x0 = 0;
      if (y0 < 0) y0 = 0;
      if (x1 >= BP_MAP_W) x1 = BP_MAP_W - 1;
      if (y1 >= BP_MAP_H) y1 = BP_MAP_H - 1;
      for (int y = y0; y <= y1; y++) {
        uint8_t *row = bp->room_id + (size_t)y * (size_t)BP_MAP_W;
        for (int x = x0; x <= x1; x++) {
          if (row[x] == 0) {
            row[x] = rv;
          }
        }
      }
    }
  }
}

static void w2bp(const World *w, FloorId fl, float wx, float wy,
                 float *bx, float *by) {
  FloorBlueprint *bp = world_bp_get(fl);
  float sc = floor_scale_of(w, (int)fl);
  int ox = bp ? bp->bp_x0 : BP_X0;
  int oy = bp ? bp->bp_y0 : BP_Y0;
  *bx = wx * sc + kPxOx - (float)ox;
  *by = wy * sc + kPxOy - (float)oy;
}

static int sample_room_bp(const World *w, FloorId fl, float bx, float by) {
  FloorBlueprint *bp = world_bp_get(fl);
  if (!bp || !bp->loaded) {
    return -1;
  }
  int ix = (int)floorf(bx + 0.5f);
  int iy = (int)floorf(by + 0.5f);
  if (ix < 0 || ix >= BP_MAP_W || iy < 0 || iy >= BP_MAP_H) {
    return -1;
  }
  uint8_t rv = bp->room_id[(size_t)iy * (size_t)BP_MAP_W + (size_t)ix];
  if (rv > 0 && rv <= w->room_count) {
    return (int)(rv - 1);
  }
  return -1;
}

static int nearest_room_on_floor(const World *w, FloorId fl,
                                 float wx, float wy) {
  int best = -1;
  float best_d2 = 1e30f;
  for (int i = 0; i < w->room_count; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor != fl) {
      continue;
    }
    float qx = ir_clampf(wx, r->bx0, r->bx1);
    float qy = ir_clampf(wy, r->by0, r->by1);
    float dx = wx - qx;
    float dy = wy - qy;
    float d2 = dx * dx + dy * dy;
    if (d2 < best_d2) {
      best_d2 = d2;
      best = i;
    }
  }
  if (best < 0 && w->room_count > 0) {
    best = 0;
  }
  return best;
}

static int assign_room_id(const World *w, FloorId fl, float wx, float wy) {
  if (w->room_count <= 0) {
    return -1;
  }
  float bx, by;
  w2bp(w, fl, wx, wy, &bx, &by);
  int ix = (int)floorf(bx + 0.5f);
  int iy = (int)floorf(by + 0.5f);
  FloorBlueprint *bp = world_bp_get(fl);
  if (bp && bp->loaded) {
    int base_ix = ix;
    int base_iy = iy;
    int best_any = -1;
    int best_non = -1;
    float best_any_d2 = 1e30f;
    float best_non_d2 = 1e30f;
    for (int dy = -32; dy <= 32; dy++) {
      int py = base_iy + dy;
      if (py < 0 || py >= BP_MAP_H) {
        continue;
      }
      const uint8_t *row = bp->room_id +
                           (size_t)py * (size_t)BP_MAP_W;
      for (int dx = -32; dx <= 32; dx++) {
        int d2i = dx * dx + dy * dy;
        if (d2i > 32 * 32) {
          continue;
        }
        int px = base_ix + dx;
        if (px < 0 || px >= BP_MAP_W) {
          continue;
        }
        uint8_t rv = row[px];
        if (rv == 0 || rv > w->room_count) {
          continue;
        }
        int rid = (int)rv - 1;
        float d2 = (float)d2i;
        if (d2 < best_any_d2) {
          best_any_d2 = d2;
          best_any = rid;
        }
        if (!w->rooms[rid].outline_only && d2 < best_non_d2) {
          best_non_d2 = d2;
          best_non = rid;
        }
      }
    }
    if (best_non >= 0) {
      return best_non;
    }
    if (best_any >= 0) {
      return best_any;
    }
  }
  return nearest_room_on_floor(w, fl, wx, wy);
}

static void resolve_door_rooms(Ctx *c) {
  World *w = c->w;
  for (int i = 0; i < w->door_count; i++) {
    Door *d = &w->doors[i];
    FloorBlueprint *bp = world_bp_get(d->floor);
    if (!bp || !bp->loaded) {
      d->room_a = nearest_room_on_floor(w, d->floor, d->x, d->y);
      d->room_b = -1;
      continue;
    }
    float cx, cy;
    w2bp(w, d->floor, d->x, d->y, &cx, &cy);
    int ra = -1;
    int rb = -1;
    static const float offs[4] = { 8.0f, 16.0f, 24.0f, 36.0f };
    for (int k = 0; k < 4 && ra < 0; k++) {
      float nx = d->horizontal ? cx : cx - offs[k];
      float ny = d->horizontal ? cy - offs[k] : cy;
      ra = sample_room_bp(w, d->floor, nx, ny);
    }
    for (int k = 0; k < 4 && rb < 0; k++) {
      float nx = d->horizontal ? cx : cx + offs[k];
      float ny = d->horizontal ? cy + offs[k] : cy;
      rb = sample_room_bp(w, d->floor, nx, ny);
    }
    if (ra < 0) {
      ra = rb;
    }
    if (ra < 0) {
      ra = nearest_room_on_floor(w, d->floor, d->x, d->y);
    }
    d->room_a = ra;
    d->room_b = rb;
  }
  (void)c;
}

static void assign_entity_rooms(Ctx *c) {
  World *w = c->w;
  for (int i = 0; i < w->item_count; i++) {
    WorldItem *it = &w->items[i];
    it->room_id = assign_room_id(w, it->floor, it->x, it->y);
  }
  for (int i = 0; i < w->container_count; i++) {
    Container *ct = &w->containers[i];
    float cx = (ct->x0 + ct->x1) * 0.5f;
    float cy = (ct->y0 + ct->y1) * 0.5f;
    ct->room_id = assign_room_id(w, ct->floor, cx, cy);
  }
  for (int i = 0; i < w->facility_count; i++) {
    Facility *fac = &w->facilities[i];
    fac->room_id = assign_room_id(w, fac->floor, fac->x, fac->y);
  }
  for (int i = 0; i < w->file_count; i++) {
    WorldFile *wf = &w->world_files[i];
    wf->room_id = assign_room_id(w, wf->floor, wf->x, wf->y);
  }
  for (int i = 0; i < w->window_count; i++) {
    WindowSpot *win = &w->windows[i];
    win->room_id = assign_room_id(w, win->floor, win->x, win->y);
  }
  for (int i = 0; i < w->puzzle_count; i++) {
    PuzzleSpot *p = &w->puzzles[i];
    p->room_id = assign_room_id(w, p->floor, p->x, p->y);
  }
  for (int i = 0; i < w->portal_count; i++) {
    PortalSpot *pt = &w->portals[i];
    pt->room_id = assign_room_id(w, pt->floor, pt->x, pt->y);
  }
  for (int i = 0; i < w->stair_count; i++) {
    StairGraphic *s = &w->stairs[i];
    float cx = (s->x0 + s->x1) * 0.5f;
    float cy = (s->y0 + s->y1) * 0.5f;
    s->room_id = assign_room_id(w, s->floor, cx, cy);
  }
  (void)c;
}

/* ------------------------------------------------------------------ */
/* Public loader                                                       */
/* ------------------------------------------------------------------ */

static char *read_entire_file(const char *path, size_t *out_len) {
  FILE *f = fopen(path, "rb");
  if (!f) {
    return NULL;
  }
  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    return NULL;
  }
  long sz = ftell(f);
  if (sz < 0) {
    fclose(f);
    return NULL;
  }
  if (fseek(f, 0, SEEK_SET) != 0) {
    fclose(f);
    return NULL;
  }
  char *buf = (char *)malloc((size_t)sz + 1u);
  if (!buf) {
    fclose(f);
    return NULL;
  }
  size_t got = fread(buf, 1, (size_t)sz, f);
  fclose(f);
  buf[got] = '\0';
  *out_len = got;
  return buf;
}

bool world_init_from_json(World *w, const char *path) {
  if (!w || !path || !path[0]) {
    return false;
  }
  arena_reset();
  world_bp_reset_all();
  memset(w, 0, sizeof(*w));

  static const char *def_names[FLOOR_COUNT] = {
    "B1", "1F", "2F", "3F", "4F", "UG Lower", "UG Middle", "UG Upper"
  };
  for (int f = 0; f < FLOOR_COUNT; f++) {
    int area = f >= FLOOR_UG_LOWER ? 1 : 0;
    w->floor_scales[f] = area ? 3.4375f : 2.75f;
    w->floor_areas[f] = area;
    w->floor_has_content[f] = false;
    snprintf(w->floor_names[f], sizeof(w->floor_names[f]), "%s",
             def_names[f]);
  }
  w->is_custom = true;
  w->start_floor = FLOOR_1F;
  w->start_x = 0.0f;
  w->start_y = 0.0f;
  w->start_angle = 0.0f;

  size_t len = 0;
  char *text = read_entire_file(path, &len);
  if (!text) {
    return false;
  }
  JParser p;
  p.s = text;
  p.len = len;
  p.pos = 0;
  p.ok = true;
  p.depth = 0;
  JVal *root = jp_value(&p);
  free(text);
  if (!root || !p.ok || root->type != J_OBJ) {
    jval_free(root);
    return false;
  }

  Ctx c;
  memset(&c, 0, sizeof(c));
  c.w = w;
  for (int i = 0; i < FLOOR_COUNT; i++) {
    c.floor_lut[i] = -1;
  }

  parse_floors(&c, root);
  parse_rooms(&c, root);
  parse_walls(&c, root);
  parse_doors(&c, root);
  parse_windows(&c, root);
  parse_stairs(&c, root);
  parse_portals(&c, root);
  parse_facilities(&c, root);
  parse_containers(&c, root);
  parse_puzzles(&c, root);
  parse_items(&c, root);
  parse_files(&c, root);
  parse_player_start(&c, root);
  apply_links(&c, root);

  for (int i = 0; i < w->room_count; i++) {
    Room *r = &w->rooms[i];
    if (r->color_mode == 1) {
      r->search_mix = 0.0f;
    } else if (r->color_mode == 2) {
      r->search_mix = 1.0f;
    } else {
      r->search_mix = world_room_uncollected(w, i) > 0 ? 1.0f : 0.0f;
    }
  }

  for (int f = 0; f < FLOOR_COUNT; f++) {
    w->floor_has_content[f] = c.floor_seen[f];
    rasterize_floor(&c, f);
  }

  resolve_door_rooms(&c);
  assign_entity_rooms(&c);

  for (int f = 0; f < FLOOR_COUNT; f++) {
    if (world_bp_get((FloorId)f)) {
      world_build_coll_edt_internal(w, (FloorId)f);
    }
  }
  world_bp_commit_custom();

  ctx_free(&c);
  jval_free(root);
  return true;
}
