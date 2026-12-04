#include "variable_registry.h"

#include "value.h"
#include "../utils/string.h"
#include "../utils/stb_sb.h"
#include "../utils/log.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

//~ internal types

typedef struct _DcAppVariableRegistryVariable {
    DcAppVariableRegistryValueIndex value_index;
    DcAppValue *sb_value_stack; // per-variable stack for push/pop
    char *sb_string_stack;      // pushed text; each stacked value's string_offset points here
    uint64_t write_sequence;
} _DcAppVariableRegistryVariable;

struct DcAppVariableRegistryContext {
    //- registry state
    bool suppress_missing_variable;
    bool sealed;

    //- variables
    char *sb_var_names;
    int *sb_var_name_offsets;
    _DcAppVariableRegistryVariable *sb_vars;

    //- values
    DcAppValue *sb_vals;
    char *sb_strings; // every value's string storage; may move until sealed
};

//~ forward declarations

static _DcAppVariableRegistryVariable *_get_var(DcAppVariableRegistryContext *lookup, DcAppVariableRegistryVariableIndex index);
static uint32_t _fitted_string_capacity(const DcAppValue *value);

//~ registry lifecycle

DcAppVariableRegistryContext *dc_app_variable_registry_context_create(void) {
    DcAppVariableRegistryContext *lookup = (DcAppVariableRegistryContext *)malloc(sizeof(DcAppVariableRegistryContext));
    *lookup = (DcAppVariableRegistryContext){0};

    // reserve index zero for undefined values and variables
    sbresize(lookup->sb_vals, 1);
    lookup->sb_vals[0] = (DcAppValue){0};
    sbresize(lookup->sb_vars, 1);
    lookup->sb_vars[0] = (_DcAppVariableRegistryVariable){0};
    sbresize(lookup->sb_var_name_offsets, 1);
    sbresize(lookup->sb_var_names, 1);
    return lookup;
}

void dc_app_variable_registry_context_destroy(DcAppVariableRegistryContext *lookup) {
    sbfree(lookup->sb_var_names);
    sbfree(lookup->sb_var_name_offsets);

    // release stacks owned by each variable
    for (int ii = DC_APP_VARIABLE_REGISTRY_FIRST_INDEX; ii < sbcount(lookup->sb_vars); ii++) {
        sbfree(lookup->sb_vars[ii].sb_value_stack);
        sbfree(lookup->sb_vars[ii].sb_string_stack);
    }
    sbfree(lookup->sb_vars);

    sbfree(lookup->sb_vals);
    sbfree(lookup->sb_strings);
    free(lookup);
}

//~ value registry

DcAppValue *dc_app_variable_registry_get_value(DcAppVariableRegistryContext *lookup, DcAppVariableRegistryValueIndex index) {
    if (index == DC_APP_VARIABLE_REGISTRY_INDEX_UNDEFINED) {
        return NULL;
    }
    return &(lookup->sb_vals[index]);
}

DcAppVariableRegistryValueIndex dc_app_variable_registry_register_value(DcAppVariableRegistryContext *lookup, DcAppValue *value) {
    if (!lookup || lookup->sealed) {
        DC_LOG_ERROR("Lookup", "cannot register a value after the lookup is sealed");
        return DC_APP_VARIABLE_REGISTRY_VALUE_INDEX_UNDEFINED;
    }

    // a requested capacity is kept (variables); otherwise the text is stored to fit (literals)
    uint32_t capacity = value->string_capacity > 0 ? value->string_capacity : _fitted_string_capacity(value);
    if (value->type == DC_APP_VALUE_TYPE_STRING && value->value_string && strlen(value->value_string) + 1 > capacity) {
        DC_LOG_WARN("Lookup", "string value '%s' is longer than its capacity of %u and was cut", value->value_string, capacity);
    }

    // the text may live in this storage already (copied from another value), so keep its
    // offset rather than its address across the growth below
    const char *text = value->value_string;
    int text_offset = -1;
    if (text && lookup->sb_strings && text >= lookup->sb_strings && text < lookup->sb_strings + sbcount(lookup->sb_strings)) {
        text_offset = (int)(text - lookup->sb_strings);
    }

    const char *old_base = lookup->sb_strings;
    const uint32_t offset = (uint32_t)sbcount(lookup->sb_strings);
    sbresize(lookup->sb_strings, (int)(offset + capacity));
    if (text_offset >= 0) {
        text = lookup->sb_strings + text_offset;
    }

    // storage moved: re-point every registered value at it
    if (lookup->sb_strings != old_base) {
        for (int ii = DC_APP_VARIABLE_REGISTRY_FIRST_INDEX; ii < sbcount(lookup->sb_vals); ii++) {
            lookup->sb_vals[ii].value_string = lookup->sb_strings + lookup->sb_vals[ii].string_offset;
        }
    }

    DcAppValue stored = *value;
    stored.value_string = lookup->sb_strings + offset;
    stored.string_capacity = capacity;
    stored.string_offset = offset;
    stored.value_string[0] = '\0';
    if (stored.type == DC_APP_VALUE_TYPE_STRING && text) {
        snprintf(stored.value_string, capacity, "%s", text);
    }
    dc_app_value_refresh(&stored);

    sbpush(lookup->sb_vals, stored);
    return sbcount(lookup->sb_vals) - 1;
}

DcAppVariableRegistryValueIndex dc_app_variable_registry_register_value_from_string(DcAppVariableRegistryContext *lookup, DcAppValueType type, const char *text) {
    // trim a copy as long as the text, so literals are not limited to a scratch size
    const size_t text_size = strlen(text) + 1;
    char *text_cleaned = (char *)malloc(text_size);
    dc_utils_trim_whitespace_copy(text, text_cleaned, text_size);

    // resolve variable references before creating literals
    if (strlen(text_cleaned) > 1 && text_cleaned[0] == '@') {
        DcAppVariableRegistryValueIndex value_index = dc_app_variable_registry_get_variable_value_index_by_name(lookup, &(text_cleaned[1]));
        free(text_cleaned);
        return value_index;
    }

    // register literal values directly
    DcAppValue val = dc_app_value_create_typed_value_from_string(type, text);
    DcAppVariableRegistryValueIndex value_index = dc_app_variable_registry_register_value(lookup, &val);
    free(text_cleaned);
    return value_index;
}

//~ variable registry

int dc_app_variable_registry_get_variable_count(DcAppVariableRegistryContext *lookup) {
    return sbcount(lookup->sb_vars);
}

DcAppVariableRegistryVariableIndex dc_app_variable_registry_get_variable_index(DcAppVariableRegistryContext *lookup, const char *name) {
    for (int ii = DC_APP_VARIABLE_REGISTRY_FIRST_INDEX; ii < sbcount(lookup->sb_var_name_offsets); ii++) {
        const char *lookup_name = &(lookup->sb_var_names[lookup->sb_var_name_offsets[ii]]);
        if (strcmp(name, lookup_name) == 0) {
            return ii;
        }
    }
    return DC_APP_VARIABLE_REGISTRY_INDEX_UNDEFINED;
}

DcAppVariableRegistryValueIndex dc_app_variable_registry_get_variable_value_index(DcAppVariableRegistryContext *lookup, DcAppVariableRegistryVariableIndex index) {
    _DcAppVariableRegistryVariable *var = _get_var(lookup, index);
    return var ? var->value_index : DC_APP_VARIABLE_REGISTRY_VALUE_INDEX_UNDEFINED;
}

DcAppVariableRegistryValueIndex dc_app_variable_registry_get_variable_value_index_by_name(DcAppVariableRegistryContext *lookup, const char *name) {
    DcAppVariableRegistryVariableIndex index = dc_app_variable_registry_get_variable_index(lookup, name);
    if (index == DC_APP_VARIABLE_REGISTRY_INDEX_UNDEFINED) {
        if (!lookup->suppress_missing_variable) {
            DC_LOG_WARN("Lookup", "dc_app_variable_registry_get_variable_value_index_by_name(): attempting to fetch non-existant variable '%s'", name);
        }
        return DC_APP_VARIABLE_REGISTRY_VALUE_INDEX_UNDEFINED;
    }
    return dc_app_variable_registry_get_variable_value_index(lookup, index);
}

DcAppVariableRegistryVariableIndex dc_app_variable_registry_register_variable(DcAppVariableRegistryContext *lookup, const char *name, DcAppVariableRegistryValueIndex value_index) {
    if (!lookup || lookup->sealed) {
        DC_LOG_ERROR("Lookup", "cannot register a variable after the lookup is sealed");
        return DC_APP_VARIABLE_REGISTRY_VARIABLE_INDEX_UNDEFINED;
    }
    DcAppVariableRegistryVariableIndex index = dc_app_variable_registry_get_variable_index(lookup, name);
    if (index != DC_APP_VARIABLE_REGISTRY_INDEX_UNDEFINED) {
        DC_LOG_WARN("Lookup", "dc_app_variable_registry_register_variable(): variable already exists '%s'", name);
        return index;
    }

    sbpush(lookup->sb_var_name_offsets, sbcount(lookup->sb_var_names));
    sbpushn(lookup->sb_var_names, name, (int)strlen(name));
    sbpush(lookup->sb_var_names, '\0');
    _DcAppVariableRegistryVariable var = {
        .value_index = value_index,
    };
    sbpush(lookup->sb_vars, var);
    return sbcount(lookup->sb_vars) - 1;
}

const char *dc_app_variable_registry_get_variable_name(DcAppVariableRegistryContext *lookup, DcAppVariableRegistryVariableIndex index) {
    if (index == DC_APP_VARIABLE_REGISTRY_INDEX_UNDEFINED) {
        DC_LOG_ERROR("Lookup", "dc_app_variable_registry_get_variable_name(): attempting to fetch invalid index %d", index);
        return NULL;
    }
    return &(lookup->sb_var_names[lookup->sb_var_name_offsets[index]]);
}

uint64_t dc_app_variable_registry_get_variable_write_sequence(DcAppVariableRegistryContext *lookup, DcAppVariableRegistryVariableIndex index) {
    if (!lookup || index == DC_APP_VARIABLE_REGISTRY_INDEX_UNDEFINED || index >= (DcAppVariableRegistryVariableIndex)sbcount(lookup->sb_vars)) {
        return 0;
    }
    return lookup->sb_vars[index].write_sequence;
}

void dc_app_variable_registry_mark_variable_written(DcAppVariableRegistryContext *lookup, DcAppVariableRegistryVariableIndex index) {
    if (!lookup || index == DC_APP_VARIABLE_REGISTRY_INDEX_UNDEFINED || index >= (DcAppVariableRegistryVariableIndex)sbcount(lookup->sb_vars)) {
        return;
    }
    lookup->sb_vars[index].write_sequence++;
}

void dc_app_variable_registry_set_variable_to_string(DcAppVariableRegistryContext *lookup, DcAppVariableRegistryVariableIndex var_index, const char *new_string) {
    DcAppVariableRegistryValueIndex value_index = dc_app_variable_registry_get_variable_value_index(lookup, var_index);
    DcAppValue *val = dc_app_variable_registry_get_value(lookup, value_index);
    dc_app_value_set_from_string(val, new_string);
}

//~ variable stacks

void dc_app_variable_registry_variable_push(DcAppVariableRegistryContext *lookup, DcAppVariableRegistryVariableIndex var_index) {
    _DcAppVariableRegistryVariable *var = _get_var(lookup, var_index);
    if (!var) return;
    DcAppValue *value = dc_app_variable_registry_get_value(lookup, var->value_index);

    // the stacked copy keeps its own text; its string_offset points into the variable's text stack
    DcAppValue stacked = *value;
    stacked.string_offset = (uint32_t)sbcount(var->sb_string_stack);
    stacked.value_string = NULL;
    const int length = (int)strlen(value->value_string);
    sbpushn(var->sb_string_stack, value->value_string, length);
    sbpush(var->sb_string_stack, '\0');
    sbpush(var->sb_value_stack, stacked);
}

// restore a stacked copy into the variable's own value and storage
static void _restore_stacked_value(_DcAppVariableRegistryVariable *var, DcAppValue *value, DcAppValue *stacked) {
    stacked->value_string = var->sb_string_stack + stacked->string_offset;
    snprintf(value->value_string, value->string_capacity, "%s", stacked->value_string);
    value->type = stacked->type;
    value->value_integer = stacked->value_integer;
    value->value_double = stacked->value_double;
    value->value_boolean = stacked->value_boolean;
}

void dc_app_variable_registry_variable_pop(DcAppVariableRegistryContext *lookup, DcAppVariableRegistryVariableIndex var_index) {
    _DcAppVariableRegistryVariable *var = _get_var(lookup, var_index);
    if (!var) return;
    if (sbcount(var->sb_value_stack) > 0) {
        DcAppValue *value = dc_app_variable_registry_get_value(lookup, var->value_index);
        DcAppValue stacked = sbpop(var->sb_value_stack);
        _restore_stacked_value(var, value, &stacked);
        sbheader(var->sb_string_stack)->sbcnt = (int)stacked.string_offset;
    } else {
        DC_LOG_ERROR("Lookup", "dc_app_variable_registry_variable_pop(): stack underflow for variable index %d", var_index);
    }
}

void dc_app_variable_registry_reset_variable_stacks(DcAppVariableRegistryContext *lookup) {
    for (int ii = DC_APP_VARIABLE_REGISTRY_FIRST_INDEX; ii < sbcount(lookup->sb_vars); ii++) {
        _DcAppVariableRegistryVariable *var = &lookup->sb_vars[ii];
        if (sbcount(var->sb_value_stack) > 0) {
            // restore the original value before clearing the stack
            _restore_stacked_value(var, &lookup->sb_vals[var->value_index], &var->sb_value_stack[0]);
            sbclear(var->sb_value_stack);
            sbclear(var->sb_string_stack);
        }
    }
}

//~ registry controls

void dc_app_variable_registry_set_suppress_missing_variable(DcAppVariableRegistryContext *lookup, bool suppress) {
    lookup->suppress_missing_variable = suppress;
}

void dc_app_variable_registry_seal(DcAppVariableRegistryContext *lookup) {
    if (lookup) lookup->sealed = true;
}

//~ internal helpers

static _DcAppVariableRegistryVariable *_get_var(DcAppVariableRegistryContext *lookup, DcAppVariableRegistryVariableIndex index) {
    if (index == DC_APP_VARIABLE_REGISTRY_INDEX_UNDEFINED) {
        DC_LOG_ERROR("Lookup", "dc_app_variable_registry_get_variable_value_index(): attempting to fetch invalid index %d", index);
        return NULL;
    }
    return &lookup->sb_vars[index];
}

// bytes needed to hold a value's current text, terminator included
static uint32_t _fitted_string_capacity(const DcAppValue *value) {
    if (value->type == DC_APP_VALUE_TYPE_STRING) {
        return (uint32_t)strlen(value->value_string ? value->value_string : "") + 1;
    }
    char scratch[DC_APP_VALUE_STRING_BUFFER_SIZE];
    DcAppValue formatted = *value;
    formatted.value_string = scratch;
    formatted.string_capacity = sizeof(scratch);
    dc_app_value_refresh(&formatted);
    return (uint32_t)strlen(scratch) + 1;
}
