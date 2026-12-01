/*
 * Compact USB catalog-driven main menu, Freeplay selector and Story Mode playlist.
 */
#include "menu.h"

#include "controller.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_field(char *destination, size_t capacity, const char *source)
{
    if (capacity == 0) return;
    if (source == 0) source = "";
    snprintf(destination, capacity, "%s", source);
}

static void load_config(FnfMenuState *menu)
{
    char path[96];
    unsigned int volume = 85;
    FILE *file;

    if (menu == 0) return;
    menu->volume = 85;
    if (snprintf(path, sizeof(path), "%s/config.txt", menu->asset_root) >= (int)sizeof(path)) return;
    file = fopen(path, "r");
    if (file == 0) return;
    if (fscanf(file, "volume=%u", &volume) == 1 && volume <= 100) {
        menu->volume = (uint8_t)volume;
    }
    fclose(file);
}

static void save_config(const FnfMenuState *menu)
{
    char path[96];
    FILE *file;

    if (menu == 0) return;
    if (snprintf(path, sizeof(path), "%s/config.txt", menu->asset_root) >= (int)sizeof(path)) return;
    file = fopen(path, "w");
    if (file == 0) return;
    fprintf(file, "volume=%u\n", (unsigned int)menu->volume);
    fclose(file);
}

static void load_songs(FnfMenuState *menu, const char *path)
{
    char line[256];
    FILE *file;
    if (path == 0 || menu == 0) return;
    file = fopen(path, "r");
    if (file == 0) return;

    while (menu->song_count < FNF_MENU_MAX_SONGS && fgets(line, sizeof(line), file) != 0) {
        char *id;
        char *name;
        char *difficulty_list;
        char *difficulty;
        FnfMenuSong *song;
        size_t length = strlen(line);

        while (length > 0 && (line[length - 1] == '\n' || line[length - 1] == '\r')) {
            line[--length] = '\0';
        }
        id = strtok(line, "|");
        name = strtok(0, "|");
        difficulty_list = strtok(0, "|");
        if (id == 0 || name == 0 || difficulty_list == 0) continue;

        song = &menu->songs[menu->song_count];
        memset(song, 0, sizeof(*song));
        copy_field(song->id, sizeof(song->id), id);
        copy_field(song->name, sizeof(song->name), name);

        difficulty = strtok(difficulty_list, ",");
        while (difficulty != 0 && song->difficulty_count < FNF_MENU_MAX_DIFFICULTIES) {
            copy_field(song->difficulties[song->difficulty_count],
                       sizeof(song->difficulties[0]), difficulty);
            ++song->difficulty_count;
            difficulty = strtok(0, ",");
        }

        if (song->difficulty_count > 0) ++menu->song_count;
    }
    fclose(file);
}

static void load_weeks(FnfMenuState *menu, const char *path)
{
    char line[256];
    FILE *file;
    if (path == 0 || menu == 0) return;
    file = fopen(path, "r");
    if (file == 0) return;

    while (menu->week_count < FNF_MENU_MAX_WEEKS && fgets(line, sizeof(line), file) != 0) {
        char *id;
        char *name;
        char *song_list;
        char *song_id;
        FnfMenuWeek *week;
        size_t length = strlen(line);

        while (length > 0 && (line[length - 1] == '\n' || line[length - 1] == '\r')) {
            line[--length] = '\0';
        }
        id = strtok(line, "|");
        name = strtok(0, "|");
        song_list = strtok(0, "|");
        if (id == 0 || name == 0 || song_list == 0) continue;

        week = &menu->weeks[menu->week_count];
        memset(week, 0, sizeof(*week));
        copy_field(week->id, sizeof(week->id), id);
        copy_field(week->name, sizeof(week->name), name);

        song_id = strtok(song_list, ",");
        while (song_id != 0 && week->song_count < FNF_MENU_MAX_WEEK_SONGS) {
            copy_field(week->songs[week->song_count], sizeof(week->songs[0]), song_id);
            ++week->song_count;
            song_id = strtok(0, ",");
        }

        if (week->song_count > 0) ++menu->week_count;
    }
    fclose(file);
}

static int find_song(const FnfMenuState *menu, const char *song_id)
{
    uint16_t i;
    for (i = 0; i < menu->song_count; ++i) {
        if (strcmp(menu->songs[i].id, song_id) == 0) return (int)i;
    }
    return -1;
}

static void load_scores(FnfMenuState *menu)
{
    char path[96];
    char line[160];
    FILE *file;

    if (menu == 0) return;
    if (snprintf(path, sizeof(path), "%s/scores.txt", menu->asset_root) >= (int)sizeof(path)) return;
    file = fopen(path, "r");
    if (file == 0) return;

    while (fgets(line, sizeof(line), file) != 0) {
        char *song_id = strtok(line, "|");
        char *difficulty_id = strtok(0, "|");
        char *score_text = strtok(0, "|");
        unsigned long score;
        uint16_t song_index;
        if (song_id == 0 || difficulty_id == 0 || score_text == 0) continue;
        score = strtoul(score_text, 0, 10);

        for (song_index = 0; song_index < menu->song_count; ++song_index) {
            FnfMenuSong *song = &menu->songs[song_index];
            uint8_t difficulty_index;
            if (strcmp(song->id, song_id) != 0) continue;
            for (difficulty_index = 0; difficulty_index < song->difficulty_count; ++difficulty_index) {
                if (strcmp(song->difficulties[difficulty_index], difficulty_id) == 0 &&
                    score > song->best_scores[difficulty_index]) {
                    song->best_scores[difficulty_index] = (uint32_t)score;
                }
            }
        }
    }
    fclose(file);
}

static void save_scores(const FnfMenuState *menu)
{
    char path[96];
    FILE *file;
    uint16_t song_index;

    if (menu == 0) return;
    if (snprintf(path, sizeof(path), "%s/scores.txt", menu->asset_root) >= (int)sizeof(path)) return;
    file = fopen(path, "w");
    if (file == 0) return;

    for (song_index = 0; song_index < menu->song_count; ++song_index) {
        const FnfMenuSong *song = &menu->songs[song_index];
        uint8_t difficulty_index;
        for (difficulty_index = 0; difficulty_index < song->difficulty_count; ++difficulty_index) {
            if (song->best_scores[difficulty_index] == 0) continue;
            fprintf(file, "%s|%s|%lu\n", song->id, song->difficulties[difficulty_index],
                    (unsigned long)song->best_scores[difficulty_index]);
        }
    }
    fclose(file);
}

static int build_launch(FnfMenuState *menu, uint16_t song_index,
                        uint8_t difficulty_index, FnfMenuLaunch *launch)
{
    const FnfMenuSong *song;
    const char *difficulty;

    if (menu == 0 || launch == 0 || song_index >= menu->song_count) return 0;
    song = &menu->songs[song_index];
    if (song->difficulty_count == 0) return 0;
    if (difficulty_index >= song->difficulty_count) difficulty_index = 0;
    difficulty = song->difficulties[difficulty_index];
    menu->current_song_index = song_index;
    menu->current_difficulty_index = difficulty_index;

    if (snprintf(launch->chart_path, sizeof(launch->chart_path),
                 "%s/songs/%s/%s.fnfchart", menu->asset_root, song->id, difficulty) >=
        (int)sizeof(launch->chart_path)) return 0;
    if (snprintf(launch->audio_path, sizeof(launch->audio_path),
                 "%s/songs/%s/song.pcm", menu->asset_root, song->id) >=
        (int)sizeof(launch->audio_path)) return 0;
    return 1;
}

static int start_story_song(FnfMenuState *menu, FnfMenuLaunch *launch)
{
    FnfMenuWeek *week;
    if (menu->week_selection >= menu->week_count) return 0;
    week = &menu->weeks[menu->week_selection];

    while (menu->story_song_index < week->song_count) {
        const char *song_id = week->songs[menu->story_song_index];
        int song_index = find_song(menu, song_id);
        if (song_index >= 0) {
            FnfMenuSong *song = &menu->songs[song_index];
            uint8_t difficulty = 0;
            uint8_t i;
            for (i = 0; i < song->difficulty_count; ++i) {
                if (strcmp(song->difficulties[i], "normal") == 0) {
                    difficulty = i;
                    break;
                }
            }
            menu->current_mode = FNF_MENU_MODE_STORY;
            return build_launch(menu, (uint16_t)song_index, difficulty, launch);
        }
        ++menu->story_song_index;
    }

    menu->story_active = 0;
    menu->screen = FNF_MENU_STORY;
    return 0;
}

void fnf_menu_set_results(FnfMenuState *menu, uint32_t score, uint32_t misses,
                          uint32_t combo, uint32_t hits, uint16_t health)
{
    uint32_t judged;
    if (menu == 0) return;
    menu->result_new_best = 0;
    menu->result_score = score;
    menu->result_misses = misses;
    menu->result_combo = combo;
    menu->result_health = (uint8_t)(health >= 1000 ? 100 : health / 10);
    judged = hits + misses;
    menu->result_accuracy = judged == 0 ? 0 : (uint8_t)((hits * 100u) / judged);
    if (menu->current_song_index < menu->song_count &&
        menu->current_difficulty_index < menu->songs[menu->current_song_index].difficulty_count) {
        uint32_t *best = &menu->songs[menu->current_song_index].best_scores[menu->current_difficulty_index];
        if (score > *best) {
            *best = score;
            menu->result_new_best = 1;
            save_scores(menu);
        }
    }
    menu->screen = FNF_MENU_RESULTS;
}

void fnf_menu_init(FnfMenuState *menu, const char *song_catalog, const char *week_catalog)
{
    if (menu == 0) return;
    memset(menu, 0, sizeof(*menu));
    menu->screen = FNF_MENU_MAIN;
    menu->current_mode = FNF_MENU_MODE_FREEPLAY;
    copy_field(menu->asset_root, sizeof(menu->asset_root), "mass:/FNF");
    menu->volume = 85;
    load_songs(menu, song_catalog);
    load_weeks(menu, week_catalog);
    load_config(menu);
    load_scores(menu);
}

int fnf_menu_update(FnfMenuState *menu, uint16_t pressed_buttons, FnfMenuLaunch *launch)
{
    if (menu == 0 || launch == 0) return 0;

    if (pressed_buttons & FNF_PAD_CIRCLE) {
        if (menu->screen == FNF_MENU_RESULTS) {
            if (menu->story_active) {
                menu->story_active = 0;
                menu->screen = FNF_MENU_STORY;
            } else {
                menu->screen = FNF_MENU_FREEPLAY;
            }
        } else if (menu->screen != FNF_MENU_MAIN) {
            menu->screen = FNF_MENU_MAIN;
            menu->story_active = 0;
        }
        return 0;
    }

    switch (menu->screen) {
        case FNF_MENU_MAIN:
            if (pressed_buttons & FNF_PAD_UP) {
                menu->main_selection = (uint8_t)((menu->main_selection + 2) % 3);
            }
            if (pressed_buttons & FNF_PAD_DOWN) {
                menu->main_selection = (uint8_t)((menu->main_selection + 1) % 3);
            }
            if (pressed_buttons & FNF_PAD_CROSS) {
                if (menu->main_selection == 0) {
                    menu->screen = FNF_MENU_FREEPLAY;
                } else if (menu->main_selection == 1) {
                    menu->screen = FNF_MENU_STORY;
                } else {
                    menu->screen = FNF_MENU_OPTIONS;
                }
            }
            break;

        case FNF_MENU_FREEPLAY:
            if (menu->song_count == 0) break;
            if (pressed_buttons & FNF_PAD_UP) {
                menu->song_selection = (uint16_t)(
                    (menu->song_selection + menu->song_count - 1) % menu->song_count
                );
                menu->difficulty_selection = 0;
            }
            if (pressed_buttons & FNF_PAD_DOWN) {
                menu->song_selection = (uint16_t)((menu->song_selection + 1) % menu->song_count);
                menu->difficulty_selection = 0;
            }
            if (pressed_buttons & FNF_PAD_LEFT) {
                const FnfMenuSong *song = &menu->songs[menu->song_selection];
                if (song->difficulty_count > 0) {
                    menu->difficulty_selection = (uint8_t)(
                        (menu->difficulty_selection + song->difficulty_count - 1) % song->difficulty_count
                    );
                }
            }
            if (pressed_buttons & FNF_PAD_RIGHT) {
                const FnfMenuSong *song = &menu->songs[menu->song_selection];
                if (song->difficulty_count > 0) {
                    menu->difficulty_selection = (uint8_t)(
                        (menu->difficulty_selection + 1) % song->difficulty_count
                    );
                }
            }
            if (pressed_buttons & FNF_PAD_CROSS) {
                menu->current_mode = FNF_MENU_MODE_FREEPLAY;
                return build_launch(menu, menu->song_selection, menu->difficulty_selection, launch);
            }
            break;

        case FNF_MENU_STORY:
            if (menu->week_count == 0) break;
            if (pressed_buttons & FNF_PAD_UP) {
                menu->week_selection = (uint8_t)(
                    (menu->week_selection + menu->week_count - 1) % menu->week_count
                );
            }
            if (pressed_buttons & FNF_PAD_DOWN) {
                menu->week_selection = (uint8_t)((menu->week_selection + 1) % menu->week_count);
            }
            if (pressed_buttons & FNF_PAD_CROSS) {
                menu->story_active = 1;
                menu->story_song_index = 0;
                return start_story_song(menu, launch);
            }
            break;

        case FNF_MENU_RESULTS:
            if (pressed_buttons & FNF_PAD_CROSS) {
                return fnf_menu_song_finished(menu, launch);
            }
            break;

        case FNF_MENU_OPTIONS:
            if ((pressed_buttons & FNF_PAD_LEFT) && menu->volume >= 5) {
                menu->volume = (uint8_t)(menu->volume - 5);
                save_config(menu);
            }
            if ((pressed_buttons & FNF_PAD_RIGHT) && menu->volume <= 95) {
                menu->volume = (uint8_t)(menu->volume + 5);
                save_config(menu);
            }
            if (pressed_buttons & FNF_PAD_CROSS) save_config(menu);
            break;

        default:
            break;
    }

    return 0;
}

int fnf_menu_song_finished(FnfMenuState *menu, FnfMenuLaunch *launch)
{
    if (menu == 0 || launch == 0) return 0;
    if (menu->story_active && menu->current_mode == FNF_MENU_MODE_STORY) {
        ++menu->story_song_index;
        return start_story_song(menu, launch);
    }

    menu->screen = FNF_MENU_FREEPLAY;
    return 0;
}

static int menu_booted_from_disc;

void fnf_menu_set_booted_from_disc(int booted_from_disc)
{
    menu_booted_from_disc = booted_from_disc != 0;
}

void fnf_menu_init_from_root(FnfMenuState *menu)
{
    static const char *const usb_first[] = {"mass0:/FNF", "mass:/FNF", "cdrom0:/FNF", "host:FNF"};
    static const char *const disc_first[] = {"cdrom0:/FNF", "host:FNF", "mass0:/FNF", "mass:/FNF"};
    /* Booted from a disc image (OPL): the assets live on the ISO, and probing mass: first would touch USB. */
    const char *const *roots = menu_booted_from_disc ? disc_first : usb_first;
    size_t i;

    if (menu == 0) return;
    for (i = 0; i < 4; ++i) {
        char song_catalog[96];
        char week_catalog[96];

        memset(menu, 0, sizeof(*menu));
        menu->screen = FNF_MENU_MAIN;
        menu->current_mode = FNF_MENU_MODE_FREEPLAY;
        copy_field(menu->asset_root, sizeof(menu->asset_root), roots[i]);

        if (snprintf(song_catalog, sizeof(song_catalog), "%s/songs/catalog.txt", roots[i]) >=
            (int)sizeof(song_catalog)) continue;
        if (snprintf(week_catalog, sizeof(week_catalog), "%s/weeks/catalog.txt", roots[i]) >=
            (int)sizeof(week_catalog)) continue;

        load_songs(menu, song_catalog);
        load_weeks(menu, week_catalog);
        if (menu->song_count > 0 || menu->week_count > 0) {
            load_config(menu);
            load_scores(menu);
            return;
        }
    }
    copy_field(menu->asset_root, sizeof(menu->asset_root), roots[0]);
    load_config(menu);
    load_scores(menu);
}

void fnf_menu_cancel_game(FnfMenuState *menu)
{
    if (menu == 0) return;
    if (menu->story_active) {
        menu->story_active = 0;
        menu->screen = FNF_MENU_STORY;
    } else {
        menu->screen = FNF_MENU_FREEPLAY;
    }
}
