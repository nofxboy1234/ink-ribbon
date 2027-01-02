#ifndef IR_EDITOR_UI_H
#define IR_EDITOR_UI_H

#include <cstdint>
#include <string>
#include <sys/types.h>
#include <vector>

#include "editor_io.h"
#include "editor_model.h"

struct ImFont;

enum EdDragMode {
  ED_DRAG_NONE = 0,
  ED_DRAG_MOVE,
  ED_DRAG_HANDLE,
  ED_DRAG_CREATE_RECT,
  ED_DRAG_CREATE_STAIR,
  ED_DRAG_LINK,
  ED_DRAG_MARQUEE,
  ED_DRAG_PLAYER
};

enum EdHandleKind {
  ED_HANDLE_NONE = 0,
  ED_HANDLE_ROOM_VERT,
  ED_HANDLE_ROOM_CURVE_CTRL,
  ED_HANDLE_ROOM_EDGE_MID,
  ED_HANDLE_WALL_P0,
  ED_HANDLE_WALL_P1,
  ED_HANDLE_WALL_CTRL,
  ED_HANDLE_STAIR_CORNER,
  ED_HANDLE_BOX_CORNER,
  ED_HANDLE_PLAYER_ANGLE,
  ED_HANDLE_PLAYER_POS
};

struct EdCanvas {
  float x = 0.0f;
  float y = 0.0f;
  float w = 1.0f;
  float h = 1.0f;
};

struct EdApp {
  EdProject proj;

  int cur_floor = 1;
  EdTool tool = TOOL_SELECT;
  std::vector<uint32_t> selection; /* last entry is primary */
  EdCanvas canvas;

  float cam_x = 2650.0f;
  float cam_y = 1100.0f;
  float zoom = 0.5f;

  bool preview_mode = false;
  bool show_links = true;
  bool show_grid = true;
  bool show_room_labels = true;
  int room_color_preview = 0; /* 0=Auto, 1=Force Blue, 2=Force Red */
  bool snap_grid = true;
  bool snap_vertex = true;
  bool snap_ortho = true;
  bool snap_guides = true;
  float grid_size = 8.0f;

  /* Floor onion skin */
  bool onion_enabled = false;
  int onion_floor = 0;
  float onion_opacity = 0.42f;
  bool onion_snap = true;
  bool onion_on_top = true;
  bool onion_show_ref = false;

  /* Interactive 2-point reference alignment against the onion skin floor */
  bool ref_align_active = false;
  int ref_align_step = 0; /* 0 = pick point on current ref, 1 = pick matching point on onion floor */
  Vec2 ref_align_p0;

  /* Contextual tool options */
  int wall_kind = EWALL_SOLID;
  bool wall_cast_shadow = true;
  bool auto_wall_rooms = true;

  int door_init_state = 0;
  int door_mark = 0;
  float door_width = ED_DEFAULT_DOOR_WIDTH;
  float door_thickness = ED_DEFAULT_DOOR_THICKNESS;
  float door_reveal_radius = ED_DEFAULT_DOOR_REVEAL_R;
  bool door_auto_unlock = false;
  int door_required_item = ITEM_NONE;

  bool stair_vertical = true;
  int stair_steps = 12;
  float stair_step_size = ED_DEFAULT_STAIR_STEP_SIZE;
  int stair_fade_dir = 1;
  bool stair_rail_l = true;
  bool stair_rail_r = true;
  bool stair_rail_t = false;
  bool stair_rail_b = false;
  bool stair_auto_join = true;
  bool stair_has_transition = false;
  int stair_target_floor = 0;
  int stair_trans_dir = 0;
  bool stair_keep_pos = true;

  int item_sel = 0;
  int item_count = 1;
  char item_search[128] = { 0 };
  int container_kind = 0;
  float container_w = ED_DEFAULT_CONTAINER_W;
  float container_h = ED_DEFAULT_CONTAINER_H;
  int container_required_item = ITEM_NONE;
  bool container_initially_open = false;
  int puzzle_kind = 0;
  int portal_kind = 0;
  float portal_w = ED_DEFAULT_PORTAL_W;
  float portal_h = ED_DEFAULT_PORTAL_H;
  int portal_lock_flag = 0;

  int facility_sub = 0; /* 0=Item Box, 1=Typewriter, 2=File, 3=Window */
  int file_sel = 0;
  bool window_boarded = false;

  int link_kind = ELINK_UNLOCKS;

  /* Room tool defaults */
  int new_room_color = 0;
  bool new_room_auto_walls = true;
  bool new_room_outline_only = false;
  bool new_room_auto_union = false;
  bool new_room_initially_revealed = false;
  bool new_room_initially_outlined = false;
  char new_room_reveal_section[64] = { 0 };
  int new_room_reveal_order = 0;
  float new_room_label_size = ED_DEFAULT_ROOM_LABEL_SIZE;

  /* Progressive map section visualization & batch editing */
  bool show_reveal_sections = false;
  int reveal_preview_stage = -1; /* -1 = all stages; >= 0 = preview up to stage */
  char batch_reveal_section[64] = { 0 };
  int batch_reveal_order = 0;

  /* UI state */
  int right_tab = 0; /* 0=Inspector, 1=Outliner */
  int modal = 0;     /* 0=none, 1=open, 2=save as, 3=export header */
  char modal_path[1024] = { 0 };
  char outliner_search[128] = { 0 };
  char addlink_search[128] = { 0 };
  char addlink_note[128] = { 0 };
  uint32_t addlink_target = 0;
  int addlink_kind = ELINK_UNLOCKS;
  bool quit_requested = false;
  bool playtest_windowed = true;
  pid_t playtest_pid = -1;
  char status_msg[192] = { 0 };
  float status_msg_timer = 0.0f;

  /* Status / cursor */
  float cursor_world_x = 0.0f;
  float cursor_world_y = 0.0f;
  float cursor_screen_x = 0.0f;
  float cursor_screen_y = 0.0f;
  bool cursor_in_canvas = false;
  bool canvas_hovered = false;
  int snap_kind = 0; /* 0=none, 1=grid, 2=vertex, 3=wall */
  Vec2 snap_pos;

  /* Smart alignment guides */
  bool guide_x_active = false;
  float guide_x = 0.0f;
  Vec2 guide_x_ref;
  bool guide_y_active = false;
  float guide_y = 0.0f;
  Vec2 guide_y_ref;

  /* Composite/ghost drafts */
  std::vector<Vec2> draft_pts;
  std::vector<EdCurveCtrl> draft_curves;
  bool draft_curve_mode = false;
  bool draft_awaiting_ctrl = false;
  bool draft_closing_curve = false;
  Vec2 draft_curve_end;
  Vec2 wall_chain_start;
  int wall_chain_segments = 0;
  bool draft_has_rect = false;
  Vec2 draft_rect_a;
  Vec2 draft_rect_b;
  bool door_ghost_valid = false;
  Vec2 door_ghost_pos;
  bool door_ghost_horizontal = true;
  uint32_t link_drag_from = 0;
  Vec2 link_drag_to;
  bool link_drag_active = false;

  /* Interaction state */
  int drag_mode = ED_DRAG_NONE;
  bool drag_undo_pushed = false;
  bool drag_moved = false;
  Vec2 drag_start_world;
  Vec2 drag_cur_world;
  uint32_t drag_handle_uid = 0;
  int drag_handle_kind = ED_HANDLE_NONE;
  int drag_handle_index = 0;
  Vec2 drag_handle_orig;
  float drag_angel_orig = 0.0f;
  EdSnapshot drag_snapshot;
  bool right_pan_candidate = false;
  Vec2 right_pan_start;
  bool marquee_active = false;
  Vec2 marquee_a;
  Vec2 marquee_b;
  bool editing_inspector = false;
  uint32_t used_undo_active_id = 0;

  /* Fonts (owned by ImGui atlas) */
  ImFont *ui_font = nullptr;
  ImFont *label_font = nullptr;

  /* Last snapshot size/flags for UI helpers */
  bool force_center_next = false;
  uint32_t last_uid = 0;
};

void ed_ui_init(EdApp &app);
void ed_ui_frame(EdApp &app, int fb_w, int fb_h, float dt);
bool ed_ui_has_selection(const EdApp &app);
uint32_t ed_ui_primary(const EdApp &app);
void ed_ui_select_only(EdApp &app, uint32_t uid);
void ed_ui_select_toggle(EdApp &app, uint32_t uid);
void ed_ui_clear_selection(EdApp &app);
void ed_ui_center_on(EdApp &app, float wx, float wy);

#endif
