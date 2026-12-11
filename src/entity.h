#ifndef ENTITY_H
#define ENTITY_H

#include "player.h"
#include <time.h>

#define ENTITY_SYMBOL_TREE 'T'
#define ENTITY_SYMBOL_ROCK 'R'
#define ENTITY_SYMBOL_HEAL '+'
#define ENTITY_SYMBOL_MONSTER 'M'

#define ENTITY_RESOURCE_BASE_HP 10
#define ENTITY_ROCK_HP_BONUS 5
#define ENTITY_MONSTER_BASE_HP 20
#define ENTITY_MONSTER_BASE_ATTACK 10
#define ENTITY_MONSTER_BASE_DEFENSE 2
#define ENTITY_LEVEL_MULTIPLIER 20
#define ENTITY_HEAL_HP 25
#define ENTITY_HEAL_STAMINA 15
#define ENTITY_TROPHY_CHANCE 25
#define ENTITY_GOLD_BASE 5
#define ENTITY_EVENT_MAX 256

typedef enum {
    ENT_TREE,
    ENT_ROCK,
    ENT_HEAL,
    ENT_MONSTER
} EntityType;

typedef struct Entity {
    EntityType type;
    char symbol;
    int x;
    int y;
    int hp;
    int max_hp;
    int attack;
    int defense;
    int drop_item_id;
    int is_alive;
    int gold_reward;
} Entity;

typedef struct {
    Entity *items;
    int count;
} EntityArray;

typedef struct {
    int resources_gathered;
    int monsters_defeated;
    int floor_reached;
    unsigned long long steps;
    unsigned long long wood_collected;
    unsigned long long stone_collected;
    unsigned long long medkits_collected;
    int max_damage_dealt;
    int max_damage_taken;
    long long fastest_floor_seconds;
    time_t floor_started_at;
} AdventureStats;

int generate_entities(EntityArray *array, char **cells,
                      unsigned char **traps, int width, int height,
                      int player_x, int player_y, int depth);
void free_entities(EntityArray *array);
Entity *find_entity(EntityArray *array, int x, int y);
int interact_entity(EntityArray *array, char **cells, Player *player,
                    int x, int y,
                    char item_names[ITEM_COUNT][MAX_NAME_LEN],
                    char *last_event, size_t event_size,
                    AdventureStats *stats);

#endif
