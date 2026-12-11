#ifndef SAVE_H
#define SAVE_H

#include "player.h"

#define DEFAULT_SAVE_FILE "save.txt"

int save_player(Player *player, const GameTime *game_time,
                const char *filename, time_t *session_started_at);
int load_player(Player **player, GameTime *game_time,
                const char *filename, time_t *session_started_at);
void show_stats(const Player *player);
void add_session_time(Player *player, time_t *session_started_at);

#endif
