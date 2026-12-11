#ifndef STATS_H
#define STATS_H

typedef struct Stats {
    unsigned long long steps;
    unsigned long long wood_collected;
    unsigned long long stone_collected;
    unsigned long long medkits_collected;
    unsigned long long monsters_defeated;
    int max_floor;
    int max_damage_dealt;
    int max_damage_taken;
    long long fastest_floor_seconds;
    long long total_play_seconds;
} Stats;

#endif
