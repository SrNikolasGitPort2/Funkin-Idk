#include "../src/chart.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#if defined(__GNUC__)
#define TEST_PACKED __attribute__((packed))
#else
#define TEST_PACKED
#endif

typedef struct TEST_PACKED {
    char magic[8];
    unsigned short version;
    unsigned short header_size;
    unsigned int note_count;
    unsigned int tempo_count;
    unsigned int kind_count;
    unsigned int event_count;
    unsigned int flags;
} TestHeader;

typedef struct TEST_PACKED {
    unsigned long long time_us;
    float bpm;
    unsigned short numerator;
    unsigned short denominator;
} TestTempo;

typedef struct TEST_PACKED {
    unsigned long long time_us;
    unsigned short data;
    unsigned int sustain_us;
    unsigned short kind_id;
    unsigned short flags;
} TestNote;

typedef struct TEST_PACKED {
    unsigned long long time_us;
    unsigned char type;
    unsigned char target;
    unsigned short name_length;
    float value1;
    float value2;
} TestEvent;

int main(void)
{
    FILE *file = tmpfile();
    TestHeader header = {{'F','N','F','P','S','2','C','\0'}, 2, 32, 2, 1, 1, 1, 0};
    TestTempo tempo = {0, 120.0f, 4, 4};
    TestNote notes[2] = {
        {500000, 0, 250000, 0, 0},
        {1000000, 3, 0, 1, 0}
    };
    const unsigned char kind_length = 9;
    const char kind[] = "Hurt Note";
    TestEvent event = {250000, 1, 1, 0, 12.0f, -4.0f};
    FnfChart chart;

    assert(file != NULL);
    assert(fwrite(&header, sizeof(header), 1, file) == 1);
    assert(fwrite(&tempo, sizeof(tempo), 1, file) == 1);
    assert(fwrite(notes, sizeof(notes), 1, file) == 1);
    assert(fwrite(&kind_length, sizeof(kind_length), 1, file) == 1);
    assert(fwrite(kind, 1, kind_length, file) == kind_length);
    assert(fwrite(&event, sizeof(event), 1, file) == 1);
    rewind(file);

    assert(fnf_chart_load(file, &chart));
    assert(chart.note_count == 2);
    assert(chart.tempo_count == 1);
    assert(chart.kind_count == 1);
    assert(chart.event_count == 1);
    assert(chart.events[0].type == 1);
    assert(chart.events[0].target == 1);
    assert(chart.events[0].value1 == 12.0f);
    assert(chart.events[0].value2 == -4.0f);
    assert(chart.notes[0].time_us == 500000);
    assert(chart.notes[0].sustain_us == 250000);
    assert(chart.notes[1].data == 3);
    assert(strcmp(chart.kinds[0], "Hurt Note") == 0);
    fclose(file);

    puts("PS2 chart loader tests: PASS");
    return 0;
}
