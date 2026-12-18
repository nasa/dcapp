#ifndef DC_APP_DRAW_TYPES_H
#define DC_APP_DRAW_TYPES_H

typedef enum DcAppDrawAlignmentType {
    DC_APP_DRAW_ALIGNMENT_TYPE_UNDEFINED,
    DC_APP_DRAW_ALIGNMENT_TYPE_LEFT,
    DC_APP_DRAW_ALIGNMENT_TYPE_CENTER,
    DC_APP_DRAW_ALIGNMENT_TYPE_RIGHT,
    DC_APP_DRAW_ALIGNMENT_TYPE_BOTTOM,
    DC_APP_DRAW_ALIGNMENT_TYPE_MIDDLE,
    DC_APP_DRAW_ALIGNMENT_TYPE_TOP,
} DcAppDrawAlignmentType;

// the order a sphere's roll, pitch, and yaw are applied in, first to last. the texture's
// center starts facing the viewer, then roll turns the ball about the axis pointing out of
// the screen, pitch about the horizontal axis, and yaw about the vertical
typedef enum DcAppRotationOrder {
    DC_APP_ROTATION_ORDER_UNDEFINED, // same as yaw pitch roll
    DC_APP_ROTATION_ORDER_ROLL_PITCH_YAW,
    DC_APP_ROTATION_ORDER_ROLL_YAW_PITCH,
    DC_APP_ROTATION_ORDER_PITCH_ROLL_YAW,
    DC_APP_ROTATION_ORDER_PITCH_YAW_ROLL,
    DC_APP_ROTATION_ORDER_YAW_ROLL_PITCH,
    DC_APP_ROTATION_ORDER_YAW_PITCH_ROLL,
} DcAppRotationOrder;

// how consecutive segments of a stroke meet; anything other than none costs
// extra cpu work per point, so strokes leave corners unjoined by default
typedef enum DcAppLineJoin {
    DC_APP_LINE_JOIN_UNDEFINED, // same as none
    DC_APP_LINE_JOIN_NONE,      // independent segments, corners notch on thick lines
    DC_APP_LINE_JOIN_MITER,     // outer edges meet at a point, bevel on very sharp corners
    DC_APP_LINE_JOIN_BEVEL,     // outer corner cut flat
} DcAppLineJoin;

#endif
