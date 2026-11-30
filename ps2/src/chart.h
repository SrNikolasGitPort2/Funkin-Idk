#ifndef FNF_PS2_CHART_H
#define FNF_PS2_CHART_H

#include <stdint.h>
#include <stdio.h>

#define FNF_PS2_CHART_MAX_NOTES 8192
#define FNF_PS2_CHART_MAX_TEMPOS 128
#define FNF_PS2_CHART_MAX_KINDS 64
#define FNF_PS2_CHART_MAX_EVENTS 256
#define FNF_PS2_CHART_KIND_BYTES 256

#define FNF_PS2_CHART_FLAG_UNPORTED_EVENTS (1u << 0)

typedef struct {
    uint64_t time_us;
    uint16_t data;
    uint32_t sustain_us;
    uint16_t kind_id;
    uint16_t flags;
} FnfChartNote;

typedef struct {
    uint64_t time_us;
    float bpm;
    uint16_t numerator;
    uint16_t denominator;
} FnfChartTempo;

typedef struct {
    uint64_t time_us;
    uint8_t type;
    uint8_t target;
    float value1;
    float value2;
    char name[64];
} FnfChartEvent;

typedef struct {
    uint32_t note_count;
    uint32_t tempo_count;
    uint32_t kind_count;
    uint32_t event_count;
    uint32_t flags;
    FnfChartTempo tempos[FNF_PS2_CHART_MAX_TEMPOS];
    FnfChartNote notes[FNF_PS2_CHART_MAX_NOTES];
    char kinds[FNF_PS2_CHART_MAX_KINDS][FNF_PS2_CHART_KIND_BYTES];
    FnfChartEvent events[FNF_PS2_CHART_MAX_EVENTS];
} FnfChart;

int fnf_chart_load(FILE *stream, FnfChart *chart);
int fnf_chart_load_file(const char *path, FnfChart *chart);

#endif
