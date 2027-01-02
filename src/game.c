#include "game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "renderer.h"
#include "ui.h"

#define PLAYER_RADIUS 2.4f
#define WALK_SPEED 22.0f
#define RUN_SPEED 46.0f
#define RUN_TURN_RATE 7.2f
#define WALK_TURN_RATE 9.2f
#define IN_PLACE_TURN_RATE 10.5f
#define IN_PLACE_ALIGN 0.18f
#define DEFAULT_ZOOM 3.6f
#define MIN_ZOOM 1.4f
#define MAX_ZOOM 6.0f
#define PAN_LIMIT_X 2600.0f
#define PAN_LIMIT_Y 1800.0f

#define ITEM_RANGE 12.0f
#define FILE_RANGE 12.0f
#define FACILITY_RANGE 13.5f
#define DOOR_RANGE 12.0f
#define WINDOW_RANGE 11.0f
#define PUZZLE_RANGE 12.0f
#define PORTAL_RANGE 14.0f

#define ITEM_GRID_X 1228.0f
#define ITEM_GRID_Y 224.0f
#define ITEM_SLOT_SZ 86.0f
#define ITEM_SLOT_GAP 12.0f

#define REVEAL_SECONDS 0.48f
#define SAVE_FILE "saves.dat"
#define SAVE_CUSTOM_FILE "saves_custom.dat"
#define SAVE_WORLD_FILES 20
#define FLOOR_FLASH_SECONDS 0.9f

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct SaveStateV1 {
  char magic[8];
  uint32_t version;
  float px, py, facing;
  int player_floor;
  bool floor_discovered[FLOOR_COUNT];
  int current_room;
  ItemStack inv[INV_SLOTS];
  int inv_count;
  int inv_capacity;
  ItemStack box[ITEM_BOX_MAX];
  int box_count;
  float buff_timer;
  int boards_used;
  int puzzles_solved;
  bool file_acquired[SAVE_WORLD_FILES];
  bool file_unread[SAVE_WORLD_FILES];
  int files_sel;
  bool room_revealed[ROOM_COUNT];
  float room_reveal[ROOM_COUNT];
  bool room_outlined[ROOM_COUNT];
  float room_search_mix[ROOM_COUNT];
  int door_state[DOOR_COUNT];
  bool door_passable[DOOR_COUNT];
  bool item_collected[WORLD_ITEM_COUNT];
  bool file_collected[WORLD_FILE_COUNT];
  bool window_boarded[WINDOW_COUNT];
  bool puzzle_solved[PUZZLE_COUNT];
  bool container_opened[CONTAINER_COUNT];
  float playtime;
  int medallions_placed;
  int elec_parts_placed;
  bool power_panel_seen;
  bool elevator_powered;
  bool fire_extinguished;
  bool bookcase_moved;
  bool garage_gate_open;
  bool game_completed;
} SaveStateV1;

static const char *save_meta_path(const Game *g) {
  return (g && g->world.is_custom) ? SAVE_CUSTOM_FILE : SAVE_FILE;
}

static void save_state_path(const Game *g, char *buf, size_t n, int slot) {
  if (g && g->world.is_custom) {
    snprintf(buf, n, "saves_custom_slot_%d.bin", slot);
  } else {
    snprintf(buf, n, "saves_slot_%d.bin", slot);
  }
}

/* ------------------------------------------------------------------ */
/* Input helpers                                                       */
/* ------------------------------------------------------------------ */

static bool kd(const Input *in, sapp_keycode k) {
  int i = (int)k;
  return i >= 0 && i < IR_KEY_COUNT && in->down[i];
}

static bool kp(const Input *in, sapp_keycode k) {
  int i = (int)k;
  return i >= 0 && i < IR_KEY_COUNT && in->pressed[i];
}

static bool nav_up(const Input *in) {
  return kp(in, SAPP_KEYCODE_W) || kp(in, SAPP_KEYCODE_UP);
}

static bool nav_down(const Input *in) {
  return kp(in, SAPP_KEYCODE_S) || kp(in, SAPP_KEYCODE_DOWN);
}

static bool nav_left(const Input *in) {
  return kp(in, SAPP_KEYCODE_A) || kp(in, SAPP_KEYCODE_LEFT);
}

static bool nav_right(const Input *in) {
  return kp(in, SAPP_KEYCODE_D) || kp(in, SAPP_KEYCODE_RIGHT);
}

static bool k_confirm(const Input *in) {
  return kp(in, SAPP_KEYCODE_F) || kp(in, SAPP_KEYCODE_ENTER) ||
         kp(in, SAPP_KEYCODE_SPACE) || kp(in, SAPP_KEYCODE_KP_ENTER);
}

static bool k_cancel(const Input *in) {
  return kp(in, SAPP_KEYCODE_ESCAPE) || kp(in, SAPP_KEYCODE_BACKSPACE);
}

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

static void game_toast(Game *g, const char *msg) {
  snprintf(g->toast, sizeof(g->toast), "%s", msg);
  g->toast_t = TOAST_DURATION;
}

static void inv_clear_slot(ItemStack *st) {
  st->id = ITEM_NONE;
  st->count = 0;
  st->equipped = false;
  st->used = false;
  st->upgraded = false;
}

static void inv_update_count(Game *g) {
  int n = 0;
  for (int i = 0; i < INV_SLOTS; i++) {
    if (g->inv[i].id != ITEM_NONE) {
      n++;
    }
  }
  g->inv_count = n;
}

int game_find_item_slot(const Game *g, ItemId id) {
  for (int i = 0; i < INV_SLOTS; i++) {
    if (g->inv[i].id == id) {
      return i;
    }
  }
  return -1;
}

int game_inv_target_slot(const Game *g, ItemId id, int count) {
  (void)count;
  const ItemDef *d = item_def(id);
  if (!d) {
    return -1;
  }
  if (d->stackable) {
    for (int i = 0; i < g->inv_capacity; i++) {
      if (g->inv[i].id == id) {
        return i;
      }
    }
  }
  for (int i = 0; i < g->inv_capacity; i++) {
    if (g->inv[i].id == ITEM_NONE) {
      return i;
    }
  }
  return -1;
}

static int inv_add_stack(Game *g, ItemId id, int count, bool used, bool equipped) {
  const ItemDef *d = item_def(id);
  if (!d) {
    return -1;
  }
  if (d->stackable) {
    for (int i = 0; i < g->inv_capacity; i++) {
      if (g->inv[i].id == id) {
        g->inv[i].count += count;
        inv_update_count(g);
        return i;
      }
    }
  }
  for (int i = 0; i < g->inv_capacity; i++) {
    if (g->inv[i].id == ITEM_NONE) {
      g->inv[i].id = id;
      g->inv[i].count = count;
      g->inv[i].equipped = equipped;
      g->inv[i].used = used;
      g->inv[i].upgraded = false;
      inv_update_count(g);
      return i;
    }
  }
  return -1;
}

static int first_occupied_inv(const Game *g) {
  for (int i = 0; i < INV_SLOTS; i++) {
    if (g->inv[i].id != ITEM_NONE) {
      return i;
    }
  }
  return 0;
}

/* ------------------------------------------------------------------ */
/* Item actions / combining                                            */
/* ------------------------------------------------------------------ */

bool game_item_discardable(const ItemStack *st) {
  if (!st || st->id == ITEM_NONE) {
    return false;
  }
  /* Only recovery herbs and key items that have already served their purpose
   * may be discarded. Weapons, ammo, and unspent key items stay protected. */
  if (st->used) {
    return true;
  }
  return st->id == ITEM_RED_HERB || st->id == ITEM_BLUE_HERB ||
         st->id == ITEM_GREEN_HERB || st->id == ITEM_MIXED_HERB ||
         st->id == ITEM_MIXED_HERB_GR || st->id == ITEM_MIXED_HERB_GB ||
         st->id == ITEM_MIXED_HERB_GRB;
}

int game_item_actions(const ItemStack *st, int actions[7]) {
  int n = 0;
  if (!st || st->id == ITEM_NONE) {
    return 0;
  }
  const ItemDef *d = item_def(st->id);
  if (!d) {
    return 0;
  }
  if (d->usable) {
    actions[n++] = ACT_USE;
  }
  if (d->weapon) {
    actions[n++] = st->equipped ? ACT_UNEQUIP : ACT_EQUIP;
  }
  actions[n++] = ACT_EXAMINE;
  if (d->can_combine) {
    actions[n++] = ACT_COMBINE;
  }
  if (game_item_discardable(st)) {
    actions[n++] = ACT_DISCARD;
  }
  actions[n++] = ACT_MOVE;
  return n;
}

const char *game_action_name(int action) {
  switch (action) {
    case ACT_USE: return "Use";
    case ACT_EQUIP: return "Equip";
    case ACT_UNEQUIP: return "Unequip";
    case ACT_EXAMINE: return "Examine";
    case ACT_COMBINE: return "Combine";
    case ACT_DISCARD: return "Discard";
    case ACT_MOVE: return "Move";
    default: return "";
  }
}

const char *game_action_hint(int action) {
  switch (action) {
    case ACT_USE: return "Use item.";
    case ACT_EQUIP: return "Equip item.";
    case ACT_UNEQUIP: return "Unequip item.";
    case ACT_EXAMINE: return "Examine item.";
    case ACT_COMBINE: return "Combine items.";
    case ACT_DISCARD: return "Discard item.";
    case ACT_MOVE: return "Move item to another slot.";
    default: return "";
  }
}

bool game_combine_valid(const Game *g, int src, int dst) {
  if (src < 0 || src >= INV_SLOTS || dst < 0 || dst >= INV_SLOTS || src == dst) {
    return false;
  }
  const ItemStack *a = &g->inv[src];
  const ItemStack *b = &g->inv[dst];
  if (a->id == ITEM_NONE || b->id == ITEM_NONE) {
    return false;
  }
  ItemId x = a->id;
  ItemId y = b->id;
  if ((x == ITEM_GREEN_HERB && y == ITEM_RED_HERB) ||
      (x == ITEM_RED_HERB && y == ITEM_GREEN_HERB) ||
      (x == ITEM_GREEN_HERB && y == ITEM_BLUE_HERB) ||
      (x == ITEM_BLUE_HERB && y == ITEM_GREEN_HERB) ||
      (x == ITEM_RED_HERB && y == ITEM_BLUE_HERB) ||
      (x == ITEM_BLUE_HERB && y == ITEM_RED_HERB) ||
      (x == ITEM_MIXED_HERB && y == ITEM_GREEN_HERB) ||
      (x == ITEM_GREEN_HERB && y == ITEM_MIXED_HERB) ||
      (x == ITEM_MIXED_HERB_GR && y == ITEM_BLUE_HERB) ||
      (x == ITEM_BLUE_HERB && y == ITEM_MIXED_HERB_GR) ||
      (x == ITEM_MIXED_HERB_GB && y == ITEM_RED_HERB) ||
      (x == ITEM_RED_HERB && y == ITEM_MIXED_HERB_GB)) {
    return true;
  }
  if ((x == ITEM_GUNPOWDER && y == ITEM_GUNPOWDER) ||
      (x == ITEM_GUNPOWDER && y == ITEM_HG_GUNPOWDER_W) ||
      (x == ITEM_HG_GUNPOWDER_W && y == ITEM_GUNPOWDER) ||
      (x == ITEM_HG_GUNPOWDER_W && y == ITEM_HG_GUNPOWDER_W)) {
    return true;
  }
  if ((x == ITEM_SPEED_LOADER && y == ITEM_SLS60 && !b->upgraded) ||
      (x == ITEM_SLS60 && y == ITEM_SPEED_LOADER && !a->upgraded)) {
    return true;
  }
  int qcap = item_def(ITEM_QUICKDRAW)->capacity;
  if ((x == ITEM_LC_AMMO && y == ITEM_QUICKDRAW && a->count > 0 &&
       b->count < qcap) ||
      (x == ITEM_QUICKDRAW && y == ITEM_LC_AMMO && b->count > 0 &&
       a->count < qcap)) {
    return true;
  }
  int gcap = item_def(ITEM_GM79)->capacity;
  if ((x == ITEM_FLAME_ROUNDS && y == ITEM_GM79 && a->count > 0 &&
       b->count < gcap) ||
      (x == ITEM_GM79 && y == ITEM_FLAME_ROUNDS && b->count > 0 &&
       a->count < gcap)) {
    return true;
  }
  int mcap = item_def(ITEM_MQ11)->capacity;
  if ((x == ITEM_SMG_AMMO && y == ITEM_MQ11 && a->count > 0 &&
       b->count < mcap) ||
      (x == ITEM_MQ11 && y == ITEM_SMG_AMMO && b->count > 0 &&
       a->count < mcap)) {
    return true;
  }
  if ((x == ITEM_STATUE_ARM && y == ITEM_RED_BOOK) ||
      (x == ITEM_RED_BOOK && y == ITEM_STATUE_ARM) ||
      (x == ITEM_RED_JEWEL && y == ITEM_BEJEWELED_BOX) ||
      (x == ITEM_BEJEWELED_BOX && y == ITEM_RED_JEWEL) ||
      (x == ITEM_ELECTRONIC_GADGET && y == ITEM_BATTERY) ||
      (x == ITEM_BATTERY && y == ITEM_ELECTRONIC_GADGET)) {
    return true;
  }
  return false;
}

/* ------------------------------------------------------------------ */
/* Save data persistence                                               */
/* ------------------------------------------------------------------ */

static void saves_load(Game *g) {
  memset(g->saves, 0, sizeof(g->saves));
  FILE *f = fopen(save_meta_path(g), "r");
  if (!f) {
    return;
  }
  char line[512];
  if (!fgets(line, sizeof(line), f)) {
    fclose(f);
    return;
  }
  if (strncmp(line, "IRSAVE1", 7) != 0) {
    fclose(f);
    return;
  }
  while (fgets(line, sizeof(line), f)) {
    int slot = 0, occ = 0, sc = 0;
    char story[32], mode[24], area[64], objective[64], date[16], tstr[16];
    memset(story, 0, sizeof(story));
    memset(mode, 0, sizeof(mode));
    memset(area, 0, sizeof(area));
    memset(objective, 0, sizeof(objective));
    memset(date, 0, sizeof(date));
    memset(tstr, 0, sizeof(tstr));
    int got = sscanf(line, "%d|%d|%d|%31[^|]|%23[^|]|%63[^|]|%63[^|]|%15[^|]|%15[^\n]",
                     &slot, &occ, &sc, story, mode, area, objective, date, tstr);
    if (got == 9 && slot >= 0 && slot < SAVE_SLOTS && occ == 1) {
      SaveSlot *s = &g->saves[slot];
      s->occupied = true;
      s->saves_count = sc;
      snprintf(s->story, sizeof(s->story), "%s", story);
      snprintf(s->mode, sizeof(s->mode), "%s", mode);
      snprintf(s->area, sizeof(s->area), "%s", area);
      snprintf(s->objective, sizeof(s->objective), "%s", objective);
      snprintf(s->date, sizeof(s->date), "%s", date);
      snprintf(s->time_str, sizeof(s->time_str), "%s", tstr);
    }
  }
  fclose(f);
}

static void saves_write(const Game *g) {
  FILE *f = fopen(save_meta_path(g), "w");
  if (!f) {
    return;
  }
  fputs("IRSAVE1\n", f);
  for (int i = 0; i < SAVE_SLOTS; i++) {
    const SaveSlot *s = &g->saves[i];
    if (!s->occupied) {
      continue;
    }
    fprintf(f, "%d|1|%d|%s|%s|%s|%s|%s|%s\n", i, s->saves_count,
            s->story, s->mode, s->area, s->objective, s->date, s->time_str);
  }
  fclose(f);
}

int game_save_count(const Game *g) {
  int n = 0;
  for (int i = 0; i < SAVE_SLOTS; i++) {
    if (g->saves[i].occupied) {
      n++;
    }
  }
  return n;
}

const char *game_objective_text(const Game *g) {
  if (g->world.is_custom) {
    return "Explore the custom level";
  }
  if (g->garage_gate_open ||
      game_find_item_slot(g, ITEM_GARAGE_CARD) >= 0) {
    return "Rescue Sherry from the orphanage";
  }
  if (g->power_panel_seen) {
    return "Find the Power Panel Parts";
  }
  if (g->world.room_count > ROOM_PARKING_GARAGE &&
      g->world.rooms[ROOM_PARKING_GARAGE].revealed) {
    return "Obtain the Parking Garage Key Card";
  }
  if (g->medallions_placed == 7) {
    return "Find a way out";
  }
  if (g->medallions_placed > 0 ||
      game_find_item_slot(g, ITEM_LION_MEDALLION) >= 0 ||
      game_find_item_slot(g, ITEM_UNICORN_MEDALLION) >= 0 ||
      game_find_item_slot(g, ITEM_MAIDEN_MEDALLION) >= 0) {
    return "Activate the Goddess Statue";
  }
  return "Investigate the police station";
}

static bool write_save_state(const Game *g, int slot) {
  SaveStateV1 st;
  memset(&st, 0, sizeof(st));
  const World *w = &g->world;
  memcpy(st.magic, "IRSTATE7", 8);
  st.version = 7;
  st.px = g->px;
  st.py = g->py;
  st.facing = g->facing;
  st.player_floor = (int)g->player_floor;
  memcpy(st.floor_discovered, g->floor_discovered,
         sizeof(st.floor_discovered));
  st.current_room = g->current_room;
  memcpy(st.inv, g->inv, sizeof(st.inv));
  st.inv_count = g->inv_count;
  st.inv_capacity = g->inv_capacity;
  memcpy(st.box, g->box, sizeof(st.box));
  st.box_count = g->box_count;
  st.buff_timer = g->buff_timer;
  st.boards_used = g->boards_used;
  st.puzzles_solved = g->puzzles_solved;
  for (int i = 0; i < SAVE_WORLD_FILES; i++) {
    st.file_acquired[i] = g->file_acquired[i];
    st.file_unread[i] = g->file_unread[i];
  }
  st.files_sel = g->files_sel;
  for (int i = 0; i < w->room_count && i < ROOM_COUNT; i++) {
    st.room_revealed[i] = g->world.rooms[i].revealed;
    st.room_reveal[i] = g->world.rooms[i].reveal;
    st.room_outlined[i] = g->world.rooms[i].outlined;
    st.room_search_mix[i] = g->world.rooms[i].search_mix;
  }
  for (int i = 0; i < w->door_count && i < DOOR_COUNT; i++) {
    st.door_state[i] = (int)g->world.doors[i].state;
    st.door_passable[i] = g->world.doors[i].passable;
  }
  for (int i = 0; i < w->item_count && i < WORLD_ITEM_COUNT; i++) {
    st.item_collected[i] = g->world.items[i].collected;
  }
  for (int i = 0; i < w->file_count && i < WORLD_FILE_COUNT; i++) {
    st.file_collected[i] = g->world.world_files[i].collected;
  }
  for (int i = 0; i < w->window_count && i < WINDOW_COUNT; i++) {
    st.window_boarded[i] = g->world.windows[i].boarded;
  }
  for (int i = 0; i < w->puzzle_count && i < PUZZLE_COUNT; i++) {
    st.puzzle_solved[i] = g->world.puzzles[i].solved;
  }
  for (int i = 0; i < w->container_count && i < CONTAINER_COUNT; i++) {
    st.container_opened[i] = g->world.containers[i].opened;
  }
  st.playtime = g->playtime;
  st.medallions_placed = g->medallions_placed;
  st.elec_parts_placed = g->elec_parts_placed;
  st.power_panel_seen = g->power_panel_seen;
  st.elevator_powered = g->elevator_powered;
  st.fire_extinguished = g->fire_extinguished;
  st.bookcase_moved = g->bookcase_moved;
  st.garage_gate_open = g->garage_gate_open;
  st.game_completed = g->game_completed;
  char path[64];
  save_state_path(g, path, sizeof(path), slot);
  FILE *f = fopen(path, "wb");
  if (!f) {
    return false;
  }
  size_t n = fwrite(&st, 1, sizeof(st), f);
  int closed = fclose(f);
  return n == sizeof(st) && closed == 0;
}

static void do_save(Game *g, int slot) {
  int ribbon_slot = game_find_item_slot(g, ITEM_INK_RIBBON);
  if (ribbon_slot < 0) {
    game_toast(g, "You don't have an ink ribbon.");
    return;
  }
  ItemStack *rib = &g->inv[ribbon_slot];
  rib->count -= 1;
  if (rib->count <= 0) {
    inv_clear_slot(rib);
  }
  inv_update_count(g);

  SaveSlot *s = &g->saves[slot];
  int prev = s->occupied ? s->saves_count : 0;
  memset(s, 0, sizeof(*s));
  s->occupied = true;
  s->saves_count = prev + 1;
  snprintf(s->story, sizeof(s->story), "%s",
           g->world.is_custom ? "Custom Level" : "Claire [2nd]");
  snprintf(s->mode, sizeof(s->mode), "%s",
           g->world.is_custom ? "CUSTOM" : "HARDCORE");
  if (g->current_room >= 0 && g->current_room < g->world.room_count &&
      g->world.rooms[g->current_room].name &&
      g->world.rooms[g->current_room].name[0] != '\0') {
    snprintf(s->area, sizeof(s->area), "%s / %s",
             g->world.is_custom ? "Custom" : "Police Station",
             g->world.rooms[g->current_room].name);
  } else {
    snprintf(s->area, sizeof(s->area), "%s",
             g->world.is_custom ? "Custom Level" : "Police Station");
  }
  snprintf(s->objective, sizeof(s->objective), "%s",
           game_objective_text(g));
  time_t now = time(NULL);
  struct tm *tmv = localtime(&now);
  if (tmv) {
    strftime(s->date, sizeof(s->date), "%d/%m/%Y", tmv);
    strftime(s->time_str, sizeof(s->time_str), "%H:%M", tmv);
  } else {
    snprintf(s->date, sizeof(s->date), "%s", "01/01/1970");
    snprintf(s->time_str, sizeof(s->time_str), "%s", "00:00");
  }
  saves_write(g);
  write_save_state(g, slot);
  g->save_banner_t = 2.6f;
}

/* ------------------------------------------------------------------ */
/* Item box helpers                                                    */
/* ------------------------------------------------------------------ */

static void box_add_entry(Game *g, ItemId id, int count, bool used,
                          bool upgraded) {
  const ItemDef *d = item_def(id);
  if (!d) {
    return;
  }
  if (d->stackable) {
    for (int i = 0; i < g->box_count; i++) {
      if (g->box[i].id == id) {
        g->box[i].count += count;
        return;
      }
    }
  }
  if (g->box_count >= ITEM_BOX_MAX) {
    return;
  }
  ItemStack *e = &g->box[g->box_count++];
  e->id = id;
  e->count = count;
  e->equipped = false;
  e->used = used;
  e->upgraded = upgraded;
}

static void box_remove_entry(Game *g, int idx) {
  if (idx < 0 || idx >= g->box_count) {
    return;
  }
  for (int i = idx; i < g->box_count - 1; i++) {
    g->box[i] = g->box[i + 1];
  }
  g->box_count--;
  inv_clear_slot(&g->box[g->box_count]);
}

static void box_clamp(Game *g) {
  const int visible = 10;
  if (g->box_sel_row < 0) {
    g->box_sel_row = 0;
  }
  if (g->box_count <= 0) {
    g->box_sel_row = 0;
    g->box_scroll = 0;
    return;
  }
  if (g->box_sel_row >= g->box_count) {
    g->box_sel_row = g->box_count - 1;
  }
  if (g->box_sel_row < g->box_scroll) {
    g->box_scroll = g->box_sel_row;
  }
  if (g->box_sel_row >= g->box_scroll + visible) {
    g->box_scroll = g->box_sel_row - visible + 1;
  }
  int max_scroll = g->box_count > visible ? g->box_count - visible : 0;
  if (g->box_scroll > max_scroll) {
    g->box_scroll = max_scroll;
  }
  if (g->box_scroll < 0) {
    g->box_scroll = 0;
  }
}

static bool item_still_needed(const Game *g, ItemId id) {
  const World *w = &g->world;
  for (int i = 0; i < w->door_count; i++) {
    if (w->doors[i].required_item == id &&
        w->doors[i].state != DOOR_UNLOCKED) {
      return true;
    }
  }
  for (int i = 0; i < w->container_count; i++) {
    if (w->containers[i].required_item == id && !w->containers[i].opened) {
      return true;
    }
  }
  for (int i = 0; i < w->puzzle_count; i++) {
    if (w->puzzles[i].required_item == id && !w->puzzles[i].solved) {
      return true;
    }
  }
  if (!w->is_custom) {
    if (id == ITEM_KEY_CARD) {
      for (int i = 0; i < w->puzzle_count; i++) {
        if (w->puzzles[i].kind == PUZ_KEYCARD &&
            !w->puzzles[i].solved) {
          return true;
        }
      }
    } else if (id == ITEM_VALVE_HANDLE) {
      for (int i = 0; i < w->puzzle_count; i++) {
        if (w->puzzles[i].kind == PUZ_VALVE &&
            !w->puzzles[i].solved) {
          return true;
        }
      }
    } else if (id == ITEM_USB_DONGLE) {
      for (int i = 0; i < w->puzzle_count; i++) {
        if (w->puzzles[i].kind == PUZ_STARS_PC &&
            !w->puzzles[i].solved) {
          return true;
        }
      }
    } else if (id == ITEM_GARAGE_CARD) {
      for (int i = 0; i < w->puzzle_count; i++) {
        if (w->puzzles[i].kind == PUZ_CARD_READER &&
            !w->puzzles[i].solved) {
          return true;
        }
      }
    }
  }
  return false;
}

static bool item_spent(const Game *g, ItemId id) {
  const World *w = &g->world;
  if (w->is_custom) {
    bool any = false;
    for (int i = 0; i < w->door_count; i++) {
      if (w->doors[i].required_item == id) {
        any = true;
        break;
      }
    }
    if (!any) {
      for (int i = 0; i < w->container_count; i++) {
        if (w->containers[i].required_item == id) {
          any = true;
          break;
        }
      }
    }
    if (!any) {
      for (int i = 0; i < w->puzzle_count; i++) {
        if (w->puzzles[i].required_item == id) {
          any = true;
          break;
        }
      }
    }
    if (!any) {
      return false;
    }
    return !item_still_needed(g, id);
  }
  switch (id) {
    case ITEM_COURTYARD_KEY:
    case ITEM_CUTTING_TOOL:
    case ITEM_SPADE_KEY:
    case ITEM_HEART_KEY:
    case ITEM_DIAMOND_KEY:
    case ITEM_CAR_KEY:
    case ITEM_SPARE_KEY: {
      bool any = false;
      for (int i = 0; i < w->door_count; i++) {
        if (w->doors[i].required_item != id) {
          continue;
        }
        any = true;
        if (w->doors[i].state != DOOR_UNLOCKED) {
          return false;
        }
      }
      for (int i = 0; i < w->container_count; i++) {
        if (w->containers[i].required_item != id) {
          continue;
        }
        any = true;
        if (!w->containers[i].opened) {
          return false;
        }
      }
      return any;
    }
    case ITEM_KEY_CARD: {
      bool any = false;
      for (int i = 0; i < w->puzzle_count; i++) {
        if (w->puzzles[i].kind != PUZ_KEYCARD) {
          continue;
        }
        any = true;
        if (!w->puzzles[i].solved) {
          return false;
        }
      }
      return any;
    }
    case ITEM_VALVE_HANDLE: {
      bool any = false;
      for (int i = 0; i < w->puzzle_count; i++) {
        if (w->puzzles[i].kind != PUZ_VALVE) {
          continue;
        }
        any = true;
        if (!w->puzzles[i].solved) {
          return false;
        }
      }
      return any;
    }
    case ITEM_USB_DONGLE: {
      bool any = false;
      for (int i = 0; i < w->puzzle_count; i++) {
        if (w->puzzles[i].kind != PUZ_STARS_PC) {
          continue;
        }
        any = true;
        if (!w->puzzles[i].solved) {
          return false;
        }
      }
      for (int i = 0; i < w->container_count; i++) {
        if (w->containers[i].required_item != ITEM_USB_DONGLE) {
          continue;
        }
        any = true;
        if (!w->containers[i].opened) {
          return false;
        }
      }
      return any;
    }
    case ITEM_GARAGE_CARD: {
      bool any = false;
      for (int i = 0; i < w->puzzle_count; i++) {
        if (w->puzzles[i].kind != PUZ_CARD_READER) {
          continue;
        }
        any = true;
        if (!w->puzzles[i].solved) {
          return false;
        }
      }
      return any;
    }
    default:
      return false;
  }
}

static void toast_append_discard(Game *g, const char *name) {
  if (g->toast_t > 0.0f && g->toast[0] != '\0') {
    size_t len = strlen(g->toast);
    if (len < sizeof(g->toast) - 1) {
      snprintf(g->toast + len, sizeof(g->toast) - len,
               " (Discarded %s.)", name);
    }
    g->toast_t = TOAST_DURATION;
    return;
  }
  char buf[160];
  snprintf(buf, sizeof(buf), "Discarded %s.", name);
  game_toast(g, buf);
}

static void auto_discard_spent_items(Game *g) {
  bool inv_changed = false;
  for (int i = 0; i < INV_SLOTS; i++) {
    ItemStack *st = &g->inv[i];
    if (st->id == ITEM_NONE || !item_spent(g, st->id)) {
      continue;
    }
    const ItemDef *d = item_def(st->id);
    const char *name = d ? d->name : "item";
    inv_clear_slot(st);
    inv_changed = true;
    toast_append_discard(g, name);
  }
  if (inv_changed) {
    inv_update_count(g);
  }
  for (int i = 0; i < g->box_count;) {
    ItemStack *st = &g->box[i];
    if (st->id != ITEM_NONE && item_spent(g, st->id)) {
      const ItemDef *d = item_def(st->id);
      const char *name = d ? d->name : "item";
      box_remove_entry(g, i);
      toast_append_discard(g, name);
    } else {
      i++;
    }
  }
}

/* ------------------------------------------------------------------ */
/* Screen transitions                                                  */
/* ------------------------------------------------------------------ */

static void clear_transient(Game *g) {
  g->action_open = false;
  g->action_sel = 0;
  g->combine_mode = false;
  g->move_mode = false;
  g->move_src = -1;
  g->confirm_discard = false;
  g->discard_choice = 1;
  g->overwrite_modal = false;
  g->overwrite_choice = 1;
}

static void open_map(Game *g) {
  g->screen = SCR_MAP;
  g->active_tab = 0;
  g->ui_fade = 0.0f;
  clear_transient(g);
  g->near_kind = NEAR_NONE;
  g->cursor_idle_t = 0.0f;
}

static void open_items(Game *g) {
  g->screen = SCR_ITEMS;
  g->active_tab = 1;
  g->ui_fade = 0.0f;
  clear_transient(g);
  g->examine_t = 0.0f;
  if (g->items_sel < 0 || g->items_sel >= INV_SLOTS ||
      g->inv[g->items_sel].id == ITEM_NONE) {
    g->items_sel = first_occupied_inv(g);
  }
}

static void open_files(Game *g, int file_id) {
  g->screen = SCR_FILES;
  g->active_tab = 2;
  g->ui_fade = 0.0f;
  clear_transient(g);
  int nfiles = world_file_def_count(&g->world);
  if (file_id >= 0 && file_id < nfiles && g->file_acquired[file_id]) {
    g->files_sel = file_id;
  } else if (g->files_sel < 0 || g->files_sel >= nfiles ||
             !g->file_acquired[g->files_sel]) {
    for (int i = 0; i < nfiles; i++) {
      if (g->file_acquired[i]) {
        g->files_sel = i;
        break;
      }
    }
  }
  g->files_page = 0;
}

static void open_item_box(Game *g) {
  g->screen = SCR_ITEMBOX;
  g->active_tab = -1;
  g->ui_fade = 0.0f;
  clear_transient(g);
  /* Always start on the inventory side, top-left slot. */
  g->box_side = 0;
  g->box_sel_inv = 0;
  g->box_sel_row = 0;
  g->box_scroll = 0;
  box_clamp(g);
}

/* ------------------------------------------------------------------ */
/* World state updates                                                 */
/* ------------------------------------------------------------------ */

static void update_doors(Game *g) {
  if (!g->world.is_custom &&
      g->world.door_count > DOOR_LIBRARY_BRIDGE &&
      g->bookcase_moved &&
      g->world.doors[DOOR_LIBRARY_BRIDGE].state != DOOR_UNLOCKED) {
    g->world.doors[DOOR_LIBRARY_BRIDGE].state = DOOR_UNLOCKED;
  }
  for (int i = 0; i < g->world.door_count; i++) {
    Door *d = &g->world.doors[i];
    if (d->state == DOOR_UNKNOWN && d->reveal_radius > 0.0f &&
        d->floor == g->player_floor) {
      bool in_adj_room = (g->current_room == d->room_a) ||
                         (d->room_b >= 0 && g->current_room == d->room_b) ||
                         (d->room_a < 0 && d->room_b < 0);
      if (in_adj_room) {
        float dx = g->px - d->x;
        float dy = g->py - d->y;
        if (dx * dx + dy * dy <= d->reveal_radius * d->reveal_radius) {
          d->state = d->auto_unlock ? DOOR_UNLOCKED : DOOR_LOCKED;
        }
      }
    }
    d->passable = (d->state == DOOR_UNLOCKED && d->has_gap);
  }
}

static void reveal_room_and_section(Game *g, int room_idx, bool instant) {
  if (room_idx < 0 || room_idx >= g->world.room_count) {
    return;
  }
  int queue[MAX_ROOMS];
  bool seen[MAX_ROOMS];
  memset(seen, 0, sizeof(seen));
  int head = 0, tail = 0;
  queue[tail++] = room_idx;
  seen[room_idx] = true;
  while (head < tail) {
    int cur = queue[head++];
    Room *r = &g->world.rooms[cur];
    if (!r->revealed) {
      r->revealed = true;
      r->reveal = instant ? 1.0f : 0.0f;
    } else if (instant && r->reveal < 1.0f) {
      r->reveal = 1.0f;
    }
    g->floor_discovered[r->floor] = true;
    if (r->reveal_group > 0) {
      for (int j = 0; j < g->world.room_count; j++) {
        if (!seen[j] && g->world.rooms[j].reveal_group == r->reveal_group) {
          seen[j] = true;
          if (tail < MAX_ROOMS) queue[tail++] = j;
        }
      }
    }
    for (int i = 0; i < g->world.link_count; i++) {
      const WorldLink *lk = &g->world.links[i];
      if (lk->kind == WLINK_REVEALS &&
          lk->from_type == WOBJ_ROOM && lk->from_idx == cur &&
          lk->to_type == WOBJ_ROOM &&
          lk->to_idx >= 0 && lk->to_idx < g->world.room_count &&
          !seen[lk->to_idx]) {
        seen[lk->to_idx] = true;
        if (tail < MAX_ROOMS) queue[tail++] = lk->to_idx;
      }
    }
  }
}

static bool trigger_reveal_links(Game *g, WorldObjType from_type, int from_idx,
                                 bool outline_only) {
  bool any = false;
  for (int i = 0; i < g->world.link_count; i++) {
    const WorldLink *lk = &g->world.links[i];
    if (lk->kind != WLINK_REVEALS ||
        lk->from_type != from_type || lk->from_idx != from_idx) {
      continue;
    }
    if (lk->to_type == WOBJ_ROOM &&
        lk->to_idx >= 0 && lk->to_idx < g->world.room_count) {
      any = true;
      if (outline_only) {
        Room *tr = &g->world.rooms[lk->to_idx];
        tr->outlined = true;
        if (tr->reveal_group > 0) {
          for (int j = 0; j < g->world.room_count; j++) {
            if (g->world.rooms[j].reveal_group == tr->reveal_group) {
              g->world.rooms[j].outlined = true;
            }
          }
        }
      } else {
        reveal_room_and_section(g, lk->to_idx, false);
      }
    }
  }
  return any;
}

static void update_rooms(Game *g, float dt) {
  int room = world_room_at(&g->world, g->player_floor, g->px, g->py);
  g->current_room = room;
  if (room >= 0) {
    Room *r = &g->world.rooms[room];
    if (!r->revealed) {
      reveal_room_and_section(g, room, false);
    }
    g->floor_discovered[r->floor] = true;
    if (!g->world.is_custom && room == ROOM_PRIVATE_COLLECTION) {
      g->power_panel_seen = true;
    }
  }
  for (int i = 0; i < g->world.room_count; i++) {
    Room *r = &g->world.rooms[i];
    if (r->revealed && r->reveal < 1.0f) {
      r->reveal += dt / REVEAL_SECONDS;
      if (r->reveal > 1.0f) {
        r->reveal = 1.0f;
      }
    }
    if (!r->revealed) {
      r->reveal = 0.0f;
    }
    float target;
    if (g->world.is_custom) {
      if (r->color_mode == 1) {
        target = 0.0f;
      } else if (r->color_mode == 2) {
        target = 1.0f;
      } else {
        target = world_room_uncollected(&g->world, i) > 0 ? 1.0f : 0.0f;
      }
    } else {
      target = world_room_uncollected(&g->world, i) > 0 ? 1.0f : 0.0f;
    }
    r->search_mix += (target - r->search_mix) * ir_clampf(dt * 5.0f, 0.0f, 1.0f);
    if (fabsf(r->search_mix - target) < 0.004f) {
      r->search_mix = target;
    }
  }
}

static void update_camera(Game *g, float dt) {
  /* Responsive follow damping: keeps Claire nearly centred even at the
   * doubled run speed (46 u/s) without abrupt camera snapping. */
  float k = 1.0f - expf(-22.0f * dt);
  if (k > 1.0f) k = 1.0f;
  g->cam_x += (g->px - g->cam_x) * k;
  g->cam_y += (g->py - g->cam_y) * k;
  float zk = 1.0f - expf(-14.0f * dt);
  if (zk > 1.0f) zk = 1.0f;
  g->zoom += (g->zoom_target - g->zoom) * zk;
  if (fabsf(g->zoom - g->zoom_target) < 0.001f) {
    g->zoom = g->zoom_target;
  }
}

static void compute_near(Game *g) {
  const World *w = &g->world;
  g->near_kind = NEAR_NONE;
  g->near_index = -1;
  g->near_wx = 0.0f;
  g->near_wy = 0.0f;
  g->near_action[0] = '\0';
  if (g->screen != SCR_MAP) {
    return;
  }
  float best = 1e30f;
  FloorId f = g->player_floor;

  for (int i = 0; i < w->item_count; i++) {
    WorldItem *it = &g->world.items[i];
    if (it->collected || it->floor != f) {
      continue;
    }
    if (it->container_id >= 0 && it->container_id < w->container_count &&
        !g->world.containers[it->container_id].opened) {
      continue;
    }
    if (it->room_id < 0 || it->room_id >= w->room_count) {
      continue;
    }
    const Room *r = &g->world.rooms[it->room_id];
    if (!r->revealed || r->reveal < 0.35f) {
      continue;
    }
    float dx = g->px - it->x;
    float dy = g->py - it->y;
    float d2 = dx * dx + dy * dy;
    if (d2 <= ITEM_RANGE * ITEM_RANGE && d2 < best) {
      best = d2;
      g->near_kind = NEAR_ITEM;
      g->near_index = i;
      g->near_wx = it->x;
      g->near_wy = it->y;
      snprintf(g->near_action, sizeof(g->near_action), "Pick up %s",
               item_def(it->item)->name);
    }
  }
  for (int i = 0; i < w->container_count; i++) {
    Container *c = &g->world.containers[i];
    if (c->opened || c->floor != f) {
      continue;
    }
    if (c->room_id < 0 || c->room_id >= w->room_count) {
      continue;
    }
    const Room *r = &g->world.rooms[c->room_id];
    if (!r->revealed || r->reveal < 0.35f) {
      continue;
    }
    float qx = ir_clampf(g->px, c->x0, c->x1);
    float qy = ir_clampf(g->py, c->y0, c->y1);
    float dx = g->px - qx;
    float dy = g->py - qy;
    float d2 = dx * dx + dy * dy;
    float dist = sqrtf(d2);
    if (dist <= 8.5f && d2 < best) {
      best = d2;
      g->near_kind = NEAR_CONTAINER;
      g->near_index = i;
      g->near_wx = (c->x0 + c->x1) * 0.5f;
      g->near_wy = (c->y0 + c->y1) * 0.5f;
      snprintf(g->near_action, sizeof(g->near_action), "Open %s", c->name);
    }
  }
  for (int i = 0; i < w->file_count; i++) {
    WorldFile *wf = &g->world.world_files[i];
    if (wf->collected || wf->floor != f) {
      continue;
    }
    if (wf->room_id < 0 || wf->room_id >= w->room_count) {
      continue;
    }
    const Room *r = &g->world.rooms[wf->room_id];
    if (!r->revealed || r->reveal < 0.35f) {
      continue;
    }
    float dx = g->px - wf->x;
    float dy = g->py - wf->y;
    float d2 = dx * dx + dy * dy;
    if (d2 <= FILE_RANGE * FILE_RANGE && d2 < best) {
      best = d2;
      g->near_kind = NEAR_FILE;
      g->near_index = i;
      g->near_wx = wf->x;
      g->near_wy = wf->y;
      const FileDef *fd = world_file_def(w, wf->file_id);
      snprintf(g->near_action, sizeof(g->near_action), "Pick up %s",
               fd ? fd->title : "file");
    }
  }
  for (int i = 0; i < w->facility_count; i++) {
    Facility *fac = &g->world.facilities[i];
    if (fac->floor != f) {
      continue;
    }
    if (fac->room_id < 0 || fac->room_id >= w->room_count) {
      continue;
    }
    const Room *r = &g->world.rooms[fac->room_id];
    if (!r->revealed || r->reveal < 0.35f) {
      continue;
    }
    float dx = g->px - fac->x;
    float dy = g->py - fac->y;
    float d2 = dx * dx + dy * dy;
    if (d2 <= FACILITY_RANGE * FACILITY_RANGE && d2 < best) {
      best = d2;
      g->near_kind = NEAR_FACILITY;
      g->near_index = i;
      g->near_wx = fac->x;
      g->near_wy = fac->y;
      snprintf(g->near_action, sizeof(g->near_action), "%s",
               fac->type == FAC_ITEMBOX ? "Open Item Box" : "Use Typewriter");
    }
  }
  for (int i = 0; i < w->door_count; i++) {
    Door *d = &g->world.doors[i];
    if (d->floor != f) {
      continue;
    }
    if (d->mark == DMARK_VAULT) {
      if (g->current_room != d->room_a) {
        continue;
      }
    } else if (d->state != DOOR_LOCKED) {
      continue;
    }
    if (d->room_a < 0 || d->room_a >= w->room_count) {
      continue;
    }
    const Room *ra = &g->world.rooms[d->room_a];
    bool room_vis = ra->revealed && ra->reveal >= 0.35f;
    if (d->room_b >= 0 && d->room_b < w->room_count) {
      const Room *rb = &g->world.rooms[d->room_b];
      room_vis = room_vis || (rb->revealed && rb->reveal >= 0.35f);
    }
    if (!room_vis) {
      continue;
    }
    float dx = g->px - d->x;
    float dy = g->py - d->y;
    float d2 = dx * dx + dy * dy;
    if (d2 <= DOOR_RANGE * DOOR_RANGE && d2 < best) {
      best = d2;
      g->near_kind = NEAR_DOOR;
      g->near_index = i;
      g->near_wx = d->x;
      g->near_wy = d->y;
      const char *act = "Locked Door";
      if (d->mark == DMARK_SHUTTER) {
        act = "Shutter";
      } else if (d->mark == DMARK_VAULT) {
        act = "Vault Through Window";
      } else if (d->mark == DMARK_ONEWAY_BAR) {
        act = "Barred Door";
      } else if (d->mark == DMARK_HAZARD) {
        act = "Hazard Gate";
      } else if (d->mark == DMARK_ELEC) {
        act = "Electronic Door";
      } else if (d->required_item == ITEM_CUTTING_TOOL) {
        act = "Chained Door";
      } else if (!w->is_custom && d->id == DOOR_LIBRARY_BRIDGE) {
        act = "Broken Walkway";
      }
      snprintf(g->near_action, sizeof(g->near_action), "%s", act);
    }
  }
  for (int i = 0; i < w->window_count; i++) {
    WindowSpot *win = &g->world.windows[i];
    if (win->boarded || win->floor != f) {
      continue;
    }
    if (win->room_id < 0 || win->room_id >= w->room_count) {
      continue;
    }
    const Room *r = &g->world.rooms[win->room_id];
    if (!r->revealed || r->reveal < 0.35f) {
      continue;
    }
    float dx = g->px - win->x;
    float dy = g->py - win->y;
    float d2 = dx * dx + dy * dy;
    if (d2 <= WINDOW_RANGE * WINDOW_RANGE && d2 < best) {
      best = d2;
      g->near_kind = NEAR_WINDOW;
      g->near_index = i;
      g->near_wx = win->x;
      g->near_wy = win->y;
      snprintf(g->near_action, sizeof(g->near_action), "Board Window");
    }
  }
  for (int i = 0; i < w->puzzle_count; i++) {
    PuzzleSpot *p = &g->world.puzzles[i];
    if (p->solved || p->floor != f) {
      continue;
    }
    if (p->room_id < 0 || p->room_id >= w->room_count) {
      continue;
    }
    const Room *r = &g->world.rooms[p->room_id];
    if (!r->revealed || r->reveal < 0.35f) {
      continue;
    }
    float dx = g->px - p->x;
    float dy = g->py - p->y;
    float d2 = dx * dx + dy * dy;
    if (d2 <= PUZZLE_RANGE * PUZZLE_RANGE && d2 < best) {
      best = d2;
      g->near_kind = NEAR_PUZZLE;
      g->near_index = i;
      g->near_wx = p->x;
      g->near_wy = p->y;
      snprintf(g->near_action, sizeof(g->near_action), "%s",
               p->label ? p->label : "Puzzle");
    }
  }
  for (int i = 0; i < w->portal_count; i++) {
    PortalSpot *pt = &g->world.portals[i];
    if (pt->floor != f) {
      continue;
    }
    if (pt->room_id < 0 || pt->room_id >= w->room_count) {
      continue;
    }
    if (pt->lock_flag == 1 && g->medallions_placed != 7) {
      continue;
    }
    const Room *r = &g->world.rooms[pt->room_id];
    if (!r->revealed || r->reveal < 0.35f) {
      continue;
    }
    float dx = g->px - pt->x;
    float dy = g->py - pt->y;
    float d2 = dx * dx + dy * dy;
    if (d2 <= PORTAL_RANGE * PORTAL_RANGE && d2 < best) {
      best = d2;
      g->near_kind = NEAR_PORTAL;
      g->near_index = i;
      g->near_wx = pt->x;
      g->near_wy = pt->y;
      snprintf(g->near_action, sizeof(g->near_action), "%s",
               pt->label ? pt->label : "Portal");
    }
  }
}

/* ------------------------------------------------------------------ */
/* Map actions                                                         */
/* ------------------------------------------------------------------ */

static bool do_load(Game *g, int slot) {
  char path[64];
  save_state_path(g, path, sizeof(path), slot);
  SaveStateV1 st;
  memset(&st, 0, sizeof(st));
  size_t got = 0;
  FILE *f = fopen(path, "rb");
  if (f) {
    got = fread(&st, 1, sizeof(st), f);
    fclose(f);
  }
  if (got != sizeof(st) || memcmp(st.magic, "IRSTATE7", 8) != 0 ||
      st.version != 7 || st.player_floor < 0 ||
      st.player_floor >= FLOOR_COUNT) {
    game_toast(g, "Save data unavailable.");
    return false;
  }
  world_init(&g->world);
  r_map_invalidate_floors();
  g->px = st.px;
  g->py = st.py;
  g->facing = st.facing;
  g->player_floor = (FloorId)st.player_floor;
  memcpy(g->floor_discovered, st.floor_discovered,
         sizeof(g->floor_discovered));
  g->current_room = (st.current_room >= 0 &&
                     st.current_room < g->world.room_count)
                        ? st.current_room : -1;
  memcpy(g->inv, st.inv, sizeof(g->inv));
  g->inv_count = st.inv_count;
  g->inv_capacity = st.inv_capacity;
  memcpy(g->box, st.box, sizeof(g->box));
  g->box_count = st.box_count;
  g->buff_timer = st.buff_timer;
  g->boards_used = st.boards_used;
  g->puzzles_solved = st.puzzles_solved;
  memset(g->file_acquired, 0, sizeof(g->file_acquired));
  memset(g->file_unread, 0, sizeof(g->file_unread));
  for (int i = 0; i < SAVE_WORLD_FILES && i < MAX_WORLD_FILES; i++) {
    g->file_acquired[i] = st.file_acquired[i];
    g->file_unread[i] = st.file_unread[i];
  }
  g->files_sel = st.files_sel;
  g->files_page = 0;
  for (int i = 0; i < g->world.room_count && i < ROOM_COUNT; i++) {
    g->world.rooms[i].revealed = st.room_revealed[i];
    g->world.rooms[i].reveal = st.room_reveal[i];
    g->world.rooms[i].outlined = st.room_outlined[i];
    g->world.rooms[i].search_mix = st.room_search_mix[i];
  }
  for (int i = 0; i < g->world.door_count && i < DOOR_COUNT; i++) {
    g->world.doors[i].state = (DoorState)st.door_state[i];
    g->world.doors[i].passable = st.door_passable[i];
  }
  for (int i = 0; i < g->world.item_count && i < WORLD_ITEM_COUNT; i++) {
    g->world.items[i].collected = st.item_collected[i];
  }
  for (int i = 0; i < g->world.file_count && i < WORLD_FILE_COUNT; i++) {
    g->world.world_files[i].collected = st.file_collected[i];
  }
  for (int i = 0; i < g->world.window_count && i < WINDOW_COUNT; i++) {
    g->world.windows[i].boarded = st.window_boarded[i];
  }
  for (int i = 0; i < g->world.puzzle_count && i < PUZZLE_COUNT; i++) {
    g->world.puzzles[i].solved = st.puzzle_solved[i];
  }
  for (int i = 0; i < g->world.container_count && i < CONTAINER_COUNT; i++) {
    g->world.containers[i].opened = st.container_opened[i];
  }
  g->playtime = st.playtime;
  g->medallions_placed = st.medallions_placed;
  g->elec_parts_placed = st.elec_parts_placed;
  g->power_panel_seen = st.power_panel_seen;
  g->elevator_powered = st.elevator_powered;
  g->fire_extinguished = st.fire_extinguished;
  g->bookcase_moved = st.bookcase_moved;
  g->garage_gate_open = st.garage_gate_open;
  g->game_completed = st.game_completed;
  g->view_floor = g->player_floor;
  g->cam_x = g->px;
  g->cam_y = g->py;
  g->pan_x = 0.0f;
  g->pan_y = 0.0f;
  g->grid_off_x = 0.0f;
  g->grid_off_y = 0.0f;
  g->zoom = DEFAULT_ZOOM;
  g->zoom_target = DEFAULT_ZOOM;
  g->cursor_on_player = true;
  g->pointer_warp_requested = true;
  g->run_latched = false;
  g->was_moving = false;
  g->turning_in_place = false;
  g->floor_flash_t = 0.0f;
  g->floor_flash_from = g->player_floor;
  g->floor_flash_to = g->player_floor;
  g->save_banner_t = 0.0f;
  g->overwrite_modal = false;
  g->active_puzzle = -1;
  g->examine_t = 0.0f;
  update_rooms(g, 0.0f);
  update_doors(g);
  compute_near(g);
  open_map(g);
  game_toast(g, "Loaded saved game.");
  return true;
}

static void teleport_player(Game *g, FloorId to, float x, float y) {
  /* Shift the camera by the exact same displacement as Claire so her screen
   * position is unchanged across the floor swap (zero camera jump). */
  float dx = x - g->px;
  float dy = y - g->py;
  g->floor_flash_from = g->player_floor;
  g->floor_flash_to = to;
  g->floor_flash_t = 1.0f;
  g->player_floor = to;
  g->view_floor = to;
  g->px = x;
  g->py = y;
  g->cam_x += dx;
  g->cam_y += dy;
  g->grid_off_x = fmodf(g->grid_off_x + dx, MAP_GRID_SPACING);
  g->grid_off_y = fmodf(g->grid_off_y + dy, MAP_GRID_SPACING);
  g->floor_discovered[to] = true;
  g->current_room = world_room_at(&g->world, to, x, y);
}

static void check_stairs(Game *g, float prev_x, float prev_y, float new_x,
                         float new_y, float dir_x, float dir_y) {
  (void)dir_x;
  (void)dir_y;
  for (int i = 0; i < g->world.stair_link_count; i++) {
    const StairLink *sl = &g->world.stair_links[i];
    if (sl->from_floor != g->player_floor) {
      continue;
    }
    if (sl->from_room >= 0 && g->current_room != sl->from_room) {
      continue;
    }
    if (new_x < sl->x0 || new_x > sl->x1 ||
        new_y < sl->y0 || new_y > sl->y1) {
      continue;
    }
    if (sl->dir == 0) {
      float mid = (sl->axis == 0) ? (sl->x0 + sl->x1) * 0.5f
                                  : (sl->y0 + sl->y1) * 0.5f;
      float pv = (sl->axis == 0) ? prev_x : prev_y;
      float nv = (sl->axis == 0) ? new_x : new_y;
      bool crossed = (pv < mid && nv >= mid) ||
                     (pv > mid && nv <= mid);
      if (!crossed) {
        continue;
      }
    } else {
      float delta = (sl->axis == 0) ? (new_x - prev_x) : (new_y - prev_y);
      if (sl->dir > 0 && delta <= 0.0001f) {
        continue;
      }
      if (sl->dir < 0 && delta >= -0.0001f) {
        continue;
      }
    }
    float dx = sl->keep_pos ? new_x : sl->dest_x;
    float dy = sl->keep_pos ? new_y : sl->dest_y;
    teleport_player(g, sl->to_floor, dx, dy);
    return;
  }
}

static void unlock_door(Game *g, int door_index) {
  if (door_index < 0 || door_index >= g->world.door_count) {
    return;
  }
  Door *d = &g->world.doors[door_index];
  d->state = DOOR_UNLOCKED;
  d->passable = d->has_gap;
  trigger_reveal_links(g, WOBJ_DOOR, door_index, false);
}

static void trigger_puzzle_links(Game *g, int pidx) {
  const World *w = &g->world;
  for (int i = 0; i < w->link_count; i++) {
    const WorldLink *lk = &w->links[i];
    if (lk->kind != WLINK_TRIGGERS ||
        lk->from_type != WOBJ_PUZZLE || lk->from_idx != pidx) {
      continue;
    }
    if (lk->to_type == WOBJ_DOOR && lk->to_idx >= 0 &&
        lk->to_idx < g->world.door_count) {
      Door *d = &g->world.doors[lk->to_idx];
      d->state = DOOR_UNLOCKED;
      d->passable = d->has_gap;
      trigger_reveal_links(g, WOBJ_DOOR, lk->to_idx, false);
    } else if (lk->to_type == WOBJ_PORTAL && lk->to_idx >= 0 &&
               lk->to_idx < g->world.portal_count) {
      g->world.portals[lk->to_idx].lock_flag = 0;
    }
  }
  trigger_reveal_links(g, WOBJ_PUZZLE, pidx, false);
}

static bool unlock_door_with_item(Game *g, Door *d, ItemStack *st) {
  if (!d || !st || st->id != d->required_item ||
      d->state == DOOR_UNLOCKED) {
    return false;
  }
  if (d->required_item == ITEM_COURTYARD_KEY ||
      d->required_item == ITEM_ELECTRICAL_PART) {
    st->used = true;
  }
  d->state = DOOR_UNLOCKED;
  d->passable = d->has_gap;
  {
    int didx = (int)(d - g->world.doors);
    if (didx >= 0 && didx < g->world.door_count) {
      trigger_reveal_links(g, WOBJ_DOOR, didx, false);
    }
  }
  g->near_kind = NEAR_NONE;
  if (g->screen != SCR_MAP) {
    open_map(g);
  }
  if (!g->world.is_custom && d->id == DOOR_COURTYARD) {
    game_toast(g, "Unlocked the courtyard gate.");
  } else if (d->required_item == ITEM_CUTTING_TOOL) {
    game_toast(g, "Cut the chain.");
  } else if (d->mark == DMARK_SHUTTER) {
    game_toast(g, "Opened the shutter.");
  } else {
    game_toast(g, "Unlocked the door.");
  }
  auto_discard_spent_items(g);
  return true;
}

static bool apply_use_item(Game *g, int ctx, int slot) {
  if (slot < 0 || slot >= INV_SLOTS) {
    return false;
  }
  ItemStack *st = &g->inv[slot];
  if (st->id == ITEM_NONE) {
    return false;
  }
  if (ctx == USE_DOOR2 && st->id == ITEM_COURTYARD_KEY &&
      !g->world.is_custom &&
      g->world.door_count > DOOR_COURTYARD) {
    return unlock_door_with_item(g, &g->world.doors[DOOR_COURTYARD], st);
  }
  if (ctx == USE_DOOR10 && st->id == ITEM_CUTTING_TOOL) {
    int best = -1;
    float best_d2 = 0.0f;
    for (int i = 0; i < g->world.door_count; i++) {
      Door *d = &g->world.doors[i];
      if (d->required_item != ITEM_CUTTING_TOOL ||
          d->floor != g->player_floor || d->state != DOOR_LOCKED) {
        continue;
      }
      float dx = g->px - d->x;
      float dy = g->py - d->y;
      float d2 = dx * dx + dy * dy;
      if (best < 0 || d2 < best_d2) {
        best = i;
        best_d2 = d2;
      }
    }
    if (best < 0) {
      if (!g->world.is_custom &&
          g->world.door_count > DOOR_EAST_OFFICE_CHAIN) {
        best = DOOR_EAST_OFFICE_CHAIN;
      } else {
        return false;
      }
    }
    return unlock_door_with_item(g, &g->world.doors[best], st);
  }
  if (ctx == USE_TYPEWRITER && st->id == ITEM_INK_RIBBON && st->count > 0) {
    g->save_sel = 0;
    g->overwrite_modal = false;
    g->overwrite_choice = 1;
    g->save_banner_t = 0.0f;
    g->screen = SCR_SAVE;
    g->active_tab = -1;
    g->ui_fade = 0.0f;
    clear_transient(g);
    return true;
  }
  return false;
}

static bool complete_puzzle(Game *g, int pidx) {
  if (pidx < 0 || pidx >= g->world.puzzle_count) {
    return false;
  }
  PuzzleSpot *p = &g->world.puzzles[pidx];
  if (p->solved) {
    auto_discard_spent_items(g);
    return true;
  }
  if (!g->world.is_custom && p->kind == PUZ_DIAL &&
      (p->id == 0 || p->id == 1)) {
    int other = p->id == 0 ? 1 : 0;
    bool other_solved = g->world.puzzles[other].solved;
    if (!other_solved) {
      p->solved = true;
      g->puzzles_solved++;
      trigger_puzzle_links(g, pidx);
      if (g->screen != SCR_MAP) {
        open_map(g);
      }
      game_toast(g, p->id == 0 ? "Left lock opened." : "Right lock opened.");
      auto_discard_spent_items(g);
      return true;
    }
    int slot = inv_add_stack(g, ITEM_SPEED_LOADER, 1, false, false);
    if (slot < 0) {
      game_toast(g, "Inventory is full.");
      return false;
    }
    p->solved = true;
    g->puzzles_solved++;
    trigger_puzzle_links(g, pidx);
    if (g->screen != SCR_MAP) {
      open_map(g);
    }
    game_toast(g, "Obtained Speed Loader (SLS 60).");
    auto_discard_spent_items(g);
    return true;
  }
  if (p->reward1 == ITEM_HIP_POUCH) {
    if (g->inv_capacity < INV_SLOTS) {
      g->inv_capacity += 2;
      if (g->inv_capacity > INV_SLOTS) {
        g->inv_capacity = INV_SLOTS;
      }
    }
    p->solved = true;
    g->puzzles_solved++;
    trigger_puzzle_links(g, pidx);
    if (g->screen != SCR_MAP) {
      open_map(g);
    }
    game_toast(g, "Inventory expanded! (+2 slots)");
    auto_discard_spent_items(g);
    return true;
  }
  if (p->kind == PUZ_CARD_READER) {
    g->garage_gate_open = true;
  } else if (p->kind == PUZ_ELEV_POWER) {
    g->elevator_powered = true;
  } else if (p->kind == PUZ_FIRE_VALVE) {
    g->fire_extinguished = true;
  } else if (p->kind == PUZ_JACK) {
    g->bookcase_moved = true;
  }
  if (p->reward1 != ITEM_NONE &&
      inv_add_stack(g, p->reward1, p->reward1_count, false, false) < 0) {
    game_toast(g, "Inventory is full.");
    return false;
  }
  if (p->reward2 != ITEM_NONE &&
      inv_add_stack(g, p->reward2, p->reward2_count, false, false) < 0) {
    game_toast(g, "Inventory is full.");
    return false;
  }
  p->solved = true;
  g->puzzles_solved++;
  trigger_puzzle_links(g, pidx);
  if (g->screen != SCR_MAP) {
    open_map(g);
  }
  g->near_kind = NEAR_NONE;
  if (p->reward1 != ITEM_NONE) {
    char buf[160];
    snprintf(buf, sizeof(buf), "Obtained %s.", item_def(p->reward1)->name);
    game_toast(g, buf);
  } else if (p->reward2 != ITEM_NONE) {
    char buf[160];
    snprintf(buf, sizeof(buf), "Obtained %s.", item_def(p->reward2)->name);
    game_toast(g, buf);
  }
  auto_discard_spent_items(g);
  return true;
}

static void do_map_interact(Game *g) {
  if (g->near_kind == NEAR_CONTAINER) {
    int ci = g->near_index;
    if (ci < 0 || ci >= g->world.container_count) {
      return;
    }
    Container *c = &g->world.containers[ci];
    if (c->opened) {
      return;
    }
    if (c->required_item != ITEM_NONE) {
      bool ok = false;
      if (c->required_item == ITEM_USB_DONGLE) {
        ok = game_find_item_slot(g, ITEM_USB_DONGLE) >= 0 ||
             game_find_item_slot(g, ITEM_STARS_BADGE) >= 0;
      } else {
        ok = game_find_item_slot(g, c->required_item) >= 0;
      }
      if (!ok) {
        const ItemDef *rd = item_def(c->required_item);
        char buf[128];
        snprintf(buf, sizeof(buf), "%s is required.",
                 rd ? rd->name : "An item");
        game_toast(g, buf);
        return;
      }
    }
    c->opened = true;
    g->near_kind = NEAR_NONE;
    char buf[128];
    snprintf(buf, sizeof(buf), "Opened %s.", c->name);
    game_toast(g, buf);
    auto_discard_spent_items(g);
    return;
  }
  if (g->near_kind == NEAR_ITEM) {
    int wi = g->near_index;
    if (wi < 0 || wi >= g->world.item_count) {
      return;
    }
    WorldItem *it = &g->world.items[wi];
    if (it->collected) {
      return;
    }
    if (it->container_id >= 0 &&
        it->container_id < g->world.container_count &&
        !g->world.containers[it->container_id].opened) {
      return;
    }
    if (it->item == ITEM_MAP_1F) {
      it->collected = true;
      g->near_kind = NEAR_NONE;
      if (!trigger_reveal_links(g, WOBJ_ITEM, wi, true)) {
        for (int i = 0; i < g->world.room_count; i++) {
          if (g->world.rooms[i].floor == FLOOR_1F) {
            g->world.rooms[i].outlined = true;
          }
        }
      }
      game_toast(g, "Obtained Police Station 1F Map.");
      return;
    }
    if (it->item == ITEM_MAP_B1) {
      it->collected = true;
      g->near_kind = NEAR_NONE;
      if (!trigger_reveal_links(g, WOBJ_ITEM, wi, true)) {
        for (int i = 0; i < g->world.room_count; i++) {
          if (g->world.rooms[i].floor == FLOOR_B1) {
            g->world.rooms[i].outlined = true;
          }
        }
      }
      game_toast(g, "Obtained Police Station B1 Map.");
      return;
    }
    if (it->item == ITEM_MAP_UPPER) {
      it->collected = true;
      g->near_kind = NEAR_NONE;
      if (!trigger_reveal_links(g, WOBJ_ITEM, wi, true)) {
        for (int i = 0; i < g->world.room_count; i++) {
          if (g->world.rooms[i].floor == FLOOR_2F ||
              g->world.rooms[i].floor == FLOOR_3F ||
              g->world.rooms[i].floor == FLOOR_4F) {
            g->world.rooms[i].outlined = true;
          }
        }
      }
      game_toast(g, "Obtained Police Station Upper Floors Map.");
      return;
    }
    if (it->item == ITEM_HIP_POUCH) {
      it->collected = true;
      g->near_kind = NEAR_NONE;
      if (g->inv_capacity < INV_SLOTS) {
        g->inv_capacity += 2;
        if (g->inv_capacity > INV_SLOTS) {
          g->inv_capacity = INV_SLOTS;
        }
      }
      game_toast(g, "Inventory expanded! (+2 slots)");
      return;
    }
    int slot = inv_add_stack(g, it->item, it->count, false, false);
    if (slot < 0) {
      game_toast(g, "Inventory is full.");
      return;
    }
    it->collected = true;
    g->near_kind = NEAR_NONE;
    trigger_reveal_links(g, WOBJ_ITEM, wi, false);
    return;
  }
  if (g->near_kind == NEAR_FILE) {
    int wi = g->near_index;
    if (wi < 0 || wi >= g->world.file_count) {
      return;
    }
    WorldFile *wf = &g->world.world_files[wi];
    if (wf->collected) {
      return;
    }
    wf->collected = true;
    int fid = wf->file_id;
    if (fid >= 0 && fid < MAX_WORLD_FILES) {
      if (!g->file_acquired[fid]) {
        g->file_unread[fid] = true;
      }
      g->file_acquired[fid] = true;
      g->files_sel = fid;
    }
    g->near_kind = NEAR_NONE;
    return;
  }
  if (g->near_kind == NEAR_FACILITY) {
    if (g->near_index < 0 ||
        g->near_index >= g->world.facility_count) {
      return;
    }
    Facility *fac = &g->world.facilities[g->near_index];
    if (fac->type == FAC_ITEMBOX) {
      open_item_box(g);
    } else {
      int slot = game_find_item_slot(g, ITEM_INK_RIBBON);
      if (slot >= 0 && apply_use_item(g, USE_TYPEWRITER, slot)) {
        return;
      }
      game_toast(g, "An Ink Ribbon is required.");
    }
    return;
  }
  if (g->near_kind == NEAR_DOOR) {
    if (g->near_index < 0 || g->near_index >= g->world.door_count) {
      return;
    }
    Door *d = &g->world.doors[g->near_index];
    if (d->mark == DMARK_VAULT) {
      if (d->horizontal) {
        float ny = (g->py < d->y) ? (d->y + 6.0f) : (d->y - 6.0f);
        teleport_player(g, d->floor, d->x, ny);
      } else {
        float nx = (g->px < d->x) ? (d->x + 6.0f) : (d->x - 6.0f);
        teleport_player(g, d->floor, nx, d->y);
      }
      g->near_kind = NEAR_NONE;
      return;
    }
    if (d->state != DOOR_LOCKED) {
      return;
    }
    if (!g->world.is_custom && d->id == DOOR_LIBRARY_BRIDGE) {
      game_toast(g, "The walkway is broken. Move the bookcases in 2F Library.");
      return;
    }
    if (d->mark == DMARK_SHUTTER) {
      game_toast(g, "The shutter is closed. Power is required.");
      return;
    }
    if (d->mark == DMARK_HAZARD) {
      game_toast(g, "The hazard gate is blocking the way.");
      return;
    }
    if (d->mark == DMARK_ELEC) {
      game_toast(g, "The electronic lock has no power.");
      return;
    }
    if (d->mark == DMARK_ONEWAY_BAR) {
      if (g->current_room == d->room_b) {
        d->state = DOOR_UNLOCKED;
        d->passable = true;
        g->near_kind = NEAR_NONE;
        game_toast(g, "Unlocked the door.");
      } else {
        game_toast(g, "Locked from the other side.");
      }
      return;
    }
    if (d->required_item != ITEM_NONE) {
      int slot = game_find_item_slot(g, d->required_item);
      if (slot >= 0 && unlock_door_with_item(g, d, &g->inv[slot])) {
        return;
      }
      if (d->required_item == ITEM_HEART_KEY) {
        game_toast(g, "Heart Key is required.");
      } else if (d->required_item == ITEM_DIAMOND_KEY) {
        game_toast(g, "Diamond Key is required.");
      } else if (d->required_item == ITEM_SPADE_KEY) {
        game_toast(g, "Spade Key is required.");
      } else if (!g->world.is_custom && d->id == DOOR_COURTYARD) {
        game_toast(g, "A key is required.");
      } else if (g->world.is_custom && d->required_item != ITEM_NONE) {
        const ItemDef *rd = item_def(d->required_item);
        char buf[128];
        snprintf(buf, sizeof(buf), "Requires %s.",
                 rd && rd->name ? rd->name : "an item");
        game_toast(g, buf);
      } else {
        game_toast(g, "An item is required.");
      }
      return;
    }
    if (d->mark == DMARK_CLUB) {
      game_toast(g, "Club Key is required.");
      return;
    }
    if (d->mark == DMARK_HEART) {
      game_toast(g, "Heart Key is required.");
      return;
    }
    if (d->mark == DMARK_DIAMOND) {
      game_toast(g, "Diamond Key is required.");
      return;
    }
    if (d->mark == DMARK_SPADE) {
      game_toast(g, "Spade Key is required.");
      return;
    }
    game_toast(g, "It's locked.");
    return;
  }
  if (g->near_kind == NEAR_WINDOW) {
    int wi = g->near_index;
    if (wi < 0 || wi >= g->world.window_count) {
      return;
    }
    WindowSpot *win = &g->world.windows[wi];
    if (win->boarded) {
      return;
    }
    int slot = game_find_item_slot(g, ITEM_WOODEN_BOARDS);
    if (slot < 0) {
      game_toast(g, "Wooden Boards are required.");
      return;
    }
    if (g->inv[slot].count > 1) {
      g->inv[slot].count--;
    } else {
      inv_clear_slot(&g->inv[slot]);
    }
    inv_update_count(g);
    win->boarded = true;
    g->boards_used++;
    g->near_kind = NEAR_NONE;
    game_toast(g, "Boarded up the window.");
    return;
  }
  if (g->near_kind == NEAR_PUZZLE) {
    int pi = g->near_index;
    if (pi < 0 || pi >= g->world.puzzle_count) {
      return;
    }
    PuzzleSpot *p = &g->world.puzzles[pi];
    if (p->solved) {
      return;
    }
    bool dedicated_item_kind =
        p->kind == PUZ_KEYCARD || p->kind == PUZ_FUSEBOX ||
        p->kind == PUZ_GODDESS || p->kind == PUZ_ART_STATUE ||
        p->kind == PUZ_STARS_PC || p->kind == PUZ_C4 ||
        p->kind == PUZ_JACK || p->kind == PUZ_CLOCK ||
        p->kind == PUZ_POWER_PANEL || p->kind == PUZ_CARD_READER ||
        p->kind == PUZ_VALVE;
    if (p->required_item != ITEM_NONE && !dedicated_item_kind) {
      int slot = game_find_item_slot(g, p->required_item);
      if (slot < 0) {
        const ItemDef *rd = item_def(p->required_item);
        char buf[128];
        snprintf(buf, sizeof(buf), "Requires %s.",
                 rd && rd->name ? rd->name : "an item");
        game_toast(g, buf);
        return;
      }
      complete_puzzle(g, pi);
      return;
    }
    if (g->world.is_custom && p->required_file >= 0 &&
        p->required_file < MAX_WORLD_FILES) {
      if (!g->file_acquired[p->required_file]) {
        const FileDef *fd = world_file_def(&g->world, p->required_file);
        char buf[160];
        snprintf(buf, sizeof(buf), "Requires file: %s.",
                 fd && fd->title ? fd->title : "unknown");
        game_toast(g, buf);
        return;
      }
      complete_puzzle(g, pi);
      return;
    }
    if (p->kind == PUZ_FUSEBOX) {
      int slot = game_find_item_slot(g, ITEM_ELECTRICAL_PART);
      if (slot < 0) {
        game_toast(g, "An Electrical Part is required.");
        return;
      }
      inv_clear_slot(&g->inv[slot]);
      inv_update_count(g);
      p->solved = true;
      g->puzzles_solved++;
      trigger_puzzle_links(g, pi);
      for (int i = 0; i < g->world.door_count; i++) {
        if (g->world.doors[i].mark == DMARK_SHUTTER) {
          g->world.doors[i].state = DOOR_UNLOCKED;
          g->world.doors[i].passable = true;
        }
      }
      g->near_kind = NEAR_NONE;
      game_toast(g, "Inserted Electrical Part. Shutter opened.");
      auto_discard_spent_items(g);
      return;
    }
    if (p->kind == PUZ_DIAL || p->kind == PUZ_SAFE) {
      if (p->required_file >= 0 && p->required_file < MAX_WORLD_FILES &&
          !g->file_acquired[p->required_file]) {
        const FileDef *fd = world_file_def(&g->world, p->required_file);
        char buf[160];
        snprintf(buf, sizeof(buf), "Requires file: %s.",
                 fd ? fd->title : "unknown");
        game_toast(g, buf);
        return;
      }
      complete_puzzle(g, pi);
      return;
    }
    if (p->kind == PUZ_KEYCARD) {
      int slot = game_find_item_slot(g, ITEM_KEY_CARD);
      if (slot < 0) {
        game_toast(g, "A Key Card is required.");
        return;
      }
      g->inv[slot].used = true;
      complete_puzzle(g, pi);
      return;
    }
    if (p->kind == PUZ_INFO) {
      game_toast(g, p->info_msg ? p->info_msg : "");
      return;
    }
    if (p->kind == PUZ_GODDESS) {
      static const ItemId meds[3] = {
        ITEM_LION_MEDALLION, ITEM_UNICORN_MEDALLION, ITEM_MAIDEN_MEDALLION
      };
      bool added = false;
      for (int k = 0; k < 3; k++) {
        if (g->medallions_placed & (1 << k)) {
          continue;
        }
        int slot = game_find_item_slot(g, meds[k]);
        if (slot >= 0) {
          inv_clear_slot(&g->inv[slot]);
          inv_update_count(g);
          g->medallions_placed |= (1 << k);
          added = true;
        }
      }
      if (g->medallions_placed == 7) {
        p->solved = true;
        g->puzzles_solved++;
        trigger_puzzle_links(g, pi);
        g->near_kind = NEAR_NONE;
        game_toast(g, "The secret passage has opened.");
      } else if (added) {
        game_toast(g, "Placed a medallion. The statue still needs more.");
      } else {
        game_toast(g, "The Goddess Statue requires three medallions.");
      }
      auto_discard_spent_items(g);
      return;
    }
    if (p->kind == PUZ_ART_STATUE) {
      int slot = game_find_item_slot(g, ITEM_LEFT_ARM_BOOK);
      if (slot < 0) {
        game_toast(g, "The statue is missing its left arm.");
        return;
      }
      inv_clear_slot(&g->inv[slot]);
      inv_update_count(g);
      complete_puzzle(g, pi);
      return;
    }
    if (p->kind == PUZ_STARS_PC) {
      int slot = game_find_item_slot(g, ITEM_USB_DONGLE);
      if (slot < 0) {
        game_toast(g, "A USB Dongle Key is required.");
        return;
      }
      g->inv[slot].used = true;
      if (!g->world.is_custom) {
        unlock_door(g, DOOR_ARMORY);
      }
      p->solved = true;
      g->puzzles_solved++;
      trigger_puzzle_links(g, pi);
      g->near_kind = NEAR_NONE;
      game_toast(g, "Inserted USB Dongle Key. Armory door unlocked.");
      auto_discard_spent_items(g);
      return;
    }
    if (p->kind == PUZ_C4) {
      int slot = game_find_item_slot(g, ITEM_DETONATOR);
      if (slot < 0) {
        game_toast(g, "A Detonator is required.");
        return;
      }
      inv_clear_slot(&g->inv[slot]);
      inv_update_count(g);
      if (!g->world.is_custom) {
        unlock_door(g, DOOR_C4_MAIDEN);
      }
      p->solved = true;
      g->puzzles_solved++;
      trigger_puzzle_links(g, pi);
      g->near_kind = NEAR_NONE;
      game_toast(g, "Detonated the C4. Barricade destroyed.");
      auto_discard_spent_items(g);
      return;
    }
    if (p->kind == PUZ_JACK) {
      int slot = game_find_item_slot(g, ITEM_JACK_HANDLE);
      if (slot < 0) {
        game_toast(g, "A Mechanic Jack Handle is required.");
        return;
      }
      inv_clear_slot(&g->inv[slot]);
      inv_update_count(g);
      if (!g->world.is_custom) {
        g->bookcase_moved = true;
        unlock_door(g, DOOR_LIBRARY_BRIDGE);
      }
      p->solved = true;
      g->puzzles_solved++;
      trigger_puzzle_links(g, pi);
      g->near_kind = NEAR_NONE;
      game_toast(g, "Moved the bookcase. Bridge unlocked.");
      auto_discard_spent_items(g);
      return;
    }
    if (p->kind == PUZ_ELEV_POWER) {
      g->elevator_powered = true;
      p->solved = true;
      g->puzzles_solved++;
      trigger_puzzle_links(g, pi);
      g->near_kind = NEAR_NONE;
      game_toast(g, "Express Elevator power restored.");
      auto_discard_spent_items(g);
      return;
    }
    if (p->kind == PUZ_FIRE_VALVE) {
      g->fire_extinguished = true;
      if (!g->world.is_custom) {
        unlock_door(g, DOOR_ROOF_FIRE);
      }
      p->solved = true;
      g->puzzles_solved++;
      trigger_puzzle_links(g, pi);
      g->near_kind = NEAR_NONE;
      game_toast(g, "Water valve opened. Fire extinguished.");
      auto_discard_spent_items(g);
      return;
    }
    if (p->kind == PUZ_VALVE) {
      int slot = game_find_item_slot(g, ITEM_VALVE_HANDLE);
      if (slot < 0) {
        game_toast(g, "A Valve Handle is required to shut off the steam.");
        return;
      }
      g->inv[slot].used = true;
      if (!g->world.is_custom) {
        unlock_door(g, DOOR_STEAM_BARRIER);
      }
      p->solved = true;
      g->puzzles_solved++;
      trigger_puzzle_links(g, pi);
      g->near_kind = NEAR_NONE;
      game_toast(g, "Steam shut off.");
      auto_discard_spent_items(g);
      return;
    }
    if (p->kind == PUZ_CLOCK) {
      int slot = game_find_item_slot(g, ITEM_LARGE_GEAR);
      if (slot < 0) {
        game_toast(g, "A Large Gear is required.");
        return;
      }
      inv_clear_slot(&g->inv[slot]);
      inv_update_count(g);
      complete_puzzle(g, pi);
      return;
    }
    if (p->kind == PUZ_POWER_PANEL) {
      g->power_panel_seen = true;
      if (g->elec_parts_placed >= 2) {
        if (!g->world.is_custom) {
          unlock_door(g, DOOR_POWER_PANEL_GATE);
        }
        p->solved = true;
        g->puzzles_solved++;
        trigger_puzzle_links(g, pi);
        auto_discard_spent_items(g);
        return;
      }
      int slot = game_find_item_slot(g, ITEM_POWER_PART);
      if (slot < 0) {
        game_toast(g, "Electronic Parts are required.");
        return;
      }
      while (g->elec_parts_placed < 2 && g->inv[slot].count > 0) {
        g->inv[slot].count--;
        g->elec_parts_placed++;
      }
      if (g->inv[slot].count <= 0) {
        inv_clear_slot(&g->inv[slot]);
      }
      inv_update_count(g);
      if (g->elec_parts_placed >= 2) {
        if (!g->world.is_custom) {
          unlock_door(g, DOOR_POWER_PANEL_GATE);
        }
        p->solved = true;
        g->puzzles_solved++;
        trigger_puzzle_links(g, pi);
        g->near_kind = NEAR_NONE;
        game_toast(g, "Power restored. Electronically-locked door opened.");
      } else {
        game_toast(g, "Inserted Electronic Part. The panel needs more power.");
      }
      auto_discard_spent_items(g);
      return;
    }
    if (p->kind == PUZ_CARD_READER) {
      int slot = game_find_item_slot(g, ITEM_GARAGE_CARD);
      if (slot < 0) {
        game_toast(g, "A Parking Garage Key Card is required.");
        return;
      }
      g->inv[slot].used = true;
      g->garage_gate_open = true;
      if (!g->world.is_custom) {
        unlock_door(g, DOOR_GARAGE_EXIT);
      }
      p->solved = true;
      g->puzzles_solved++;
      trigger_puzzle_links(g, pi);
      g->near_kind = NEAR_NONE;
      game_toast(g, "Parking Garage exit gate opened.");
      auto_discard_spent_items(g);
      return;
    }
  }
  if (g->near_kind == NEAR_PORTAL) {
    int pi = g->near_index;
    if (pi < 0 || pi >= g->world.portal_count) {
      return;
    }
    PortalSpot *pt = &g->world.portals[pi];
    if (pt->lock_flag == 1 && g->medallions_placed != 7) {
      return;
    }
    if (pt->lock_flag == 2 && !g->elevator_powered) {
      game_toast(g,
                 "No power. Activate the elevator in Elevator Controls Room.");
      return;
    }
    AreaId from_area = floor_area(pt->floor);
    AreaId to_area = floor_area(pt->dest_floor);
    teleport_player(g, pt->dest_floor, pt->dest_x, pt->dest_y);
    if (from_area != to_area) {
      g->cam_x = pt->dest_x;
      g->cam_y = pt->dest_y;
      g->pan_x = 0.0f;
      g->pan_y = 0.0f;
    }
    int dr = world_room_at(&g->world, pt->dest_floor, pt->dest_x, pt->dest_y);
    if (dr >= 0) {
      Room *rr = &g->world.rooms[dr];
      if (!rr->revealed) {
        rr->revealed = true;
        rr->reveal = 0.0f;
      }
      g->floor_discovered[rr->floor] = true;
      g->current_room = dr;
    }
    g->near_kind = NEAR_NONE;
    return;
  }
}

static void grid_nav(int *sel, const Input *in, int capacity) {
  if (capacity < 1) {
    *sel = 0;
    return;
  }
  if (capacity > INV_SLOTS) {
    capacity = INV_SLOTS;
  }
  int cur = *sel;
  if (cur < 0 || cur >= capacity) {
    cur = 0;
  }
  int row = cur / 4;
  int col = cur % 4;
  int rows = (capacity + 3) / 4;
  int row_len = capacity - row * 4;
  if (row_len > 4) {
    row_len = 4;
  }
  if (nav_left(in)) {
    if (col > 0) {
      col--;
    } else {
      row = (row + rows - 1) % rows;
      row_len = capacity - row * 4;
      if (row_len > 4) row_len = 4;
      col = row_len - 1;
    }
  }
  if (nav_right(in)) {
    if (col + 1 < row_len) {
      col++;
    } else {
      row = (row + 1) % rows;
      col = 0;
    }
  }
  if (nav_up(in)) {
    row = (row + rows - 1) % rows;
    row_len = capacity - row * 4;
    if (row_len > 4) row_len = 4;
    if (col >= row_len) col = row_len - 1;
  }
  if (nav_down(in)) {
    row = (row + 1) % rows;
    row_len = capacity - row * 4;
    if (row_len > 4) row_len = 4;
    if (col >= row_len) col = row_len - 1;
  }
  *sel = row * 4 + col;
}

static int items_grid_hit(const Input *in) {
  if (!in->mouse_pressed[0]) {
    return -1;
  }
  float step = ITEM_SLOT_SZ + ITEM_SLOT_GAP;
  for (int i = 0; i < INV_SLOTS; i++) {
    float x = ITEM_GRID_X + (float)(i % 4) * step;
    float y = ITEM_GRID_Y + (float)(i / 4) * step;
    if (in->mouse_x >= x && in->mouse_x <= x + ITEM_SLOT_SZ &&
        in->mouse_y >= y && in->mouse_y <= y + ITEM_SLOT_SZ) {
      return i;
    }
  }
  return -1;
}

static bool handle_tab_hotkeys(Game *g, const Input *in) {
  if (kp(in, SAPP_KEYCODE_TAB)) {
    if (g->screen == SCR_MAP) {
      open_items(g);
    } else {
      open_map(g);
    }
    return true;
  }
  if (kp(in, SAPP_KEYCODE_I)) {
    if (g->screen == SCR_ITEMS) {
      open_map(g);
    } else {
      open_items(g);
    }
    return true;
  }
  if (kp(in, SAPP_KEYCODE_O)) {
    if (g->screen == SCR_FILES) {
      open_map(g);
    } else {
      open_files(g, -1);
    }
    return true;
  }
  if (kp(in, SAPP_KEYCODE_E)) {
    if (g->screen == SCR_MAP) {
      open_items(g);
    } else if (g->screen == SCR_ITEMS) {
      open_files(g, -1);
    } else {
      open_map(g);
    }
    return true;
  }
  if (kp(in, SAPP_KEYCODE_Q)) {
    if (g->screen == SCR_MAP) {
      open_files(g, -1);
    } else if (g->screen == SCR_FILES) {
      open_items(g);
    } else {
      open_map(g);
    }
    return true;
  }
  return false;
}

static void map_logical_size(float *lw, float *lh) {
  int w = sapp_width();
  int h = sapp_height();
  *lh = 1080.0f;
  *lw = (h > 0) ? (float)w * 1080.0f / (float)h : 1920.0f;
}

static void reset_map_view(Game *g) {
  bool needs_reset = !g->cursor_on_player ||
                     fabsf(g->pan_x) > 0.01f ||
                     fabsf(g->pan_y) > 0.01f ||
                     fabsf(g->zoom - DEFAULT_ZOOM) > 0.01f;
  g->zoom = DEFAULT_ZOOM;
  g->zoom_target = DEFAULT_ZOOM;
  g->pan_x = 0.0f;
  g->pan_y = 0.0f;
  g->cursor_on_player = true;
  g->cursor_idle_t = 0.0f;
  if (needs_reset) {
    g->pointer_warp_requested = true;
  }
}

/* Map cursor + drag panning. The cursor is locked to Claire until the mouse
 * moves, then becomes a free screen-space reticle; dragging pans both the map
 * and the reticle by the same delta so the grabbed point stays under it. */
static void update_map_pointer(Game *g, const Input *in, float dt) {
  if (g->screen != SCR_MAP) {
    return;
  }
  float lw = 1920.0f, lh = 1080.0f;
  map_logical_size(&lw, &lh);
  float psx = lw * 0.5f + g->pan_x + (g->px - g->cam_x) * g->zoom;
  float psy = lh * 0.5f + g->pan_y + (g->py - g->cam_y) * g->zoom;
  if (g->cursor_on_player) {
    g->cursor_x = ir_clampf(psx, 0.0f, lw);
    g->cursor_y = ir_clampf(psy, 0.0f, lh);
  }
  float mdx = in->mouse_dx;
  float mdy = in->mouse_dy;
  bool mouse_moved = fabsf(mdx) > 0.001f || fabsf(mdy) > 0.001f;
  if (mouse_moved || in->mouse_down[0]) {
    g->cursor_idle_t = 0.0f;
  } else {
    g->cursor_idle_t += dt;
  }
  if (g->cursor_idle_t >= 2.0f) {
    g->cursor_alpha -= dt / 0.25f;
  } else {
    g->cursor_alpha += dt / 0.10f;
  }
  g->cursor_alpha = ir_clampf(g->cursor_alpha, 0.0f, 1.0f);
  if (mouse_moved) {
    if (g->cursor_on_player) {
      g->cursor_on_player = false;
    }
    if (in->mouse_down[0]) {
      g->pan_x = ir_clampf(g->pan_x + mdx, -PAN_LIMIT_X, PAN_LIMIT_X);
      g->pan_y = ir_clampf(g->pan_y + mdy, -PAN_LIMIT_Y, PAN_LIMIT_Y);
    }
  }
  if (!g->cursor_on_player) {
    /* Track the absolute OS pointer 1:1 so the reticle can never drift or
     * get stranded when the physical pointer reaches a window/screen edge. */
    g->cursor_x = ir_clampf(in->mouse_x, 0.0f, lw);
    g->cursor_y = ir_clampf(in->mouse_y, 0.0f, lh);
  }
}

/* Gently funnel Claire toward the centre of a passable doorway when she is
 * pushing perpendicular into its jamb. This removes corner snagging without
 * changing the collision shape of the walls. */
static void doorway_corner_assist(Game *g, const WallSeg *walls, int nwalls,
                                  float dir_x, float dir_y, bool blocked_x,
                                  bool blocked_y, float dt) {
  const float assist_speed = 22.0f;
  const float range_along = 4.5f;
  const float range_perp = 5.0f;
  for (int i = 0; i < g->world.door_count; i++) {
    const Door *d = &g->world.doors[i];
    if (d->floor != g->player_floor || d->state != DOOR_UNLOCKED ||
        !d->has_gap) {
      continue;
    }
    if (d->horizontal) {
      if (!blocked_y || fabsf(dir_y) < 0.25f) {
        continue;
      }
      float along = g->px - d->x;
      if (fabsf(along) > range_along || fabsf(g->py - d->y) > range_perp) {
        continue;
      }
      float step = ir_clampf(-along, -assist_speed * dt, assist_speed * dt);
      if (fabsf(step) > 0.0001f) {
        float nx = g->px + step;
        if (world_circle_valid(&g->world, g->player_floor, nx, g->py,
                               PLAYER_RADIUS, walls, nwalls)) {
          g->px = nx;
        }
      }
      return;
    }
    if (!blocked_x || fabsf(dir_x) < 0.25f) {
      continue;
    }
    float along = g->py - d->y;
    if (fabsf(along) > range_along || fabsf(g->px - d->x) > range_perp) {
      continue;
    }
    float step = ir_clampf(-along, -assist_speed * dt, assist_speed * dt);
    if (fabsf(step) > 0.0001f) {
      float ny = g->py + step;
      if (world_circle_valid(&g->world, g->player_floor, g->px, ny,
                             PLAYER_RADIUS, walls, nwalls)) {
        g->py = ny;
      }
    }
    return;
  }
}

static bool floor_viewable(const Game *g, FloorId fl) {
  if (!g->floor_discovered[fl]) {
    return false;
  }
  if (g->world.is_custom && !g->world.floor_has_content[fl]) {
    return false;
  }
  return true;
}

static bool custom_exit_gate_passed(const Game *g) {
  if (!g->world.is_custom || !g->garage_gate_open || g->game_completed) {
    return false;
  }
  const World *w = &g->world;
  int card_floor = -1;
  bool has_trigger_gate = false;
  for (int i = 0; i < w->link_count; i++) {
    const WorldLink *lk = &w->links[i];
    if (lk->kind != WLINK_TRIGGERS ||
        lk->from_type != WOBJ_PUZZLE || lk->to_type != WOBJ_DOOR) {
      continue;
    }
    if (lk->from_idx < 0 || lk->from_idx >= w->puzzle_count ||
        w->puzzles[lk->from_idx].kind != PUZ_CARD_READER) {
      continue;
    }
    if (lk->to_idx < 0 || lk->to_idx >= w->door_count) {
      continue;
    }
    has_trigger_gate = true;
    card_floor = (int)w->puzzles[lk->from_idx].floor;
    const Door *d = &w->doors[lk->to_idx];
    if (d->floor == g->player_floor && d->state == DOOR_UNLOCKED &&
        g->py <= d->y - 6.0f) {
      return true;
    }
  }
  if (has_trigger_gate && card_floor < 0) {
    card_floor = (int)g->player_floor;
  }
  if (has_trigger_gate && card_floor != (int)g->player_floor) {
    return false;
  }
  for (int i = 0; i < w->door_count; i++) {
    const Door *d = &w->doors[i];
    if (d->floor != g->player_floor || d->state != DOOR_UNLOCKED) {
      continue;
    }
    if (d->mark != DMARK_ELEC && d->mark != DMARK_HAZARD) {
      continue;
    }
    if (has_trigger_gate && card_floor >= 0 &&
        d->floor != (FloorId)card_floor) {
      continue;
    }
    if (g->py <= d->y - 6.0f) {
      return true;
    }
  }
  return false;
}

static void update_map(Game *g, const Input *in, float dt) {
  float ix = 0.0f, iy = 0.0f;
  if (kd(in, SAPP_KEYCODE_W) || kd(in, SAPP_KEYCODE_UP)) iy -= 1.0f;
  if (kd(in, SAPP_KEYCODE_S) || kd(in, SAPP_KEYCODE_DOWN)) iy += 1.0f;
  if (kd(in, SAPP_KEYCODE_A) || kd(in, SAPP_KEYCODE_LEFT)) ix -= 1.0f;
  if (kd(in, SAPP_KEYCODE_D) || kd(in, SAPP_KEYCODE_RIGHT)) ix += 1.0f;

  bool has_move_input = (ix != 0.0f || iy != 0.0f);
  if (has_move_input) {
    if (g->view_floor != g->player_floor) {
      g->view_floor = g->player_floor;
    }
    /* Shift is a run latch: while moving, pressing or holding either Shift
     * latches running until movement input stops or we leave the map. */
    if (kd(in, SAPP_KEYCODE_LEFT_SHIFT) || kd(in, SAPP_KEYCODE_RIGHT_SHIFT) ||
        kp(in, SAPP_KEYCODE_LEFT_SHIFT) || kp(in, SAPP_KEYCODE_RIGHT_SHIFT)) {
      g->run_latched = true;
    }
    float len = sqrtf(ix * ix + iy * iy);
    ix /= len;
    iy /= len;
    /* Stationary direction changes pivot in place before translating; once
     * already moving, steering follows the weighted turning circle below. */
    float target = atan2f(iy, ix);
    float diff = target - g->facing;
    while (diff > (float)M_PI) diff -= 2.0f * (float)M_PI;
    while (diff < -(float)M_PI) diff += 2.0f * (float)M_PI;
    if (!g->was_moving && fabsf(diff) > IN_PLACE_ALIGN) {
      g->turning_in_place = true;
    }
    if (g->turning_in_place) {
      float max_turn = IN_PLACE_TURN_RATE * dt;
      float turn_step = diff * (1.0f - expf(-IN_PLACE_TURN_RATE * dt));
      if (turn_step > max_turn) turn_step = max_turn;
      if (turn_step < -max_turn) turn_step = -max_turn;
      g->facing += turn_step;
      while (g->facing > (float)M_PI) g->facing -= 2.0f * (float)M_PI;
      while (g->facing < -(float)M_PI) g->facing += 2.0f * (float)M_PI;
      float rem = target - g->facing;
      while (rem > (float)M_PI) rem -= 2.0f * (float)M_PI;
      while (rem < -(float)M_PI) rem += 2.0f * (float)M_PI;
      if (fabsf(rem) <= IN_PLACE_ALIGN) {
        g->facing = target;
        g->turning_in_place = false;
      }
    } else {
      float speed = g->run_latched ? RUN_SPEED : WALK_SPEED;
      /* Weighted turning circle: face the requested heading at a bounded
       * angular rate with an ease-out settle, then move along the heading. */
      float turn_rate = g->run_latched ? RUN_TURN_RATE : WALK_TURN_RATE;
      float max_turn = turn_rate * dt;
      float turn_step = diff * (1.0f - expf(-turn_rate * dt));
      if (turn_step > max_turn) turn_step = max_turn;
      if (turn_step < -max_turn) turn_step = -max_turn;
      g->facing += turn_step;
      while (g->facing > (float)M_PI) g->facing -= 2.0f * (float)M_PI;
      while (g->facing < -(float)M_PI) g->facing += 2.0f * (float)M_PI;
      float turn_scale = 0.55f + 0.45f * fmaxf(0.0f, cosf(diff));
      float move_x = cosf(g->facing);
      float move_y = sinf(g->facing);
      float move_speed = speed * turn_scale;
      WallSeg walls[MAX_FLOOR_WALLS];
      int nwalls = world_build_collision(&g->world, g->player_floor,
                                         g->world.doors, walls, MAX_FLOOR_WALLS);
      float total_x = move_x * move_speed * dt;
      float total_y = move_y * move_speed * dt;
      /* Sub-step so a frame displacement never exceeds 1.0 unit. This keeps
       * thin-wall collision and staircase thresholds solid on frame spikes. */
      float max_axis = fmaxf(fabsf(total_x), fabsf(total_y));
      int steps = (int)ceilf(max_axis / 1.0f);
      if (steps < 1) steps = 1;
      if (steps > 16) steps = 16;
      float sub_x = total_x / (float)steps;
      float sub_y = total_y / (float)steps;
      float sub_dt = dt / (float)steps;
      FloorId floor_before = g->player_floor;
      for (int s = 0; s < steps; s++) {
        float prev_x = g->px;
        float prev_y = g->py;
        float moved_x = 0.0f, moved_y = 0.0f;
        world_move_circle(&g->world, g->player_floor, &g->px, &g->py,
                          sub_x, sub_y, PLAYER_RADIUS, walls, nwalls,
                          &moved_x, &moved_y);
        bool blocked_x = fabsf(sub_x) > 0.01f &&
                         fabsf(moved_x) < fabsf(sub_x) * 0.35f;
        bool blocked_y = fabsf(sub_y) > 0.01f &&
                         fabsf(moved_y) < fabsf(sub_y) * 0.35f;
        doorway_corner_assist(g, walls, nwalls, move_x, move_y, blocked_x,
                              blocked_y, sub_dt);
        check_stairs(g, prev_x, prev_y, g->px, g->py, move_x, move_y);
        if (g->player_floor != floor_before) {
          break;
        }
      }
      g->was_moving = true;
    }
  } else {
    /* Stopping disarms the run latch and clears movement/turning state. */
    g->run_latched = false;
    g->was_moving = false;
    g->turning_in_place = false;
  }

  bool exited_garage =
      !g->world.is_custom &&
      g->player_floor == FLOOR_B1 &&
      g->world.room_count > ROOM_PARKING_GARAGE &&
      g->current_room == ROOM_PARKING_GARAGE && g->garage_gate_open &&
      g->py <= GARAGE_EXIT_Y && !g->game_completed;
  if (!exited_garage && custom_exit_gate_passed(g)) {
    exited_garage = true;
  }
  if (exited_garage) {
    g->game_completed = true;
    g->screen = SCR_COMPLETE;
    g->active_tab = -1;
    g->ui_fade = 0.0f;
    clear_transient(g);
    return;
  }

  if (kd(in, SAPP_KEYCODE_Z)) {
    g->zoom_target *= expf(1.9f * dt);
  }
  if (kd(in, SAPP_KEYCODE_X)) {
    g->zoom_target /= expf(1.9f * dt);
  }
  if (in->wheel != 0.0f) {
    g->zoom_target *= expf(in->wheel * 0.12f);
  }
  g->zoom_target = ir_clampf(g->zoom_target, MIN_ZOOM, MAX_ZOOM);

  if (kp(in, SAPP_KEYCODE_R)) {
    reset_map_view(g);
  }

  {
    static const FloorId rpd_order[5] = {
      FLOOR_4F, FLOOR_3F, FLOOR_2F, FLOOR_1F, FLOOR_B1
    };
    static const FloorId ug_order[3] = {
      FLOOR_UG_UPPER, FLOOR_UG_MIDDLE, FLOOR_UG_LOWER
    };
    AreaId area = floor_area(g->view_floor);
    const FloorId *order = area == AREA_RPD ? rpd_order : ug_order;
    int norder = area == AREA_RPD ? 5 : 3;
    FloorId discovered[FLOOR_COUNT];
    int nd = 0;
    for (int i = 0; i < norder; i++) {
      if (floor_viewable(g, order[i])) {
        discovered[nd++] = order[i];
      }
    }
    if (nd > 1) {
      int idx = 0;
      for (int i = 0; i < nd; i++) {
        if (discovered[i] == g->view_floor) {
          idx = i;
          break;
        }
      }
      if (kp(in, SAPP_KEYCODE_PAGE_UP)) {
        g->view_floor = discovered[(idx + nd - 1) % nd];
      }
      if (kp(in, SAPP_KEYCODE_PAGE_DOWN)) {
        g->view_floor = discovered[(idx + 1) % nd];
      }
    }
    bool ug_available = false;
    for (int i = 0; i < 3; i++) {
      if (floor_viewable(g, ug_order[i])) {
        ug_available = true;
        break;
      }
    }
    if (ug_available && (kp(in, SAPP_KEYCODE_LEFT_BRACKET) ||
                         kp(in, SAPP_KEYCODE_RIGHT_BRACKET) ||
                         kp(in, SAPP_KEYCODE_G))) {
      AreaId cur = floor_area(g->view_floor);
      AreaId target = (cur == AREA_RPD) ? AREA_UNDERGROUND : AREA_RPD;
      bool picked = false;
      if (floor_area(g->player_floor) == target &&
          floor_viewable(g, g->player_floor)) {
        g->view_floor = g->player_floor;
        picked = true;
      }
      if (!picked) {
        const FloorId *tord = target == AREA_RPD ? rpd_order : ug_order;
        int tn = target == AREA_RPD ? 5 : 3;
        for (int i = 0; i < tn; i++) {
          if (floor_viewable(g, tord[i])) {
            g->view_floor = tord[i];
            break;
          }
        }
      }
    }
  }

  if (handle_tab_hotkeys(g, in)) {
    return;
  }
  if (kp(in, SAPP_KEYCODE_ESCAPE)) {
    g->screen = SCR_PAUSE;
    g->active_tab = -1;
    g->ui_fade = 0.0f;
    g->pause_sel = 0;
    clear_transient(g);
    return;
  }

  update_doors(g);
  compute_near(g);
  if (k_confirm(in)) {
    do_map_interact(g);
  }
}

static void do_combine(Game *g, int src, int dst) {
  ItemStack *a = &g->inv[src];
  ItemStack *b = &g->inv[dst];
  ItemId x = a->id;
  ItemId y = b->id;
  ItemId herb_res = ITEM_NONE;
  if ((x == ITEM_GREEN_HERB && y == ITEM_RED_HERB) ||
      (x == ITEM_RED_HERB && y == ITEM_GREEN_HERB)) {
    herb_res = ITEM_MIXED_HERB_GR;
  } else if ((x == ITEM_GREEN_HERB && y == ITEM_BLUE_HERB) ||
             (x == ITEM_BLUE_HERB && y == ITEM_GREEN_HERB)) {
    herb_res = ITEM_MIXED_HERB_GB;
  } else if ((x == ITEM_RED_HERB && y == ITEM_BLUE_HERB) ||
             (x == ITEM_BLUE_HERB && y == ITEM_RED_HERB)) {
    herb_res = ITEM_MIXED_HERB;
  } else if ((x == ITEM_MIXED_HERB && y == ITEM_GREEN_HERB) ||
             (x == ITEM_GREEN_HERB && y == ITEM_MIXED_HERB) ||
             (x == ITEM_MIXED_HERB_GR && y == ITEM_BLUE_HERB) ||
             (x == ITEM_BLUE_HERB && y == ITEM_MIXED_HERB_GR) ||
             (x == ITEM_MIXED_HERB_GB && y == ITEM_RED_HERB) ||
             (x == ITEM_RED_HERB && y == ITEM_MIXED_HERB_GB)) {
    herb_res = ITEM_MIXED_HERB_GRB;
  }
  if (herb_res != ITEM_NONE) {
    char buf[160];
    a->id = herb_res;
    a->count = 1;
    a->equipped = false;
    a->used = false;
    a->upgraded = false;
    inv_clear_slot(b);
    inv_update_count(g);
    g->items_sel = src;
    snprintf(buf, sizeof(buf), "Made %s.", item_def(herb_res)->name);
    game_toast(g, buf);
    return;
  }
  ItemId powder_res = ITEM_NONE;
  int powder_count = 0;
  if (x == ITEM_GUNPOWDER && y == ITEM_GUNPOWDER) {
    powder_res = ITEM_LC_AMMO;
    powder_count = 15;
  } else if ((x == ITEM_GUNPOWDER && y == ITEM_HG_GUNPOWDER_W) ||
             (x == ITEM_HG_GUNPOWDER_W && y == ITEM_GUNPOWDER)) {
    powder_res = ITEM_FLAME_ROUNDS;
    powder_count = 3;
  } else if (x == ITEM_HG_GUNPOWDER_W && y == ITEM_HG_GUNPOWDER_W) {
    powder_res = ITEM_SMG_AMMO;
    powder_count = 50;
  }
  if (powder_res != ITEM_NONE) {
    char buf[160];
    a->id = powder_res;
    a->count = powder_count;
    a->equipped = false;
    a->used = false;
    a->upgraded = false;
    inv_clear_slot(b);
    inv_update_count(g);
    g->items_sel = src;
    snprintf(buf, sizeof(buf), "Made %s.", item_def(powder_res)->name);
    game_toast(g, buf);
    return;
  }
  ItemId craft_res = ITEM_NONE;
  if ((x == ITEM_STATUE_ARM && y == ITEM_RED_BOOK) ||
      (x == ITEM_RED_BOOK && y == ITEM_STATUE_ARM)) {
    craft_res = ITEM_LEFT_ARM_BOOK;
  } else if ((x == ITEM_RED_JEWEL && y == ITEM_BEJEWELED_BOX) ||
             (x == ITEM_BEJEWELED_BOX && y == ITEM_RED_JEWEL)) {
    craft_res = ITEM_STARS_BADGE;
  } else if ((x == ITEM_ELECTRONIC_GADGET && y == ITEM_BATTERY) ||
             (x == ITEM_BATTERY && y == ITEM_ELECTRONIC_GADGET)) {
    craft_res = ITEM_DETONATOR;
  }
  if (craft_res != ITEM_NONE) {
    char buf[160];
    a->id = craft_res;
    a->count = 1;
    a->equipped = false;
    a->used = false;
    a->upgraded = false;
    inv_clear_slot(b);
    inv_update_count(g);
    g->items_sel = src;
    snprintf(buf, sizeof(buf), "Made %s.", item_def(craft_res)->name);
    game_toast(g, buf);
    return;
  }
  if ((x == ITEM_SPEED_LOADER && y == ITEM_SLS60) ||
      (x == ITEM_SLS60 && y == ITEM_SPEED_LOADER)) {
    ItemStack *gun = x == ITEM_SLS60 ? a : b;
    ItemStack *part = x == ITEM_SPEED_LOADER ? a : b;
    gun->upgraded = true;
    inv_clear_slot(part);
    inv_update_count(g);
    g->items_sel = x == ITEM_SLS60 ? src : dst;
    game_toast(g, "Attached Speed Loader to SLS 60.");
    return;
  }
  ItemStack *ammo = NULL;
  ItemStack *gun = NULL;
  if (a->id == ITEM_LC_AMMO && b->id == ITEM_QUICKDRAW) {
    ammo = a;
    gun = b;
  } else if (a->id == ITEM_QUICKDRAW && b->id == ITEM_LC_AMMO) {
    ammo = b;
    gun = a;
  } else if (a->id == ITEM_FLAME_ROUNDS && b->id == ITEM_GM79) {
    ammo = a;
    gun = b;
  } else if (a->id == ITEM_GM79 && b->id == ITEM_FLAME_ROUNDS) {
    ammo = b;
    gun = a;
  } else if (a->id == ITEM_SMG_AMMO && b->id == ITEM_MQ11) {
    ammo = a;
    gun = b;
  } else if (a->id == ITEM_MQ11 && b->id == ITEM_SMG_AMMO) {
    ammo = b;
    gun = a;
  }
  if (ammo && gun) {
    int cap = item_def(gun->id)->capacity;
    int need = gun->count < cap ? cap - gun->count : 0;
    int take = ammo->count < need ? ammo->count : need;
    gun->count += take;
    ammo->count -= take;
    bool src_cleared = false;
    if (ammo->count <= 0) {
      inv_clear_slot(ammo);
      src_cleared = (ammo == a);
    }
    inv_update_count(g);
    if (src_cleared) {
      g->items_sel = dst;
    } else {
      g->items_sel = src;
    }
    const char *reload_msg = "Reloaded Quickdraw Army.";
    if (gun->id == ITEM_GM79) {
      reload_msg = "Reloaded GM 79.";
    } else if (gun->id == ITEM_MQ11) {
      reload_msg = "Reloaded MQ 11.";
    }
    game_toast(g, reload_msg);
  }
}

static void execute_item_action(Game *g, int action) {
  ItemStack *st = &g->inv[g->items_sel];
  if (st->id == ITEM_NONE) {
    g->action_open = false;
    return;
  }
  const ItemDef *d = item_def(st->id);
  char buf[160];
  switch (action) {
    case ACT_USE:
      if (st->id == ITEM_MIXED_HERB || st->id == ITEM_FIRST_AID ||
          st->id == ITEM_GREEN_HERB || st->id == ITEM_MIXED_HERB_GR ||
          st->id == ITEM_MIXED_HERB_GB || st->id == ITEM_MIXED_HERB_GRB) {
        if (st->id == ITEM_MIXED_HERB) {
          game_toast(g, "Used Mixed Herb (R+B). Defense boosted.");
        } else {
          snprintf(buf, sizeof(buf), "Used %s.", d->name);
          game_toast(g, buf);
        }
        if (st->count > 1) {
          st->count--;
        } else {
          inv_clear_slot(st);
        }
        inv_update_count(g);
        g->buff_timer = 120.0f;
        g->action_open = false;
      }
      break;
    case ACT_EQUIP:
      st->equipped = true;
      g->action_open = false;
      snprintf(buf, sizeof(buf), "Equipped %s.", d->name);
      game_toast(g, buf);
      break;
    case ACT_UNEQUIP:
      st->equipped = false;
      g->action_open = false;
      snprintf(buf, sizeof(buf), "Unequipped %s.", d->name);
      game_toast(g, buf);
      break;
    case ACT_EXAMINE:
      g->action_open = false;
      if (st->id == ITEM_SCEPTER) {
        st->id = ITEM_RED_JEWEL;
        st->count = 1;
        st->equipped = false;
        st->used = false;
        st->upgraded = false;
        inv_update_count(g);
        game_toast(g, "Examined Scepter. Obtained Red Jewel.");
      } else if (st->id == ITEM_STARS_BADGE) {
        st->id = ITEM_USB_DONGLE;
        st->count = 1;
        st->equipped = false;
        st->used = false;
        st->upgraded = false;
        inv_update_count(g);
        game_toast(g, "Examined S.T.A.R.S. Badge. Revealed USB Dongle Key.");
      } else if (st->id == ITEM_PORTABLE_SAFE) {
        inv_clear_slot(st);
        inv_update_count(g);
        inv_add_stack(g, ITEM_SPARE_KEY, 1, false, false);
        game_toast(g, "Examined Portable Safe. Obtained Spare Key.");
      } else if (st->id == ITEM_LOVERS_RELIEF) {
        st->id = ITEM_HEART_KEY;
        st->count = 1;
        st->equipped = false;
        st->used = false;
        st->upgraded = false;
        inv_update_count(g);
        game_toast(g, "Examined Lovers Relief. Obtained Heart Key.");
      } else if (st->id == ITEM_TIN_BOX) {
        st->id = ITEM_CAR_KEY;
        st->count = 1;
        st->equipped = false;
        st->used = false;
        st->upgraded = false;
        inv_update_count(g);
        game_toast(g, "Examined Tin Storage Box. Obtained Car Key.");
      } else if (st->id == ITEM_BOXED_ELEC_PART) {
        inv_clear_slot(st);
        inv_update_count(g);
        inv_add_stack(g, ITEM_POWER_PART, 1, false, false);
        game_toast(g, "Examined Boxed Electronic Part. Obtained Electronic Part.");
      } else {
        g->examine_t = 1.8f;
      }
      break;
    case ACT_COMBINE:
      g->combine_mode = true;
      g->combine_src = g->items_sel;
      g->action_open = false;
      break;
    case ACT_DISCARD:
      if (game_item_discardable(st)) {
        g->confirm_discard = true;
        g->discard_choice = 1; /* default No */
      }
      break;
    case ACT_MOVE:
      g->move_mode = true;
      g->move_src = g->items_sel;
      g->action_open = false;
      break;
    default:
      break;
  }
}

static void update_items(Game *g, const Input *in) {
  if (handle_tab_hotkeys(g, in)) {
    return;
  }
  if (g->confirm_discard) {
    if (nav_left(in) || nav_right(in) || nav_up(in) || nav_down(in)) {
      g->discard_choice ^= 1;
    }
    if (k_cancel(in)) {
      g->confirm_discard = false;
      return;
    }
    if (k_confirm(in)) {
      if (g->discard_choice == 0) {
        ItemStack *st = &g->inv[g->items_sel];
        if (st->id != ITEM_NONE && game_item_discardable(st)) {
          char buf[160];
          snprintf(buf, sizeof(buf), "Discarded %s.", item_def(st->id)->name);
          inv_clear_slot(st);
          inv_update_count(g);
          g->action_open = false;
          game_toast(g, buf);
        }
      }
      g->confirm_discard = false;
    }
    return;
  }
  int clicked = items_grid_hit(in);
  if (clicked >= 0) {
    if (clicked < g->inv_capacity) {
      if (g->move_mode) {
        if (clicked == g->move_src) {
          g->items_sel = g->move_src;
          g->move_mode = false;
        } else if (g->move_src >= 0 && g->move_src < g->inv_capacity) {
          ItemStack tmp = g->inv[g->move_src];
          g->inv[g->move_src] = g->inv[clicked];
          g->inv[clicked] = tmp;
          g->items_sel = clicked;
          g->move_mode = false;
          inv_update_count(g);
        }
      } else {
        g->items_sel = clicked;
        g->action_open = false;
        g->action_sel = 0;
      }
    }
    return;
  }
  if (g->move_mode) {
    if (k_cancel(in)) {
      g->move_mode = false;
      g->items_sel = g->move_src;
      return;
    }
    grid_nav(&g->items_sel, in, g->inv_capacity);
    if (k_confirm(in)) {
      if (g->items_sel == g->move_src) {
        g->move_mode = false;
      } else if (g->items_sel >= 0 &&
                 g->items_sel < g->inv_capacity) {
        ItemStack tmp = g->inv[g->move_src];
        g->inv[g->move_src] = g->inv[g->items_sel];
        g->inv[g->items_sel] = tmp;
        g->move_mode = false;
        inv_update_count(g);
      }
    }
    return;
  }
  if (kp(in, SAPP_KEYCODE_M) && !g->action_open && !g->combine_mode &&
      !g->move_mode && !g->confirm_discard &&
      g->inv[g->items_sel].id != ITEM_NONE) {
    g->move_mode = true;
    g->move_src = g->items_sel;
    return;
  }
  if (k_cancel(in)) {
    if (g->combine_mode) {
      g->combine_mode = false;
      g->items_sel = g->combine_src;
    } else if (g->action_open) {
      g->action_open = false;
    } else {
      open_map(g);
    }
    return;
  }
  if (g->combine_mode) {
    grid_nav(&g->items_sel, in, g->inv_capacity);
    if (k_confirm(in)) {
      if (g->items_sel == g->combine_src) {
        game_toast(g, "Select another item to combine.");
      } else if (game_combine_valid(g, g->combine_src, g->items_sel)) {
        do_combine(g, g->combine_src, g->items_sel);
        g->combine_mode = false;
      } else {
        game_toast(g, "Cannot combine these items.");
      }
    }
    return;
  }
  if (g->action_open) {
    int acts[7];
    int nact = game_item_actions(&g->inv[g->items_sel], acts);
    if (nact == 0) {
      g->action_open = false;
      return;
    }
    if (nav_up(in)) {
      g->action_sel = (g->action_sel + nact - 1) % nact;
    }
    if (nav_down(in)) {
      g->action_sel = (g->action_sel + 1) % nact;
    }
    if (g->action_sel >= nact) {
      g->action_sel = 0;
    }
    if (k_confirm(in)) {
      execute_item_action(g, acts[g->action_sel]);
    }
    return;
  }
  grid_nav(&g->items_sel, in, g->inv_capacity);
  if (k_confirm(in) && g->inv[g->items_sel].id != ITEM_NONE) {
    g->action_open = true;
    g->action_sel = 0;
  }
}
static int build_file_list(const Game *g, int *list) {
  int n = 0;
  int nfiles = world_file_def_count(&g->world);
  for (int i = 0; i < nfiles && n < MAX_WORLD_FILES; i++) {
    if (g->file_acquired[i]) {
      list[n++] = i;
    }
  }
  return n;
}

static void update_files(Game *g, const Input *in) {
  if (handle_tab_hotkeys(g, in)) {
    return;
  }
  int list[MAX_WORLD_FILES];
  int n = build_file_list(g, list);
  if (n == 0) {
    if (kp(in, SAPP_KEYCODE_ESCAPE)) {
      open_map(g);
    }
    return;
  }
  int pos = 0;
  for (int i = 0; i < n; i++) {
    if (list[i] == g->files_sel) {
      pos = i;
      break;
    }
  }
  g->files_sel = list[pos];
  int newpos = pos;
  if (nav_up(in)) {
    newpos = (pos + n - 1) % n;
  }
  if (nav_down(in)) {
    newpos = (pos + 1) % n;
  }
  if (newpos != pos) {
    g->file_unread[g->files_sel] = false;
    g->files_sel = list[newpos];
    g->files_page = 0;
  }
  if (kp(in, SAPP_KEYCODE_ESCAPE)) {
    g->file_unread[g->files_sel] = false;
    open_map(g);
    return;
  }
  int pages = ui_file_page_count(&g->world, g->files_sel);
  if (pages < 1) pages = 1;
  if (nav_left(in) || kp(in, SAPP_KEYCODE_PAGE_UP)) {
    if (g->files_page > 0) g->files_page--;
  }
  if (nav_right(in) || kp(in, SAPP_KEYCODE_PAGE_DOWN)) {
    if (g->files_page < pages - 1) g->files_page++;
  }
  if (g->files_page > pages - 1) g->files_page = pages - 1;
  if (g->files_page < 0) g->files_page = 0;
}

static void update_itembox(Game *g, const Input *in) {
  if (k_cancel(in)) {
    open_map(g);
    return;
  }
  if (kp(in, SAPP_KEYCODE_TAB)) {
    g->box_side ^= 1;
    box_clamp(g);
    return;
  }
  if (g->box_side == 1) {
    /* Box table is on the left: Right returns to the inventory grid. */
    if (nav_right(in)) {
      g->box_side = 0;
      g->box_sel_inv &= ~3; /* column 0 of the same row */
      box_clamp(g);
      return;
    }
  } else {
    if (nav_left(in)) {
      if (g->box_sel_inv % 4 > 0) {
        g->box_sel_inv -= 1;
      } else {
        g->box_side = 1;
        box_clamp(g);
        return;
      }
    }
    if (nav_right(in)) {
      if (g->box_sel_inv % 4 < 3) {
        g->box_sel_inv += 1;
      }
    }
  }
  if (nav_up(in)) {
    if (g->box_side == 0) {
      int row = g->box_sel_inv / 4;
      int col = g->box_sel_inv % 4;
      row = (row + 2) % 3;
      g->box_sel_inv = row * 4 + col;
    } else if (g->box_count > 0) {
      g->box_sel_row = (g->box_sel_row + g->box_count - 1) % g->box_count;
    }
    box_clamp(g);
  }
  if (nav_down(in)) {
    if (g->box_side == 0) {
      int row = g->box_sel_inv / 4;
      int col = g->box_sel_inv % 4;
      row = (row + 1) % 3;
      g->box_sel_inv = row * 4 + col;
    } else if (g->box_count > 0) {
      g->box_sel_row = (g->box_sel_row + 1) % g->box_count;
    }
    box_clamp(g);
  }
  if (k_confirm(in)) {
    char buf[160];
    if (g->box_side == 0) {
      ItemStack *st = &g->inv[g->box_sel_inv];
      if (st->id == ITEM_NONE) {
        return;
      }
      if (g->box_count >= ITEM_BOX_MAX) {
        game_toast(g, "Item Box is full.");
        return;
      }
      ItemId id = st->id;
      int count = st->count;
      bool used = st->used;
      bool upgraded = st->upgraded;
      snprintf(buf, sizeof(buf), "Stored %s.", item_def(id)->name);
      inv_clear_slot(st);
      inv_update_count(g);
      box_add_entry(g, id, count, used, upgraded);
      game_toast(g, buf);
    } else {
      if (g->box_count <= 0 || g->box_sel_row < 0 || g->box_sel_row >= g->box_count) {
        return;
      }
      ItemStack *e = &g->box[g->box_sel_row];
      ItemId id = e->id;
      int count = e->count;
      bool used = e->used;
      bool upgraded = e->upgraded;
      int slot = inv_add_stack(g, id, count, used, false);
      if (slot < 0) {
        game_toast(g, "Inventory is full.");
        return;
      }
      g->inv[slot].upgraded = upgraded;
      snprintf(buf, sizeof(buf), "Took out %s.", item_def(id)->name);
      box_remove_entry(g, g->box_sel_row);
      box_clamp(g);
      game_toast(g, buf);
    }
  }
}

static void update_useitem(Game *g, const Input *in) {
  if (k_cancel(in)) {
    open_map(g);
    return;
  }
  grid_nav(&g->use_sel, in, g->inv_capacity);
  if (!k_confirm(in)) {
    return;
  }
  if (apply_use_item(g, g->use_ctx, g->use_sel)) {
    return;
  }
  game_toast(g, "You can't use that here.");
}

static void update_pickup(Game *g, const Input *in) {
  if (k_cancel(in)) {
    open_map(g);
    return;
  }
  if (!k_confirm(in)) {
    return;
  }
  if (g->pickup_item < 0 || g->pickup_item >= g->world.item_count) {
    open_map(g);
    return;
  }
  WorldItem *it = &g->world.items[g->pickup_item];
  if (it->collected) {
    open_map(g);
    return;
  }
  int slot = inv_add_stack(g, it->item, it->count, false, false);
  if (slot < 0) {
    game_toast(g, "Inventory is full.");
    return;
  }
  it->collected = true;
  open_map(g);
}

static void update_dial(Game *g, const Input *in) {
  if (k_cancel(in)) {
    open_map(g);
    return;
  }
  if (nav_left(in)) {
    g->dial_sel = (g->dial_sel + 2) % 3;
  }
  if (nav_right(in)) {
    g->dial_sel = (g->dial_sel + 1) % 3;
  }
  int delta = 0;
  if (nav_up(in)) delta = 1;
  if (nav_down(in)) delta = -1;
  if (delta != 0) {
    int v = g->dial_letters[g->dial_sel] - 'A';
    v = (v + delta + 26) % 26;
    g->dial_letters[g->dial_sel] = (char)('A' + v);
  }
  if (k_confirm(in)) {
    if (g->active_puzzle < 0 ||
        g->active_puzzle >= g->world.puzzle_count) {
      open_map(g);
      return;
    }
    PuzzleSpot *p = &g->world.puzzles[g->active_puzzle];
    if (strncmp(g->dial_letters, p->code, 3) == 0) {
      complete_puzzle(g, g->active_puzzle);
    } else {
      game_toast(g, "Wrong combination.");
    }
  }
}

static void update_safe(Game *g, const Input *in) {
  if (k_cancel(in)) {
    open_map(g);
    return;
  }
  if (kp(in, SAPP_KEYCODE_A) || kp(in, SAPP_KEYCODE_LEFT)) {
    g->safe_dial = (g->safe_dial + 1) % 16;
    g->safe_last_dir = -1;
  }
  if (kp(in, SAPP_KEYCODE_D) || kp(in, SAPP_KEYCODE_RIGHT)) {
    g->safe_dial = (g->safe_dial + 15) % 16;
    g->safe_last_dir = 1;
  }
  if (k_confirm(in)) {
    if (g->active_puzzle < 0 ||
        g->active_puzzle >= g->world.puzzle_count) {
      open_map(g);
      return;
    }
    PuzzleSpot *p = &g->world.puzzles[g->active_puzzle];
    int step = p->steps[g->safe_step];
    int want_dir = step < 0 ? -1 : 1;
    int want_num = step < 0 ? -step : step;
    if (g->safe_last_dir == want_dir && g->safe_dial == want_num) {
      g->safe_step++;
      if (g->safe_step >= 3) {
        complete_puzzle(g, g->active_puzzle);
      } else {
        g->safe_last_dir = 0;
      }
    } else {
      game_toast(g, "Wrong combination.");
      g->safe_step = 0;
      g->safe_last_dir = 0;
    }
  }
}

static void update_save(Game *g, const Input *in) {
  if (g->overwrite_modal) {
    if (nav_left(in) || nav_right(in) || nav_up(in) || nav_down(in)) {
      g->overwrite_choice ^= 1;
    }
    if (k_cancel(in)) {
      g->overwrite_modal = false;
      return;
    }
    if (k_confirm(in)) {
      int choice = g->overwrite_choice;
      int slot = g->save_sel;
      g->overwrite_modal = false;
      if (choice == 0) {
        do_save(g, slot);
      }
    }
    return;
  }
  if (k_cancel(in)) {
    open_map(g);
    return;
  }
  if (nav_up(in)) {
    g->save_sel = (g->save_sel + SAVE_SLOTS - 1) % SAVE_SLOTS;
  }
  if (nav_down(in)) {
    g->save_sel = (g->save_sel + 1) % SAVE_SLOTS;
  }
  if (k_confirm(in)) {
    if (g->saves[g->save_sel].occupied) {
      g->overwrite_modal = true;
      g->overwrite_choice = 1; /* default No */
    } else {
      do_save(g, g->save_sel);
    }
  }
}

static void open_load(Game *g) {
  saves_load(g);
  g->screen = SCR_LOAD;
  g->active_tab = -1;
  g->ui_fade = 0.0f;
  clear_transient(g);
  int sel = 0;
  for (int i = 0; i < SAVE_SLOTS; i++) {
    if (g->saves[i].occupied) {
      sel = i;
      break;
    }
  }
  g->save_sel = sel;
  g->overwrite_modal = false;
  g->overwrite_choice = 0;
}

static void update_load(Game *g, const Input *in) {
  if (g->overwrite_modal) {
    if (nav_left(in) || nav_right(in) || nav_up(in) || nav_down(in)) {
      g->overwrite_choice ^= 1;
    }
    if (k_cancel(in)) {
      g->overwrite_modal = false;
      return;
    }
    if (k_confirm(in)) {
      int choice = g->overwrite_choice;
      int slot = g->save_sel;
      g->overwrite_modal = false;
      if (choice == 0) {
        do_load(g, slot);
      }
    }
    return;
  }
  if (k_cancel(in)) {
    g->screen = SCR_PAUSE;
    g->active_tab = -1;
    g->ui_fade = 0.0f;
    clear_transient(g);
    return;
  }
  if (nav_up(in)) {
    g->save_sel = (g->save_sel + SAVE_SLOTS - 1) % SAVE_SLOTS;
  }
  if (nav_down(in)) {
    g->save_sel = (g->save_sel + 1) % SAVE_SLOTS;
  }
  if (k_confirm(in)) {
    if (g->saves[g->save_sel].occupied) {
      g->overwrite_modal = true;
      g->overwrite_choice = 0;
    } else {
      game_toast(g, "No save data in this slot.");
    }
  }
}

static void update_pause(Game *g, const Input *in) {
  if (kp(in, SAPP_KEYCODE_ESCAPE)) {
    open_map(g);
    return;
  }
  if (nav_up(in)) {
    g->pause_sel = (g->pause_sel + 2) % 3;
  }
  if (nav_down(in)) {
    g->pause_sel = (g->pause_sel + 1) % 3;
  }
  if (k_confirm(in)) {
    if (g->pause_sel == 0) {
      open_map(g);
    } else if (g->pause_sel == 1) {
      open_load(g);
    } else {
      g->request_quit = true;
    }
  }
}

static void update_complete(Game *g, const Input *in) {
  if (kp(in, SAPP_KEYCODE_ESCAPE)) {
    g->request_quit = true;
    return;
  }
  if (kp(in, SAPP_KEYCODE_ENTER) || kp(in, SAPP_KEYCODE_KP_ENTER) ||
      kp(in, SAPP_KEYCODE_R)) {
    game_init(g);
  }
}

/* ------------------------------------------------------------------ */
/* Init / main update                                                  */
/* ------------------------------------------------------------------ */

void game_init(Game *g) {
  memset(g, 0, sizeof(*g));
  r_map_invalidate_floors();
  world_init(&g->world);
  g->screen = SCR_MAP;
  g->active_tab = 0;
  g->ui_fade = 1.0f;

  g->px = g->world.start_x;
  g->py = g->world.start_y;
  g->facing = g->world.start_angle;
  g->player_floor = g->world.start_floor;
  g->view_floor = g->world.start_floor;
  g->floor_discovered[g->player_floor] = true;
  g->run_latched = false;
  g->was_moving = false;
  g->turning_in_place = false;
  g->current_room =
      world_room_at(&g->world, g->player_floor, g->px, g->py);
  for (int i = 0; i < g->world.room_count; i++) {
    if (g->world.rooms[i].initially_revealed) {
      reveal_room_and_section(g, i, true);
    }
  }
  if (g->current_room >= 0 && g->current_room < g->world.room_count) {
    reveal_room_and_section(g, g->current_room, true);
  }
  g->zoom = DEFAULT_ZOOM;
  g->zoom_target = DEFAULT_ZOOM;
  g->cam_x = g->px;
  g->cam_y = g->py;
  g->pan_x = 0.0f;
  g->pan_y = 0.0f;
  g->grid_off_x = 0.0f;
  g->grid_off_y = 0.0f;
  {
    float lw = 1920.0f, lh = 1080.0f;
    map_logical_size(&lw, &lh);
    g->cursor_on_player = true;
    g->pointer_warp_requested = true;
    g->cursor_x = lw * 0.5f;
    g->cursor_y = lh * 0.5f;
    g->cursor_idle_t = 0.0f;
    g->cursor_alpha = 1.0f;
  }

  for (int i = 0; i < INV_SLOTS; i++) {
    inv_clear_slot(&g->inv[i]);
  }
  for (int i = 0; i < ITEM_BOX_MAX; i++) {
    inv_clear_slot(&g->box[i]);
  }
  g->inv[0].id = ITEM_SLS60;
  g->inv[0].count = 5;
  g->inv[0].equipped = true;
  g->inv_capacity = 8;
  g->inv_count = 1;
  g->box[0].id = ITEM_SAMURAI_EDGE;
  g->box[0].count = 0;
  g->box_count = 1;
  g->buff_timer = 0.0f;

  memset(g->file_acquired, 0, sizeof(g->file_acquired));
  memset(g->file_unread, 0, sizeof(g->file_unread));
  if (!g->world.is_custom && world_file_def_count(&g->world) > 0) {
    g->file_acquired[0] = true;
    g->file_unread[0] = true;
  }
  g->files_sel = 0;
  g->files_page = 0;

  saves_load(g);

  g->items_sel = 0;
  g->action_open = false;
  g->action_sel = 0;
  g->combine_mode = false;
  g->combine_src = 0;
  g->move_mode = false;
  g->move_src = -1;
  g->confirm_discard = false;
  g->discard_choice = 1;
  g->examine_t = 0.0f;
  g->box_side = 0;
  g->box_sel_inv = 0;
  g->box_sel_row = 0;
  g->box_scroll = 0;
  g->use_ctx = 0;
  g->use_sel = 0;
  g->pickup_item = -1;
  g->active_puzzle = -1;
  g->dial_letters[0] = 'A';
  g->dial_letters[1] = 'A';
  g->dial_letters[2] = 'A';
  g->dial_sel = 0;
  g->safe_dial = 0;
  g->safe_step = 0;
  g->safe_last_dir = 0;
  g->boards_used = 0;
  g->puzzles_solved = 0;
  g->save_sel = 0;
  g->overwrite_modal = false;
  g->overwrite_choice = 1;
  g->save_banner_t = 0.0f;
  g->pause_sel = 0;
  g->toast_t = 0.0f;
  g->toast[0] = '\0';
  g->near_kind = NEAR_NONE;
  g->near_index = -1;
  g->near_action[0] = '\0';
  g->floor_flash_t = 0.0f;
  g->floor_flash_from = g->world.start_floor;
  g->floor_flash_to = g->world.start_floor;
  g->request_quit = false;

  update_rooms(g, 0.0f);
  update_doors(g);
  compute_near(g);
}

void game_update(Game *g, const Input *in, float dt) {
  if (dt < 0.0f) dt = 0.0f;
  if (dt > 0.05f) dt = 0.05f;
  g->time += dt;
  if (g->screen != SCR_PAUSE && g->screen != SCR_COMPLETE) {
    g->playtime += dt;
  }
  if (g->toast_t > 0.0f) {
    g->toast_t -= dt;
    if (g->toast_t < 0.0f) g->toast_t = 0.0f;
  }
  if (g->save_banner_t > 0.0f) {
    g->save_banner_t -= dt;
    if (g->save_banner_t < 0.0f) g->save_banner_t = 0.0f;
  }
  if (g->examine_t > 0.0f) {
    g->examine_t -= dt;
    if (g->examine_t < 0.0f) g->examine_t = 0.0f;
  }
  if (g->floor_flash_t > 0.0f) {
    g->floor_flash_t -= dt / FLOOR_FLASH_SECONDS;
    if (g->floor_flash_t < 0.0f) g->floor_flash_t = 0.0f;
  }
  if (g->buff_timer > 0.0f) {
    g->buff_timer -= dt;
    if (g->buff_timer < 0.0f) g->buff_timer = 0.0f;
  }
  g->ui_fade += dt / 0.16f;
  if (g->ui_fade > 1.0f) {
    g->ui_fade = 1.0f;
  }

  update_doors(g);

  switch (g->screen) {
    case SCR_MAP:
      update_map(g, in, dt);
      break;
    case SCR_ITEMS:
      update_items(g, in);
      break;
    case SCR_FILES:
      update_files(g, in);
      break;
    case SCR_ITEMBOX:
      update_itembox(g, in);
      break;
    case SCR_USEITEM:
      update_useitem(g, in);
      break;
    case SCR_PICKUP:
      update_pickup(g, in);
      break;
    case SCR_SAVE:
      update_save(g, in);
      break;
    case SCR_PAUSE:
      update_pause(g, in);
      break;
    case SCR_DIAL:
      update_dial(g, in);
      break;
    case SCR_SAFE:
      update_safe(g, in);
      break;
    case SCR_LOAD:
      update_load(g, in);
      break;
    case SCR_COMPLETE:
      update_complete(g, in);
      break;
    default:
      break;
  }

  if (g->screen != SCR_MAP) {
    g->run_latched = false;
    g->was_moving = false;
    g->turning_in_place = false;
  }
  update_doors(g);
  update_rooms(g, dt);
  update_camera(g, dt);
  update_map_pointer(g, in, dt);
  compute_near(g);
}

void game_set_zoom(Game *g, float zoom) {
  g->zoom_target = ir_clampf(zoom, MIN_ZOOM, MAX_ZOOM);
  g->zoom = g->zoom_target;
}
