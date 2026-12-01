#include "../src/menu.h"
#include "../src/controller.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    FnfMenuState menu;
    FnfMenuLaunch launch;
    FILE *file;

    file = fopen("build/songs_catalog_test.txt", "w");
    assert(file != NULL);
    fputs("bopeebo|Bopeebo|normal,hard\ntutorial|Tutorial|easy,normal,hard\n", file);
    fclose(file);

    file = fopen("build/weeks_catalog_test.txt", "w");
    assert(file != NULL);
    fputs("week1|DADDY DEAREST|bopeebo,tutorial\n", file);
    fclose(file);

    fnf_menu_init(&menu, "build/songs_catalog_test.txt", "build/weeks_catalog_test.txt");
    assert(menu.song_count == 2);
    assert(menu.week_count == 1);
    assert(menu.screen == FNF_MENU_MAIN);

    /* Main menu -> Story Mode -> sequential week songs. */
    assert(!fnf_menu_update(&menu, FNF_PAD_DOWN, &launch));
    assert(menu.main_selection == 1);
    assert(!fnf_menu_update(&menu, FNF_PAD_CROSS, &launch));
    assert(menu.screen == FNF_MENU_STORY);
    assert(fnf_menu_update(&menu, FNF_PAD_CROSS, &launch));
    assert(strcmp(launch.chart_path, "mass:/FNF/songs/bopeebo/normal.fnfchart") == 0);
    fnf_menu_set_results(&menu, 123456, 2, 5, 8, 90);
    assert(menu.screen == FNF_MENU_RESULTS);
    assert(menu.result_accuracy == 80);
    assert(menu.result_new_best == 1);
    assert(menu.songs[0].best_scores[0] == 123456);
    assert(fnf_menu_update(&menu, FNF_PAD_CROSS, &launch));
    assert(strcmp(launch.chart_path, "mass:/FNF/songs/tutorial/normal.fnfchart") == 0);
    fnf_menu_set_results(&menu, 234567, 1, 8, 10, 95);
    assert(menu.result_new_best == 1);
    assert(menu.songs[1].best_scores[1] == 234567);
    assert(!fnf_menu_update(&menu, FNF_PAD_CROSS, &launch));
    assert(menu.screen == FNF_MENU_STORY);

    /* Back to main, open Freeplay and choose a difficulty. */
    assert(!fnf_menu_update(&menu, FNF_PAD_CIRCLE, &launch));
    assert(menu.screen == FNF_MENU_MAIN);
    assert(!fnf_menu_update(&menu, FNF_PAD_UP, &launch));
    assert(menu.main_selection == 0);
    assert(!fnf_menu_update(&menu, FNF_PAD_CROSS, &launch));
    assert(menu.screen == FNF_MENU_FREEPLAY);
    assert(!fnf_menu_update(&menu, FNF_PAD_DOWN, &launch));
    assert(menu.song_selection == 1);
    assert(!fnf_menu_update(&menu, FNF_PAD_RIGHT, &launch));
    assert(!fnf_menu_update(&menu, FNF_PAD_RIGHT, &launch));
    assert(fnf_menu_update(&menu, FNF_PAD_CROSS, &launch));
    assert(strcmp(launch.chart_path, "mass:/FNF/songs/tutorial/hard.fnfchart") == 0);
    assert(strcmp(launch.audio_path, "mass:/FNF/songs/tutorial/song.pcm") == 0);
    fnf_menu_set_results(&menu, 999, 0, 10, 10, 100);
    assert(menu.result_new_best == 1);
    assert(menu.songs[1].best_scores[2] == 999);
    assert(!fnf_menu_update(&menu, FNF_PAD_CROSS, &launch));
    assert(menu.screen == FNF_MENU_FREEPLAY);

    assert(!fnf_menu_update(&menu, FNF_PAD_CIRCLE, &launch));
    assert(menu.screen == FNF_MENU_MAIN);
    assert(!fnf_menu_update(&menu, FNF_PAD_DOWN, &launch));
    assert(!fnf_menu_update(&menu, FNF_PAD_DOWN, &launch));
    assert(menu.main_selection == 2);
    assert(!fnf_menu_update(&menu, FNF_PAD_CROSS, &launch));
    assert(menu.screen == FNF_MENU_OPTIONS);
    assert(menu.volume == 85);
    assert(!fnf_menu_update(&menu, FNF_PAD_LEFT, &launch));
    assert(menu.volume == 80);
    assert(!fnf_menu_update(&menu, FNF_PAD_RIGHT, &launch));
    assert(menu.volume == 85);

    remove("build/songs_catalog_test.txt");
    remove("build/weeks_catalog_test.txt");
    puts("PS2 menu tests: PASS");
    return 0;
}
