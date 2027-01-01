#ifndef IR_WORLD_H
#define IR_WORLD_H

#include <stdbool.h>
#include <stdint.h>

#define ROOM_COUNT 77
#define DOOR_COUNT 73
#define WORLD_ITEM_COUNT 137
#define FACILITY_COUNT 11
#define WORLD_FILE_COUNT 15
#define CONTAINER_COUNT 26
#define STAIR_COUNT 36
#define STAIR_LINK_COUNT 28
#define PORTAL_COUNT 14
#define WINDOW_COUNT 6
#define PUZZLE_COUNT 26

#define MAX_FLOOR_WALLS 4096
#define MAX_WORLD_FILES 32

#define MAX_ROOMS        127
#define MAX_DOORS        128
#define MAX_WORLD_ITEMS  256
#define MAX_CONTAINERS   64
#define MAX_FACILITIES   32
#define MAX_STAIRS       64
#define MAX_STAIR_LINKS  64
#define MAX_PORTALS      32
#define MAX_WINDOWS      32
#define MAX_PUZZLES      64
#define MAX_WORLD_LINKS  256

#define PLAYER_START_X 26.18f
#define PLAYER_START_Y 385.45f
#define GARAGE_EXIT_Y  160.00f

#define ROOM_WEST_COURTYARD     0
#define ROOM_PARKING_GARAGE     31
#define ROOM_PRIVATE_COLLECTION 49

#define DOOR_COURTYARD           0
#define DOOR_EAST_OFFICE_CHAIN   4
#define DOOR_EAST_SHUTTER        6
#define DOOR_GUARDROOM           28
#define DOOR_GARAGE_EXIT         29
#define DOOR_ROOF_FIRE           47
#define DOOR_POWER_PANEL_GATE    51
#define DOOR_ARMORY              57
#define DOOR_STEAM_BARRIER       60
#define DOOR_C4_MAIDEN           64
#define DOOR_LIBRARY_BRIDGE      65

static inline float ir_clampf(float v, float a, float b) {
  return v < a ? a : (v > b ? b : v);
}

static inline float ir_minf(float a, float b) { return a < b ? a : b; }
static inline float ir_maxf(float a, float b) { return a > b ? a : b; }

static inline float ir_lerpf(float a, float b, float t) {
  return a + (b - a) * t;
}

static inline float ir_smoothstep(float e0, float e1, float x) {
  float t = ir_clampf((x - e0) / (e1 - e0), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

typedef enum AreaId {
  AREA_RPD = 0,
  AREA_UNDERGROUND = 1,
  AREA_COUNT = 2
} AreaId;

typedef enum FloorId {
  FLOOR_B1 = 0,
  FLOOR_1F = 1,
  FLOOR_2F = 2,
  FLOOR_3F = 3,
  FLOOR_4F = 4,
  FLOOR_UG_LOWER = 5,
  FLOOR_UG_MIDDLE = 6,
  FLOOR_UG_UPPER = 7,
  FLOOR_COUNT = 8
} FloorId;

static inline AreaId floor_area(FloorId f) {
  return (f >= FLOOR_UG_LOWER) ? AREA_UNDERGROUND : AREA_RPD;
}

typedef enum DoorState {
  DOOR_UNKNOWN = 0, /* white */
  DOOR_LOCKED = 1,  /* red */
  DOOR_UNLOCKED = 2 /* blue */
} DoorState;

typedef enum DoorMark {
  DMARK_NONE = 0,
  DMARK_SPADE,
  DMARK_HEART,
  DMARK_CLUB,
  DMARK_DIAMOND,
  DMARK_VAULT,
  DMARK_SHUTTER,
  DMARK_ONEWAY_BAR,
  DMARK_HAZARD,
  DMARK_ELEC
} DoorMark;

typedef enum ItemId {
  ITEM_NONE = -1,
  ITEM_SLS60 = 0,
  ITEM_INK_RIBBON,
  ITEM_RED_HERB,
  ITEM_BLUE_HERB,
  ITEM_MIXED_HERB,
  ITEM_CUTTING_TOOL,
  ITEM_HAND_GRENADE,
  ITEM_QUICKDRAW,
  ITEM_COURTYARD_KEY,
  ITEM_LC_AMMO,
  ITEM_SAMURAI_EDGE,
  ITEM_COMBAT_KNIFE,
  ITEM_FLAME_ROUNDS,
  ITEM_WOODEN_BOARDS,
  ITEM_ELECTRICAL_PART,
  ITEM_SMG_AMMO,
  ITEM_GUNPOWDER,
  ITEM_HG_GUNPOWDER_W,
  ITEM_FIRST_AID,
  ITEM_GREEN_HERB,
  ITEM_MIXED_HERB_GR,
  ITEM_MIXED_HERB_GB,
  ITEM_MIXED_HERB_GRB,
  ITEM_FLASH_GRENADE,
  ITEM_KEY_CARD,
  ITEM_SPADE_KEY,
  ITEM_STATUE_ARM,
  ITEM_BEJEWELED_BOX,
  ITEM_SPEED_LOADER,
  ITEM_HIP_POUCH,
  ITEM_GM79,
  ITEM_ELECTRONIC_GADGET,
  ITEM_MAP_1F,
  ITEM_HIGH_CAP_MAG,
  ITEM_RED_BOOK,
  ITEM_LEFT_ARM_BOOK,
  ITEM_SCEPTER,
  ITEM_RED_JEWEL,
  ITEM_STARS_BADGE,
  ITEM_USB_DONGLE,
  ITEM_MQ11,
  ITEM_BATTERY,
  ITEM_DETONATOR,
  ITEM_LION_MEDALLION,
  ITEM_UNICORN_MEDALLION,
  ITEM_MAIDEN_MEDALLION,
  ITEM_MAP_B1,
  ITEM_DIAMOND_KEY,
  ITEM_HEART_KEY,
  ITEM_JACK_HANDLE,
  ITEM_LARGE_GEAR,
  ITEM_POWER_PART,
  ITEM_GARAGE_CARD,
  ITEM_VALVE_HANDLE,
  ITEM_MAP_UPPER,
  ITEM_PORTABLE_SAFE,
  ITEM_SPARE_KEY,
  ITEM_CAR_KEY,
  ITEM_JMB_HP3,
  ITEM_SHOULDER_STOCK,
  ITEM_GUNPOWDER_LARGE,
  ITEM_HP_ROUNDS,
  ITEM_SUPPRESSOR_MQ11,
  ITEM_LOVERS_RELIEF,
  ITEM_TIN_BOX,
  ITEM_BOXED_ELEC_PART,
  ITEM_COUNT
} ItemId;

typedef enum ItemShape {
  SHAPE_CROSS = 0,
  SHAPE_HANDGUN,
  SHAPE_DIAMOND,
  SHAPE_TRIANGLE,
  SHAPE_HEXAGON,
  SHAPE_TRAPEZOID,
  SHAPE_SQUARE
} ItemShape;

typedef enum FacilityType {
  FAC_ITEMBOX = 0,
  FAC_TYPEWRITER = 1
} FacilityType;

typedef enum PuzzleKind {
  PUZ_DIAL = 0,
  PUZ_SAFE,
  PUZ_KEYCARD,
  PUZ_INFO,
  PUZ_FUSEBOX,
  PUZ_GODDESS,
  PUZ_ART_STATUE,
  PUZ_STARS_PC,
  PUZ_C4,
  PUZ_JACK,
  PUZ_ELEV_POWER,
  PUZ_FIRE_VALVE,
  PUZ_CLOCK,
  PUZ_POWER_PANEL,
  PUZ_CARD_READER,
  PUZ_VALVE
} PuzzleKind;

#define BP_MAP_W 1840
#define BP_MAP_H 1320
#define BP_X0    1740
#define BP_Y0    440

#define BP_WALL_SOLID   1u
#define BP_WALL_DECOR   2u
#define BP_WALL_OUTLINE 4u

typedef struct WallSeg {
  float x0, y0, x1, y1;
  int8_t inward;
} WallSeg;

typedef struct Gap {
  bool horiz; /* true: horizontal line y=pos, x in [a0,a1] */
  float pos;
  float a0, a1;
} Gap;

typedef struct Room {
  int id;
  const char *name;
  const char *label;
  float label_x, label_y;
  float label_size; /* 0 = default 15px-equivalent */
  FloorId floor;
  bool initially_revealed;
  bool initially_outlined;
  int reveal_group;
  bool outline_only;
  float bx0, by0, bx1, by1;
  int color_mode; /* 0 = auto, 1 = blue completed, 2 = red searching */
  /* dynamic state */
  bool revealed;
  float reveal;
  bool outlined;
  float search_mix; /* 1 = red searching, 0 = blue completed */
} Room;

typedef struct Door {
  int id;
  const char *name;
  float x, y;
  bool horizontal;
  float width;
  float thickness; /* 0 = built-in default bar thickness */
  FloorId floor;
  int room_a;
  int room_b;
  DoorState state;
  DoorMark mark;
  float reveal_radius;
  bool auto_unlock;
  ItemId required_item;
  bool has_gap;
  Gap gaps[2];
  int ngaps;
  bool passable;
} Door;

typedef enum ContainerKind {
  CONT_LOCKER = 0,
  CONT_BODY_LOCKER,
  CONT_CABINET,
  CONT_TRUNK,
  CONT_BAG,
  CONT_BASKET
} ContainerKind;

typedef struct Container {
  int id;
  ContainerKind kind;
  const char *name;
  float x0, y0, x1, y1;
  FloorId floor;
  int room_id;
  ItemId required_item;
  bool opened;
} Container;

typedef struct WorldItem {
  int id;
  ItemId item;
  int count;
  float x, y;
  FloorId floor;
  int room_id;
  int container_id;
  bool collected;
} WorldItem;

typedef struct Facility {
  FacilityType type;
  float x, y;
  FloorId floor;
  int room_id;
} Facility;

typedef struct WorldFile {
  int file_id;
  float x, y;
  FloorId floor;
  int room_id;
  bool collected;
} WorldFile;

typedef struct StairGraphic {
  FloorId floor;
  int room_id;
  float x0, y0, x1, y1;
  int lines;
  bool handrail;
  int fade_dir; /* +1 fades toward +axis, -1 toward -axis, 0 subtle +axis */
  bool vertical_run; /* false: horizontal corridor, true: north-south flight */
  bool rail_l, rail_r, rail_t, rail_b;
  float step_size; /* world units; 0 = use lines/count */
  bool is_landing; /* flat stairwell landing: no treads, walkable inside */
} StairGraphic;

typedef struct StairLink {
  FloorId from_floor;
  int from_room; /* -1 = any */
  float x0, y0, x1, y1;
  int axis; /* 0 = X, 1 = Y */
  int dir;  /* +1 = new > prev, -1 = new < prev */
  FloorId to_floor;
  bool keep_pos;
  float dest_x, dest_y;
} StairLink;

typedef enum PortalKind {
  PORTAL_LADDER = 0,
  PORTAL_ELEVATOR,
  PORTAL_PASSAGE
} PortalKind;

typedef struct PortalSpot {
  int id;
  PortalKind kind;
  FloorId floor;
  int room_id;
  float x, y;
  float w, h; /* world-space shaft dimensions for custom elevator portals */
  FloorId dest_floor;
  float dest_x, dest_y;
  const char *label;
  int lock_flag; /* 0 = always open, 1 = requires goddess_open, 2 = requires elevator_powered */
} PortalSpot;

typedef struct WindowSpot {
  float x, y;
  FloorId floor;
  int room_id;
  bool horizontal;
  bool boarded;
} WindowSpot;

typedef struct PuzzleSpot {
  int id;
  PuzzleKind kind;
  float x, y;
  FloorId floor;
  int room_id;
  const char *label;
  int required_file;
  ItemId required_item;
  char code[4];
  int steps[3];
  bool solved;
  const char *info_msg;
  ItemId reward1;
  int reward1_count;
  ItemId reward2;
  int reward2_count;
} PuzzleSpot;

typedef struct ItemDef {
  const char *name;
  const char *category;
  const char *desc;
  ItemShape shape;
  uint32_t color;
  uint32_t color2; /* optional second color (mixed herb), 0 if none */
  bool weapon;     /* can be equipped */
  bool handgun;
  bool usable;     /* can be used from inventory */
  int capacity;    /* loaded-ammo capacity for handguns */
  bool stackable;
  bool show_count;
  bool can_combine;
} ItemDef;

typedef struct FileDef {
  const char *title;
  const char *location;
  const char *body;
} FileDef;

typedef enum WorldLinkKind {
  WLINK_UNLOCKS = 0,
  WLINK_CONTAINS = 1,
  WLINK_SOLVES = 2,
  WLINK_TRIGGERS = 3,
  WLINK_CONNECTS = 4,
  WLINK_COMBINES = 5,
  WLINK_REVEALS = 6
} WorldLinkKind;

typedef enum WorldObjType {
  WOBJ_NONE = 0,
  WOBJ_ROOM,
  WOBJ_DOOR,
  WOBJ_WINDOW,
  WOBJ_STAIR,
  WOBJ_PORTAL,
  WOBJ_FACILITY,
  WOBJ_CONTAINER,
  WOBJ_PUZZLE,
  WOBJ_ITEM,
  WOBJ_FILE
} WorldObjType;

typedef struct WorldLink {
  WorldLinkKind kind;
  WorldObjType from_type;
  int from_idx;
  WorldObjType to_type;
  int to_idx;
} WorldLink;

typedef struct World {
  Room rooms[MAX_ROOMS];
  Door doors[MAX_DOORS];
  WorldItem items[MAX_WORLD_ITEMS];
  Container containers[MAX_CONTAINERS];
  Facility facilities[MAX_FACILITIES];
  WorldFile world_files[MAX_WORLD_FILES];
  StairGraphic stairs[MAX_STAIRS];
  StairLink stair_links[MAX_STAIR_LINKS];
  PortalSpot portals[MAX_PORTALS];
  WindowSpot windows[MAX_WINDOWS];
  PuzzleSpot puzzles[MAX_PUZZLES];

  int room_count, door_count, item_count, container_count;
  int facility_count, file_count, stair_count, stair_link_count;
  int portal_count, window_count, puzzle_count;
  bool is_custom;
  FloorId start_floor;
  float start_x, start_y, start_angle;
  float floor_scales[FLOOR_COUNT];
  bool floor_has_content[FLOOR_COUNT];
  int floor_areas[FLOOR_COUNT];
  char floor_names[FLOOR_COUNT][32];
  FileDef custom_files[MAX_WORLD_FILES];
  int custom_file_count;
  WorldLink links[MAX_WORLD_LINKS];
  int link_count;
} World;

/* Item metadata */
const ItemDef *item_def(ItemId id);

/* File metadata */
const FileDef *file_def(int id);
int file_def_count(void);
const FileDef *world_file_def(const World *w, int id);
int world_file_def_count(const World *w);

/* World setup & exact 4K blueprint access */
void world_init(World *w);
void world_set_custom_level_path(const char *path);
const char *world_custom_level_path(void);
bool world_init_from_json(World *w, const char *path);
bool world_floor_blueprint(FloorId floor, int *out_w, int *out_h,
                           const uint8_t **out_room_id,
                           const uint8_t **out_flags);
void world_floor_bp_origin(FloorId floor, float *out_wx0, float *out_wy0,
                           float *out_ww, float *out_wh);

/* Collision helpers */
int world_room_at(const World *w, FloorId floor, float x, float y);
bool world_in_walkable(const World *w, FloorId floor, float x, float y);
int world_build_collision(const World *w, FloorId floor, const Door *doors,
                          WallSeg *out, int max_walls);
bool world_circle_valid(const World *w, FloorId floor, float x, float y,
                        float radius, const WallSeg *walls, int nwalls);
bool world_move_circle(const World *w, FloorId floor, float *x, float *y,
                       float dx, float dy, float radius, const WallSeg *walls,
                       int nwalls, float *out_moved_x, float *out_moved_y);
int world_room_uncollected(const World *w, int room_id);

#endif
