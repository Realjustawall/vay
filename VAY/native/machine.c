#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

enum Kind { VAY_TEXT, VAY_TITLE, VAY_INPUT, VAY_OUTPUT, VAY_ADD, VAY_SET, VAY_CALC };
typedef struct {
    enum Kind kind;
    const char *label;
    int slot, a, b, op;
} Row;
#ifdef VAY_IMAGE
#include "image_host.h"
#elif defined(VAY_OBJECT)
#include <stddef.h>
#ifdef _WIN64
_Static_assert(sizeof(Row)==32 && offsetof(Row,label)==8 && offsetof(Row,slot)==16, "Unexpected x64 row layout");
#else
_Static_assert(sizeof(Row)==24 && offsetof(Row,label)==4 && offsetof(Row,slot)==8, "Unexpected x86 row layout");
#endif
extern double values[];
extern const Row rows[];
extern const size_t vay_count;
extern void *controls[];
extern double vay_calc(double, double, int);
#define COUNT vay_count
#else
static double values[] = { /*values*/ };
static const Row rows[] = { /*rows*/ };
#define COUNT (sizeof(rows) / sizeof(rows[0]))
static void *controls[COUNT];
#endif
static const char *error = "";

static int valid(double x) {
    return x >= -9007199254740991.0 && x <= 9007199254740991.0;
}

static void format_number(char *text, double value) {
    if (isnan(value)) { strcpy(text, "—"); return; }
    if (valid(value) && (long long)value == value) {
        snprintf(text, 64, "%lld", (long long)value);
        return;
    }
    for (int digits = 1; digits <= 17; ++digits) {
        snprintf(text, 64, "%.*g", digits, value);
        if (strtod(text, NULL) == value) break;
    }
}

static void input_number(int slot, const char *text) {
    char *end;
    double x = strtod(text, &end);
    values[slot] = end != text && !*end && isfinite(x) ? x : NAN;
    error = "";
}

#ifdef VAY_EVENTS_V1
extern unsigned vay_slots_v1(void);
extern int vay_event_v1(double*,unsigned,unsigned,double);
static void execute(const Row *row){
 static const char *errors[]={"","Invalid storage.","Enter a valid number.","Enter two valid numbers.",
 "Cannot divide by zero.","Number exceeds the supported range.","Invalid event."};
 error=errors[vay_event_v1(values,vay_slots_v1(),(unsigned)(row-rows),0)];
}
#else
static void execute(const Row *row) {
    double next = row->a;
    error = "";
    if (row->kind == VAY_ADD) {
        if (!valid(values[row->slot])) { error = "Enter a valid number."; return; }
        next += values[row->slot];
    } else if (row->kind == VAY_CALC) {
        double x = values[row->a], y = values[row->b];
        if (!valid(x) || !valid(y)) { error = "Enter two valid numbers."; return; }
        if (row->op == 3 && y == 0) { error = "Cannot divide by zero."; return; }
#ifdef VAY_IMAGE
        next = vay_ops[row-rows](values);
#elif defined(VAY_OBJECT)
        next = vay_calc(x,y,row->op);
#else
        switch (row->op) {
            case 0: next = x+y; break;
            case 1: next = x-y; break;
            case 2: next = x*y; break;
            case 3: next = x/y; break;
        }
#endif
    }
    if (!valid(next)) { error = "Number exceeds the supported range."; return; }
    values[row->slot] = next == 0 ? 0 : next;
}

#endif
static void smoke(void) {
    for (size_t i = 0; i < COUNT; i++) {
        const Row *row = &rows[i];
        if (row->kind < VAY_ADD) continue;
        execute(row);
        char value[64];
        format_number(value, values[row->slot]);
        printf("%zu %s %s\n", i, value, error);
    }
}
