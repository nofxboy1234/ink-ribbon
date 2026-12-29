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
    true, true, false, 5, false, true, true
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
    false, false, true, 0, false, false, true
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
    false, false, false, 0, true, true, true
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
    "used to repair the main hall\n"
    "shutter.",
    SHAPE_SQUARE, 0x8f8068, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_SMG_AMMO] = {
    "SMG Ammo", "Ammo",
    "A box of 9mm rounds for\n"
    "submachine guns.",
    SHAPE_TRIANGLE, 0x6fa8d6, 0,
    false, false, false, 0, true, true, false
  },
  [ITEM_GUNPOWDER] = {
    "Gunpowder", "Material",
    "A canister of gunpowder.\n"
    "Can be combined to make ammo.",
    SHAPE_SQUARE, 0x8f8068, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_HG_GUNPOWDER_W] = {
    "High-Grade Gunpowder (White)", "Material",
    "A refined canister of white\n"
    "gunpowder. Can be combined\n"
    "to make powerful ammo.",
    SHAPE_SQUARE, 0xe8e8e0, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_FIRST_AID] = {
    "First Aid Spray", "Recovery Item",
    "An aerosol spray that treats\n"
    "injuries and restores health.",
    SHAPE_SQUARE, 0x46b96a, 0,
    false, false, true, 0, false, false, false
  },
  [ITEM_GREEN_HERB] = {
    "Green Herb", "Recovery Item",
    "A green herb native to the Arklay\n"
    "Mountains. It restores a small\n"
    "amount of health.",
    SHAPE_CROSS, 0x3fae5a, 0,
    false, false, true, 0, false, false, true
  },
  [ITEM_MIXED_HERB_GR] = {
    "Mixed Herb (G+R)", "Recovery Item",
    "A blend of green and red herbs.\n"
    "Restores more health.",
    SHAPE_CROSS, 0x3fae5a, 0xc93636,
    false, false, true, 0, false, false, true
  },
  [ITEM_MIXED_HERB_GB] = {
    "Mixed Herb (G+B)", "Recovery Item",
    "A blend of green and blue herbs.\n"
    "Restores health and removes toxins.",
    SHAPE_CROSS, 0x3fae5a, 0x3672c9,
    false, false, true, 0, false, false, true
  },
  [ITEM_MIXED_HERB_GRB] = {
    "Mixed Herb (G+R+B)", "Recovery Item",
    "All three herbs combined.\n"
    "Fully restores health and\n"
    "guards against toxins.",
    SHAPE_CROSS, 0x3fae5a, 0xc93636,
    false, false, true, 0, false, false, false
  },
  [ITEM_FLASH_GRENADE] = {
    "Flash Grenade", "Sub-weapon",
    "A grenade that emits a blinding\n"
    "flash of light on detonation.",
    SHAPE_DIAMOND, 0xd6d8da, 0,
    true, false, false, 0, false, true, false
  },
  [ITEM_KEY_CARD] = {
    "Key Card", "Key Item",
    "A magnetic key card used to\n"
    "open the weapons locker.",
    SHAPE_HEXAGON, 0x4f8fd6, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_SPADE_KEY] = {
    "Spade Key", "Key Item",
    "A key marked with a spade.\n"
    "Opens spade-marked doors.",
    SHAPE_HEXAGON, 0x4f8fd6, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_STATUE_ARM] = {
    "Statue's Left Arm", "Key Item",
    "The missing left arm of a\n"
    "statue. It holds a small item.",
    SHAPE_HEXAGON, 0xbfa76a, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_BEJEWELED_BOX] = {
    "Bejeweled Box", "Key Item",
    "An ornate box decorated with\n"
    "precious stones.",
    SHAPE_HEXAGON, 0xd4af37, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_SPEED_LOADER] = {
    "Speed Loader (SLS 60)", "Weapon Part",
    "A speed loader attachment for\n"
    "the SLS 60 handgun.",
    SHAPE_SQUARE, 0x9aa0a6, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_HIP_POUCH] = {
    "Hip Pouch", "Key Item",
    "A pouch that provides two\n"
    "additional inventory slots.",
    SHAPE_SQUARE, 0x6f6a58, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_GM79] = {
    "GM 79", "Weapon",
    "A 1-shot grenade launcher.\n"
    "Uses Flame Rounds.",
    SHAPE_HANDGUN, 0x6e7b58, 0,
    true, false, false, 1, false, true, true
  },
  [ITEM_ELECTRONIC_GADGET] = {
    "Electronic Gadget", "Key Item",
    "A small electronic device of\n"
    "unknown purpose.",
    SHAPE_SQUARE, 0x6f8f9f, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_MAP_1F] = {
    "Police Station 1F Map", "Key Item",
    "A map of the police station's\n"
    "first floor.",
    SHAPE_SQUARE, 0xd4cfa8, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_HIGH_CAP_MAG] = {
    "High-Capacity Magazine", "Weapon Part",
    "An extended magazine for a\n"
    "handgun.",
    SHAPE_SQUARE, 0x8a8a8a, 0,
    false, false, false, 0, false, false, false
  },
};

const ItemDef *item_def(ItemId id) {
  if ((int)id < 0 || (int)id >= ITEM_COUNT) {
    return NULL;
  }
  return &s_item_defs[id];
}

static const FileDef s_file_defs[] = {
  {
    "Starter Note",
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
  {
    "Officer's Notebook",
    "Police Station - 2F Main Hall",
    "Second floor patrol notes.\n"
    "\n"
    "The west stairwell leads up to the third floor and down\n"
    "to the first. The fire escape ends at the east balcony.\n"
    "\n"
    "The waiting room safe takes three numbers. The first\n"
    "floor shutter can be repaired with an electrical part.\n"
    "\n"
    "The statue in the main hall is missing its medallions."
  },
  {
    "Guide Pamphlet",
    "Police Station - 2F Waiting Room",
    "Welcome to the Raccoon Police Department.\n"
    "\n"
    "Visitors are asked to wait here until an officer escorts\n"
    "them. The library is locked to the public; a spade key\n"
    "is required for the main hall door.\n"
    "\n"
    "Please do not disturb the items in the display cases."
  },
  {
    "Operation Report",
    "Police Station - Operations Room",
    "Operations Room log.\n"
    "\n"
    "The main hall east shutter has been jammed in place since\n"
    "the incident. An electrical part is needed to restore the\n"
    "control panel.\n"
    "\n"
    "The back room is chained off. Use the cutting tool found\n"
    "in the east courtyard. There is also an old vault window\n"
    "leading back to the west hallway."
  },
  {
    "Medicinal Benefits of Herbs",
    "Police Station - Darkroom",
    "Field notes on herbal medicine.\n"
    "\n"
    "Green herbs restore health. Red herbs increase the\n"
    "strength of a mixture. Blue herbs neutralize toxins.\n"
    "\n"
    "Combine two herbs for a stronger effect, or all three\n"
    "for a powerful restorative."
  },
  {
    "Uses of Gunpowder",
    "Police Station - West Office",
    "Armory notes on gunpowder.\n"
    "\n"
    "Two canisters of ordinary gunpowder can be combined into\n"
    "large-caliber handgun ammunition.\n"
    "\n"
    "Mixing ordinary gunpowder with high-grade white gunpowder\n"
    "produces flame rounds. Two high-grade canisters produce\n"
    "submachine gun ammunition."
  },
  {
    "Rookie's First Assignment",
    "Police Station - West Office",
    "A rookie officer's first assignment sheet.\n"
    "\n"
    "Report to the West Office. The desk locks have two\n"
    "separate three-letter combinations. Solve both to open\n"
    "the concealed drawer.\n"
    "\n"
    "The office safe requires a three-step combination."
  },
  {
    "Portable Safe Instructions",
    "Police Station - 2F Shower Room",
    "Instructions for a portable dial lock.\n"
    "\n"
    "Rotate the three letter tumblers to form the code. The\n"
    "lockers in the shower room use a three-letter code.\n"
    "\n"
    "A careless guard wrote the letters near the stall."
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
    } else if (r->id == 32) {
      if (horiz && fabsf(w.y0 - 136.0f) < EPS) {
        drop = true;
      }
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
  d->mark = DMARK_NONE;
  d->reveal_radius = reveal_radius;
  d->auto_unlock = auto_unlock;
  d->required_item = required_item;
}

static void set_door_gap(Door *d, bool horiz, float pos, float a0, float a1) {
  d->has_gap = true;
  d->gaps[0] = (Gap){ horiz, pos, a0, a1 };
  d->ngaps = 1;
}

static void setup_puzzle(PuzzleSpot *p, int id, PuzzleKind kind,
                         FloorId floor, int room_id, float x, float y,
                         const char *label) {
  memset(p, 0, sizeof(*p));
  p->id = id;
  p->kind = kind;
  p->floor = floor;
  p->room_id = room_id;
  p->x = x;
  p->y = y;
  p->label = label;
  p->code[0] = '\0';
  p->reward1 = ITEM_NONE;
  p->reward2 = ITEM_NONE;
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
    { "Break Room", "Break Room", 604.0f, 92.0f, FLOOR_1F, false },
    { "Underground Passage", NULL, 0, 0, FLOOR_B1, false },
    { "Guardroom", "Guardroom", 306.0f, 352.0f, FLOOR_B1, false },
    { "Break Room Basement Corridor", NULL, 0, 0, FLOOR_B1, false },
    { "East Office", "East Office", 470.0f, 212.0f, FLOOR_1F, false },
    { "East Storage Alcove", NULL, 0, 0, FLOOR_1F, false },
    { "Press Room", "Press Room", 481.0f, 116.0f, FLOOR_1F, false },
    { "Bathroom", "Bathroom", 556.0f, 128.0f, FLOOR_1F, false },
    { "Main Hall", "Main Hall", 311.0f, 175.0f, FLOOR_1F, false },
    { "Reception", "Reception", 220.0f, 236.0f, FLOOR_1F, false },
    { "West Hallway", NULL, 0, 0, FLOOR_1F, false },
    { "Operations Room", "Operations Room", 76.0f, 56.0f, FLOOR_1F, false },
    { "Operations Back Room", NULL, 0, 0, FLOOR_1F, false },
    { "Safety Deposit Room", "Safety Deposit\nRoom", 158.0f, 64.0f, FLOOR_1F, false },
    { "Darkroom", "Dark-\nroom", 223.0f, 74.0f, FLOOR_1F, false },
    { "West Office", "West Office", 188.0f, 172.0f, FLOOR_1F, false },
    { "Records Room", "Records Room", 76.0f, 196.0f, FLOOR_1F, false },
    { "Observation Room", "Observation\nRoom", 397.0f, 90.0f, FLOOR_1F, false },
    { "Interrogation Room", "Interrogation\nRoom", 397.0f, 54.0f, FLOOR_1F, false },
    { "Boiler Room", "Boiler Room", 454.0f, -4.0f, FLOOR_1F, false },
    { "Fire Escape", "Fire Escape", 616.0f, 206.0f, FLOOR_2F, false },
    { "East Balcony", NULL, 0, 0, FLOOR_2F, false },
    { "Art Room", "Art Room", 530.0f, 178.0f, FLOOR_2F, false },
    { "Waiting Room", "Waiting Room", 432.0f, 202.0f, FLOOR_2F, false },
    { "Main Hall", "Main Hall", 311.0f, 175.0f, FLOOR_2F, false },
    { "2F West Stairwell", NULL, 0, 0, FLOOR_2F, false },
    { "Shower Room", "Shower Room", 132.0f, 24.0f, FLOOR_2F, false },
    { "3F West Stairwell", NULL, 0, 0, FLOOR_3F, false },
    { "3F West Corridor", NULL, 0, 0, FLOOR_3F, false },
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
  /* Room 4: Fire Escape 1F */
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
  add_rect(&w->rooms[8], 584, 65, 625, 136);
  /* Room 9: Underground Passage (B1) */
  add_rect(&w->rooms[9], 212, 320, 405, 340);
  /* Room 10: Guardroom (B1) */
  add_rect(&w->rooms[10], 286, 340, 326, 368);
  /* Room 11: Break Room Basement Corridor (B1) */
  add_rect(&w->rooms[11], 491, 21, 640, 36);
  add_rect(&w->rooms[11], 491, 36, 507, 108);

  /* 1F new rooms */
  add_rect(&w->rooms[12], 406, 172, 535, 255);
  add_rect(&w->rooms[13], 422, 108, 450, 147);
  add_rect(&w->rooms[14], 450, 87, 513, 147);
  add_rect(&w->rooms[15], 537, 108, 575, 147);
  add_rect(&w->rooms[16], 250, 38, 372, 290);
  add_rect(&w->rooms[17], 174, 206, 250, 264);
  add_rect(&w->rooms[18], 24, 244, 174, 264);
  add_rect(&w->rooms[18], 24, 6, 46, 244);
  add_rect(&w->rooms[18], 46, 6, 106, 26);
  add_rect(&w->rooms[18], 106, 62, 134, 244);
  add_rect(&w->rooms[18], 134, 114, 204, 136);
  add_rect(&w->rooms[18], 182, 6, 204, 114);
  add_rect(&w->rooms[18], 204, 6, 242, 38);
  add_rect(&w->rooms[19], 46, 26, 106, 90);
  add_rect(&w->rooms[20], 46, 90, 106, 148);
  add_rect(&w->rooms[21], 134, 14, 182, 114);
  add_rect(&w->rooms[22], 204, 38, 242, 114);
  add_rect(&w->rooms[23], 134, 136, 250, 206);
  add_rect(&w->rooms[23], 134, 206, 174, 244);
  add_rect(&w->rooms[24], 46, 148, 106, 244);
  add_rect(&w->rooms[25], 372, 72, 422, 108);
  add_rect(&w->rooms[26], 372, 36, 422, 72);
  add_rect(&w->rooms[27], 422, -28, 486, 21);

  /* 2F rooms */
  add_rect(&w->rooms[28], 587, 186, 645, 255);
  add_rect(&w->rooms[29], 472, 230, 587, 250);
  add_rect(&w->rooms[29], 562, 152, 587, 230);
  add_rect(&w->rooms[29], 472, 114, 498, 230);
  add_rect(&w->rooms[29], 498, 114, 554, 134);
  add_rect(&w->rooms[30], 498, 134, 562, 224);
  add_rect(&w->rooms[31], 393, 178, 472, 224);
  add_rect(&w->rooms[32], 226, 38, 393, 78);
  add_rect(&w->rooms[32], 226, 78, 250, 255);
  add_rect(&w->rooms[32], 372, 78, 393, 255);
  add_rect(&w->rooms[32], 250, 78, 276, 136);
  add_rect(&w->rooms[32], 346, 78, 372, 136);
  add_rect(&w->rooms[33], 168, 6, 226, 18);
  add_rect(&w->rooms[33], 168, 18, 186, 42);
  add_rect(&w->rooms[33], 210, 18, 226, 42);
  add_rect(&w->rooms[33], 96, 42, 226, 62);
  add_rect(&w->rooms[34], 96, 6, 168, 42);

  /* 3F rooms */
  add_rect(&w->rooms[35], 168, 6, 226, 18);
  add_rect(&w->rooms[35], 168, 18, 186, 42);
  add_rect(&w->rooms[35], 210, 18, 226, 42);
  add_rect(&w->rooms[35], 118, 42, 226, 62);
  add_rect(&w->rooms[35], 118, 6, 168, 32);
  add_rect(&w->rooms[35], 148, 32, 168, 42);
  add_rect(&w->rooms[36], 24, 6, 118, 26);
  add_rect(&w->rooms[36], 96, 26, 118, 62);
  add_rect(&w->rooms[36], 24, 26, 46, 164);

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
    r->revealed = r->initially_revealed;
    r->reveal = r->initially_revealed ? 1.0f : 0.0f;
    r->outlined = false;
    r->search_mix = 0.0f;
  }

  /* Static open arches (subtracted from both sides). */
  static const struct {
    int room;
    Gap gap;
  } static_gaps[] = {
    { 0, { false, 176.0f, 320.0f, 340.0f } },
    { 1, { false, 176.0f, 320.0f, 340.0f } },
    { 6, { false, 587.0f, 166.0f, 184.0f } },
    { 7, { false, 587.0f, 166.0f, 184.0f } },
    { 16, { false, 250.0f, 228.0f, 250.0f } },
    { 17, { false, 250.0f, 228.0f, 250.0f } },
    { 5, { false, 422.0f, 122.0f, 136.0f } },
    { 13, { false, 422.0f, 122.0f, 136.0f } },
    { 32, { true, 78.0f, 276.0f, 346.0f } },
  };
  for (int g = 0; g < (int)(sizeof(static_gaps) / sizeof(static_gaps[0])); g++) {
    Room *r = &w->rooms[static_gaps[g].room];
    subtract_gap_from_walls(r->walls, &r->nwalls, &static_gaps[g].gap);
  }
  for (int i = 0; i < ROOM_COUNT; i++) {
    trim_rounded_corners(&w->rooms[i]);
  }

  /* Doors 0..31 */
  setup_door(&w->doors[0], 0, "Main Gate", 316.0f, 290.0f, true, 17.5f,
             FLOOR_1F, 2, 16, 0.0f, false, ITEM_NONE);
  setup_door(&w->doors[1], 1, "Street Gate", 316.0f, 393.0f, true, 17.5f,
             FLOOR_1F, 2, -1, 0.0f, false, ITEM_NONE);

  setup_door(&w->doors[2], 2, "Courtyard Wire Fence Gate", 618.0f, 255.0f,
             true, 11.5f, FLOOR_1F, 3, 4, 24.0f, false,
             ITEM_COURTYARD_KEY);
  set_door_gap(&w->doors[2], true, 255.0f, 612.0f, 624.0f);

  setup_door(&w->doors[3], 3, "Fire Escape Door", 587.0f, 245.0f, false,
             11.5f, FLOOR_1F, 4, 5, 22.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[3], false, 587.0f, 239.0f, 251.0f);

  setup_door(&w->doors[4], 4, "Watchman's Room Door", 575.0f, 232.0f, true,
             10.5f, FLOOR_1F, 5, 6, 9.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[4], true, 232.0f, 570.0f, 580.0f);

  setup_door(&w->doors[5], 5, "East Office Chained Door", 535.0f, 212.0f,
             false, 10.5f, FLOOR_1F, 5, 12, 18.0f, false,
             ITEM_CUTTING_TOOL);
  set_door_gap(&w->doors[5], false, 535.0f, 206.0f, 218.0f);

  setup_door(&w->doors[6], 6, "Bathroom Door", 537.0f, 121.0f, false, 10.5f,
             FLOOR_1F, 5, 15, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[6], false, 537.0f, 115.0f, 127.0f);

  setup_door(&w->doors[7], 7, "Press Room Door", 474.0f, 147.0f, true, 12.0f,
             FLOOR_1F, 5, 14, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[7], true, 147.0f, 468.0f, 480.0f);

  setup_door(&w->doors[8], 8, "East Office West Barred Door", 406.0f, 206.0f,
             false, 12.0f, FLOOR_1F, 5, 12, 18.0f, false, ITEM_NONE);
  w->doors[8].mark = DMARK_ONEWAY_BAR;
  set_door_gap(&w->doors[8], false, 406.0f, 200.0f, 212.0f);

  setup_door(&w->doors[9], 9, "Break Room Door", 596.0f, 65.0f, true, 10.5f,
             FLOOR_1F, 7, 8, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[9], true, 65.0f, 591.0f, 601.0f);

  setup_door(&w->doors[10], 10, "Chained Door", 306.0f, 340.0f, true, 11.5f,
             FLOOR_B1, 9, 10, 24.0f, false, ITEM_CUTTING_TOOL);
  set_door_gap(&w->doors[10], true, 340.0f, 300.0f, 312.0f);

  setup_door(&w->doors[11], 11, "B1 Locked Door", 499.0f, 108.0f, true,
             10.5f, FLOOR_B1, 11, -1, 22.0f, false, ITEM_NONE);

  setup_door(&w->doors[12], 12, "Main Hall East Shutter", 372.0f, 261.0f,
             false, 14.0f, FLOOR_1F, 5, 16, 18.0f, false, ITEM_NONE);
  w->doors[12].mark = DMARK_SHUTTER;
  set_door_gap(&w->doors[12], false, 372.0f, 254.0f, 268.0f);

  setup_door(&w->doors[13], 13, "Reception West Door", 174.0f, 254.0f, false,
             10.5f, FLOOR_1F, 17, 18, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[13], false, 174.0f, 248.0f, 260.0f);

  setup_door(&w->doors[14], 14, "Main Hall / West Office Spade Door",
             250.0f, 154.0f, false, 11.5f, FLOOR_1F, 16, 23, 18.0f, false,
             ITEM_SPADE_KEY);
  w->doors[14].mark = DMARK_SPADE;
  set_door_gap(&w->doors[14], false, 250.0f, 148.0f, 160.0f);

  setup_door(&w->doors[15], 15, "West Office North Door", 146.0f, 136.0f,
             true, 10.5f, FLOOR_1F, 18, 23, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[15], true, 136.0f, 140.0f, 152.0f);

  setup_door(&w->doors[16], 16, "Operations Room North Door", 76.0f, 26.0f,
             true, 11.5f, FLOOR_1F, 18, 19, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[16], true, 26.0f, 70.0f, 82.0f);

  setup_door(&w->doors[17], 17, "Operations Room Chained Door", 58.0f, 90.0f,
             true, 10.5f, FLOOR_1F, 19, 20, 18.0f, false,
             ITEM_CUTTING_TOOL);
  set_door_gap(&w->doors[17], true, 90.0f, 52.0f, 64.0f);

  setup_door(&w->doors[18], 18, "Operations Room One-Way Vault Window",
             106.0f, 74.0f, false, 10.0f, FLOOR_1F, 19, 18, 18.0f, false,
             ITEM_NONE);
  w->doors[18].mark = DMARK_VAULT;
  w->doors[18].state = DOOR_UNLOCKED;

  setup_door(&w->doors[19], 19, "Operations Back Room East Door",
             106.0f, 118.0f, false, 10.5f, FLOOR_1F, 18, 20, 18.0f, false,
             ITEM_NONE);
  w->doors[19].mark = DMARK_ONEWAY_BAR;
  set_door_gap(&w->doors[19], false, 106.0f, 112.0f, 124.0f);

  setup_door(&w->doors[20], 20, "Records Room Club Door", 46.0f, 198.0f,
             false, 10.5f, FLOOR_1F, 18, 24, 18.0f, false, ITEM_NONE);
  w->doors[20].mark = DMARK_CLUB;

  setup_door(&w->doors[21], 21, "Records Room Heart Door", 92.0f, 148.0f,
             true, 10.5f, FLOOR_1F, 20, 24, 18.0f, false, ITEM_NONE);
  w->doors[21].mark = DMARK_HEART;

  setup_door(&w->doors[22], 22, "Safety Deposit Room Door", 158.0f, 114.0f,
             true, 10.5f, FLOOR_1F, 18, 21, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[22], true, 114.0f, 152.0f, 164.0f);

  setup_door(&w->doors[23], 23, "Darkroom Door", 224.0f, 38.0f, true, 10.5f,
             FLOOR_1F, 18, 22, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[23], true, 38.0f, 218.0f, 230.0f);

  setup_door(&w->doors[24], 24, "2F Fire Escape Door", 587.0f, 240.0f, false,
             10.5f, FLOOR_2F, 28, 29, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[24], false, 587.0f, 234.0f, 246.0f);

  setup_door(&w->doors[25], 25, "Art Room Door", 498.0f, 152.0f, false, 10.5f,
             FLOOR_2F, 29, 30, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[25], false, 498.0f, 146.0f, 158.0f);

  setup_door(&w->doors[26], 26, "Waiting Room East Spade Door", 472.0f, 198.0f,
             false, 11.5f, FLOOR_2F, 31, 29, 18.0f, false,
             ITEM_SPADE_KEY);
  w->doors[26].mark = DMARK_SPADE;
  set_door_gap(&w->doors[26], false, 472.0f, 192.0f, 204.0f);

  setup_door(&w->doors[27], 27, "Waiting Room West Door", 393.0f, 200.0f,
             false, 10.5f, FLOOR_2F, 32, 31, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[27], false, 393.0f, 194.0f, 206.0f);

  setup_door(&w->doors[28], 28, "2F Main Hall West Spade Door", 226.0f,
             156.0f, false, 11.5f, FLOOR_2F, 32, -1, 18.0f, false,
             ITEM_SPADE_KEY);
  w->doors[28].mark = DMARK_SPADE;

  setup_door(&w->doors[29], 29, "2F Shower Room Door", 148.0f, 42.0f, true,
             10.5f, FLOOR_2F, 33, 34, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[29], true, 42.0f, 142.0f, 154.0f);

  setup_door(&w->doors[30], 30, "3F West Corridor Door", 118.0f, 16.0f,
             false, 10.5f, FLOOR_3F, 35, 36, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[30], false, 118.0f, 10.0f, 22.0f);

  setup_door(&w->doors[31], 31, "3F East Storage Locked Door", 46.0f, 76.0f,
             false, 10.5f, FLOOR_3F, 36, -1, 18.0f, false, ITEM_NONE);

  /* World items */
  static const struct {
    ItemId item;
    int count;
    float x, y;
    FloorId floor;
    int room;
  } item_tbl[WORLD_ITEM_COUNT] = {
    { ITEM_INK_RIBBON, 1, 132.0f, 308.0f, FLOOR_1F, 0 },
    { ITEM_RED_HERB, 1, 432.0f, 324.0f, FLOOR_1F, 3 },
    { ITEM_BLUE_HERB, 1, 494.0f, 348.0f, FLOOR_1F, 3 },
    { ITEM_CUTTING_TOOL, 1, 588.0f, 263.0f, FLOOR_1F, 3 },
    { ITEM_LC_AMMO, 15, 614.0f, 231.0f, FLOOR_1F, 4 },
    { ITEM_WOODEN_BOARDS, 1, 639.0f, 249.0f, FLOOR_1F, 4 },
    { ITEM_COMBAT_KNIFE, 1, 637.0f, 134.0f, FLOOR_1F, 7 },
    { ITEM_FLAME_ROUNDS, 2, 591.0f, 29.0f, FLOOR_1F, 7 },
    { ITEM_BLUE_HERB, 1, 602.0f, 84.0f, FLOOR_1F, 8 },
    { ITEM_LC_AMMO, 8, 596.0f, 100.0f, FLOOR_1F, 8 },
    { ITEM_HG_GUNPOWDER_W, 1, 607.0f, 101.0f, FLOOR_1F, 8 },
    { ITEM_ELECTRICAL_PART, 1, 596.0f, 123.0f, FLOOR_1F, 8 },
    { ITEM_SMG_AMMO, 50, 616.0f, 128.0f, FLOOR_1F, 8 },
    { ITEM_COURTYARD_KEY, 1, 292.0f, 347.0f, FLOOR_B1, 10 },
    { ITEM_LC_AMMO, 6, 298.0f, 345.0f, FLOOR_B1, 10 },
    { ITEM_HAND_GRENADE, 1, 318.0f, 345.0f, FLOOR_B1, 10 },
    { ITEM_QUICKDRAW, 6, 317.0f, 356.0f, FLOOR_B1, 10 },
    { ITEM_FLASH_GRENADE, 1, 522.0f, 186.0f, FLOOR_1F, 12 },
    { ITEM_GUNPOWDER, 1, 496.0f, 200.0f, FLOOR_1F, 12 },
    { ITEM_HG_GUNPOWDER_W, 1, 440.0f, 240.0f, FLOOR_1F, 12 },
    { ITEM_WOODEN_BOARDS, 1, 432.0f, 122.0f, FLOOR_1F, 13 },
    { ITEM_LC_AMMO, 5, 492.0f, 114.0f, FLOOR_1F, 14 },
    { ITEM_FIRST_AID, 1, 562.0f, 122.0f, FLOOR_1F, 15 },
    { ITEM_FIRST_AID, 1, 324.0f, 240.0f, FLOOR_1F, 16 },
    { ITEM_INK_RIBBON, 1, 345.0f, 198.0f, FLOOR_1F, 16 },
    { ITEM_GREEN_HERB, 1, 224.0f, 218.0f, FLOOR_1F, 17 },
    { ITEM_LC_AMMO, 6, 212.0f, 242.0f, FLOOR_1F, 17 },
    { ITEM_GREEN_HERB, 1, 214.0f, 32.0f, FLOOR_1F, 18 },
    { ITEM_WOODEN_BOARDS, 1, 234.0f, 18.0f, FLOOR_1F, 18 },
    { ITEM_MAP_1F, 1, 74.0f, 74.0f, FLOOR_1F, 19 },
    { ITEM_LC_AMMO, 5, 56.0f, 42.0f, FLOOR_1F, 19 },
    { ITEM_GREEN_HERB, 1, 76.0f, 102.0f, FLOOR_1F, 20 },
    { ITEM_FLASH_GRENADE, 1, 88.0f, 116.0f, FLOOR_1F, 20 },
    { ITEM_WOODEN_BOARDS, 1, 80.0f, 138.0f, FLOOR_1F, 20 },
    { ITEM_ELECTRONIC_GADGET, 1, 54.0f, 116.0f, FLOOR_1F, 20 },
    { ITEM_GUNPOWDER, 1, 212.0f, 46.0f, FLOOR_1F, 22 },
    { ITEM_RED_HERB, 1, 220.0f, 46.0f, FLOOR_1F, 22 },
    { ITEM_LC_AMMO, 2, 146.0f, 198.0f, FLOOR_1F, 23 },
    { ITEM_GUNPOWDER, 1, 196.0f, 160.0f, FLOOR_1F, 23 },
    { ITEM_GREEN_HERB, 1, 574.0f, 174.0f, FLOOR_2F, 29 },
    { ITEM_WOODEN_BOARDS, 1, 486.0f, 122.0f, FLOOR_2F, 29 },
    { ITEM_KEY_CARD, 1, 542.0f, 160.0f, FLOOR_2F, 30 },
    { ITEM_STATUE_ARM, 1, 520.0f, 210.0f, FLOOR_2F, 30 },
    { ITEM_GREEN_HERB, 1, 432.0f, 194.0f, FLOOR_2F, 31 },
    { ITEM_LC_AMMO, 3, 238.0f, 190.0f, FLOOR_2F, 32 },
    { ITEM_INK_RIBBON, 2, 382.0f, 165.0f, FLOOR_2F, 32 },
    { ITEM_GREEN_HERB, 1, 382.0f, 238.0f, FLOOR_2F, 32 },
    { ITEM_LC_AMMO, 3, 176.0f, 52.0f, FLOOR_2F, 33 },
    { ITEM_BEJEWELED_BOX, 1, 142.0f, 26.0f, FLOOR_2F, 34 },
    { ITEM_RED_HERB, 1, 112.0f, 16.0f, FLOOR_2F, 34 },
    { ITEM_LC_AMMO, 5, 186.0f, 52.0f, FLOOR_3F, 35 },
    { ITEM_SPADE_KEY, 1, 35.0f, 152.0f, FLOOR_3F, 36 },
  };
  for (int i = 0; i < WORLD_ITEM_COUNT; i++) {
    w->items[i] = (WorldItem){ i, item_tbl[i].item, item_tbl[i].count,
                               item_tbl[i].x, item_tbl[i].y,
                               item_tbl[i].floor, item_tbl[i].room, false };
  }

  /* Facilities */
  w->facilities[0] = (Facility){ FAC_ITEMBOX, 618.0f, 74.0f, FLOOR_1F, 8 };
  w->facilities[1] = (Facility){ FAC_TYPEWRITER, 618.0f, 94.0f, FLOOR_1F, 8 };
  w->facilities[2] = (Facility){ FAC_ITEMBOX, 306.0f, 360.0f, FLOOR_B1, 10 };
  w->facilities[3] = (Facility){ FAC_TYPEWRITER, 222.0f, 62.0f, FLOOR_1F, 22 };
  w->facilities[4] = (Facility){ FAC_ITEMBOX, 236.0f, 86.0f, FLOOR_1F, 22 };

  /* World files (ids 1..9; id 0 is the starter note) */
  static const struct {
    int file_id;
    float x, y;
    FloorId floor;
    int room;
  } file_tbl[WORLD_FILE_COUNT] = {
    { 1, 292.0f, 356.0f, FLOOR_B1, 10 },
    { 2, 570.0f, 180.0f, FLOOR_1F, 6 },
    { 3, 286.0f, 60.0f, FLOOR_2F, 32 },
    { 4, 414.0f, 208.0f, FLOOR_2F, 31 },
    { 5, 88.0f, 42.0f, FLOOR_1F, 19 },
    { 6, 232.0f, 46.0f, FLOOR_1F, 22 },
    { 7, 166.0f, 160.0f, FLOOR_1F, 23 },
    { 8, 182.0f, 182.0f, FLOOR_1F, 23 },
    { 9, 160.0f, 34.0f, FLOOR_2F, 34 },
  };
  for (int i = 0; i < WORLD_FILE_COUNT; i++) {
    w->world_files[i] = (WorldFile){ file_tbl[i].file_id, file_tbl[i].x,
                                     file_tbl[i].y, file_tbl[i].floor,
                                     file_tbl[i].room, false };
  }

  /* Stair graphics */
  w->stairs[0] = (StairGraphic){ FLOOR_1F, 1, 212.0f, 320.0f, 246.0f, 340.0f, 11, false, 1, false };
  w->stairs[1] = (StairGraphic){ FLOOR_1F, 3, 368.0f, 320.0f, 405.0f, 340.0f, 12, false, -1, false };
  w->stairs[2] = (StairGraphic){ FLOOR_1F, 7, 596.0f, 21.0f, 626.0f, 36.0f, 12, true, -1, false };
  w->stairs[3] = (StairGraphic){ FLOOR_B1, 11, 590.0f, 21.0f, 626.0f, 36.0f, 13, false, 0, false };
  w->stairs[4] = (StairGraphic){ FLOOR_1F, 16, 250.0f, 78.0f, 276.0f, 136.0f, 16, false, -1, true };
  w->stairs[5] = (StairGraphic){ FLOOR_1F, 16, 346.0f, 78.0f, 372.0f, 136.0f, 16, false, -1, true };
  w->stairs[6] = (StairGraphic){ FLOOR_2F, 32, 250.0f, 78.0f, 276.0f, 136.0f, 16, false, 1, true };
  w->stairs[7] = (StairGraphic){ FLOOR_2F, 32, 346.0f, 78.0f, 372.0f, 136.0f, 16, false, 1, true };
  w->stairs[8] = (StairGraphic){ FLOOR_1F, 18, 204.0f, 6.0f, 242.0f, 22.0f, 10, false, 1, false };
  w->stairs[9] = (StairGraphic){ FLOOR_2F, 33, 168.0f, 18.0f, 186.0f, 42.0f, 8, false, -1, true };
  w->stairs[10] = (StairGraphic){ FLOOR_2F, 33, 210.0f, 18.0f, 226.0f, 42.0f, 8, false, -1, true };
  w->stairs[11] = (StairGraphic){ FLOOR_3F, 35, 168.0f, 18.0f, 186.0f, 42.0f, 8, false, -1, true };
  w->stairs[12] = (StairGraphic){ FLOOR_3F, 35, 210.0f, 18.0f, 226.0f, 42.0f, 8, false, -1, true };
  w->stairs[13] = (StairGraphic){ FLOOR_1F, 23, 230.0f, 168.0f, 250.0f, 184.0f, 6, false, 0, true };

  /* Extra walls */
  w->extra_walls[0] = (ExtraWall){ FLOOR_1F, 3, { 506.0f, 320.0f, 506.0f, 336.0f, 0 } };
  w->extra_walls[1] = (ExtraWall){ FLOOR_1F, 3, { 506.0f, 354.0f, 506.0f, 371.0f, 0 } };
  w->extra_walls[2] = (ExtraWall){ FLOOR_1F, 8, { 584.0f, 106.0f, 606.0f, 106.0f, 0 } };
  w->extra_walls[3] = (ExtraWall){ FLOOR_1F, 12, { 406.0f, 218.0f, 468.0f, 218.0f, 0 } };
  w->extra_walls[4] = (ExtraWall){ FLOOR_1F, 12, { 468.0f, 218.0f, 468.0f, 236.0f, 0 } };
  w->extra_walls[5] = (ExtraWall){ FLOOR_1F, 16, { 284.0f, 210.0f, 284.0f, 188.0f, 0 } };
  w->extra_walls[6] = (ExtraWall){ FLOOR_1F, 16, { 284.0f, 188.0f, 292.0f, 180.0f, 0 } };
  w->extra_walls[7] = (ExtraWall){ FLOOR_1F, 16, { 292.0f, 180.0f, 330.0f, 180.0f, 0 } };
  w->extra_walls[8] = (ExtraWall){ FLOOR_1F, 16, { 330.0f, 180.0f, 338.0f, 188.0f, 0 } };
  w->extra_walls[9] = (ExtraWall){ FLOOR_1F, 16, { 338.0f, 188.0f, 338.0f, 210.0f, 0 } };
  w->extra_walls[10] = (ExtraWall){ FLOOR_1F, 17, { 216.0f, 236.0f, 216.0f, 264.0f, 0 } };
  w->extra_walls[11] = (ExtraWall){ FLOOR_2F, 34, { 132.0f, 6.0f, 132.0f, 28.0f, 0 } };
  w->extra_walls[12] = (ExtraWall){ FLOOR_1F, 16, { 276.0f, 78.0f, 276.0f, 136.0f, 0 } };
  w->extra_walls[13] = (ExtraWall){ FLOOR_1F, 16, { 346.0f, 78.0f, 346.0f, 136.0f, 0 } };
  w->extra_walls[14] = (ExtraWall){ FLOOR_1F, 16, { 276.0f, 78.0f, 302.0f, 92.0f, 0 } };
  w->extra_walls[15] = (ExtraWall){ FLOOR_1F, 16, { 302.0f, 92.0f, 320.0f, 92.0f, 0 } };
  w->extra_walls[16] = (ExtraWall){ FLOOR_1F, 16, { 320.0f, 92.0f, 346.0f, 78.0f, 0 } };
  w->extra_walls[17] = (ExtraWall){ FLOOR_1F, 18, { 106.0f, 200.0f, 134.0f, 200.0f, 0 } };
  w->extra_walls[18] = (ExtraWall){ FLOOR_1F, 23, { 134.0f, 206.0f, 160.0f, 206.0f, 0 } };
  w->extra_walls[19] = (ExtraWall){ FLOOR_1F, 23, { 230.0f, 136.0f, 230.0f, 184.0f, 0 } };
  w->extra_walls[20] = (ExtraWall){ FLOOR_1F, 22, { 216.0f, 88.0f, 242.0f, 88.0f, 0 } };
  w->extra_walls[21] = (ExtraWall){ FLOOR_1F, 18, { 24.0f, 166.0f, 29.0f, 166.0f, 0 } };
  w->extra_walls[22] = (ExtraWall){ FLOOR_1F, 18, { 41.0f, 166.0f, 46.0f, 166.0f, 0 } };
  w->extra_walls[23] = (ExtraWall){ FLOOR_2F, 32, { 250.0f, 78.0f, 250.0f, 136.0f, 0 } };
  w->extra_walls[24] = (ExtraWall){ FLOOR_2F, 32, { 372.0f, 78.0f, 372.0f, 136.0f, 0 } };
  w->extra_walls[25] = (ExtraWall){ FLOOR_2F, 32, { 276.0f, 78.0f, 302.0f, 92.0f, -1 } };
  w->extra_walls[26] = (ExtraWall){ FLOOR_2F, 32, { 302.0f, 92.0f, 320.0f, 92.0f, -1 } };
  w->extra_walls[27] = (ExtraWall){ FLOOR_2F, 32, { 320.0f, 92.0f, 346.0f, 78.0f, -1 } };

  /* Boardable windows */
  static const struct {
    float x, y;
    FloorId floor;
    int room;
  } win_tbl[WINDOW_COUNT] = {
    { 645.0f, 50.0f, FLOOR_1F, 7 },
    { 645.0f, 80.0f, FLOOR_1F, 7 },
    { 645.0f, 128.0f, FLOOR_1F, 7 },
    { 645.0f, 160.0f, FLOOR_1F, 7 },
    { 24.0f, 100.0f, FLOOR_1F, 18 },
    { 24.0f, 160.0f, FLOOR_1F, 18 },
    { 24.0f, 215.0f, FLOOR_1F, 18 },
  };
  for (int i = 0; i < WINDOW_COUNT; i++) {
    w->windows[i] = (WindowSpot){ win_tbl[i].x, win_tbl[i].y,
                                  win_tbl[i].floor, win_tbl[i].room,
                                  false, false };
  }

  /* Puzzles, safes, dial locks & landmarks */
  setup_puzzle(&w->puzzles[0], 0, PUZ_DIAL, FLOOR_1F, 23, 178.0f, 174.0f,
               "Dial Lock");
  strcpy(w->puzzles[0].code, "NED");
  setup_puzzle(&w->puzzles[1], 1, PUZ_DIAL, FLOOR_1F, 23, 192.0f, 174.0f,
               "Dial Lock");
  strcpy(w->puzzles[1].code, "MRG");
  setup_puzzle(&w->puzzles[2], 2, PUZ_DIAL, FLOOR_2F, 34, 150.0f, 12.0f,
               "Dial Lock");
  strcpy(w->puzzles[2].code, "CAP");
  w->puzzles[2].reward1 = ITEM_FLAME_ROUNDS;
  w->puzzles[2].reward1_count = 2;
  setup_puzzle(&w->puzzles[3], 3, PUZ_DIAL, FLOOR_3F, 35, 134.0f, 52.0f,
               "Dial Lock");
  strcpy(w->puzzles[3].code, "DCM");
  w->puzzles[3].reward1 = ITEM_SMG_AMMO;
  w->puzzles[3].reward1_count = 50;
  setup_puzzle(&w->puzzles[4], 4, PUZ_SAFE, FLOOR_1F, 23, 146.0f, 224.0f,
               "Safe");
  w->puzzles[4].steps[0] = -9;
  w->puzzles[4].steps[1] = 15;
  w->puzzles[4].steps[2] = -7;
  w->puzzles[4].reward1 = ITEM_HIP_POUCH;
  w->puzzles[4].reward1_count = 1;
  setup_puzzle(&w->puzzles[5], 5, PUZ_SAFE, FLOOR_2F, 31, 458.0f, 212.0f,
               "Safe");
  w->puzzles[5].steps[0] = -6;
  w->puzzles[5].steps[1] = 2;
  w->puzzles[5].steps[2] = -11;
  w->puzzles[5].reward1 = ITEM_HIGH_CAP_MAG;
  w->puzzles[5].reward1_count = 1;
  setup_puzzle(&w->puzzles[6], 6, PUZ_KEYCARD, FLOOR_1F, 21, 158.0f, 28.0f,
               "Weapons Locker");
  w->puzzles[6].reward1 = ITEM_GM79;
  w->puzzles[6].reward1_count = 1;
  w->puzzles[6].reward2 = ITEM_FLAME_ROUNDS;
  w->puzzles[6].reward2_count = 2;
  setup_puzzle(&w->puzzles[7], 7, PUZ_INFO, FLOOR_1F, 16, 311.0f, 108.0f,
               "Goddess Statue");
  w->puzzles[7].info_msg = "3 medallions are missing.";
  setup_puzzle(&w->puzzles[8], 8, PUZ_INFO, FLOOR_2F, 32, 311.0f, 58.0f,
               "Lion Statue");
  w->puzzles[8].info_msg = "A statue with 3 symbol dials.";
  setup_puzzle(&w->puzzles[9], 9, PUZ_INFO, FLOOR_2F, 30, 532.0f, 210.0f,
               "Statue");
  w->puzzles[9].info_msg = "The statue is missing its left arm.";
  setup_puzzle(&w->puzzles[10], 10, PUZ_INFO, FLOOR_1F, 22, 226.0f, 100.0f,
               "Darkroom Sink");
  w->puzzles[10].info_msg = "Used for developing film rolls.";
  setup_puzzle(&w->puzzles[11], 11, PUZ_INFO, FLOOR_2F, 29, 548.0f, 122.0f,
               "Valve Handle Slot");
  w->puzzles[11].info_msg = "A Valve Handle is required.";
  setup_puzzle(&w->puzzles[12], 12, PUZ_INFO, FLOOR_2F, 34, 126.0f, 28.0f,
               "Steam Pipe");
  w->puzzles[12].info_msg = "A Valve Handle is required to shut off the steam.";
  setup_puzzle(&w->puzzles[13], 13, PUZ_FUSEBOX, FLOOR_1F, 5, 384.0f, 240.0f,
               "Fuse Box");

  for (int i = 0; i < ROOM_COUNT; i++) {
    w->rooms[i].search_mix =
        world_room_uncollected(w, i) > 0 ? 1.0f : 0.0f;
  }
}

int world_room_uncollected(const World *w, int room_id) {
  int n = 0;
  for (int i = 0; i < WORLD_ITEM_COUNT; i++) {
    if (!w->items[i].collected && w->items[i].room_id == room_id) {
      n++;
    }
  }
  for (int i = 0; i < PUZZLE_COUNT; i++) {
    const PuzzleSpot *p = &w->puzzles[i];
    if (!p->solved && p->room_id == room_id &&
        (p->kind == PUZ_DIAL || p->kind == PUZ_SAFE ||
         p->kind == PUZ_KEYCARD)) {
      n++;
    }
  }
  return n;
}

static bool in_2f_balcony_notch(float x, float y) {
  if (x < 276.0f - EPS || x > 346.0f + EPS || y < 78.0f - EPS ||
      y > 92.0f + EPS) {
    return false;
  }
  float ymax = (x < 302.0f)
                   ? (78.0f + (x - 276.0f) * (14.0f / 26.0f))
                   : ((x <= 320.0f)
                          ? 92.0f
                          : (78.0f + (346.0f - x) * (14.0f / 26.0f)));
  return y <= ymax + EPS;
}

int world_room_at(const World *w, FloorId floor, float x, float y) {
  if (floor == FLOOR_2F && in_2f_balcony_notch(x, y)) {
    return 32;
  }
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
  if (floor == FLOOR_2F && in_2f_balcony_notch(x, y)) {
    return true;
  }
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
    { 638.0f, 214.0f, 638.0f, 244.0f, 0 },  /* Fire Escape right outer rail */
    { 594.0f, 229.0f, 626.0f, 229.0f, 0 },  /* Fire Escape inner south rail */
    { 626.0f, 229.0f, 626.0f, 244.0f, 0 },  /* Fire Escape inner west rail */
    { 250.0f, 78.0f, 276.0f, 78.0f, 0 },    /* Main Hall west stair top */
    { 346.0f, 78.0f, 372.0f, 78.0f, 0 }     /* Main Hall east stair top */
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
  float vx = s->x1 - s->x0;
  float vy = s->y1 - s->y0;
  float len2 = vx * vx + vy * vy;
  float t = len2 > 1e-6f
                ? ir_clampf(((x - s->x0) * vx + (y - s->y0) * vy) / len2,
                            0.0f, 1.0f)
                : 0.0f;
  float cx = s->x0 + vx * t;
  float cy = s->y0 + vy * t;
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
