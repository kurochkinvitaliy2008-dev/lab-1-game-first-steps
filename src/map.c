#include "map.h"
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#define MIN_MAP_SIZE 5
#define MAX_MAP_SIZE 30
#define MIN_OBSTACLE_PERCENT 15
#define MAX_OBSTACLE_PERCENT 30
#define MIN_TRAP_PERCENT 5
#define MAX_TRAP_PERCENT 10
#define SAFE_PASS_PERCENT 50
#define PERCENT_BASE 100
#define HOURS_PER_DAY 24
#define NIGHT_HOUR 2
#define TILE_WALL '#'
#define TILE_FLOOR '.'
#define TILE_TREE 'T'
#define TILE_ROCK 'R'
#define TILE_DOWN 'D'
#define TILE_UP 'U'
#define TILE_CRACKED ','
#define TRAP_NONE 0
#define TRAP_HIDDEN 1
#define TRAP_EXPOSED 2
#define MOVE_STAMINA_COST 1
#define INTERACTION_STAMINA_COST 2
#define FLOOR_STAMINA_COST 5
#define BASE_FLOOR_REWARD 10
#define LAST_EVENT_SIZE ENTITY_EVENT_MAX

static time_t get_current_time(void) { return time(NULL); }

static void free_grid(char ***grid, int height) {
    if (!grid || !*grid) return;
    for (int y = 0; y < height; y++) free((*grid)[y]);
    free(*grid);
    *grid = NULL;
}

static char **alloc_chars(int height, int width) {
    char **grid = calloc((size_t)height, sizeof(*grid));
    if (!grid) return NULL;
    for (int y = 0; y < height; y++) {
        grid[y] = malloc((size_t)width);
        if (!grid[y]) {
            free_grid(&grid, height);
            return NULL;
        }
    }
    return grid;
}

static unsigned char **alloc_traps(int height, int width) {
    unsigned char **traps = calloc((size_t)height, sizeof(*traps));
    if (!traps) return NULL;
    for (int y = 0; y < height; y++) {
        traps[y] = calloc((size_t)width, sizeof(*traps[y]));
        if (!traps[y]) {
            for (int i = 0; i < height; i++) free(traps[i]);
            free(traps);
            return NULL;
        }
    }
    return traps;
}

Map *create_map(void) {
    Map *map = calloc(1, sizeof(*map));
    if (!map) puts("Не удалось выделить память под структуру карты.");
    return map;
}

static void clear_map_data(Map *map) {
    if (!map) return;

    free_entities(&map->entities);

    if (map->traps) {
        for (int y = 0; y < map->height; y++) free(map->traps[y]);
        free(map->traps);
        map->traps = NULL;
    }

    free_grid(&map->cells, map->height);
    map->width = 0;
    map->height = 0;
}

void free_map(Map **map) {
    if (!map || !*map) return;
    clear_map_data(*map);
    printf("Память структуры по адресу %p освобождена\n", (void *)*map);
    free(*map);
    *map = NULL;
}

static int random_floor(const Map *map, int excluded_x, int excluded_y,
                        int *result_x, int *result_y) {
    int count = 0;
    for (int y = 1; y < map->height - 1; y++) {
        for (int x = 1; x < map->width - 1; x++) {
            if (map->cells[y][x] == TILE_FLOOR &&
                map->traps[y][x] == TRAP_NONE &&
                (x != excluded_x || y != excluded_y))
                count++;
        }
    }

    if (!count) return 0;

    int selected = rand() % count;
    for (int y = 1; y < map->height - 1; y++) {
        for (int x = 1; x < map->width - 1; x++) {
            if (map->cells[y][x] != TILE_FLOOR ||
                map->traps[y][x] != TRAP_NONE ||
                (x == excluded_x && y == excluded_y))
                continue;

            if (selected-- == 0) {
                *result_x = x;
                *result_y = y;
                return 1;
            }
        }
    }
    return 0;
}

int generate_map(Map *map, int create_upstairs, Player *player) {
    if (!map || !player) return 0;

    clear_map_data(map);

    map->height = rand() % (MAX_MAP_SIZE - MIN_MAP_SIZE + 1) + MIN_MAP_SIZE;
    map->width = rand() % (MAX_MAP_SIZE - MIN_MAP_SIZE + 1) + MIN_MAP_SIZE;
    map->cells = alloc_chars(map->height, map->width);
    map->traps = alloc_traps(map->height, map->width);

    if (!map->cells || !map->traps) {
        clear_map_data(map);
        return 0;
    }

    int obstacles = rand() % (MAX_OBSTACLE_PERCENT - MIN_OBSTACLE_PERCENT + 1)
                    + MIN_OBSTACLE_PERCENT;

    for (int y = 0; y < map->height; y++) {
        for (int x = 0; x < map->width; x++) {
            if (!x || !y || x == map->width - 1 || y == map->height - 1)
                map->cells[y][x] = TILE_WALL;
            else if (rand() % PERCENT_BASE < obstacles)
                map->cells[y][x] = rand() % 2 ? TILE_TREE : TILE_ROCK;
            else
                map->cells[y][x] = TILE_FLOOR;
        }
    }

    int floors = 0;
    for (int y = 1; y < map->height - 1; y++)
        for (int x = 1; x < map->width - 1; x++)
            floors += map->cells[y][x] == TILE_FLOOR;

    while (floors < (create_upstairs ? 3 : 2)) {
        int changed = 0;
        for (int y = 1; y < map->height - 1 && !changed; y++) {
            for (int x = 1; x < map->width - 1; x++) {
                if (map->cells[y][x] == TILE_TREE || map->cells[y][x] == TILE_ROCK) {
                    map->cells[y][x] = TILE_FLOOR;
                    floors++;
                    changed = 1;
                    break;
                }
            }
        }
        if (!changed) {
            clear_map_data(map);
            return 0;
        }
    }

    int down_x, down_y;
    if (!random_floor(map, -1, -1, &player->x, &player->y) ||
        !random_floor(map, player->x, player->y, &down_x, &down_y)) {
        clear_map_data(map);
        return 0;
    }
    map->cells[down_y][down_x] = TILE_DOWN;

    if (create_upstairs) {
        const int dx[4] = {0, 1, 0, -1};
        const int dy[4] = {-1, 0, 1, 0};
        int candidates_x[4], candidates_y[4], count = 0;

        for (int i = 0; i < 4; i++) {
            int x = player->x + dx[i];
            int y = player->y + dy[i];
            if (x > 0 && x < map->width - 1 &&
                y > 0 && y < map->height - 1 &&
                map->cells[y][x] == TILE_FLOOR) {
                candidates_x[count] = x;
                candidates_y[count] = y;
                count++;
            }
        }

        if (count) {
            int selected = rand() % count;
            map->cells[candidates_y[selected]][candidates_x[selected]] = TILE_UP;
        }
    }

    int trap_percent = rand() % (MAX_TRAP_PERCENT - MIN_TRAP_PERCENT + 1)
                       + MIN_TRAP_PERCENT;
    for (int y = 1; y < map->height - 1; y++) {
        for (int x = 1; x < map->width - 1; x++) {
            if (map->cells[y][x] == TILE_FLOOR &&
                (x != player->x || y != player->y) &&
                rand() % PERCENT_BASE < trap_percent)
                map->traps[y][x] = TRAP_HIDDEN;
        }
    }

    if (!generate_entities(&map->entities, map->cells, map->traps,
                           map->width, map->height,
                           player->x, player->y, map->depth)) {
        clear_map_data(map);
        return 0;
    }

    player->magic_shield_used = 0;
    player->magic_shield_active = 0;
    return 1;
}

static void draw_map(const Map *map, const Player *player,
                     const GameTime *time, const char *last_event) {
    printf("\n===== ПОДЗЕМЕЛЬЕ: ЭТАЖ %d =====\n", map->depth);
    printf("HP: %d/%d | Выносливость: %d/%d | Атака: %d | Защита: %d\n",
           player->hp, player->max_hp, player->stamina,
           player->max_stamina, player->attack, player->defense);
    printf("Золото: %d | Время: %02d:00 | Магический щит: %s\n",
           player->gold, time->hour,
           player->magic_shield_active ? "заряжен" :
           player->magic_shield_used ? "израсходован" : "не активирован");

    for (int y = 0; y < map->height; y++) {
        for (int x = 0; x < map->width; x++)
            putchar(x == player->x && y == player->y ? '@' : map->cells[y][x]);
        putchar('\n');
    }

    puts("W/A/S/D - движение, Q - домой на U");
    printf("Последнее событие: %s\n", last_event);
}

static int evacuate(Player *player, Map **map, GameTime *time) {
    puts("Герой обессилел. Спасательная служба доставляет его домой.");
    player->gold /= 2;
    time->day++;
    time->hour = START_HOUR;
    rest_player(player);
    free_map(map);
    return 0;
}

static int next_floor(Map *map, Player *player, GameTime *time,
                      int create_upstairs, AdventureStats *stats) {
    player->stamina -= FLOOR_STAMINA_COST;
    time->hour++;
    if (time->hour >= HOURS_PER_DAY) {
        time->hour = 0;
        time->day++;
    }

    if (player->stamina <= 0 || time->hour == NIGHT_HOUR) return 0;

    map->depth++;
    if (!generate_map(map, create_upstairs, player)) {
        puts("Не удалось создать новый этаж.");
        return 0;
    }

    if (stats) {
        time_t now = get_current_time();
        long long elapsed = (long long)difftime(now, stats->floor_started_at);
        if (elapsed >= 0 && (stats->fastest_floor_seconds == 0 ||
                             elapsed < stats->fastest_floor_seconds))
            stats->fastest_floor_seconds = elapsed;
        stats->floor_started_at = now;
        stats->floor_reached = map->depth;
    }
    int reward = BASE_FLOOR_REWARD * map->depth;
    player->gold += reward;
    printf("Новый этаж %d. Получено золота: %d.\n", map->depth, reward);
    return 1;
}

static void write_adventure_report(const Player *player,
                                   const GameTime *time,
                                   const AdventureStats *stats,
                                   const char *reason) {
    FILE *file = fopen("data/diary.txt", "a");
    if (!file) file = fopen("diary.txt", "a");
    if (!file) {
        puts("Не удалось открыть diary.txt для записи отчёта о походе.");
        return;
    }

    fprintf(file,
            "===== Отчёт о походе =====\n"
            "Фермер: %s\n"
            "Завершение: %s\n"
            "День: %d\n"
            "Этаж: %d\n"
            "Добыто ресурсов: %d\n"
            "Побеждено монстров: %d\n\n",
            player->name, reason, time->day, stats->floor_reached,
            stats->resources_gathered, stats->monsters_defeated);
    fclose(file);
    puts("Отчёт о походе добавлен в diary.txt.");
}

static int move_player(Map *map, Player *player, GameTime *time,
                       int dx, int dy,
                       char item_names[ITEM_COUNT][MAX_NAME_LEN],
                       char *last_event, AdventureStats *stats) {
    int x = player->x + dx;
    int y = player->y + dy;

    if (x < 0 || x >= map->width || y < 0 || y >= map->height) {
        snprintf(last_event, LAST_EVENT_SIZE, "За пределами карты пройти нельзя.");
        return 1;
    }

    char target = map->cells[y][x];
    if (target == TILE_WALL) {
        snprintf(last_event, LAST_EVENT_SIZE, "Путь преграждает стена.");
        return 1;
    }

    Entity *entity = find_entity(&map->entities, x, y);
    if (entity) {
        if (player->stamina < INTERACTION_STAMINA_COST) {
            player->stamina = 0;
            snprintf(last_event, LAST_EVENT_SIZE,
                     "Недостаточно выносливости для взаимодействия.");
            return 0;
        }

        player->stamina -= INTERACTION_STAMINA_COST;
        int result = interact_entity(&map->entities, map->cells, player,
                                     x, y, item_names, last_event,
                                     LAST_EVENT_SIZE, stats);
        return result && player->hp > 0 && player->stamina > 0;
    }

    if (target == TILE_TREE || target == TILE_ROCK ||
        target == ENTITY_SYMBOL_HEAL || target == ENTITY_SYMBOL_MONSTER) {
        snprintf(last_event, LAST_EVENT_SIZE,
                 "Объект на карте не удалось распознать.");
        return 1;
    }

    player->stamina -= MOVE_STAMINA_COST;
    if (stats) stats->steps++;
    if (map->traps[y][x] == TRAP_HIDDEN) {
        map->traps[y][x] = TRAP_EXPOSED;
        map->cells[y][x] = TILE_CRACKED;
        player->x = x;
        player->y = y;
        snprintf(last_event, LAST_EVENT_SIZE, "Осторожно, скрипучий пол!");
    } else if (map->traps[y][x] == TRAP_EXPOSED) {
        if (rand() % PERCENT_BASE < SAFE_PASS_PERCENT) {
            player->x = x;
            player->y = y;
            snprintf(last_event, LAST_EVENT_SIZE,
                     "Пол скрипит! Вы прошли безопасно.");
        } else {
            snprintf(last_event, LAST_EVENT_SIZE,
                     "Пол проломился! Вы падаете на следующий этаж.");
            if (!next_floor(map, player, time, 0, stats)) return 0;
        }
    } else {
        player->x = x;
        player->y = y;
        if (target == TILE_DOWN) {
            snprintf(last_event, LAST_EVENT_SIZE,
                     "Вы спустились по лестнице.");
            if (!next_floor(map, player, time, 1, stats)) return 0;
        } else {
            snprintf(last_event, LAST_EVENT_SIZE, "Вы переместились.");
        }
    }

    return player->stamina > 0 && time->hour != NIGHT_HOUR;
}

static int read_adventure_command(char *command, size_t size) {
    printf("Ваш ход: ");
    if (!read_text(command, size) || !command[0] || command[1]) {
        puts("Введите одну клавишу: W, A, S, D или Q.");
        return 0;
    }
    command[0] = (char)toupper((unsigned char)command[0]);
    if (command[0] != 'W' && command[0] != 'A' &&
        command[0] != 'S' && command[0] != 'D' &&
        command[0] != 'Q') {
        puts("Неизвестная команда. Используйте W, A, S, D или Q.");
        return 0;
    }
    return 1;
}

static int update(Map **map, Player *player, GameTime *time,
                  char command,
                  char item_names[ITEM_COUNT][MAX_NAME_LEN],
                  char *last_event, AdventureStats *stats) {
    switch (command) {
    case 'Q':
        if ((*map)->cells[player->y][player->x] == TILE_UP) {
            snprintf(last_event, LAST_EVENT_SIZE,
                     "Вы вернулись домой.");
            return 0;   /* завершить приключение */
        }
        snprintf(last_event, LAST_EVENT_SIZE,
                 "Домой можно вернуться только с лестницы U.");
        return 1;

    case 'W':
        return move_player(*map, player, time, 0, -1,
                           item_names, last_event, stats);

    case 'A':
        return move_player(*map, player, time, -1, 0,
                           item_names, last_event, stats);

    case 'S':
        return move_player(*map, player, time, 0, 1,
                           item_names, last_event, stats);

    case 'D':
        return move_player(*map, player, time, 1, 0,
                           item_names, last_event, stats);

    default:
        return 1;
    }
}

void run_adventure(Player *player, GameTime *time,
                   char item_names[ITEM_COUNT][MAX_NAME_LEN]) {
    if (!player || !time || !item_names) {
        puts("Не удалось начать приключение: отсутствуют необходимые данные.");
        return;
    }
    if (player->stamina <= 0 || time->hour == NIGHT_HOUR) {
        puts("Нельзя отправиться в поход: нет сил или уже ночь.");
        return;
    }

    Map *map = create_map();
    if (!map) return;
    map->depth = 1;

    AdventureStats stats = {0};
    stats.floor_reached = 1;
    stats.floor_started_at = get_current_time();
    char last_event[LAST_EVENT_SIZE] = "Вы отправились в подземелье.";
    char command[MAX_INPUT_LEN];
    int active = 1;
    int evacuated = 0;

    if (!generate_map(map, 1, player)) {
        puts("Не удалось создать подземелье.");
        free_map(&map);
        return;
    }

    if (player->stats.max_floor < 1) player->stats.max_floor = 1;
    puts("Вы отправились в подземелье. Найдите лестницу D.");

        while (active) {
        draw_map(map, player, time, last_event);

        if (!read_adventure_command(command, sizeof(command)))
            continue;

        active = update(&map, player, time, command[0],
                        item_names, last_event, &stats);

        if (player->hp <= 0 || player->stamina <= 0 ||
            time->hour == NIGHT_HOUR) {
            evacuate(player, &map, time);
            active = 0;
            evacuated = 1;
        }
    }

    stats.floor_reached = map ? map->depth : stats.floor_reached;
    player->stats.steps += stats.steps;
    player->stats.wood_collected += stats.wood_collected;
    player->stats.stone_collected += stats.stone_collected;
    player->stats.medkits_collected += stats.medkits_collected;
    player->stats.monsters_defeated += (unsigned long long)stats.monsters_defeated;
    if (stats.floor_reached > player->stats.max_floor)
        player->stats.max_floor = stats.floor_reached;
    if (stats.max_damage_dealt > player->stats.max_damage_dealt)
        player->stats.max_damage_dealt = stats.max_damage_dealt;
    if (stats.max_damage_taken > player->stats.max_damage_taken)
        player->stats.max_damage_taken = stats.max_damage_taken;
    if (stats.fastest_floor_seconds > 0 &&
        (player->stats.fastest_floor_seconds == 0 ||
         stats.fastest_floor_seconds < player->stats.fastest_floor_seconds))
        player->stats.fastest_floor_seconds = stats.fastest_floor_seconds;
    write_adventure_report(player, time, &stats,
                           evacuated ? "экстренная эвакуация" : "штатный выход");

    if (map) free_map(&map);
    puts("Приключение завершено. Вы вернулись в меню фермы.");
}
