// flight display
//
// pfd.xml declares the flight and engine values as variables, draws the static parts
// (panel backgrounds, labels, text readouts bound to those variables, logos), and has
// one <DrawFunction Name="draw_pfd"/>. this file does two things:
//
//   1. display_draw() flies a scripted demo flight and writes the variables
//   2. draw_pfd() lays out the moving instruments, each one a function in its own file
//
// the instrument functions never read a variable themselves. draw_pfd() reads each one
// and passes plain numbers in, so every instrument can be reused with any data source.
//
// to drive the display from a real simulation, bind the same variables to trick or
// edge in pfd.xml and delete the demo flight below; none of the drawing changes

#include "pfd_common.h"

#include <time.h>

// each instrument lives in its own file and is included here, so the display still
// builds as one library from this file
#include "adi.c"
#include "altitude_tape.c"
#include "attitude.c"
#include "deviation.c"
#include "gauges.c"
#include "hsi.c"
#include "speed_tape.c"
#include "vsi.c"

#define DEG_TO_RAD (3.14159265358979323846 / 180.0)

// the angle between where the aircraft points and where it travels. pitch minus this is
// the climb or descent angle
#define ANGLE_OF_ATTACK 2.5

//~ state

// private to this file, so it lives in user_data rather than in xml variables. dcapp
// hands the same pointer to every callback and draw function of this display
typedef struct PfdState {
    DcTextureId ball;
    double time;
    double speed_trend; // knots gained over the next six seconds, smoothed
} PfdState;

//~ lifecycle

void display_init(DcAppContext *app_ctx, void **user_data) {
    PfdState *state = calloc(1, sizeof(PfdState));
    *user_data = state;
    if (!state) return;

    // paths are relative to pfd.xml. the image wraps the ball like a world map: latitude is
    // pitch, longitude is heading, and north is in the middle
    state->ball = dc_texture->load_image(app_ctx, "../../assets/attitude-ball.png", NULL);
}

// runs once per logic update: 60 times a second, set by UpdateRate in pfd.xml
void display_draw(DcAppContext *app_ctx, void *user_data) {
    (void)app_ctx;
    PfdState *state = user_data;
    if (!state) return;

    const double dt = 1.0 / 60.0;
    state->time += dt;
    double t = state->time;

    //- demo flight: attitude and air data
    // bank gently left and right, with a little turbulence on top
    *Roll = 22.0 * sin(t * 0.12) + 1.5 * sin(t * 1.7);

    // pitch rides a slow climb-and-descend cycle around level flight
    *Pitch = ANGLE_OF_ATTACK + 4.0 * sin(t * 0.09) + 0.6 * sin(t * 1.3);

    // speed bleeds off in a climb and builds in a descent
    double last_airspeed = *Airspeed;
    *Airspeed = 124.0 - 3.0 * (*Pitch - ANGLE_OF_ATTACK) + 4.0 * sin(t * 0.05);
    state->speed_trend += 0.05 * ((*Airspeed - last_airspeed) / dt * 6.0 - state->speed_trend);
    *TrueAirspeed = *Airspeed * 1.08;
    *GroundSpeed = *TrueAirspeed - 3.0;

    // climb rate is the speed along the climb angle: knots to feet per minute is 101.27
    *VerticalSpeed = *Airspeed * 101.27 * sin((*Pitch - ANGLE_OF_ATTACK) * DEG_TO_RAD);
    *Altitude += *VerticalSpeed / 60.0 * dt;
    *RadarAltitude = *Altitude - 6680.0;

    // a coordinated turn: degrees per second = 1091 * tan(bank) / knots
    *Heading = fmod(*Heading + 1091.0 * tan(*Roll * DEG_TO_RAD) / *Airspeed * dt + 360.0, 360.0);
    *Track = fmod(*Heading - 4.0 + 360.0, 360.0);
    *Slip = 0.25 * sin(t * 0.7);

    //- demo flight: navigation
    *CourseDeviation = 0.45 * sin(t * 0.21);
    *GlideslopeDeviation = 0.50 * sin(t * 0.17 + 1.0);
    *Bearing = 215.0 + 8.0 * sin(t * 0.05);

    //- demo flight: engine
    // the engine works harder in a climb, and fuel drains at the fuel flow rate
    double effort = *Pitch - ANGLE_OF_ATTACK;
    *Rpm = 2380.0 + 12.0 * effort + 8.0 * sin(t * 0.9);
    *ManifoldPressure = 24.6 + 0.15 * effort + 0.05 * sin(t * 0.6);
    *FuelFlow = 9.8 + 0.2 * effort;
    *FuelLeft -= *FuelFlow * 0.5 / 3600.0 * dt;
    *FuelRight -= *FuelFlow * 0.5 / 3600.0 * dt;
    *OilTemperature = 188.0 + 1.5 * sin(t * 0.04);
    *OilPressure = 62.0 + 1.0 * sin(t * 0.3);
    *Egt = 1385.0 + 10.0 * effort + 4.0 * sin(t * 0.5);
}

void display_close(DcAppContext *app_ctx, void *user_data) {
    (void)app_ctx;
    free(user_data);
}

//~ draw functions

// runs where <DrawFunction Name="draw_pfd"/> appears in pfd.xml. coordinates are the
// panel's virtual 1400 x 900, with (0, 0) at the bottom left
void draw_pfd(DcDrawContext *ctx, const DcDrawFuncArgs *args, void *user_data) {
    (void)args;
    PfdState *state = user_data;
    if (!state) return;

    //- read the variables once; everything below works with plain numbers
    float roll = (float)*Roll;
    float pitch = (float)*Pitch;
    float heading = (float)*Heading;
    float slip = (float)*Slip;
    float altitude = (float)*Altitude;
    float vertical_speed = (float)*VerticalSpeed;

    //- main attitude view, with the tapes and deviation scales drawn over it
    // the flight director asks for a little more bank and pitch than the aircraft has
    float flight_path_angle = pitch - (float)ANGLE_OF_ATTACK;
    float fd_roll_error = 5.0f * sinf((float)state->time * 0.3f);
    float fd_pitch_error = 1.2f * sinf((float)state->time * 0.23f);
    draw_attitude(ctx, (DcVec2){0.0f, 340.0f}, (DcVec2){900.0f, 510.0f}, roll, pitch, fd_roll_error, fd_pitch_error, flight_path_angle, slip * 4.0f, slip);

    draw_speed_tape(ctx, (DcVec2){20.0f, 385.0f}, (DcVec2){92.0f, 420.0f}, (float)*Airspeed, (float)*SpeedBug, (float)state->speed_trend, (float)*TrueAirspeed);
    draw_altitude_tape(ctx, (DcVec2){768.0f, 385.0f}, (DcVec2){100.0f, 420.0f}, altitude, (float)*SelectedAltitude, vertical_speed / 10.0f, (float)*Barometer);
    draw_vsi(ctx, (DcVec2){872.0f, 435.0f}, (DcVec2){26.0f, 320.0f}, vertical_speed);

    draw_deviation_scale(ctx, (DcVec2){735.0f, 595.0f}, 44.0f, true, (float)*GlideslopeDeviation, "G/S");
    draw_deviation_scale(ctx, (DcVec2){450.0f, 408.0f}, 44.0f, false, (float)*CourseDeviation, NULL);

    char text[24];
    snprintf(text, sizeof(text), "%.0f", round(*RadarAltitude / 10.0) * 10.0);
    draw_status_box(ctx, (DcVec2){128.0f, 388.0f}, (DcVec2){86.0f, 54.0f}, "RA", text, PFD_GREEN);
    snprintf(text, sizeof(text), "%.0f", *Minimums);
    draw_status_box(ctx, (DcVec2){628.0f, 388.0f}, (DcVec2){86.0f, 54.0f}, "MIN", text, PFD_CYAN);

    //- compass
    draw_hsi(ctx, (DcVec2){450.0f, 152.0f}, 132.0f, heading, (float)*HeadingBug, (float)*Course, (float)*CourseDeviation, (float)*Bearing);

    //- standby attitude ball
    draw_adi(ctx, state->ball, (DcVec2){1150.0f, 705.0f}, 112.0f, roll, pitch, heading, slip);

    //- engine
    static const PfdRange rpm_ranges[] = {{1800.0f, 2600.0f, {0.24f, 0.78f, 0.34f, 1.0f}}, {2600.0f, 2700.0f, {1.0f, 0.80f, 0.12f, 1.0f}}, {2700.0f, 3000.0f, {0.90f, 0.20f, 0.18f, 1.0f}}};
    static const PfdRange manifold_ranges[] = {{15.0f, 27.0f, {0.24f, 0.78f, 0.34f, 1.0f}}, {27.0f, 32.0f, {1.0f, 0.80f, 0.12f, 1.0f}}};
    draw_dial_gauge(ctx, (DcVec2){1030.0f, 440.0f}, 78.0f, "RPM", "x100", (float)*Rpm, 0.0f, 3000.0f, rpm_ranges, 3, "%.0f");
    draw_dial_gauge(ctx, (DcVec2){1270.0f, 440.0f}, 78.0f, "MAN PRESS", "IN HG", (float)*ManifoldPressure, 10.0f, 32.0f, manifold_ranges, 2, "%.1f");

    static const PfdRange fuel_ranges[] = {{0.0f, 3.5f, {0.90f, 0.20f, 0.18f, 1.0f}}, {3.5f, 9.0f, {1.0f, 0.80f, 0.12f, 1.0f}}, {9.0f, 30.0f, {0.24f, 0.78f, 0.34f, 1.0f}}};
    static const PfdRange oil_temperature_ranges[] = {{50.0f, 100.0f, {0.23f, 0.44f, 0.85f, 1.0f}}, {100.0f, 220.0f, {0.24f, 0.78f, 0.34f, 1.0f}}, {220.0f, 240.0f, {1.0f, 0.80f, 0.12f, 1.0f}}, {240.0f, 260.0f, {0.90f, 0.20f, 0.18f, 1.0f}}};
    static const PfdRange oil_pressure_ranges[] = {{0.0f, 20.0f, {0.90f, 0.20f, 0.18f, 1.0f}}, {20.0f, 40.0f, {1.0f, 0.80f, 0.12f, 1.0f}}, {40.0f, 95.0f, {0.24f, 0.78f, 0.34f, 1.0f}}, {95.0f, 115.0f, {0.90f, 0.20f, 0.18f, 1.0f}}};
    static const PfdRange egt_ranges[] = {{1000.0f, 1500.0f, {0.24f, 0.78f, 0.34f, 1.0f}}, {1500.0f, 1600.0f, {1.0f, 0.80f, 0.12f, 1.0f}}};
    static const PfdRange fuel_flow_ranges[] = {{0.0f, 18.0f, {0.24f, 0.78f, 0.34f, 1.0f}}, {18.0f, 20.0f, {1.0f, 0.80f, 0.12f, 1.0f}}};
    draw_bar_gauge(ctx, (DcVec2){930.0f, 340.0f}, 200.0f, "FUEL L", (float)*FuelLeft, 0.0f, 30.0f, fuel_ranges, 3, "%.1f GAL");
    draw_bar_gauge(ctx, (DcVec2){1170.0f, 340.0f}, 200.0f, "FUEL R", (float)*FuelRight, 0.0f, 30.0f, fuel_ranges, 3, "%.1f GAL");
    draw_bar_gauge(ctx, (DcVec2){930.0f, 280.0f}, 200.0f, "OIL TEMP", (float)*OilTemperature, 50.0f, 260.0f, oil_temperature_ranges, 4, "%.0f \xc2\xb0"
                                                                                                                                        "F");
    draw_bar_gauge(ctx, (DcVec2){1170.0f, 280.0f}, 200.0f, "OIL PRESS", (float)*OilPressure, 0.0f, 115.0f, oil_pressure_ranges, 4, "%.0f PSI");
    draw_bar_gauge(ctx, (DcVec2){930.0f, 220.0f}, 200.0f, "EGT", (float)*Egt, 1000.0f, 1600.0f, egt_ranges, 2, "%.0f \xc2\xb0"
                                                                                                               "F");
    draw_bar_gauge(ctx, (DcVec2){1170.0f, 220.0f}, 200.0f, "FUEL FLOW", (float)*FuelFlow, 0.0f, 20.0f, fuel_flow_ranges, 2, "%.1f GPH");

    //- systems
    draw_status_box(ctx, (DcVec2){920.0f, 66.0f}, (DcVec2){108.0f, 60.0f}, "FLAPS", "10\xc2\xb0", PFD_CYAN);
    draw_status_box(ctx, (DcVec2){1038.0f, 66.0f}, (DcVec2){108.0f, 60.0f}, "GEAR", "DOWN", PFD_GREEN);
    snprintf(text, sizeof(text), "%.1f V", *BusVoltage);
    draw_status_box(ctx, (DcVec2){1156.0f, 66.0f}, (DcVec2){108.0f, 60.0f}, "BUS", text, PFD_WHITE);

    time_t now = time(NULL);
    strftime(text, sizeof(text), "%H:%M:%S", gmtime(&now));
    draw_status_box(ctx, (DcVec2){1274.0f, 66.0f}, (DcVec2){108.0f, 60.0f}, "UTC", text, PFD_WHITE);
}
