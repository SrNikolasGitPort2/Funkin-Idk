/*
 * Loader for the compact .fnfchart format emitted by tools/convert_chart.py.
 * The file format is little-endian and deliberately uses bounded arrays.
 */
#include "chart.h"

#include <math.h>
#include <string.h>

#if defined(__GNUC__)
#define FNF_PACKED __attribute__((packed))
#else
#define FNF_PACKED
#endif

typedef struct FNF_PACKED {
    char magic[8];
    uint16_t version;
    uint16_t header_size;
    uint32_t note_count;
    uint32_t tempo_count;
    uint32_t kind_count;
    uint32_t event_count;
    uint32_t flags;
} FnfChartWireHeader;

typedef struct FNF_PACKED {
    uint64_t time_us;
    float bpm;
    uint16_t numerator;
    uint16_t denominator;
} FnfChartWireTempo;

typedef struct FNF_PACKED {
    uint64_t time_us;
    uint16_t data;
    uint32_t sustain_us;
    uint16_t kind_id;
    uint16_t flags;
} FnfChartWireNote;

typedef struct FNF_PACKED {
    uint64_t time_us;
    uint8_t type;
    uint8_t target;
    uint16_t name_length;
    float value1;
    float value2;
} FnfChartWireEvent;

static const char chart_magic[8] = {'F', 'N', 'F', 'P', 'S', '2', 'C', '\0'};

int fnf_chart_load(FILE *stream, FnfChart *chart)
{
    FnfChartWireHeader header;
    uint32_t i;

    if (stream == NULL || chart == NULL) return 0;
    memset(chart, 0, sizeof(*chart));

    if (fread(&header, sizeof(header), 1, stream) != 1) return 0;
    if (memcmp(header.magic, chart_magic, sizeof(chart_magic)) != 0) return 0;
    if (header.version != 2 || header.header_size != sizeof(header)) return 0;
    if (header.note_count > FNF_PS2_CHART_MAX_NOTES ||
        header.tempo_count > FNF_PS2_CHART_MAX_TEMPOS ||
        header.kind_count > FNF_PS2_CHART_MAX_KINDS ||
        header.event_count > FNF_PS2_CHART_MAX_EVENTS) return 0;

    chart->note_count = header.note_count;
    chart->tempo_count = header.tempo_count;
    chart->kind_count = header.kind_count;
    chart->event_count = header.event_count;
    chart->flags = header.flags;

    for (i = 0; i < chart->tempo_count; ++i) {
        FnfChartWireTempo wire;
        if (fread(&wire, sizeof(wire), 1, stream) != 1) return 0;
        if (!isfinite(wire.bpm) || wire.bpm <= 0.0f || wire.numerator == 0 || wire.denominator == 0) return 0;
        chart->tempos[i].time_us = wire.time_us;
        chart->tempos[i].bpm = wire.bpm;
        chart->tempos[i].numerator = wire.numerator;
        chart->tempos[i].denominator = wire.denominator;
    }

    for (i = 0; i < chart->note_count; ++i) {
        FnfChartWireNote wire;
        if (fread(&wire, sizeof(wire), 1, stream) != 1) return 0;
        if (wire.kind_id > chart->kind_count) return 0;
        chart->notes[i].time_us = wire.time_us;
        chart->notes[i].data = wire.data;
        chart->notes[i].sustain_us = wire.sustain_us;
        chart->notes[i].kind_id = wire.kind_id;
        chart->notes[i].flags = wire.flags;
    }

    for (i = 0; i < chart->kind_count; ++i) {
        unsigned char length;
        if (fread(&length, sizeof(length), 1, stream) != 1) return 0;
        if (length >= sizeof(chart->kinds[i])) return 0;
        if (fread(chart->kinds[i], 1, length, stream) != length) return 0;
        chart->kinds[i][length] = '\0';
    }

    for (i = 0; i < chart->event_count; ++i) {
        FnfChartWireEvent wire;
        if (fread(&wire, sizeof(wire), 1, stream) != 1) return 0;
        if (wire.name_length >= sizeof(chart->events[i].name) ||
            !isfinite(wire.value1) || !isfinite(wire.value2)) return 0;
        if (fread(chart->events[i].name, 1, wire.name_length, stream) != wire.name_length) return 0;
        chart->events[i].name[wire.name_length] = '\0';
        chart->events[i].time_us = wire.time_us;
        chart->events[i].type = wire.type;
        chart->events[i].target = wire.target;
        chart->events[i].value1 = wire.value1;
        chart->events[i].value2 = wire.value2;
    }

    return 1;
}

int fnf_chart_load_file(const char *path, FnfChart *chart)
{
    FILE *stream;
    int result;

    if (path == NULL || chart == NULL) return 0;
    stream = fopen(path, "rb");
    if (stream == NULL) return 0;

    result = fnf_chart_load(stream, chart);
    fclose(stream);
    return result;
}
