#ifndef IR_EDITOR_IO_H
#define IR_EDITOR_IO_H

#include "editor_model.h"

bool ed_save_json(const EdProject &proj, const char *path);
bool ed_load_json(EdProject &proj, const char *path);

void ed_init_default_project(EdProject &proj);
void ed_import_game_world(EdProject &proj);
bool ed_export_c_header(const EdProject &proj, const char *path);

#endif
