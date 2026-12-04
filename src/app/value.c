#include "value.h"
#include "../utils/string.h"
#include "../utils/log.h"

#include <stdio.h>
#include <string.h>

//~ forward declarations

static const char *_text(const DcAppValue *value);
static uint64_t _hash_text(const char *text);

//~ value creation

DcAppValue dc_app_value_create_typed_value_from_string(DcAppValueType type, const char *value_str) {
    DcAppValue new_value = {0};
    new_value.type = type;
    dc_app_value_set_from_string(&new_value, value_str);
    return new_value;
}

DcAppValue dc_app_value_create_value_string(const char *value) {
    DcAppValue new_value = {0};
    new_value.type = DC_APP_VALUE_TYPE_STRING;
    new_value.value_string = (char *)value; // borrowed until registration copies it
    dc_app_value_refresh(&new_value);
    return new_value;
}

DcAppValue dc_app_value_create_value_integer(int value) {
    DcAppValue new_value = {0};
    new_value.type = DC_APP_VALUE_TYPE_INTEGER;
    new_value.value_integer = value;
    dc_app_value_refresh(&new_value);
    return new_value;
}

DcAppValue dc_app_value_create_value_double(double value) {
    DcAppValue new_value = {0};
    new_value.type = DC_APP_VALUE_TYPE_DOUBLE;
    new_value.value_double = value;
    dc_app_value_refresh(&new_value);
    return new_value;
}

DcAppValue dc_app_value_create_value_boolean(bool value) {
    DcAppValue new_value = {0};
    new_value.type = DC_APP_VALUE_TYPE_BOOLEAN;
    new_value.value_boolean = value;
    dc_app_value_refresh(&new_value);
    return new_value;
}

//~ representation sync

void dc_app_value_refresh(DcAppValue *value) {
    dc_app_value_refresh_from_type(value, value->type);
}

void dc_app_value_refresh_from_type(DcAppValue *value, DcAppValueType type) {
    // an unregistered value has no storage to format into yet
    const bool has_storage = value->value_string && value->string_capacity > 0;
    switch (type) {
        case DC_APP_VALUE_TYPE_BOOLEAN:
            value->value_integer = (int)value->value_boolean;
            value->value_double = (double)value->value_boolean;
            if (has_storage) {
                snprintf(value->value_string, value->string_capacity, "%s", value->value_boolean ? "True" : "False");
            }
            break;
        case DC_APP_VALUE_TYPE_INTEGER:
            value->value_boolean = (bool)value->value_integer;
            value->value_double = (double)value->value_integer;
            if (has_storage) {
                snprintf(value->value_string, value->string_capacity, "%d", value->value_integer);
            }
            break;
        case DC_APP_VALUE_TYPE_DOUBLE:
            value->value_boolean = (bool)value->value_double;
            value->value_integer = (int)value->value_double;
            if (has_storage) {
                snprintf(value->value_string, value->string_capacity, "%f", value->value_double);
            }
            break;
        case DC_APP_VALUE_TYPE_STRING: {
            const char *text = value->value_string ? value->value_string : "";
            value->value_boolean = dc_utils_string_to_boolean(text);
            value->value_double = dc_utils_string_to_double(text);
            value->value_integer = dc_utils_string_to_integer(text);
            break;
        }
        default:
            DC_LOG_ERROR("Value", "dc_app_value_refresh(): invalid value type %d", value->type);
            break;
    }
}

void dc_app_value_set_from_string(DcAppValue *value, const char *value_str) {
    switch (value->type) {
        case DC_APP_VALUE_TYPE_BOOLEAN:
            value->value_boolean = dc_utils_string_to_boolean(value_str);
            break;
        case DC_APP_VALUE_TYPE_DOUBLE:
            value->value_double = dc_utils_string_to_double(value_str);
            break;
        case DC_APP_VALUE_TYPE_INTEGER:
            value->value_integer = dc_utils_string_to_integer(value_str);
            break;
        case DC_APP_VALUE_TYPE_STRING:
            if (value->string_capacity > 0) {
                snprintf(value->value_string, value->string_capacity, "%s", value_str);
            } else {
                value->value_string = (char *)value_str; // borrowed until registration copies it
            }
            break;
        default:
            DC_LOG_ERROR("Value", "dc_app_value_set_from_string(): invalid value type %d", value->type);
            break;
    }
    dc_app_value_refresh(value);
}

void dc_app_value_assign(DcAppValue *dst, const DcAppValue *src) {
    if (dst == src) return;
    dst->value_integer = src->value_integer;
    dst->value_double = src->value_double;
    dst->value_boolean = src->value_boolean;
    if (dst->value_string && dst->string_capacity > 0) {
        snprintf(dst->value_string, dst->string_capacity, "%s", src->value_string ? src->value_string : "");
    }
    // dst keeps its declared type; refresh re-derives the other fields from it
    dc_app_value_refresh(dst);
}

void *dc_app_value_get_addr(DcAppValue *value) {
    switch (value->type) {
        case DC_APP_VALUE_TYPE_BOOLEAN:
            return &(value->value_boolean);
        case DC_APP_VALUE_TYPE_DOUBLE:
            return &(value->value_double);
        case DC_APP_VALUE_TYPE_INTEGER:
            return &(value->value_integer);
        case DC_APP_VALUE_TYPE_STRING:
            return value->value_string;
        default:
            DC_LOG_ERROR("Value", "dc_app_value_get_addr(): invalid value type %d", value->type);
            break;
    }
    return NULL;
}

//~ value comparisons

bool dc_app_value_is_equal(DcAppValue *value1, DcAppValue *value2) {
    switch (value1->type) {
        case DC_APP_VALUE_TYPE_BOOLEAN:
            return value1->value_boolean == value2->value_boolean;
        case DC_APP_VALUE_TYPE_INTEGER:
            return value1->value_integer == value2->value_integer;
        case DC_APP_VALUE_TYPE_DOUBLE:
            return value1->value_double == value2->value_double;
        case DC_APP_VALUE_TYPE_STRING:
            return strcmp(_text(value1), _text(value2)) == 0;
        default:
            DC_LOG_ERROR("Value", "dc_app_value_is_equal(): invalid value type %d", value1->type);
            break;
    }
    return false;
}

bool dc_app_value_is_not_equal(DcAppValue *value1, DcAppValue *value2) {
    switch (value1->type) {
        case DC_APP_VALUE_TYPE_BOOLEAN:
            return value1->value_boolean != value2->value_boolean;
        case DC_APP_VALUE_TYPE_INTEGER:
            return value1->value_integer != value2->value_integer;
        case DC_APP_VALUE_TYPE_DOUBLE:
            return value1->value_double != value2->value_double;
        case DC_APP_VALUE_TYPE_STRING:
            return strcmp(_text(value1), _text(value2)) != 0;
        default:
            DC_LOG_ERROR("Value", "dc_app_value_is_not_equal(): invalid value type %d", value1->type);
            break;
    }
    return false;
}

bool dc_app_value_is_greater(DcAppValue *value1, DcAppValue *value2) {
    switch (value1->type) {
        case DC_APP_VALUE_TYPE_INTEGER:
            return value1->value_integer > value2->value_integer;
        case DC_APP_VALUE_TYPE_DOUBLE:
            return value1->value_double > value2->value_double;
        default:
            DC_LOG_ERROR("Value", "dc_app_value_is_greater(): invalid value type %d", value1->type);
            break;
    }
    return false;
}

bool dc_app_value_is_greater_or_equal(DcAppValue *value1, DcAppValue *value2) {
    switch (value1->type) {
        case DC_APP_VALUE_TYPE_INTEGER:
            return value1->value_integer >= value2->value_integer;
        case DC_APP_VALUE_TYPE_DOUBLE:
            return value1->value_double >= value2->value_double;
        default:
            DC_LOG_ERROR("Value", "dc_app_value_is_greater_or_equal(): invalid value type %d", value1->type);
            break;
    }
    return false;
}

bool dc_app_value_is_less(DcAppValue *value1, DcAppValue *value2) {
    switch (value1->type) {
        case DC_APP_VALUE_TYPE_INTEGER:
            return value1->value_integer < value2->value_integer;
        case DC_APP_VALUE_TYPE_DOUBLE:
            return value1->value_double < value2->value_double;
        default:
            DC_LOG_ERROR("Value", "dc_app_value_is_less(): invalid value type %d", value1->type);
            break;
    }
    return false;
}

bool dc_app_value_is_less_or_equal(DcAppValue *value1, DcAppValue *value2) {
    switch (value1->type) {
        case DC_APP_VALUE_TYPE_INTEGER:
            return value1->value_integer <= value2->value_integer;
        case DC_APP_VALUE_TYPE_DOUBLE:
            return value1->value_double <= value2->value_double;
        default:
            DC_LOG_ERROR("Value", "dc_app_value_is_less_or_equal(): invalid value type %d", value1->type);
            break;
    }
    return false;
}

//~ snapshots

DcAppValueSnapshot dc_app_value_snapshot(const DcAppValue *value) {
    DcAppValueSnapshot snapshot = {
        .type = value->type,
        .value_integer = value->value_integer,
        .value_double = value->value_double,
        .string_hash = _hash_text(_text(value)),
        .value_boolean = value->value_boolean,
    };
    return snapshot;
}

bool dc_app_value_matches_snapshot(const DcAppValue *value, const DcAppValueSnapshot *snapshot) {
    switch (value->type) {
        case DC_APP_VALUE_TYPE_BOOLEAN:
            return value->value_boolean == snapshot->value_boolean;
        case DC_APP_VALUE_TYPE_INTEGER:
            return value->value_integer == snapshot->value_integer;
        case DC_APP_VALUE_TYPE_DOUBLE:
            return value->value_double == snapshot->value_double;
        case DC_APP_VALUE_TYPE_STRING:
            return _hash_text(_text(value)) == snapshot->string_hash;
        default:
            DC_LOG_ERROR("Value", "dc_app_value_matches_snapshot(): invalid value type %d", value->type);
            break;
    }
    return false;
}

//~ internal helpers

static const char *_text(const DcAppValue *value) {
    return value->value_string ? value->value_string : "";
}

// fnv-1a; an empty string hashes to 0 so a zeroed snapshot matches it
static uint64_t _hash_text(const char *text) {
    if (text[0] == '\0') return 0;
    uint64_t hash = 14695981039346656037ull;
    for (const unsigned char *c = (const unsigned char *)text; *c; c++) {
        hash ^= *c;
        hash *= 1099511628211ull;
    }
    return hash;
}
