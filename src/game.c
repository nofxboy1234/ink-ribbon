#include "game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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

#define REVEAL_SECONDS 0.48f
#define SAVE_FILE "saves.dat"
#define FLOOR_FLASH_SECONDS 0.9f

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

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
    for (int i = 0; i < INV_SLOTS; i++) {
      if (g->inv[i].id == id) {
        return i;
      }
    }
  }
  for (int i = 0; i < INV_SLOTS; i++) {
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
    for (int i = 0; i < INV_SLOTS; i++) {
      if (g->inv[i].id == id) {
        g->inv[i].count += count;
        inv_update_count(g);
        return i;
      }
    }
  }
  for (int i = 0; i < INV_SLOTS; i++) {
    if (g->inv[i].id == ITEM_NONE) {
      g->inv[i].id = id;
      g->inv[i].count = count;
      g->inv[i].equipped = equipped;
      g->inv[i].used = used;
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
         st->id == ITEM_MIXED_HERB;
}

int game_item_actions(const ItemStack *st, int actions[6]) {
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
  if ((a->id == ITEM_RED_HERB && b->id == ITEM_BLUE_HERB) ||
      (a->id == ITEM_BLUE_HERB && b->id == ITEM_RED_HERB)) {
    return true;
  }
  int cap = item_def(ITEM_QUICKDRAW)->capacity;
  if (a->id == ITEM_LC_AMMO && b->id == ITEM_QUICKDRAW) {
    return a->count > 0 && b->count < cap;
  }
  if (a->id == ITEM_QUICKDRAW && b->id == ITEM_LC_AMMO) {
    return b->count > 0 && a->count < cap;
  }
  return false;
}

/* ------------------------------------------------------------------ */
/* Save data persistence                                               */
/* ------------------------------------------------------------------ */

static void saves_load(Game *g) {
  memset(g->saves, 0, sizeof(g->saves));
  FILE *f = fopen(SAVE_FILE, "r");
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
  FILE *f = fopen(SAVE_FILE, "w");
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
  snprintf(s->story, sizeof(s->story), "%s", "Claire [2nd]");
  snprintf(s->mode, sizeof(s->mode), "%s", "HARDCORE");
  snprintf(s->area, sizeof(s->area), "%s", "Police Station / Break Room");
  snprintf(s->objective, sizeof(s->objective), "%s", "Investigate the police station");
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
  g->save_banner_t = 2.6f;
}

/* ------------------------------------------------------------------ */
/* Item box helpers                                                    */
/* ------------------------------------------------------------------ */

static void box_add_entry(Game *g, ItemId id, int count, bool used) {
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

/* ------------------------------------------------------------------ */
/* Screen transitions                                                  */
/* ------------------------------------------------------------------ */

static void clear_transient(Game *g) {
  g->action_open = false;
  g->action_sel = 0;
  g->combine_mode = false;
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
  int nfiles = file_def_count();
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

static void open_use_item(Game *g, int ctx, ItemId required_hint) {
  g->screen = SCR_USEITEM;
  g->active_tab = -1;
  g->ui_fade = 0.0f;
  clear_transient(g);
  g->use_ctx = ctx;
  int slot = required_hint != ITEM_NONE ? game_find_item_slot(g, required_hint) : -1;
  g->use_sel = slot >= 0 ? slot : first_occupied_inv(g);
}

/* ------------------------------------------------------------------ */
/* World state updates                                                 */
/* ------------------------------------------------------------------ */

static void update_doors(Game *g, float dt) {
  for (int i = 0; i < DOOR_COUNT; i++) {
    Door *d = &g->world.doors[i];
    if (d->anim > 0.0f) {
      d->anim -= dt * 2.2f;
      if (d->anim < 0.0f) d->anim = 0.0f;
    }
    if (d->state == DOOR_UNKNOWN && d->reveal_radius > 0.0f &&
        d->floor == g->player_floor) {
      bool in_adj_room = (g->current_room == d->room_a) ||
                         (d->room_b >= 0 && g->current_room == d->room_b);
      if (in_adj_room) {
        float dx = g->px - d->x;
        float dy = g->py - d->y;
        if (dx * dx + dy * dy <= d->reveal_radius * d->reveal_radius) {
          d->state = d->auto_unlock ? DOOR_UNLOCKED : DOOR_LOCKED;
          d->anim = 1.0f;
        }
      }
    }
    d->passable = (d->state == DOOR_UNLOCKED && d->has_gap);
  }
}

static void update_rooms(Game *g, float dt) {
  int room = world_room_at(&g->world, g->player_floor, g->px, g->py);
  g->current_room = room;
  if (room >= 0) {
    Room *r = &g->world.rooms[room];
    if (!r->revealed) {
      r->revealed = true;
      r->reveal = 0.0f;
    }
    if (r->floor == FLOOR_B1) {
      g->b1_discovered = true;
    }
  }
  for (int i = 0; i < ROOM_COUNT; i++) {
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
    float target = world_room_uncollected(&g->world, i) > 0 ? 1.0f : 0.0f;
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

  for (int i = 0; i < WORLD_ITEM_COUNT; i++) {
    WorldItem *it = &g->world.items[i];
    if (it->collected || it->floor != f) {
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
  for (int i = 0; i < WORLD_FILE_COUNT; i++) {
    WorldFile *wf = &g->world.world_files[i];
    if (wf->collected || wf->floor != f) {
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
      const FileDef *fd = file_def(wf->file_id);
      snprintf(g->near_action, sizeof(g->near_action), "Pick up %s",
               fd ? fd->title : "file");
    }
  }
  for (int i = 0; i < FACILITY_COUNT; i++) {
    Facility *fac = &g->world.facilities[i];
    if (fac->floor != f) {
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
  for (int i = 0; i < DOOR_COUNT; i++) {
    Door *d = &g->world.doors[i];
    if (d->floor != f || d->state != DOOR_LOCKED) {
      continue;
    }
    const Room *ra = &g->world.rooms[d->room_a];
    if (!ra->revealed || ra->reveal < 0.35f) {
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
      snprintf(g->near_action, sizeof(g->near_action), "%s",
               d->id == 10 ? "Chained Door" : "Locked Door");
    }
  }
}

/* ------------------------------------------------------------------ */
/* Map actions                                                         */
/* ------------------------------------------------------------------ */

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
  if (to == FLOOR_B1) {
    g->b1_discovered = true;
  }
}

static bool in_band(float v, float a, float b) {
  return v >= a - 0.05f && v <= b + 0.05f;
}

static void check_stairs(Game *g, float prev_x, float new_x, float dir_x) {
  float y = g->py;
  if (g->player_floor == FLOOR_1F) {
    if (in_band(y, 320.0f, 340.0f)) {
      if (dir_x > 0.15f && prev_x < 242.0f && new_x >= 242.0f) {
        teleport_player(g, FLOOR_B1, 224.0f, y);
        return;
      }
      if (dir_x < -0.15f && prev_x > 370.0f && new_x <= 370.0f) {
        teleport_player(g, FLOOR_B1, 392.0f, y);
        return;
      }
    } else if (in_band(y, 21.0f, 36.0f)) {
      if (dir_x < -0.15f && prev_x > 599.0f && new_x <= 599.0f) {
        teleport_player(g, FLOOR_B1, 620.0f, ir_clampf(y, 24.6f, 32.4f));
        return;
      }
    }
  } else {
    if (in_band(y, 320.0f, 340.0f)) {
      if (prev_x > 216.0f && new_x <= 216.0f) {
        teleport_player(g, FLOOR_1F, 232.0f, y);
        return;
      }
      if (prev_x < 400.0f && new_x >= 400.0f) {
        teleport_player(g, FLOOR_1F, 378.0f, y);
        return;
      }
    } else if (in_band(y, 21.0f, 36.0f)) {
      if (prev_x < 635.0f && new_x >= 635.0f) {
        teleport_player(g, FLOOR_1F, 614.0f, ir_clampf(y, 24.6f, 32.4f));
        return;
      }
    }
  }
}

static void do_map_interact(Game *g) {
  if (g->near_kind == NEAR_ITEM) {
    int wi = g->near_index;
    if (wi < 0 || wi >= WORLD_ITEM_COUNT) {
      return;
    }
    WorldItem *it = &g->world.items[wi];
    if (it->collected) {
      return;
    }
    int slot = inv_add_stack(g, it->item, it->count, false, false);
    if (slot < 0) {
      game_toast(g, "Inventory is full.");
      return;
    }
    it->collected = true;
    g->near_kind = NEAR_NONE;
    char buf[160];
    snprintf(buf, sizeof(buf), "Obtained %s.", item_def(it->item)->name);
    game_toast(g, buf);
    return;
  }
  if (g->near_kind == NEAR_FILE) {
    int wi = g->near_index;
    if (wi < 0 || wi >= WORLD_FILE_COUNT) {
      return;
    }
    WorldFile *wf = &g->world.world_files[wi];
    if (wf->collected) {
      return;
    }
    wf->collected = true;
    int fid = wf->file_id;
    const char *title = "file";
    if (fid >= 0 && fid < MAX_WORLD_FILES) {
      if (!g->file_acquired[fid]) {
        g->file_unread[fid] = true;
      }
      g->file_acquired[fid] = true;
      g->files_sel = fid;
      const FileDef *fd = file_def(fid);
      if (fd) {
        title = fd->title;
      }
    }
    g->near_kind = NEAR_NONE;
    char buf[160];
    snprintf(buf, sizeof(buf), "Obtained %s.", title);
    game_toast(g, buf);
    return;
  }
  if (g->near_kind == NEAR_FACILITY) {
    Facility *fac = &g->world.facilities[g->near_index];
    if (fac->type == FAC_ITEMBOX) {
      open_item_box(g);
    } else {
      open_use_item(g, USE_TYPEWRITER, ITEM_INK_RIBBON);
    }
    return;
  }
  if (g->near_kind == NEAR_DOOR) {
    Door *d = &g->world.doors[g->near_index];
    if (d->state != DOOR_LOCKED) {
      return;
    }
    if (d->required_item != ITEM_NONE) {
      if (d->id == 2) {
        open_use_item(g, USE_DOOR2, ITEM_COURTYARD_KEY);
      } else {
        open_use_item(g, USE_DOOR10, ITEM_CUTTING_TOOL);
      }
    } else {
      game_toast(g, "It's locked.");
    }
  }
}

/* ------------------------------------------------------------------ */
/* Screen input handlers                                               */
/* ------------------------------------------------------------------ */

static void grid_nav(int *sel, const Input *in) {
  int col = (*sel) % 4;
  int row = (*sel) / 4;
  if (row < 0 || row > 1) row = 0;
  if (nav_left(in)) col = (col + 3) % 4;
  if (nav_right(in)) col = (col + 1) % 4;
  if (nav_up(in) || nav_down(in)) row ^= 1;
  *sel = row * 4 + col;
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
  for (int i = 0; i < DOOR_COUNT; i++) {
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
        check_stairs(g, prev_x, g->px, move_x);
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

  if (g->b1_discovered) {
    static const FloorId floors[] = { FLOOR_1F, FLOOR_B1 };
    const int nfloors = 2;
    int idx = 0;
    for (int i = 0; i < nfloors; i++) {
      if (floors[i] == g->view_floor) {
        idx = i;
        break;
      }
    }
    if (kp(in, SAPP_KEYCODE_LEFT_BRACKET) || kp(in, SAPP_KEYCODE_PAGE_UP)) {
      g->view_floor = floors[(idx + nfloors - 1) % nfloors];
    }
    if (kp(in, SAPP_KEYCODE_RIGHT_BRACKET) || kp(in, SAPP_KEYCODE_PAGE_DOWN)) {
      g->view_floor = floors[(idx + 1) % nfloors];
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

  update_doors(g, 0.0f);
  compute_near(g);
  if (k_confirm(in)) {
    do_map_interact(g);
  }
}

static void do_combine(Game *g, int src, int dst) {
  ItemStack *a = &g->inv[src];
  ItemStack *b = &g->inv[dst];
  if ((a->id == ITEM_RED_HERB && b->id == ITEM_BLUE_HERB) ||
      (a->id == ITEM_BLUE_HERB && b->id == ITEM_RED_HERB)) {
    a->id = ITEM_MIXED_HERB;
    a->count = 1;
    a->equipped = false;
    a->used = false;
    inv_clear_slot(b);
    inv_update_count(g);
    g->items_sel = src;
    game_toast(g, "Made Mixed Herb (R+B).");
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
  }
  if (ammo && gun) {
    int cap = item_def(ITEM_QUICKDRAW)->capacity;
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
    game_toast(g, "Reloaded Quickdraw Army.");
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
      if (st->id == ITEM_MIXED_HERB) {
        inv_clear_slot(st);
        inv_update_count(g);
        g->buff_timer = 120.0f;
        g->action_open = false;
        game_toast(g, "Used Mixed Herb (R+B). Defense boosted.");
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
      g->examine_t = 1.8f;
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
    grid_nav(&g->items_sel, in);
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
    int acts[6];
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
  grid_nav(&g->items_sel, in);
  if (k_confirm(in) && g->inv[g->items_sel].id != ITEM_NONE) {
    g->action_open = true;
    g->action_sel = 0;
  }
}

static int build_file_list(const Game *g, int *list) {
  int n = 0;
  int nfiles = file_def_count();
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
  int pages = ui_file_page_count(g->files_sel);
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
      g->box_sel_inv ^= 4; /* toggle row 0 <-> row 1, same column */
    } else if (g->box_count > 0) {
      g->box_sel_row = (g->box_sel_row + g->box_count - 1) % g->box_count;
    }
    box_clamp(g);
  }
  if (nav_down(in)) {
    if (g->box_side == 0) {
      g->box_sel_inv ^= 4;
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
      snprintf(buf, sizeof(buf), "Stored %s.", item_def(id)->name);
      inv_clear_slot(st);
      inv_update_count(g);
      box_add_entry(g, id, count, used);
      game_toast(g, buf);
    } else {
      if (g->box_count <= 0 || g->box_sel_row < 0 || g->box_sel_row >= g->box_count) {
        return;
      }
      ItemStack *e = &g->box[g->box_sel_row];
      ItemId id = e->id;
      int count = e->count;
      bool used = e->used;
      int slot = inv_add_stack(g, id, count, used, false);
      if (slot < 0) {
        game_toast(g, "Inventory is full.");
        return;
      }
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
  grid_nav(&g->use_sel, in);
  if (!k_confirm(in)) {
    return;
  }
  ItemStack *st = &g->inv[g->use_sel];
  if (st->id == ITEM_NONE) {
    return;
  }
  if (g->use_ctx == USE_DOOR2 && st->id == ITEM_COURTYARD_KEY) {
    st->used = true;
    Door *d = &g->world.doors[2];
    d->state = DOOR_UNLOCKED;
    d->passable = true;
    d->anim = 1.0f;
    game_toast(g, "Unlocked the courtyard gate.");
    open_map(g);
    return;
  }
  if (g->use_ctx == USE_DOOR10 && st->id == ITEM_CUTTING_TOOL) {
    Door *d = &g->world.doors[10];
    d->state = DOOR_UNLOCKED;
    d->passable = true;
    d->anim = 1.0f;
    game_toast(g, "Cut the chain.");
    open_map(g);
    return;
  }
  if (g->use_ctx == USE_TYPEWRITER && st->id == ITEM_INK_RIBBON) {
    g->save_sel = 0;
    g->overwrite_modal = false;
    g->overwrite_choice = 1;
    g->save_banner_t = 0.0f;
    g->screen = SCR_SAVE;
    g->active_tab = -1;
    g->ui_fade = 0.0f;
    clear_transient(g);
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
  if (g->pickup_item < 0 || g->pickup_item >= WORLD_ITEM_COUNT) {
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
  char buf[160];
  snprintf(buf, sizeof(buf), "Obtained %s.", item_def(it->item)->name);
  open_map(g);
  game_toast(g, buf);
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

static void update_pause(Game *g, const Input *in) {
  if (kp(in, SAPP_KEYCODE_ESCAPE)) {
    open_map(g);
    return;
  }
  if (nav_up(in) || nav_down(in) || nav_left(in) || nav_right(in)) {
    g->pause_sel ^= 1;
  }
  if (k_confirm(in)) {
    if (g->pause_sel == 0) {
      open_map(g);
    } else {
      g->request_quit = true;
    }
  }
}

/* ------------------------------------------------------------------ */
/* Init / main update                                                  */
/* ------------------------------------------------------------------ */

void game_init(Game *g) {
  memset(g, 0, sizeof(*g));
  world_init(&g->world);
  g->screen = SCR_MAP;
  g->active_tab = 0;
  g->ui_fade = 1.0f;

  g->px = 22.0f;
  g->py = 336.0f;
  g->facing = 0.0f;
  g->player_floor = FLOOR_1F;
  g->view_floor = FLOOR_1F;
  g->b1_discovered = false;
  g->run_latched = false;
  g->was_moving = false;
  g->turning_in_place = false;
  g->current_room = 0;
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
  g->inv_count = 1;
  g->box[0].id = ITEM_SAMURAI_EDGE;
  g->box[0].count = 0;
  g->box_count = 1;
  g->buff_timer = 0.0f;

  memset(g->file_acquired, 0, sizeof(g->file_acquired));
  memset(g->file_unread, 0, sizeof(g->file_unread));
  g->file_acquired[0] = true;
  g->file_unread[0] = true;
  g->files_sel = 0;
  g->files_page = 0;

  saves_load(g);

  g->items_sel = 0;
  g->action_open = false;
  g->action_sel = 0;
  g->combine_mode = false;
  g->combine_src = 0;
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
  g->floor_flash_from = FLOOR_1F;
  g->floor_flash_to = FLOOR_1F;
  g->request_quit = false;

  update_rooms(g, 0.0f);
  update_doors(g, 0.0f);
  compute_near(g);
}

void game_update(Game *g, const Input *in, float dt) {
  if (dt < 0.0f) dt = 0.0f;
  if (dt > 0.05f) dt = 0.05f;
  g->time += dt;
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

  update_doors(g, dt);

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
    default:
      break;
  }

  if (g->screen != SCR_MAP) {
    g->run_latched = false;
    g->was_moving = false;
    g->turning_in_place = false;
  }
  update_doors(g, 0.0f);
  update_rooms(g, dt);
  update_camera(g, dt);
  update_map_pointer(g, in, dt);
  compute_near(g);
}

void game_set_zoom(Game *g, float zoom) {
  g->zoom_target = ir_clampf(zoom, MIN_ZOOM, MAX_ZOOM);
  g->zoom = g->zoom_target;
}
