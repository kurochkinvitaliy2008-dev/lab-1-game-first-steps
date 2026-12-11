#include "save.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SAVE_VERSION "FARM_SAVE_1"
#define MAX_OFFLINE_SECONDS (24 * 60 * 60)
#define GOLD_PER_OFFLINE_MINUTE 2

static int read_line(FILE *file, char *buffer, size_t size) {
    if (!fgets(buffer, (int)size, file)) return 0;
    buffer[strcspn(buffer, "\r\n")] = '\0';
    return 1;
}

static int read_ints(FILE *file, int *values, size_t count) {
    for (size_t i = 0; i < count; i++)
        if (fscanf(file, "%d", &values[i]) != 1) return 0;
    return 1;
}

void show_stats(const Player *player) {
    if (!player) return;
    const Stats *s = &player->stats;
    puts("\n===== СТАТИСТИКА ПЕРСОНАЖА =====");
    printf("Шагов в походах: %llu\n", s->steps);
    printf("Добыто дерева: %llu\n", s->wood_collected);
    printf("Добыто камня: %llu\n", s->stone_collected);
    printf("Собрано аптечек: %llu\n", s->medkits_collected);
    printf("Побеждено противников: %llu\n", s->monsters_defeated);
    printf("Максимальный этаж: %d\n", s->max_floor);
    printf("Максимальный нанесённый урон за удар: %d\n", s->max_damage_dealt);
    printf("Максимальный полученный урон за удар: %d\n", s->max_damage_taken);
    if (s->fastest_floor_seconds > 0)
        printf("Рекорд скорости этажа: %lld сек.\n", s->fastest_floor_seconds);
    else
        puts("Рекорд скорости этажа: пока нет завершённых этажей");
    printf("Время в игре: %lld сек. (%.1f мин.)\n",
           s->total_play_seconds, s->total_play_seconds / 60.0);
}

void add_session_time(Player *player, time_t *session_started_at) {
    if (!player || !session_started_at || *session_started_at <= 0) return;
    time_t now = time(NULL);
    if (now >= *session_started_at)
        player->stats.total_play_seconds += (long long)difftime(now, *session_started_at);
    *session_started_at = now;
}

int save_player(Player *player, const GameTime *game_time,
                const char *filename, time_t *session_started_at) {
    if (!player || !game_time || !filename || !session_started_at) return 0;

    add_session_time(player, session_started_at);
    time_t now = time(NULL);

    FILE *file = fopen(filename, "w");
    if (!file) {
        puts("Не удалось открыть файл сохранения для записи.");
        return 0;
    }

    player->saved_at = now;
    fprintf(file, "%s\n%s\n", SAVE_VERSION, player->name);
    fprintf(file, "%d %d %d %d %d %d %d\n",
            player->hp, player->max_hp, player->stamina,
            player->max_stamina, player->gold, player->attack, player->defense);
    fprintf(file, "%d %d\n", game_time->day, game_time->hour);
    for (int i = 0; i < INVENTORY_SIZE; i++) fprintf(file, "%d%c", player->inventory[i], i + 1 == INVENTORY_SIZE ? '\n' : ' ');
    for (int i = 0; i < EQUIPMENT_SLOTS; i++) {
        const Equipment *e = &player->equipment[i];
        fprintf(file, "%d %d %d %d %s\n", e->equipped, (int)e->slot,
                e->hp_bonus, e->stamina_bonus, e->name[0] ? e->name : "-");
    }
    const Stats *s = &player->stats;
    fprintf(file, "%llu %llu %llu %llu %llu %d %d %d %lld %lld\n",
            s->steps, s->wood_collected, s->stone_collected,
            s->medkits_collected, s->monsters_defeated, s->max_floor,
            s->max_damage_dealt, s->max_damage_taken,
            s->fastest_floor_seconds, s->total_play_seconds);
    fprintf(file, "%lld\n", (long long)player->saved_at);

    int ok = !ferror(file);
    if (fclose(file) != 0) ok = 0;
    if (!ok) {
        puts("Ошибка при записи файла сохранения.");
        return 0;
    }
    *session_started_at = now;
    printf("Персонаж сохранён в файл %s.\n", filename);
    return 1;
}

static int read_save_file(FILE *file, Player *temp, GameTime *game_time) {
    char version[32];
    int values[7];
    if (!read_line(file, version, sizeof(version)) || strcmp(version, SAVE_VERSION) != 0 ||
        !read_line(file, temp->name, sizeof(temp->name)) || !temp->name[0] ||
        !read_ints(file, values, 7)) return 0;

    temp->hp = values[0]; temp->max_hp = values[1];
    temp->stamina = values[2]; temp->max_stamina = values[3];
    temp->gold = values[4]; temp->attack = values[5]; temp->defense = values[6];
    if (fscanf(file, "%d %d", &game_time->day, &game_time->hour) != 2 ||
        game_time->day < 1 || game_time->hour < 0 || game_time->hour >= HOURS_PER_DAY ||
        !read_ints(file, temp->inventory, INVENTORY_SIZE)) return 0;

    for (int i = 0; i < EQUIPMENT_SLOTS; i++) {
        Equipment *e = &temp->equipment[i];
        int equipped, slot;
        char name[MAX_NAME_LEN];
        if (fscanf(file, "%d %d %d %d ", &equipped, &slot,
                   &e->hp_bonus, &e->stamina_bonus) != 4 ||
            !read_line(file, name, sizeof(name)) ||
            (equipped != 0 && equipped != 1) || slot < SLOT_HEAD || slot > SLOT_FEET)
            return 0;
        e->equipped = equipped; e->slot = (EquipmentSlot)slot;
        if (strcmp(name, "-") != 0) snprintf(e->name, sizeof(e->name), "%s", name);
    }

    Stats *s = &temp->stats;
    if (fscanf(file, "%llu %llu %llu %llu %llu %d %d %d %lld %lld",
               &s->steps, &s->wood_collected, &s->stone_collected,
               &s->medkits_collected, &s->monsters_defeated, &s->max_floor,
               &s->max_damage_dealt, &s->max_damage_taken,
               &s->fastest_floor_seconds, &s->total_play_seconds) != 10)
        return 0;
    long long saved_at;
    if (fscanf(file, "%lld", &saved_at) != 1) return 0;
    temp->saved_at = (time_t)saved_at;

    if (temp->hp < 0 || temp->max_hp < 1 || temp->hp > temp->max_hp ||
        temp->stamina < 0 || temp->max_stamina < 1 || temp->stamina > temp->max_stamina ||
        temp->gold < 0 || temp->attack < 0 || temp->defense < 0 ||
        temp->saved_at < 0 ||
        s->max_floor < 0 || s->max_damage_dealt < 0 || s->max_damage_taken < 0 ||
        s->fastest_floor_seconds < 0 || s->total_play_seconds < 0)
        return 0;
    for (int i = 0; i < INVENTORY_SIZE; i++)
        if (temp->inventory[i] < ITEM_EMPTY || temp->inventory[i] >= ITEM_COUNT) return 0;
    return 1;
}

int load_player(Player **player, GameTime *game_time,
                const char *filename, time_t *session_started_at) {
    if (!player || !game_time || !filename || !session_started_at) return 0;
    FILE *file = fopen(filename, "r");
    if (!file) {
        printf("Файл сохранения %s не найден или недоступен.\n", filename);
        return 0;
    }

    Player *temp = calloc(1, sizeof(*temp));
    if (!temp) { fclose(file); puts("Не удалось выделить память для загрузки."); return 0; }
    GameTime loaded_time = *game_time;
    int valid = read_save_file(file, temp, &loaded_time);
    fclose(file);
    if (!valid) {
        puts("Файл сохранения повреждён или имеет неверный формат.");
        printf("Память структуры по адресу %p освобождена\n", (void *)temp);
        free(temp);
        return 0;
    }

    time_t now = time(NULL);
    double elapsed = difftime(now, temp->saved_at);
    if (elapsed < 0) elapsed = 0;
    if (elapsed > MAX_OFFLINE_SECONDS) elapsed = MAX_OFFLINE_SECONDS;
    long long minutes = (long long)elapsed / 60;
    long long income = minutes * GOLD_PER_OFFLINE_MINUTE;
    if (income > 0) {
        if (income > 2147483647LL - temp->gold)
            temp->gold = 2147483647;
        else
            temp->gold += (int)income;
        printf("Вы отсутствовали %lld минут. Ваша ферма заработала %lld золота!\n",
               minutes, income);
    } else {
        puts("Офлайн-прогресс: прошло менее одной полной минуты.");
    }

    free_player(player);
    *player = temp;
    *game_time = loaded_time;
    (*player)->saved_at = now;
    *session_started_at = now;
    printf("Персонаж %s загружен из файла %s.\n", (*player)->name, filename);
    return 1;
}
