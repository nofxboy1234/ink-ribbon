#ifndef IR_WORLD_INTERNAL_H
#define IR_WORLD_INTERNAL_H

#include "world.h"

typedef struct FloorBlueprint {
  uint8_t *room_id;  /* BP_MAP_W * BP_MAP_H: 0 = void, 1..room_count = rid + 1 */
  uint8_t *flags;    /* BP_MAP_W * BP_MAP_H: wall bits + stair nibble */
  uint8_t *coll_edt; /* BP_MAP_W * BP_MAP_H: dist in 0.25 px (0..63.75) */
  int bp_x0, bp_y0;
  float scale;
  bool loaded;
} FloorBlueprint;

FloorBlueprint *world_bp_get(FloorId floor);
void world_bp_reset_all(void);
bool world_bp_prepare_custom_floor(FloorId floor, int bp_x0, int bp_y0,
                                   float scale);
void world_bp_commit_custom(void);
void world_build_coll_edt_internal(const World *w, FloorId fl);

#endif
