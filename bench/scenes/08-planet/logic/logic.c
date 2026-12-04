#include "dcapp.h"

#include <math.h>

static int _frame;

void display_init(DcAppContext *app_ctx, void **user_data) {
    (void)app_ctx;
    (void)user_data;
}

void display_draw(DcAppContext *app_ctx, void *user_data) {
    (void)app_ctx;
    (void)user_data;

    // fly a closed loop around the south pole region the data covers, changing height
    // so the terrain detail in view keeps changing; the path depends only on the frame count.
    // one loop is about 31,000 frames, slow enough to follow by eye at a thousand frames a second
    const double t = 0.0002 * (double)_frame;
    *CamLat = -70.0 + 12.0 * sin(t);
    *CamLon = 60.0 * cos(t);
    *CamElev = 250000.0 + 200000.0 * sin(2.0 * t);
    *CamYaw = fmod(0.005 * (double)_frame, 360.0);
    _frame++;
}

void display_close(DcAppContext *app_ctx, void *user_data) {
    (void)app_ctx;
    (void)user_data;
}
