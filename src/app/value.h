#ifndef DC_APP_VALUE_H
#define DC_APP_VALUE_H

#include "value_types.h"

#include <stdbool.h>
#include <stdint.h>

// scratch size for local text buffers; values size their own string storage
#define DC_APP_VALUE_STRING_BUFFER_SIZE 256

// string capacity of a variable when its <Variable> sets no Capacity
#define DC_APP_VALUE_DEFAULT_VARIABLE_CAPACITY 256

//~ value storage

// each value caches every representation while type marks the authoritative field.
// the string representation lives outside the value: a registered value points into
// the variable registry's string storage (string_capacity bytes, terminator included),
// and an unregistered value only borrows its caller's text until it is registered.
typedef struct DcAppValue {
    DcAppValueType type;
    int value_integer;
    double value_double;
    char *value_string;
    uint32_t string_capacity; // 0 before registration: literals are then sized to fit
    uint32_t string_offset;   // [internal] offset of value_string in the registry's storage
    bool value_boolean;
} DcAppValue;

// a value as it was, for change detection; strings are kept as a hash
typedef struct DcAppValueSnapshot {
    DcAppValueType type;
    int value_integer;
    double value_double;
    uint64_t string_hash;
    bool value_boolean;
} DcAppValueSnapshot;

typedef struct DcAppValue2 {
    union {
        DcAppValue x, r, lat;
    };
    union {
        DcAppValue y, g, lon;
    };
} DcAppValue2;

typedef struct DcAppValue3 {
    union {
        DcAppValue x, r, lat;
    };
    union {
        DcAppValue y, g, lon;
    };
    union {
        DcAppValue z, b, ele;
    };
} DcAppValue3;

typedef struct DcAppValue4 {
    union {
        DcAppValue x, r;
    };
    union {
        DcAppValue y, g;
    };
    union {
        DcAppValue z, b;
    };
    union {
        DcAppValue w, a;
    };
} DcAppValue4;

#ifdef __cplusplus
extern "C" {
#endif

//~ value creation and conversion

// string values created here borrow value_str; register them before it is freed
DcAppValue dc_app_value_create_typed_value_from_string(DcAppValueType type, const char *value_str);
DcAppValue dc_app_value_create_value_string(const char *value);
DcAppValue dc_app_value_create_value_integer(int value);
DcAppValue dc_app_value_create_value_double(double value);
DcAppValue dc_app_value_create_value_boolean(bool value);
void dc_app_value_refresh(DcAppValue *value);
void dc_app_value_refresh_from_type(DcAppValue *value, DcAppValueType type);
void dc_app_value_set_from_string(DcAppValue *value, const char *string_value);
// copy src into dst's own storage, keeping dst's type (text is cut to dst's capacity)
void dc_app_value_assign(DcAppValue *dst, const DcAppValue *src);
void *dc_app_value_get_addr(DcAppValue *value);

//~ value comparisons

bool dc_app_value_is_equal(DcAppValue *value1, DcAppValue *value2);
bool dc_app_value_is_not_equal(DcAppValue *value1, DcAppValue *value2);
bool dc_app_value_is_greater(DcAppValue *value1, DcAppValue *value2);
bool dc_app_value_is_greater_or_equal(DcAppValue *value1, DcAppValue *value2);
bool dc_app_value_is_less(DcAppValue *value1, DcAppValue *value2);
bool dc_app_value_is_less_or_equal(DcAppValue *value1, DcAppValue *value2);

//~ snapshots

DcAppValueSnapshot dc_app_value_snapshot(const DcAppValue *value);
// compares the way dc_app_value_is_equal does, using value's type
bool dc_app_value_matches_snapshot(const DcAppValue *value, const DcAppValueSnapshot *snapshot);

#ifdef __cplusplus
}
#endif

#endif
