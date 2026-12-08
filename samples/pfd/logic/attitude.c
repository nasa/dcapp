// attitude display
//
// the main view: a flat blue-over-brown horizon that fills its box and moves opposite to
// the aircraft, with a pitch ladder drawn on it. fixed on top are a roll scale, the
// yellow aircraft symbol, the magenta flight director (where the autopilot wants the
// nose), the green flight path marker (where the aircraft is actually going), and a slip
// indicator
//
// * position, size: the view's box (bottom-left corner and size)
// * roll, pitch: aircraft attitude in degrees
// * fd_roll_error, fd_pitch_error: how far the flight director's commanded attitude is
//   from the current one, in degrees
// * flight_path_angle: climb angle in degrees above the horizon
// * drift_angle: degrees the flight path points right of the nose
// * slip: slip indicator deflection, -1 (full left) to 1 (full right)

#include "pfd_common.h"

#define ATTITUDE_PX_PER_DEGREE 10.0f
#define ATTITUDE_ROLL_SCALE_RADIUS 215.0f

// the horizon's own frame: x runs along the horizon and y is pixels above it. turning the
// frame by the roll angle and sliding it down by the pitch is all the "moving" there is
typedef struct _AttitudeFrame {
    DcVec2 center;
    float cos_roll;
    float sin_roll;
    float pitch_px;
} _AttitudeFrame;

static DcVec2 _attitude_point(const _AttitudeFrame *frame, float x, float y) {
    y -= frame->pitch_px;
    return (DcVec2){
        frame->center.x + x * frame->cos_roll - y * frame->sin_roll,
        frame->center.y + x * frame->sin_roll + y * frame->cos_roll,
    };
}

// a band of the horizon frame between two heights, far wider than the view
static void _attitude_band(DcDrawContext *ctx, const _AttitudeFrame *frame, float y0, float y1, DcVec4 color) {
    dc_draw->quad_filled(ctx, _attitude_point(frame, -1400.0f, y0), _attitude_point(frame, 1400.0f, y0),
                         _attitude_point(frame, 1400.0f, y1), _attitude_point(frame, -1400.0f, y1), color);
}

// one half of a chevron (the aircraft symbol and the flight director share the shape),
// turned by angle_degrees about its nose
static void _attitude_chevron_half(DcDrawContext *ctx, DcVec2 nose, float angle_degrees, float side, float outer, float inner, float drop, DcVec4 color) {
    float angle = angle_degrees * PFD_PI / 180.0f;
    float c = cosf(angle);
    float s = sinf(angle);
    const DcVec2 local[3] = {{0.0f, 0.0f}, {side * outer, -drop}, {side * inner, -drop}};

    DcVec2 points[3];
    for (int ii = 0; ii < 3; ii++) {
        points[ii] = (DcVec2){nose.x + local[ii].x * c - local[ii].y * s, nose.y + local[ii].x * s + local[ii].y * c};
    }
    dc_draw->convex_polygon_filled(ctx, points, 3, color);
    dc_draw->polygon(ctx, points, 3, (DcStroke){.color = PFD_BLACK, .width = 1.5f});
}

static void draw_attitude(DcDrawContext *ctx, DcVec2 position, DcVec2 size, float roll, float pitch, float fd_roll_error, float fd_pitch_error, float flight_path_angle, float drift_angle, float slip) {
    const DcStroke white = {.color = PFD_WHITE, .width = 3.0f};
    DcVec2 center = {position.x + size.x * 0.5f, position.y + size.y * 0.5f};

    // a right bank turns the world counterclockwise, and pitching up slides it down
    float roll_radians = roll * PFD_PI / 180.0f;
    _AttitudeFrame frame = {center, cosf(roll_radians), sinf(roll_radians), pitch * ATTITUDE_PX_PER_DEGREE};

    pfd_clip_rect_begin(ctx, position, size);

    //- sky and ground
    // the draw api fills with flat colors, so each half is a stack of bands that fade
    // from the horizon outward
    const DcVec4 sky_low = {0.25f, 0.58f, 0.93f, 1.0f};
    const DcVec4 sky_high = {0.04f, 0.25f, 0.61f, 1.0f};
    const DcVec4 ground_high = {0.60f, 0.35f, 0.13f, 1.0f};
    const DcVec4 ground_low = {0.29f, 0.16f, 0.06f, 1.0f};
    enum {
        BANDS = 14
    };
    for (int ii = 0; ii < BANDS; ii++) {
        float t0 = (float)ii / BANDS;
        float t1 = (float)(ii + 1) / BANDS;
        float far_edge = ii == BANDS - 1 ? 3000.0f : t1 * 600.0f;
        _attitude_band(ctx, &frame, t0 * 600.0f, far_edge, pfd_mix(sky_low, sky_high, t0));
        _attitude_band(ctx, &frame, -far_edge, -t0 * 600.0f, pfd_mix(ground_high, ground_low, t0));
    }

    // lines on the ground that converge at the horizon give it depth
    const DcStroke ground_line = {.color = {0.0f, 0.0f, 0.0f, 0.13f}, .width = 2.0f};
    for (int ii = -14; ii <= 14; ii++) {
        dc_draw->line(ctx, _attitude_point(&frame, (float)ii * 18.0f, 0.0f), _attitude_point(&frame, (float)ii * 260.0f, -700.0f), ground_line);
    }
    const float depths[] = {8.0f, 20.0f, 38.0f, 64.0f, 100.0f, 150.0f, 220.0f, 320.0f};
    for (int ii = 0; ii < 8; ii++) {
        dc_draw->line(ctx, _attitude_point(&frame, -1400.0f, -depths[ii]), _attitude_point(&frame, 1400.0f, -depths[ii]), ground_line);
    }
    dc_draw->line(ctx, _attitude_point(&frame, -1400.0f, 0.0f), _attitude_point(&frame, 1400.0f, 0.0f), white);

    //- pitch ladder
    // long numbered bars every 10 degrees, shorter ones at 5 and 2.5. the end ticks on the
    // long bars point toward the horizon
    for (int step = -12; step <= 12; step++) {
        if (step == 0) continue;
        float degrees = (float)step * 2.5f;
        float y = degrees * ATTITUDE_PX_PER_DEGREE;

        if (step % 4 == 0) {
            float tick = degrees > 0.0f ? -10.0f : 10.0f;
            for (float side = -1.0f; side <= 1.0f; side += 2.0f) {
                dc_draw->line(ctx, _attitude_point(&frame, side * 95.0f, y), _attitude_point(&frame, side * 34.0f, y), white);
                dc_draw->line(ctx, _attitude_point(&frame, side * 95.0f, y), _attitude_point(&frame, side * 95.0f, y + tick), white);

                char label[4];
                snprintf(label, sizeof(label), "%d", abs((int)degrees));
                dc_draw->text_ex(ctx, _attitude_point(&frame, side * 120.0f, y), label, (DcTextStyle){.color = PFD_WHITE, .size = 20.0f},
                                 (DcPlacement){.rotation_degrees = roll, .local_align_x = DC_ALIGN_CENTER, .local_align_y = DC_ALIGN_MIDDLE}, NULL);
            }
        } else {
            float half_width = step % 2 == 0 ? 48.0f : 24.0f;
            dc_draw->line(ctx, _attitude_point(&frame, -half_width, y), _attitude_point(&frame, half_width, y), (DcStroke){.color = PFD_WHITE, .width = 2.0f});
        }
    }

    //- roll scale, fixed to the view
    DcVec2 arc[41];
    for (int ii = 0; ii <= 40; ii++) {
        arc[ii] = pfd_polar(center, ATTITUDE_ROLL_SCALE_RADIUS, -60.0f + 3.0f * (float)ii);
    }
    dc_draw->polyline(ctx, arc, 41, (DcStroke){.color = PFD_WHITE, .width = 2.5f});

    const float marks[] = {10.0f, 20.0f, 30.0f, 45.0f, 60.0f};
    for (int ii = 0; ii < 5; ii++) {
        float length = (marks[ii] == 30.0f || marks[ii] == 60.0f) ? 20.0f : 11.0f;
        for (float side = -1.0f; side <= 1.0f; side += 2.0f) {
            dc_draw->line(ctx, pfd_polar(center, ATTITUDE_ROLL_SCALE_RADIUS, side * marks[ii]), pfd_polar(center, ATTITUDE_ROLL_SCALE_RADIUS + length, side * marks[ii]), white);
        }
    }
    DcVec2 zero_mark[3] = {
        pfd_polar_offset(center, 0.0f, ATTITUDE_ROLL_SCALE_RADIUS, 0.0f),
        pfd_polar_offset(center, 0.0f, ATTITUDE_ROLL_SCALE_RADIUS + 20.0f, 11.0f),
        pfd_polar_offset(center, 0.0f, ATTITUDE_ROLL_SCALE_RADIUS + 20.0f, -11.0f),
    };
    dc_draw->convex_polygon_filled(ctx, zero_mark, 3, PFD_WHITE);

    // the bank pointer turns with the horizon and reads against the fixed scale; the bar
    // under it slides sideways with slip
    DcVec2 pointer[3] = {
        pfd_polar_offset(center, -roll, ATTITUDE_ROLL_SCALE_RADIUS - 3.0f, 0.0f),
        pfd_polar_offset(center, -roll, ATTITUDE_ROLL_SCALE_RADIUS - 24.0f, 12.0f),
        pfd_polar_offset(center, -roll, ATTITUDE_ROLL_SCALE_RADIUS - 24.0f, -12.0f),
    };
    dc_draw->polygon(ctx, pointer, 3, white);

    float slip_offset = slip * 16.0f;
    DcVec2 slip_bar[4] = {
        pfd_polar_offset(center, -roll, ATTITUDE_ROLL_SCALE_RADIUS - 28.0f, slip_offset + 12.0f),
        pfd_polar_offset(center, -roll, ATTITUDE_ROLL_SCALE_RADIUS - 28.0f, slip_offset - 12.0f),
        pfd_polar_offset(center, -roll, ATTITUDE_ROLL_SCALE_RADIUS - 35.0f, slip_offset - 12.0f),
        pfd_polar_offset(center, -roll, ATTITUDE_ROLL_SCALE_RADIUS - 35.0f, slip_offset + 12.0f),
    };
    dc_draw->convex_polygon_filled(ctx, slip_bar, 4, PFD_WHITE);
    dc_draw->polygon(ctx, slip_bar, 4, (DcStroke){.color = PFD_BLACK, .width = 1.0f});

    //- flight director, then the aircraft symbol over it
    // the director sits where the nose should be: fly the yellow chevron up into it
    DcVec2 director_nose = {center.x, center.y + fd_pitch_error * ATTITUDE_PX_PER_DEGREE + 16.0f};
    _attitude_chevron_half(ctx, director_nose, -fd_roll_error, -1.0f, 150.0f, 96.0f, 46.0f, PFD_MAGENTA);
    _attitude_chevron_half(ctx, director_nose, -fd_roll_error, 1.0f, 150.0f, 96.0f, 46.0f, PFD_MAGENTA);

    _attitude_chevron_half(ctx, center, 0.0f, -1.0f, 120.0f, 62.0f, 38.0f, PFD_YELLOW);
    _attitude_chevron_half(ctx, center, 0.0f, 1.0f, 120.0f, 62.0f, 38.0f, PFD_YELLOW);
    for (float side = -1.0f; side <= 1.0f; side += 2.0f) {
        DcVec2 wing_position = {center.x + (side > 0.0f ? 190.0f : -235.0f), center.y - 4.0f};
        dc_draw->rect_filled(ctx, (DcVec2){wing_position.x - 1.5f, wing_position.y - 1.5f}, (DcVec2){48.0f, 11.0f}, PFD_BLACK);
        dc_draw->rect_filled(ctx, wing_position, (DcVec2){45.0f, 8.0f}, PFD_YELLOW);
    }

    //- flight path marker
    // drawn in the horizon's frame, so it shows the climb angle against the ladder
    const DcStroke green = {.color = PFD_GREEN, .width = 3.0f};
    DcVec2 marker = _attitude_point(&frame, drift_angle * ATTITUDE_PX_PER_DEGREE, flight_path_angle * ATTITUDE_PX_PER_DEGREE);
    dc_draw->circle(ctx, marker, 10.0f, green);
    dc_draw->line(ctx, (DcVec2){marker.x - 26.0f, marker.y}, (DcVec2){marker.x - 10.0f, marker.y}, green);
    dc_draw->line(ctx, (DcVec2){marker.x + 10.0f, marker.y}, (DcVec2){marker.x + 26.0f, marker.y}, green);
    dc_draw->line(ctx, (DcVec2){marker.x, marker.y + 10.0f}, (DcVec2){marker.x, marker.y + 20.0f}, green);

    pfd_clip_end(ctx);
}
