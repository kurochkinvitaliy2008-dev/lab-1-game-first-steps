#include "entity.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PERCENT_BASE 100
#define MIN_EXTRA_ENTITIES 1
#define ENTITY_AREA_DIVISOR 100

static int scale_entity_stat(int base_value, int depth) {
    int multiplier = PERCENT_BASE + (depth - 1) * ENTITY_LEVEL_MULTIPLIER;
    return (base_value * multiplier + PERCENT_BASE - 1) / PERCENT_BASE;
}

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
                e->symbol = ENTITY_SYMBOL_HEAL;
            } else {
                e->symbol = ENTITY_SYMBOL_MONSTER;
                e->max_hp = scale_entity_stat(ENTITY_MONSTER_BASE_HP, depth);
                e->hp = e->max_hp;
                e->attack = scale_entity_stat(ENTITY_MONSTER_BASE_ATTACK, depth);
                e->defense = scale_entity_stat(ENTITY_MONSTER_BASE_DEFENSE, depth);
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
            if (cells[y][x] == ENTITY_SYMBOL_TREE || cells[y][x] == ENTITY_SYMBOL_ROCK) resources++;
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
            if (cells[y][x] != ENTITY_SYMBOL_TREE && cells[y][x] != ENTITY_SYMBOL_ROCK) continue;

            Entity *e = &array->items[index++];
            e->type = cells[y][x] == ENTITY_SYMBOL_TREE ? ENT_TREE : ENT_ROCK;
            e->symbol = cells[y][x];
            e->x = x;
            e->y = y;
            e->is_alive = 1;
            e->drop_item_id = e->type == ENT_TREE ? ITEM_WOOD : ITEM_STONE;
            int base_hp = ENTITY_RESOURCE_BASE_HP;
            if (e->type == ENT_ROCK) base_hp += ENTITY_ROCK_HP_BONUS;
            e->max_hp = scale_entity_stat(base_hp, depth);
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

static int add_inventory_item(Player *player, int item_id) {
    for (int i = 0; i < INVENTORY_SIZE; i++) {
        if (player->inventory[i] == ITEM_EMPTY) {
            player->inventory[i] = item_id;
            return i;
        }
    }
    return -1;
}

static int calculate_damage(int attack, int defense) {
    int damage = attack - defense / 2;
    return damage > 0 ? damage : 1;
}

static void activate_magic_shield(Player *player, char *message,
                                   size_t message_size) {
    if (!player->magic_shield_used &&
        player->hp > 0 && player->hp * 2 < player->max_hp) {
        player->magic_shield_used = 1;
        player->magic_shield_active = 1;
        snprintf(message, message_size,
                 "HP ниже 50%%. Магический щит активирован.");
    }
}

static void monster_attack(Entity *monster, Player *player,
                           char *event, size_t event_size,
                           AdventureStats *stats) {
    if (player->magic_shield_active) {
        player->magic_shield_active = 0;
        snprintf(event, event_size,
                 "Магический щит полностью заблокировал атаку монстра!");
        return;
    }

    int damage = calculate_damage(monster->attack, player->defense);
    if (stats && damage > stats->max_damage_taken)
        stats->max_damage_taken = damage;
    player->hp -= damage;
    if (player->hp < 0) player->hp = 0;

    char damage_event[128];
    char shield_event[128] = "";
    snprintf(damage_event, sizeof(damage_event),
             "Монстр нанёс %d урона. HP: %d/%d.",
             damage, player->hp, player->max_hp);
    activate_magic_shield(player, shield_event, sizeof(shield_event));

    if (shield_event[0])
        snprintf(event, event_size, "%s %s", damage_event, shield_event);
    else
        snprintf(event, event_size, "%s", damage_event);
}

static void defeat_monster(Entity *monster, char **cells, Player *player,
                           char item_names[ITEM_COUNT][MAX_NAME_LEN],
                           char *event, size_t event_size,
                           AdventureStats *stats) {
    monster->is_alive = 0;
    cells[monster->y][monster->x] = '.';
    player->gold += monster->gold_reward;
    if (stats) stats->monsters_defeated++;

    char reward[96] = "";
    if (rand() % PERCENT_BASE < ENTITY_TROPHY_CHANCE) {
        int slot = add_inventory_item(player, ITEM_SEEDS);
        if (slot >= 0)
            snprintf(reward, sizeof(reward), " Получен трофей: %s.",
                     item_names[ITEM_SEEDS]);
        else
            snprintf(reward, sizeof(reward), " Рюкзак полон: трофей не помещается.");
    }

    snprintf(event, event_size,
             "Монстр побеждён! Получено золота: %d.%s",
             monster->gold_reward, reward);
}

int interact_entity(EntityArray *array, char **cells, Player *player,
                    int x, int y,
                    char item_names[ITEM_COUNT][MAX_NAME_LEN],
                    char *last_event, size_t event_size,
                    AdventureStats *stats) {
    Entity *e = find_entity(array, x, y);
    if (!e || !cells || !player || !last_event || event_size == 0)
        return 1;

    if (e->type == ENT_TREE || e->type == ENT_ROCK) {
        int damage = player->attack;
        if (stats && damage > stats->max_damage_dealt)
            stats->max_damage_dealt = damage;
        e->hp -= damage;
        if (e->hp > 0) {
            snprintf(last_event, event_size,
                     "Нанесено %d урона объекту. Прочность: %d/%d.",
                     damage, e->hp, e->max_hp);
            return 1;
        }

        e->is_alive = 0;
        cells[y][x] = '.';
        int slot = add_inventory_item(player, e->drop_item_id);
        if (stats) {
            stats->resources_gathered++;
            if (e->type == ENT_TREE) stats->wood_collected++;
            else stats->stone_collected++;
        }
        if (slot >= 0)
            snprintf(last_event, event_size,
                     "Ресурс разрушен. Получено: %s.",
                     item_names[e->drop_item_id]);
        else
            snprintf(last_event, event_size,
                     "Ресурс разрушен, но рюкзак полон! Предмет пропал.");
        return 1;
    }

    if (e->type == ENT_HEAL) {
        int old_hp = player->hp;
        int old_stamina = player->stamina;
        if (stats) stats->medkits_collected++;
        player->hp += ENTITY_HEAL_HP;
        player->stamina += ENTITY_HEAL_STAMINA;
        if (player->hp > player->max_hp) player->hp = player->max_hp;
        if (player->stamina > player->max_stamina)
            player->stamina = player->max_stamina;
        player->x = x;
        player->y = y;
        e->is_alive = 0;
        cells[y][x] = '.';
        snprintf(last_event, event_size,
                 "Собран целебный куст: +%d HP, +%d выносливости.",
                 player->hp - old_hp, player->stamina - old_stamina);
        return 1;
    }

    if (e->type == ENT_MONSTER) {
        int damage = calculate_damage(player->attack, e->defense);
        if (stats && damage > stats->max_damage_dealt)
            stats->max_damage_dealt = damage;
        e->hp -= damage;
        if (e->hp <= 0) {
            defeat_monster(e, cells, player, item_names,
                           last_event, event_size, stats);
            return 1;
        }

        char player_event[128];
        snprintf(player_event, sizeof(player_event),
                 "Вы нанесли монстру %d урона. Его HP: %d/%d.",
                 damage, e->hp, e->max_hp);
        monster_attack(e, player, last_event, event_size, stats);
        char monster_event[ENTITY_EVENT_MAX];
        snprintf(monster_event, sizeof(monster_event), "%s", last_event);
        snprintf(last_event, event_size, "%s %s",
                 player_event, monster_event);
        return player->hp > 0 && player->stamina > 0;
    }

    return 1;
}
