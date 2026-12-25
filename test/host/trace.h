/*
 * A recorded trace: what the runs of a test came to when it was recorded, a line a run, "name: hash hash ...", each hash
 * that of all that was seen since the one before it. A test is to see the same again. Hashes tell the run and about when,
 * not what: play the same with the engine as it was then to see it. Recorded anew, once a difference is wanted, with
 * TRACE_RECORD=1 in the environment, and the change of the file is looked at.
 */
#pragma once

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"

static struct {
    FILE    *file;
    bool     records;
    char     run[96];
    uint32_t hash;
    int      marks, runs, others; /* the marks of this run, the runs, those that went otherwise */
    bool     differs;
} trace;

static void trace_open(const char *path)
{
    const char *record = getenv("TRACE_RECORD");
    trace.records      = record && *record;
    trace.file         = fopen(path, trace.records ? "w" : "r");
    if (!trace.file) fprintf(stderr, "%s: no such trace\n", path);
    CHECK(trace.file);
}

static void trace_begin(const char *run)
{
    char was[sizeof trace.run] = "";
    snprintf(trace.run, sizeof trace.run, "%s", run);
    trace.hash = 2166136261u, trace.marks = 0, trace.differs = false, trace.runs++;
    if (!trace.file) return;
    if (trace.records) fprintf(trace.file, "%s:", run);
    else if (fscanf(trace.file, " %95[^:]:", was) != 1 || strcmp(was, trace.run)) {
        fprintf(stderr, "the trace has the run \"%s\" where \"%s\" is\n", was, run);
        trace.differs = true;
    }
}

/* whole numbers seen, by their order */
static void trace_ints(const int32_t *v, int n)
{
    for (int i = 0; i < n; i++) trace.hash = (trace.hash ^ (uint32_t)v[i]) * 16777619u, trace.hash ^= trace.hash >> 15;
}
#define TRACE(...) trace_ints((int32_t[]){__VA_ARGS__}, (int)(sizeof((int32_t[]){__VA_ARGS__}) / sizeof(int32_t)))

__attribute__((unused)) /* not every test sees text */
static void trace_text(const char *s)
{
    do trace_ints(&(int32_t){(unsigned char)*s}, 1);
    while (*s++);
}

/* all that was seen up to here, compared with the record, at a moment to be told of */
static void trace_mark(uint32_t at)
{
    unsigned was = 0;
    trace.marks++;
    if (!trace.file) return;
    if (trace.records) fprintf(trace.file, " %08x", (unsigned)trace.hash);
    else if (!trace.differs && (fscanf(trace.file, "%*[ ]%8x", &was) != 1 || was != trace.hash)) {
        fprintf(stderr, "%s: at %u it goes otherwise than recorded\n", trace.run, (unsigned)at);
        trace.differs = true;
    }
}

/* the run is over; false when it went otherwise than recorded */
static bool trace_end(void)
{
    if (trace.file && trace.records) fputc('\n', trace.file);
    else if (trace.file) {
        int c, more = 0;
        while ((c = fgetc(trace.file)) != '\n' && c != EOF) more++;
        if (more && !trace.differs) fprintf(stderr, "%s: shorter than recorded\n", trace.run), trace.differs = true;
    }
    trace.others += trace.differs;
    return !trace.differs;
}

/* all the runs are over: there are no more of them in the record */
static void trace_close(void)
{
    char c;
    if (!trace.file) return;
    CHECK(trace.records || fscanf(trace.file, " %c", &c) != 1);
    fclose(trace.file);
    CHECK(trace.runs > 0 && trace.others == 0);
}
