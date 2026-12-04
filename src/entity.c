#include "entity.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PERCENT_BASE 100
#define MIN_EXTRA_ENTITIES 1
#define ENTITY_AREA_DIVISOR 100

static int is_available_floor(char **cells, unsigned char **traps,
                              int x, int y, int player_x, int player_y) {
    return cells[y][x] == '.' && traps[y][x] == 0 &&
           (x != player_x || y != player_y);
}

static int place_extra_entity(EntityArray *array, char **cells,
                              unsigned char **traps, int width, int height,
                              int player_x, int player_y, int *index,
                              EntityType type, int depth) {
    int available = 0;
    for (int y = 1; y < height - 1; y++)
        for (int x = 1; x < width - 1; x++)
            if (is_available_floor(cells, traps, x, y, player_x, player_y))
                available++;

    if (!available) return 0;

    int selected = rand() % available;
    for (int y = 1; y < height - 1; y++) {
        for (int x = 1; x < width - 1; x++) {
            if (!is_available_floor(cells, traps, x, y, player_x, player_y))
                continue;
            if (selected-- != 0) continue;

            Entity *e = &array->items[*index];
            memset(e, 0, sizeof(*e));
            e->type = type;
            e->x = x;
            e->y = y;
            e->is_alive = 1;

            if (type == ENT_HEAL) {
                e->symbol = '+';
            } else {
                e->symbol = 'M';
                e->max_hp = ENTITY_MONSTER_BASE_HP + depth * 5;
                e->hp = e->max_hp;
                e->attack = ENTITY_MONSTER_BASE_ATTACK + depth * 2;
                e->defense = ENTITY_MONSTER_BASE_DEFENSE + depth;
                e->gold_reward = ENTITY_GOLD_BASE * depth;
            }

            cells[y][x] = e->symbol;
            (*index)++;
            return 1;
        }
    }
    return 0;
}

int generate_entities(EntityArray *array, char **cells,
                      unsigned char **traps, int width, int height,
                      int player_x, int player_y, int depth) {
    if (!array || !cells || !traps || width < 3 || height < 3 || depth < 1)
        return 0;

    free_entities(array);

    int resources = 0;
    int free_floors = 0;
    for (int y = 1; y < height - 1; y++) {
        for (int x = 1; x < width - 1; x++) {
            if (cells[y][x] == 'T' || cells[y][x] == 'R') resources++;
            if (is_available_floor(cells, traps, x, y, player_x, player_y))
                free_floors++;
        }
    }

    int extra_count = free_floors / ENTITY_AREA_DIVISOR;
    if (extra_count < MIN_EXTRA_ENTITIES && free_floors > 0)
        extra_count = MIN_EXTRA_ENTITIES;
    int total_count = resources + extra_count * 2;

    if (total_count <= 0) return 1;

    array->items = calloc((size_t)total_count, sizeof(*array->items));
    if (!array->items) {
        puts("Не удалось выделить память под сущности этажа.");
        return 0;
    }
    array->count = total_count;

    int index = 0;
    for (int y = 1; y < height - 1; y++) {
        for (int x = 1; x < width - 1; x++) {
            if (cells[y][x] != 'T' && cells[y][x] != 'R') continue;

            Entity *e = &array->items[index++];
            e->type = cells[y][x] == 'T' ? ENT_TREE : ENT_ROCK;
            e->symbol = cells[y][x];
            e->x = x;
            e->y = y;
            e->is_alive = 1;
            e->drop_item_id = e->type == ENT_TREE ? ITEM_WOOD : ITEM_STONE;
            e->max_hp = ENTITY_RESOURCE_BASE_HP * depth;
            if (e->type == ENT_ROCK) e->max_hp += ENTITY_ROCK_HP_BONUS * depth;
            e->hp = e->max_hp;
        }
    }

    for (int i = 0; i < extra_count; i++)
        if (!place_extra_entity(array, cells, traps, width, height,
                                player_x, player_y, &index, ENT_HEAL, depth))
            break;

    for (int i = 0; i < extra_count; i++)
        if (!place_extra_entity(array, cells, traps, width, height,
                                player_x, player_y, &index, ENT_MONSTER, depth))
            break;

    array->count = index;
    return 1;
}

void free_entities(EntityArray *array) {
    if (!array || !array->items) return;
    printf("Память массива сущностей по адресу %p освобождена\n",
           (void *)array->items);
    free(array->items);
    array->items = NULL;
    array->count = 0;
}

Entity *find_entity(EntityArray *array, int x, int y) {
    if (!array || !array->items) return NULL;
    for (int i = 0; i < array->count; i++) {
        Entity *e = &array->items[i];
        if (e->is_alive && e->x == x && e->y == y)
            return e;
    }
    return NULL;
}
