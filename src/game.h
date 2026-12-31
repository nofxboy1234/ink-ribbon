#ifndef IR_GAME_H
#define IR_GAME_H

#include <stdbool.h>

#include "sokol_app.h"
#include "world.h"

#define INV_SLOTS 12
#define ITEM_BOX_MAX 128
#define SAVE_SLOTS 8
#define IR_KEY_COUNT 512
#define TOAST_DURATION 2.2f
#define MAP_GRID_SPACING 56.0f

typedef struct Input {
  bool down[IR_KEY_COUNT];
  bool pressed[IR_KEY_COUNT];
  float wheel;
  float mouse_x, mouse_y;
  float mouse_dx, mouse_dy;
  bool mouse_down[3];
  bool mouse_pressed[3];
  bool mouse_released[3];
} Input;

typedef enum Screen {
  SCR_MAP = 0,
  SCR_ITEMS,
  SCR_FILES,
  SCR_ITEMBOX,
  SCR_USEITEM,
  SCR_PICKUP,
  SCR_SAVE,
  SCR_PAUSE,
  SCR_DIAL,
  SCR_SAFE,
  SCR_LOAD,
  SCR_COMPLETE
} Screen;

typedef enum UseCtx {
  USE_DOOR2 = 0,
  USE_DOOR10 = 1,
  USE_TYPEWRITER = 2
} UseCtx;

typedef enum NearKind {
  NEAR_NONE = 0,
  NEAR_ITEM,
  NEAR_FILE,
  NEAR_FACILITY,
  NEAR_DOOR,
  NEAR_WINDOW,
  NEAR_PUZZLE,
  NEAR_PORTAL,
  NEAR_CONTAINER
} NearKind;

typedef enum ItemAction {
  ACT_USE = 0,
  ACT_EQUIP,
  ACT_UNEQUIP,
  ACT_EXAMINE,
  ACT_COMBINE,
  ACT_DISCARD,
  ACT_MOVE
} ItemAction;

typedef struct ItemStack {
  ItemId id;
  int count;
  bool equipped;
  bool used;
  bool upgraded;
} ItemStack;

typedef struct SaveSlot {
  bool occupied;
  int saves_count;
  char story[32];
  char mode[24];
  char area[64];
  char objective[64];
  char date[16];
  char time_str[8];
} SaveSlot;

typedef struct Game {
  World world;
  Screen screen;
  float time;
  float ui_fade;
  bool request_quit;

  /* Player */
  float px, py;
  float facing;
  FloorId player_floor;
  FloorId view_floor;
  bool floor_discovered[FLOOR_COUNT];
  bool run_latched;
  bool was_moving;
  bool turning_in_place;
  int current_room;
  float zoom, zoom_target;
  float cam_x, cam_y;
  float pan_x, pan_y;
  bool cursor_on_player;
  bool pointer_warp_requested;
  float cursor_x, cursor_y;
  float cursor_idle_t;
  float cursor_alpha;
  float grid_off_x, grid_off_y;

  /* Floor transition indicator */
  float floor_flash_t;
  FloorId floor_flash_from;
  FloorId floor_flash_to;

  /* Inventory + item box */
  ItemStack inv[INV_SLOTS];
  int inv_count;
  int inv_capacity;
  ItemStack box[ITEM_BOX_MAX];
  int box_count;
  float buff_timer;
  int boards_used;
  int puzzles_solved;

  /* Files */
  bool file_acquired[MAX_WORLD_FILES];
  bool file_unread[MAX_WORLD_FILES];
  int files_sel;
  int files_page;

  /* Saves */
  SaveSlot saves[SAVE_SLOTS];

  /* UI state */
  int active_tab; /* 0 map, 1 items, 2 files */
  int items_sel;
  bool action_open;
  int action_sel;
  bool combine_mode;
  int combine_src;
  bool move_mode;
  int move_src;
  bool confirm_discard;
  int discard_choice; /* 0 = Yes, 1 = No */
  float examine_t;
  int box_side; /* 0 = inventory/store, 1 = box/take out */
  int box_sel_inv;
  int box_sel_row;
  int box_scroll;
  int use_ctx;
  int use_sel;
  int pickup_item;
  int active_puzzle;
  char dial_letters[3];
  int dial_sel;
  int safe_dial;
  int safe_step;
  int safe_last_dir;
  int save_sel;
  bool overwrite_modal;
  int overwrite_choice; /* 0 = Yes, 1 = No */
  float save_banner_t;
  int pause_sel;
  char toast[160];
  float toast_t;

  /* Proximity callout */
  int near_kind;
  int near_index;
  float near_wx, near_wy;
  char near_action[96];

  /* Progression + playtime */
  float playtime;
  int medallions_placed;
  int elec_parts_placed;
  bool power_panel_seen;
  bool elevator_powered;
  bool fire_extinguished;
  bool bookcase_moved;
  bool garage_gate_open;
  bool game_completed;
} Game;

void game_init(Game *g);
void game_update(Game *g, const Input *in, float dt);
void game_set_zoom(Game *g, float zoom);

int game_item_actions(const ItemStack *st, int actions[7]);
bool game_item_discardable(const ItemStack *st);
const char *game_action_name(int action);
const char *game_action_hint(int action);
int game_find_item_slot(const Game *g, ItemId id);
bool game_combine_valid(const Game *g, int src, int dst);
int game_inv_target_slot(const Game *g, ItemId id, int count);
int game_save_count(const Game *g);
const char *game_objective_text(const Game *g);

#endif
