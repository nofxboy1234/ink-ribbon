#ifndef IR_UI_H
#define IR_UI_H

#include "game.h"

void ui_draw(const Game *g, float lw, float lh, float fps);
int ui_file_page_count(const World *w, int file_id);

#endif
