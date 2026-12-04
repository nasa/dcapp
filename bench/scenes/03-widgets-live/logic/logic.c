#include "dcapp.h"

#include <math.h>
#include <stdio.h>

#define VALUE_COUNT 100

static double *_values[VALUE_COUNT];

void display_init(DcAppContext *app_ctx, void **user_data) {
    (void)user_data;
    for (int ii = 0; ii < VALUE_COUNT; ii++) {
        char name[8];
        snprintf(name, sizeof(name), "V%03d", ii);
        _values[ii] = (double *)dc_app->get_variable(app_ctx, name);
    }
}

void display_draw(DcAppContext *app_ctx, void *user_data) {
    (void)app_ctx;
    (void)user_data;

    // every change is a function of the frame count, so each run does the same work
    for (int ii = 0; ii < VALUE_COUNT; ii++) {
        if (_values[ii]) *_values[ii] = 100.0 * sin(0.02 * (double)*FRAME + (double)ii);
    }
}

void display_close(DcAppContext *app_ctx, void *user_data) {
    (void)app_ctx;
    (void)user_data;
}
