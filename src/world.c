#include "world.h"

#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define EPS 0.001f

/* ------------------------------------------------------------------ */
/* Metadata tables                                                     */
/* ------------------------------------------------------------------ */

static const ItemDef s_item_defs[ITEM_COUNT] = {
  [ITEM_SLS60] = {
    "SLS 60", "Handgun",
    "5-shot capacity 9mm handgun.\n"
    "Its smaller capacity allows\n"
    "for its small size, making\n"
    "it extremely easy to handle.",
    SHAPE_HANDGUN, 0xd49a3a, 0,
    true, true, false, 5, false, true, false
  },
  [ITEM_INK_RIBBON] = {
    "Ink Ribbon", "Key Item",
    "An ink ribbon.\n"
    "Required when using a Typewriter.",
    SHAPE_HEXAGON, 0x2e9e68, 0,
    false, false, false, 0, true, true, false
  },
  [ITEM_RED_HERB] = {
    "Red Herb", "Recovery Item",
    "A red herb native to the Arklay\n"
    "Mountains. It can't be used as is.",
    SHAPE_CROSS, 0xc93636, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_BLUE_HERB] = {
    "Blue Herb", "Recovery Item",
    "A blue herb native to the Arklay\n"
    "Mountains. It can be used to\n"
    "remove toxins from your body.",
    SHAPE_CROSS, 0x3672c9, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_MIXED_HERB] = {
    "Mixed Herb (R+B)", "Recovery Item",
    "This blend of 2 different herbs\n"
    "removes toxins, plus, it reduces\n"
    "damage taken and guards against\n"
    "poison for a short period.",
    SHAPE_CROSS, 0xc93636, 0x3672c9,
    false, false, true, 0, false, false, false
  },
  [ITEM_CUTTING_TOOL] = {
    "Cutting Tool", "Key Item",
    "A large work tool.",
    SHAPE_HEXAGON, 0xc43030, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_HAND_GRENADE] = {
    "Hand Grenade", "Sub-weapon",
    "A hand grenade that disperses\n"
    "lethal metal fragments and\n"
    "destroys its surroundings on\n"
    "detonation.",
    SHAPE_DIAMOND, 0xc76b2a, 0,
    true, false, false, 0, false, true, false
  },
  [ITEM_QUICKDRAW] = {
    "Quickdraw Army", "Handgun",
    "6-shot capacity .45 ACP,\n"
    "single-action handgun. Various\n"
    "customizations of this gun exist,\n"
    "each with their own name.",
    SHAPE_HANDGUN, 0xd49a3a, 0,
    true, true, false, 6, false, true, true
  },
  [ITEM_COURTYARD_KEY] = {
    "Courtyard Key", "Key Item",
    "The key to the police station's\n"
    "courtyard wire fence door.",
    SHAPE_HEXAGON, 0xd9c25f, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_LC_AMMO] = {
    "Large-caliber Handgun Ammo", "Ammo",
    ".45 ACP rounds for the M19 and\n"
    "Quickdraw Army handguns.\n"
    "They make shots much more\n"
    "powerful than normal rounds.",
    SHAPE_TRIANGLE, 0xd6b84c, 0,
    false, false, false, 0, true, true, true
  },
  [ITEM_SAMURAI_EDGE] = {
    "Samurai Edge (Albert Model)", "Handgun",
    "A custom Beretta 92F handgun\n"
    "modeled after Albert Wesker's\n"
    "weapon. Stored in the Item Box.",
    SHAPE_HANDGUN, 0xd49a3a, 0,
    true, true, false, 13, false, true, false
  },
  [ITEM_COMBAT_KNIFE] = {
    "Combat Knife", "Sub-weapon",
    "A sturdy combat knife used\n"
    "for self-defense and close\n"
    "quarters encounters.",
    SHAPE_DIAMOND, 0xc76b2a, 0,
    true, false, false, 0, false, false, false
  },
  [ITEM_FLAME_ROUNDS] = {
    "Flame Rounds", "Ammo",
    "Incendiary rounds for the\n"
    "GM 79 grenade launcher.",
    SHAPE_TRIANGLE, 0xd94a2b, 0,
    false, false, false, 0, true, true, false
  },
  [ITEM_WOODEN_BOARDS] = {
    "Wooden Boards", "Key Item",
    "Sturdy wooden boards used\n"
    "to barricade windows.",
    SHAPE_TRAPEZOID, 0x8f8068, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_ELECTRICAL_PART] = {
    "Electrical Part", "Material",
    "A small electrical component\n"
    "salvaged from the basement.",
    SHAPE_SQUARE, 0x8f8068, 0,
    false, false, false, 0, false, false, false
  },
};

const ItemDef *item_def(ItemId id) {
  if ((int)id < 0 || id >= ITEM_COUNT) {
    return NULL;
  }
  return &s_item_defs[id];
}

static const FileDef s_file_defs[] = {
  {
    "Note from Leon",
    "Police Station - Main Hall",
    "Claire,\n"
    "\n"
    "If you're reading this, I made it to the police station\n"
    "ahead of you. Something has gone terribly wrong in\n"
    "Raccoon City. The station is crawling with things that\n"
    "used to be people, and the roads out are blocked.\n"
    "\n"
    "I'm going to look for a way into the station's upper\n"
    "floors and find out what happened to the others. There's\n"
    "an old courtyard route through the cemetery that should\n"
    "get you inside. Watch the doors -- some of them are\n"
    "chained or locked, and ammunition is scarce.\n"
    "\n"
    "If we get separated, check every room carefully. Leave\n"
    "whatever you can spare in the Item Box, and use the\n"
    "typewriters to record your progress. You'll need an ink\n"
    "ribbon for each one.\n"
    "\n"
    "Stay safe. I'll find you.\n"
    "\n"
    "-- Leon"
  },
  {
    "Scrap of Paper",
    "Police Station - Guardroom",
    "Guardroom duty log -- night shift\n"
    "\n"
    "The chain on the south door is rusted solid. Maintenance\n"
    "left a cutting tool somewhere out by the east courtyard\n"
    "fence. Until it's cut, nobody gets in or out of this room\n"
    "without the key.\n"
    "\n"
    "The courtyard wire gate is kept locked as well. The key\n"
    "is hanging on the board in here -- don't lose it.\n"
    "\n"
    "If the power cuts out again, check the breaker panel in\n"
    "the basement corridor. One of the parts is missing."
  },
  {
    "Watchman's Diary",
    "Police Station - Watchman's Room",
    "I keep hearing scratching in the walls.\n"
    "\n"
    "The shutter to the break room hallway is jammed half\n"
    "open. Something came through it last night -- the floor\n"
    "was covered in ash. I boarded up the east doors and\n"
    "hoped it would stay on the other side.\n"
    "\n"
    "If you're reading this, take the knife from the wall and\n"
    "the flame rounds by the stairs. The typewriter in the\n"
    "break room still works. Save yourself the trouble and\n"
    "don't go down the basement stairs."
  },
};

const FileDef *file_def(int id) {
  if (id < 0 || id >= (int)(sizeof(s_file_defs) / sizeof(s_file_defs[0]))) {
    return NULL;
  }
  return &s_file_defs[id];
}

int file_def_count(void) {
  return (int)(sizeof(s_file_defs) / sizeof(s_file_defs[0]));
}

/* ------------------------------------------------------------------ */
/* Geometry utilities                                                  */
/* ------------------------------------------------------------------ */

static void add_rect(Room *r, float x0, float y0, float x1, float y1) {
  if (r->nrects >= MAX_ROOM_RECTS) {
    return;
  }
  Rect *rc = &r->rects[r->nrects++];
  rc->x0 = x0;
  rc->y0 = y0;
  rc->x1 = x1;
  rc->y1 = y1;
}

static void add_wall(Room *r, float x0, float y0, float x1, float y1,
                     int inward) {
  if (r->nwalls >= MAX_ROOM_WALLS) {
    return;
  }
  WallSeg *s = &r->walls[r->nwalls++];
  s->x0 = x0;
  s->y0 = y0;
  s->x1 = x1;
  s->y1 = y1;
  s->inward = (int8_t)inward;
}

static int sort_unique(float *a, int n) {
  for (int i = 1; i < n; i++) {
    float v = a[i];
    int j = i - 1;
    while (j >= 0 && a[j] > v) {
      a[j + 1] = a[j];
      j--;
    }
    a[j + 1] = v;
  }
  int m = 0;
  for (int i = 0; i < n; i++) {
    if (m == 0 || fabsf(a[i] - a[m - 1]) > EPS) {
      a[m++] = a[i];
    }
  }
  return m;
}

static bool rect_contains_pt(const Rect *r, float x, float y) {
  return x >= r->x0 - EPS && x <= r->x1 + EPS &&
         y >= r->y0 - EPS && y <= r->y1 + EPS;
}

/* Extract the perimeter of a union of axis-aligned rectangles. Internal
 * seams (and edges covered by overlapping rects of the same room) vanish. */
static void build_room_perimeter(Room *r) {
  float xs[2 * MAX_ROOM_RECTS];
  float ys[2 * MAX_ROOM_RECTS];
  int nx = 0, ny = 0;
  for (int i = 0; i < r->nrects; i++) {
    xs[nx++] = r->rects[i].x0;
    xs[nx++] = r->rects[i].x1;
    ys[ny++] = r->rects[i].y0;
    ys[ny++] = r->rects[i].y1;
  }
  nx = sort_unique(xs, nx);
  ny = sort_unique(ys, ny);
  bool inside[2 * MAX_ROOM_RECTS][2 * MAX_ROOM_RECTS];
  memset(inside, 0, sizeof(inside));
  for (int j = 0; j < ny - 1; j++) {
    for (int i = 0; i < nx - 1; i++) {
      float cx = (xs[i] + xs[i + 1]) * 0.5f;
      float cy = (ys[j] + ys[j + 1]) * 0.5f;
      bool in = false;
      for (int k = 0; k < r->nrects; k++) {
        if (rect_contains_pt(&r->rects[k], cx, cy)) {
          in = true;
          break;
        }
      }
      inside[j][i] = in;
    }
  }

  r->nwalls = 0;
  /* Horizontal boundaries */
  for (int j = 0; j < ny; j++) {
    for (int i = 0; i < nx - 1; i++) {
      bool above = (j > 0) ? inside[j - 1][i] : false;
      bool below = (j < ny - 1) ? inside[j][i] : false;
      if (above == below) {
        continue;
      }
      int inward = below ? 1 : -1;
      float x0 = xs[i], x1 = xs[i + 1], y = ys[j];
      if (r->nwalls > 0) {
        WallSeg *prev = &r->walls[r->nwalls - 1];
        if (fabsf(prev->y0 - y) < EPS && fabsf(prev->y1 - y) < EPS &&
            prev->inward == inward && fabsf(prev->x1 - x0) < EPS) {
          prev->x1 = x1;
          continue;
        }
      }
      add_wall(r, x0, y, x1, y, inward);
    }
  }
  /* Vertical boundaries */
  for (int i = 0; i < nx; i++) {
    for (int j = 0; j < ny - 1; j++) {
      bool left = (i > 0) ? inside[j][i - 1] : false;
      bool right = (i < nx - 1) ? inside[j][i] : false;
      if (left == right) {
        continue;
      }
      int inward = right ? 1 : -1;
      float y0 = ys[j], y1 = ys[j + 1], x = xs[i];
      if (r->nwalls > 0) {
        WallSeg *prev = &r->walls[r->nwalls - 1];
        if (fabsf(prev->x0 - x) < EPS && fabsf(prev->x1 - x) < EPS &&
            prev->inward == inward && fabsf(prev->y1 - y0) < EPS) {
          prev->y1 = y1;
          continue;
        }
      }
      add_wall(r, x, y0, x, y1, inward);
    }
  }
}

static void subtract_gap_from_walls(WallSeg *walls, int *n, const Gap *g) {
  WallSeg tmp[MAX_FLOOR_WALLS + 64];
  int m = 0;
  for (int i = 0; i < *n; i++) {
    WallSeg w = walls[i];
    bool horiz = fabsf(w.y0 - w.y1) < EPS;
    bool vertical = fabsf(w.x0 - w.x1) < EPS;
    if (g->horiz) {
      if (!horiz || fabsf(w.y0 - g->pos) > EPS) {
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = w;
        continue;
      }
      float a = ir_minf(w.x0, w.x1);
      float b = ir_maxf(w.x0, w.x1);
      if (b <= g->a0 + EPS || a >= g->a1 - EPS) {
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = w;
        continue;
      }
      if (a < g->a0 - EPS) {
        WallSeg p = w;
        p.x0 = a;
        p.x1 = g->a0;
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = p;
      }
      if (b > g->a1 + EPS) {
        WallSeg p = w;
        p.x0 = g->a1;
        p.x1 = b;
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = p;
      }
    } else {
      if (!vertical || fabsf(w.x0 - g->pos) > EPS) {
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = w;
        continue;
      }
      float a = ir_minf(w.y0, w.y1);
      float b = ir_maxf(w.y0, w.y1);
      if (b <= g->a0 + EPS || a >= g->a1 - EPS) {
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = w;
        continue;
      }
      if (a < g->a0 - EPS) {
        WallSeg p = w;
        p.y0 = a;
        p.y1 = g->a0;
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = p;
      }
      if (b > g->a1 + EPS) {
        WallSeg p = w;
        p.y0 = g->a1;
        p.y1 = b;
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = p;
      }
    }
  }
  for (int i = 0; i < m; i++) {
    walls[i] = tmp[i];
  }
  *n = m;
}

static void trim_rounded_corners(Room *r) {
  r->nrender = 0;
  r->narcs = 0;
  for (int i = 0; i < r->nwalls; i++) {
    WallSeg w = r->walls[i];
    bool vertical = fabsf(w.x0 - w.x1) < EPS;
    bool horiz = fabsf(w.y0 - w.y1) < EPS;
    bool drop = false;
    /* Keep collision bounds intact, but omit the open-ended corridor/stub
     * end walls so those passages fade into darkness on the map. */
    if (r->id == 9 && vertical &&
        (fabsf(w.x0 - 212.0f) < EPS || fabsf(w.x0 - 405.0f) < EPS)) {
      drop = true;
    } else if (r->id == 11 && vertical && fabsf(w.x0 - 640.0f) < EPS) {
      drop = true;
    } else if (r->id == 5 && vertical && fabsf(w.x0 - 372.0f) < EPS) {
      drop = true;
    }
    if (r->id == 2) {
      if (vertical && fabsf(w.x0 - 211.0f) < EPS) {
        if (w.y1 > 386.0f) w.y1 = 386.0f;
      } else if (vertical && fabsf(w.x0 - 425.0f) < EPS) {
        if (w.y1 > 386.0f) w.y1 = 386.0f;
      } else if (horiz && fabsf(w.y0 - 393.0f) < EPS) {
        if (w.x0 < 218.0f) w.x0 = 218.0f;
        if (w.x1 > 418.0f) w.x1 = 418.0f;
      }
      if (vertical && w.y1 - w.y0 < EPS) drop = true;
      if (horiz && w.x1 - w.x0 < EPS) drop = true;
    } else if (r->id == 3) {
      if (horiz && fabsf(w.y0 - 371.0f) < EPS) {
        if (w.x1 > 639.0f) w.x1 = 639.0f;
      } else if (vertical && fabsf(w.x0 - 645.0f) < EPS) {
        if (w.y1 > 365.0f) w.y1 = 365.0f;
      }
      if (vertical && w.y1 - w.y0 < EPS) drop = true;
      if (horiz && w.x1 - w.x0 < EPS) drop = true;
    }
    if (!drop && r->nrender < MAX_ROOM_WALLS) {
      r->render_walls[r->nrender++] = w;
    }
  }
  if (r->id == 2) {
    r->arcs[r->narcs++] = (ArcSeg){ 218.0f, 386.0f, 7.0f, (float)(M_PI * 0.5), (float)M_PI };
    r->arcs[r->narcs++] = (ArcSeg){ 418.0f, 386.0f, 7.0f, 0.0f, (float)(M_PI * 0.5) };
  } else if (r->id == 3) {
    r->arcs[r->narcs++] = (ArcSeg){ 639.0f, 365.0f, 6.0f, 0.0f, (float)(M_PI * 0.5) };
  }
}

/* ------------------------------------------------------------------ */
/* World initialization                                                */
/* ------------------------------------------------------------------ */

static void setup_door(Door *d, int id, const char *name, float x, float y,
                       bool horizontal, float width, FloorId floor,
                       int room_a, int room_b, float reveal_radius,
                       bool auto_unlock, ItemId required_item) {
  memset(d, 0, sizeof(*d));
  d->id = id;
  d->name = name;
  d->x = x;
  d->y = y;
  d->horizontal = horizontal;
  d->width = width;
  d->floor = floor;
  d->room_a = room_a;
  d->room_b = room_b;
  d->state = DOOR_UNKNOWN;
  d->reveal_radius = reveal_radius;
  d->auto_unlock = auto_unlock;
  d->required_item = required_item;
}

void world_init(World *w) {
  memset(w, 0, sizeof(*w));

  struct RoomSpec {
    const char *name;
    const char *label;
    float lx, ly;
    FloorId floor;
    bool init_rev;
  };
  static const struct RoomSpec specs[ROOM_COUNT] = {
    { "Cemetery", NULL, 0, 0, FLOOR_1F, true },
    { "West Courtyard Alley", NULL, 0, 0, FLOOR_1F, false },
    { "Entrance", "Entrance", 316.0f, 360.0f, FLOOR_1F, true },
    { "East Yard", NULL, 0, 0, FLOOR_1F, false },
    { "Fire Escape", "Fire Escape", 616.0f, 206.0f, FLOOR_1F, false },
    { "East Hallway", NULL, 0, 0, FLOOR_1F, false },
    { "Watchman's Room", "Watchman's\nRoom", 573.0f, 198.0f, FLOOR_1F, false },
    { "Break Room Hallway", NULL, 0, 0, FLOOR_1F, false },
    { "Break Room", "Break Room", 604.0f, 102.0f, FLOOR_1F, false },
    { "Underground Passage", NULL, 0, 0, FLOOR_B1, false },
    { "Guardroom", "Guardroom", 306.0f, 352.0f, FLOOR_B1, false },
    { "Break Room Basement Corridor", NULL, 0, 0, FLOOR_B1, false },
  };

  for (int i = 0; i < ROOM_COUNT; i++) {
    Room *r = &w->rooms[i];
    r->id = i;
    r->name = specs[i].name;
    r->label = specs[i].label;
    r->label_x = specs[i].lx;
    r->label_y = specs[i].ly;
    r->floor = specs[i].floor;
    r->initially_revealed = specs[i].init_rev;
  }

  /* Room 0: Cemetery */
  add_rect(&w->rooms[0], 0, 264, 176, 345);
  add_rect(&w->rooms[0], 12, 345, 176, 371);
  /* Room 1: West Courtyard Alley */
  add_rect(&w->rooms[1], 176, 320, 280, 340);
  add_rect(&w->rooms[1], 176, 340, 211, 371);
  /* Room 2: Entrance */
  add_rect(&w->rooms[2], 280, 290, 352, 340);
  add_rect(&w->rooms[2], 211, 340, 425, 393);
  /* Room 3: East Yard */
  add_rect(&w->rooms[3], 352, 320, 425, 340);
  add_rect(&w->rooms[3], 425, 320, 580, 371);
  add_rect(&w->rooms[3], 580, 255, 645, 371);
  /* Room 4: Fire Escape */
  add_rect(&w->rooms[4], 587, 186, 645, 255);
  /* Room 5: East Hallway */
  add_rect(&w->rooms[5], 535, 232, 587, 255);
  add_rect(&w->rooms[5], 535, 147, 559, 232);
  add_rect(&w->rooms[5], 513, 87, 537, 147);
  add_rect(&w->rooms[5], 405, 147, 535, 172);
  add_rect(&w->rooms[5], 382, 108, 422, 172);
  add_rect(&w->rooms[5], 382, 172, 406, 275);
  add_rect(&w->rooms[5], 372, 252, 382, 270);
  /* Room 6: Watchman's Room */
  add_rect(&w->rooms[6], 559, 166, 587, 232);
  /* Room 7: Break Room Hallway */
  add_rect(&w->rooms[7], 587, 153, 645, 186);
  add_rect(&w->rooms[7], 625, 65, 645, 153);
  add_rect(&w->rooms[7], 584, 21, 645, 65);
  /* Room 8: Break Room */
  add_rect(&w->rooms[8], 584, 65, 625, 121);
  /* Room 9: Underground Passage (B1) */
  add_rect(&w->rooms[9], 212, 320, 405, 340);
  /* Room 10: Guardroom (B1) */
  add_rect(&w->rooms[10], 286, 340, 326, 368);
  /* Room 11: Break Room Basement Corridor (B1) */
  add_rect(&w->rooms[11], 491, 21, 640, 36);
  add_rect(&w->rooms[11], 491, 36, 507, 108);

  for (int i = 0; i < ROOM_COUNT; i++) {
    Room *r = &w->rooms[i];
    r->bx0 = 1e9f;
    r->by0 = 1e9f;
    r->bx1 = -1e9f;
    r->by1 = -1e9f;
    for (int k = 0; k < r->nrects; k++) {
      r->bx0 = ir_minf(r->bx0, r->rects[k].x0);
      r->by0 = ir_minf(r->by0, r->rects[k].y0);
      r->bx1 = ir_maxf(r->bx1, r->rects[k].x1);
      r->by1 = ir_maxf(r->by1, r->rects[k].y1);
    }
    build_room_perimeter(r);
  }

  /* Static openings: cemetery passage, broken shutter, Door 4 frame gap */
  static const struct { int room; Gap gap; } static_gaps[] = {
    { 0, { false, 176.0f, 320.0f, 340.0f } },
    { 1, { false, 176.0f, 320.0f, 340.0f } },
    { 6, { false, 587.0f, 166.0f, 184.0f } },
    { 7, { false, 587.0f, 166.0f, 184.0f } },
  };
  for (int g = 0; g < (int)(sizeof(static_gaps) / sizeof(static_gaps[0])); g++) {
    Room *r = &w->rooms[static_gaps[g].room];
    subtract_gap_from_walls(r->walls, &r->nwalls, &static_gaps[g].gap);
  }
  for (int i = 0; i < ROOM_COUNT; i++) {
    trim_rounded_corners(&w->rooms[i]);
  }

  /* Doors */
  setup_door(&w->doors[0], 0, "Main Gate", 316.0f, 290.0f, true, 17.5f,
             FLOOR_1F, 2, -1, 0.0f, false, ITEM_NONE);
  setup_door(&w->doors[1], 1, "Street Gate", 316.0f, 393.0f, true, 17.5f,
             FLOOR_1F, 2, -1, 0.0f, false, ITEM_NONE);
  setup_door(&w->doors[2], 2, "Courtyard Wire Fence Gate", 618.0f, 255.0f,
             true, 11.5f, FLOOR_1F, 3, 4, 24.0f, false,
             ITEM_COURTYARD_KEY);
  w->doors[2].has_gap = true;
  w->doors[2].gaps[0] = (Gap){ true, 255.0f, 612.0f, 624.0f };
  w->doors[2].ngaps = 1;

  setup_door(&w->doors[3], 3, "Fire Escape Door", 587.0f, 245.0f, false,
             11.5f, FLOOR_1F, 4, 5, 22.0f, true, ITEM_NONE);
  w->doors[3].has_gap = true;
  w->doors[3].gaps[0] = (Gap){ false, 587.0f, 239.0f, 251.0f };
  w->doors[3].ngaps = 1;

  setup_door(&w->doors[4], 4, "Watchman's Room Door", 575.0f, 232.0f, true,
             10.5f, FLOOR_1F, 5, 6, 18.0f, true, ITEM_NONE);
  w->doors[4].has_gap = true;
  w->doors[4].gaps[0] = (Gap){ true, 232.0f, 570.0f, 580.0f };
  w->doors[4].ngaps = 1;

  setup_door(&w->doors[5], 5, "Locked Door", 535.0f, 212.0f, false, 10.5f,
             FLOOR_1F, 5, -1, 18.0f, false, ITEM_NONE);
  setup_door(&w->doors[6], 6, "Locked Door", 537.0f, 121.0f, false, 10.5f,
             FLOOR_1F, 5, -1, 18.0f, false, ITEM_NONE);
  setup_door(&w->doors[7], 7, "Locked Door", 474.0f, 147.0f, true, 14.5f,
             FLOOR_1F, 5, -1, 18.0f, false, ITEM_NONE);
  setup_door(&w->doors[8], 8, "Locked Door", 406.0f, 206.0f, false, 15.5f,
             FLOOR_1F, 5, -1, 18.0f, false, ITEM_NONE);

  setup_door(&w->doors[9], 9, "Break Room Door", 596.0f, 65.0f, true, 10.5f,
             FLOOR_1F, 7, 8, 18.0f, true, ITEM_NONE);
  w->doors[9].has_gap = true;
  w->doors[9].gaps[0] = (Gap){ true, 65.0f, 591.0f, 601.0f };
  w->doors[9].ngaps = 1;

  setup_door(&w->doors[10], 10, "Chained Door", 306.0f, 340.0f, true, 11.5f,
             FLOOR_B1, 9, 10, 24.0f, false, ITEM_CUTTING_TOOL);
  w->doors[10].has_gap = true;
  w->doors[10].gaps[0] = (Gap){ true, 340.0f, 300.0f, 312.0f };
  w->doors[10].ngaps = 1;

  setup_door(&w->doors[11], 11, "Locked Door", 499.0f, 108.0f, true, 10.5f,
             FLOOR_B1, 11, -1, 22.0f, false, ITEM_NONE);

  /* World items */
  static const struct {
    ItemId item;
    int count;
    float x, y;
    FloorId floor;
    int room;
  } item_tbl[WORLD_ITEM_COUNT] = {
    { ITEM_INK_RIBBON, 1, 158.0f, 326.0f, FLOOR_1F, 0 },
    { ITEM_RED_HERB, 1, 432.0f, 324.0f, FLOOR_1F, 3 },
    { ITEM_BLUE_HERB, 1, 494.0f, 348.0f, FLOOR_1F, 3 },
    { ITEM_CUTTING_TOOL, 1, 588.0f, 263.0f, FLOOR_1F, 3 },
    { ITEM_LC_AMMO, 3, 602.0f, 236.0f, FLOOR_1F, 4 },
    { ITEM_WOODEN_BOARDS, 1, 634.0f, 198.0f, FLOOR_1F, 4 },
    { ITEM_COMBAT_KNIFE, 1, 638.0f, 134.0f, FLOOR_1F, 7 },
    { ITEM_FLAME_ROUNDS, 2, 590.0f, 44.0f, FLOOR_1F, 7 },
    { ITEM_BLUE_HERB, 1, 602.0f, 88.0f, FLOOR_1F, 8 },
    { ITEM_HAND_GRENADE, 1, 318.0f, 346.0f, FLOOR_B1, 10 },
    { ITEM_QUICKDRAW, 6, 315.0f, 358.0f, FLOOR_B1, 10 },
    { ITEM_COURTYARD_KEY, 1, 294.0f, 346.0f, FLOOR_B1, 10 },
    { ITEM_LC_AMMO, 6, 320.0f, 362.0f, FLOOR_B1, 10 },
    { ITEM_ELECTRICAL_PART, 1, 499.0f, 92.0f, FLOOR_B1, 11 },
  };
  for (int i = 0; i < WORLD_ITEM_COUNT; i++) {
    WorldItem *it = &w->items[i];
    it->id = i;
    it->item = item_tbl[i].item;
    it->count = item_tbl[i].count;
    it->x = item_tbl[i].x;
    it->y = item_tbl[i].y;
    it->floor = item_tbl[i].floor;
    it->room_id = item_tbl[i].room;
    it->collected = false;
  }

  /* Facilities */
  w->facilities[0] = (Facility){ FAC_ITEMBOX, 618.0f, 74.0f, FLOOR_1F, 8 };
  w->facilities[1] = (Facility){ FAC_TYPEWRITER, 615.0f, 86.0f, FLOOR_1F, 8 };
  w->facilities[2] = (Facility){ FAC_ITEMBOX, 302.0f, 363.0f, FLOOR_B1, 10 };

  /* Readable files placed on the map */
  w->world_files[0] = (WorldFile){ 1, 292.0f, 352.0f, FLOOR_B1, 10, false };
  w->world_files[1] = (WorldFile){ 2, 570.0f, 180.0f, FLOOR_1F, 6, false };

  /* Stairs (graphics) */
  w->stairs[0] = (StairGraphic){ FLOOR_1F, 1, 212.0f, 320.0f, 246.0f, 340.0f, 11, false, 1 };
  w->stairs[1] = (StairGraphic){ FLOOR_1F, 3, 368.0f, 320.0f, 405.0f, 340.0f, 12, false, -1 };
  w->stairs[2] = (StairGraphic){ FLOOR_1F, 7, 596.0f, 21.0f, 626.0f, 36.0f, 12, true, -1 };
  w->stairs[3] = (StairGraphic){ FLOOR_B1, 11, 590.0f, 21.0f, 626.0f, 36.0f, 13, false, 0 };

  /* Extra interior walls: East Yard fence divider */
  w->extra_walls[0] = (ExtraWall){ FLOOR_1F, 3, { 506.0f, 320.0f, 506.0f, 336.0f, 0 } };
  w->extra_walls[1] = (ExtraWall){ FLOOR_1F, 3, { 506.0f, 354.0f, 506.0f, 371.0f, 0 } };

  /* Initial room reveal + search state */
  for (int i = 0; i < ROOM_COUNT; i++) {
    Room *r = &w->rooms[i];
    r->revealed = r->initially_revealed;
    r->reveal = r->revealed ? 1.0f : 0.0f;
    r->search_mix = world_room_uncollected(w, i) > 0 ? 1.0f : 0.0f;
  }
}

/* ------------------------------------------------------------------ */
/* Queries + collision                                                 */
/* ------------------------------------------------------------------ */

int world_room_uncollected(const World *w, int room_id) {
  int n = 0;
  for (int i = 0; i < WORLD_ITEM_COUNT; i++) {
    if (!w->items[i].collected && w->items[i].room_id == room_id) {
      n++;
    }
  }
  return n;
}

int world_room_at(const World *w, FloorId floor, float x, float y) {
  for (int i = 0; i < ROOM_COUNT; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor != floor) {
      continue;
    }
    for (int k = 0; k < r->nrects; k++) {
      if (rect_contains_pt(&r->rects[k], x, y)) {
        return i;
      }
    }
  }
  return -1;
}

bool world_in_walkable(const World *w, FloorId floor, float x, float y) {
  for (int i = 0; i < ROOM_COUNT; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor != floor) {
      continue;
    }
    for (int k = 0; k < r->nrects; k++) {
      if (rect_contains_pt(&r->rects[k], x, y)) {
        return true;
      }
    }
  }
  return false;
}

int world_build_collision(const World *w, FloorId floor, const Door *doors,
                          WallSeg *out, int max_walls) {
  int n = 0;
  for (int i = 0; i < ROOM_COUNT; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor != floor) {
      continue;
    }
    for (int k = 0; k < r->nwalls && n < max_walls; k++) {
      out[n++] = r->walls[k];
    }
  }
  for (int i = 0; i < EXTRA_WALL_COUNT && n < max_walls; i++) {
    if (w->extra_walls[i].floor == floor) {
      out[n++] = w->extra_walls[i].seg;
    }
  }
  /* Stair outer rail/wall collision on 1F. */
  static const WallSeg stair_collision[] = {
    { 590.0f, 21.0f, 590.0f, 36.0f, 0 },    /* Break Room left rail */
    { 590.0f, 36.0f, 629.0f, 36.0f, 0 },    /* Break Room bottom rail */
    { 594.0f, 214.0f, 638.0f, 214.0f, 0 },  /* Fire Escape top outer rail */
    { 638.0f, 214.0f, 638.0f, 248.0f, 0 },  /* Fire Escape right outer rail */
    { 594.0f, 229.0f, 626.0f, 229.0f, 0 },  /* Fire Escape inner south rail */
    { 626.0f, 229.0f, 626.0f, 248.0f, 0 }   /* Fire Escape inner west rail */
  };
  if (floor == FLOOR_1F) {
    int nsc = (int)(sizeof(stair_collision) / sizeof(stair_collision[0]));
    for (int i = 0; i < nsc && n < max_walls; i++) {
      out[n++] = stair_collision[i];
    }
  }
  for (int i = 0; i < DOOR_COUNT; i++) {
    const Door *d = &doors[i];
    if (d->floor != floor || d->state != DOOR_UNLOCKED || !d->has_gap) {
      continue;
    }
    for (int g = 0; g < d->ngaps; g++) {
      if (n < MAX_FLOOR_WALLS - 40) {
        subtract_gap_from_walls(out, &n, &d->gaps[g]);
      }
    }
  }
  return n;
}

static bool circle_hits_wall(const WallSeg *s, float x, float y, float r2) {
  bool horiz = fabsf(s->y0 - s->y1) < EPS;
  float cx, cy;
  if (horiz) {
    cx = ir_clampf(x, ir_minf(s->x0, s->x1), ir_maxf(s->x0, s->x1));
    cy = s->y0;
  } else {
    cx = s->x0;
    cy = ir_clampf(y, ir_minf(s->y0, s->y1), ir_maxf(s->y0, s->y1));
  }
  float dx = x - cx;
  float dy = y - cy;
  return dx * dx + dy * dy < r2 - 1e-4f;
}

bool world_circle_valid(const World *w, FloorId floor, float x, float y,
                        float radius, const WallSeg *walls, int nwalls) {
  if (!world_in_walkable(w, floor, x, y)) {
    return false;
  }
  float r2 = radius * radius;
  for (int i = 0; i < nwalls; i++) {
    if (circle_hits_wall(&walls[i], x, y, r2)) {
      return false;
    }
  }
  return true;
}

bool world_move_circle(const World *w, FloorId floor, float *x, float *y,
                       float dx, float dy, float radius, const WallSeg *walls,
                       int nwalls, float *out_moved_x, float *out_moved_y) {
  float ox = *x, oy = *y;
  if (dx != 0.0f) {
    float nx = *x + dx;
    if (world_circle_valid(w, floor, nx, *y, radius, walls, nwalls)) {
      *x = nx;
    }
  }
  if (dy != 0.0f) {
    float ny = *y + dy;
    if (world_circle_valid(w, floor, *x, ny, radius, walls, nwalls)) {
      *y = ny;
    }
  }
  if (out_moved_x) *out_moved_x = *x - ox;
  if (out_moved_y) *out_moved_y = *y - oy;
  return (*x != ox) || (*y != oy);
}
