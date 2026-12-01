#ifndef FNF_PS2_MENU_H
#define FNF_PS2_MENU_H

#include <stdint.h>

#define FNF_MENU_MAX_SONGS 64
#define FNF_MENU_MAX_WEEKS 32
#define FNF_MENU_MAX_DIFFICULTIES 4
#define FNF_MENU_MAX_WEEK_SONGS 8

#define FNF_MENU_MAIN 0
#define FNF_MENU_FREEPLAY 1
#define FNF_MENU_STORY 2
#define FNF_MENU_OPTIONS 3
#define FNF_MENU_RESULTS 4

#define FNF_MENU_MODE_FREEPLAY 0
#define FNF_MENU_MODE_STORY 1

typedef struct {
    char id[48];
    char name[64];
    char difficulties[FNF_MENU_MAX_DIFFICULTIES][16];
    uint32_t best_scores[FNF_MENU_MAX_DIFFICULTIES];
    uint8_t difficulty_count;
} FnfMenuSong;

typedef struct {
    char id[32];
    char name[64];
    char songs[FNF_MENU_MAX_WEEK_SONGS][48];
    uint8_t song_count;
} FnfMenuWeek;

typedef struct {
    uint8_t screen;
    uint8_t main_selection;
    uint8_t difficulty_selection;
    uint8_t week_selection;
    uint8_t story_song_index;
    uint8_t current_mode;
    uint8_t story_active;
    uint16_t song_selection;
    uint16_t song_count;
    uint16_t week_count;
    uint32_t result_score;
    uint32_t result_misses;
    uint32_t result_combo;
    uint8_t result_accuracy;
    uint8_t result_health;
    uint8_t result_new_best;
    uint16_t current_song_index;
    uint8_t current_difficulty_index;
    uint8_t volume;
    char asset_root[32];
    FnfMenuSong songs[FNF_MENU_MAX_SONGS];
    FnfMenuWeek weeks[FNF_MENU_MAX_WEEKS];
} FnfMenuState;

typedef struct {
    char chart_path[128];
    char audio_path[128];
} FnfMenuLaunch;

void fnf_menu_init(FnfMenuState *menu, const char *song_catalog, const char *week_catalog);
/* Prefer cdrom0:/FNF over mass: when the ELF was started from a disc image (OPL). Call before fnf_menu_init_from_root. */
void fnf_menu_set_booted_from_disc(int booted_from_disc);
void fnf_menu_init_from_root(FnfMenuState *menu);
void fnf_menu_set_results(FnfMenuState *menu, uint32_t score, uint32_t misses, uint32_t combo, uint32_t hits, uint16_t health);
int fnf_menu_update(FnfMenuState *menu, uint16_t pressed_buttons, FnfMenuLaunch *launch);
int fnf_menu_song_finished(FnfMenuState *menu, FnfMenuLaunch *launch);
void fnf_menu_cancel_game(FnfMenuState *menu);

#endif
