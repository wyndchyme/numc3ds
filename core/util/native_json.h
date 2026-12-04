#ifndef NUMC3DS_NATIVE_JSON_H
#define NUMC3DS_NATIVE_JSON_H

#include "../rt.h"
#include "../commands/native_types.h"

/* Typed calls into the game's Json::Value, values are borrowed; constructors initialize caller storage of
   sizeof(NativeJsonValue), released with native_json_release, the insert lookups add a null member when the key is
   absent */
static inline int native_json_value_is_null(void *value) {
    return (reinterpret_cast<int (*)(void *)>(SEAM_Json_Value_isNull))(value);
}
static inline int native_json_value_is_bool(void *value) {
    return (reinterpret_cast<int (*)(void *)>(SEAM_Json_Value_isBool))(value);
}
static inline int native_json_value_is_int(void *value) {
    return (reinterpret_cast<int (*)(void *)>(SEAM_Json_Value_isInt))(value);
}
static inline int native_json_value_is_uint(void *value) {
    return (reinterpret_cast<int (*)(void *)>(SEAM_Json_Value_isUInt))(value);
}
static inline int native_json_value_is_double(void *value) {
    return (reinterpret_cast<int (*)(void *)>(SEAM_Json_Value_isDouble))(value);
}
static inline int native_json_value_is_string(void *value) {
    return (reinterpret_cast<int (*)(void *)>(SEAM_Json_Value_isString))(value);
}
static inline int native_json_value_is_array_or_null(void *value) {
    return (reinterpret_cast<int (*)(void *)>(SEAM_Json_Value_isArrayOrNull))(value);
}
static inline int native_json_value_is_object_or_null(void *value) {
    return (reinterpret_cast<int (*)(void *)>(SEAM_Json_Value_isObjectIncludingNull))(value);
}
/* asInt and asBool return the fallback for a null value */
static inline int native_json_value_as_int(void *value, int fallback) {
    return (reinterpret_cast<int (*)(void *, int)>(SEAM_Json_Value_asInt))(value, fallback);
}
static inline int native_json_value_as_bool(void *value, int fallback) {
    return (reinterpret_cast<int (*)(void *, int)>(SEAM_Json_Value_asBool))(value, fallback);
}
static inline s64 native_json_value_as_int64(void *value) {
    return (reinterpret_cast<s64 (*)(void *)>(SEAM_Json_Value_asInt64))(value);
}
static inline double native_json_value_as_double(void *value) {
    return (reinterpret_cast<double (*)(void *)>(SEAM_Json_Value_asDouble))(value);
}
static inline u32 native_json_value_size(void *value) {
    return (reinterpret_cast<u32 (*)(void *)>(SEAM_Json_Value_size))(value);
}
/* the index must be below native_json_value_size */
static inline void *native_json_value_at(void *array, u32 index) {
    return (reinterpret_cast<void *(*)(void *, u32)>(SEAM_Json_Value_indexByUint))(array, index);
}
static inline void *native_json_value_find(void *object, const NativeGstdString *key) {
    return (reinterpret_cast<void *(*)(void *, const NativeGstdString *)>(SEAM_Json_Value_lookupGstd))(object, key);
}
static inline void *native_json_value_insert(void *object, const NativeGstdString *key) {
    return (reinterpret_cast<void *(*)(void *, const NativeGstdString *)>(SEAM_Json_Value_getOrCreate))(object, key);
}
static inline void *native_json_value_insert_cstring(void *object, const char *key) {
    return (reinterpret_cast<void *(*)(void *, const char *)>(SEAM_Json_Value_objectMemberCString))(object, key);
}
static inline void native_json_value_construct_bool(void *out, int value) {
    reinterpret_cast<void *(*)(void *, int)>(SEAM_Json_Value_boolCtor)(out, value);
}
static inline void native_json_value_construct_int(void *out, int value) {
    reinterpret_cast<void *(*)(void *, int)>(SEAM_Json_Value_intCtor)(out, value);
}
static inline void native_json_value_construct_int64(void *out, s64 value) {
    reinterpret_cast<void *(*)(void *, s64)>(SEAM_Json_Value_int64Ctor)(out, value);
}
static inline void native_json_value_construct_double(void *out, double value) {
    reinterpret_cast<void *(*)(void *, double)>(SEAM_Json_Value_doubleCtor)(out, value);
}
static inline void native_json_value_construct_string(void *out, const NativeGstdString *value) {
    reinterpret_cast<void *(*)(void *, const NativeGstdString *)>(SEAM_Json_Value_stdStringCtor)(out, value);
}
/* copies source into destination */
static inline void native_json_value_assign(void *destination, const void *source) {
    reinterpret_cast<void *(*)(void *, const void *)>(SEAM_Json_Value_assign)(destination, source);
}
/* appends a copy of value to the array */
static inline void native_json_value_append(void *array, const void *value) {
    reinterpret_cast<void *(*)(void *, const void *)>(SEAM_Json_Value_append)(array, value);
}
/* constructs out; the caller destroys it with SEAM_StrDtor */
static inline void native_json_value_write_string(NativeGstdString *out, void *value) {
    reinterpret_cast<void (*)(NativeGstdString *, void *)>(SEAM_Json_StyledStreamWriter_writeToString)(out, value);
}
/* constructs a vector of NativeGstdString member names */
static inline void native_json_value_member_names(NativeVector *out, void *object) {
    reinterpret_cast<void (*)(NativeVector *, void *)>(SEAM_Json_Value_getMemberNames)(out, object);
}

static inline int native_json_is_object(void *value) {
    /* the native object predicate also accepts null values */
    return value && !native_json_value_is_null(value) && native_json_value_is_object_or_null(value);
}

int native_json_parse(const u8 *bytes, u32 length, NativeJsonValue *value);
int native_json_parse_strict(const u8 *bytes, u32 length, NativeJsonValue *value);
void native_json_release(NativeJsonValue *value);
void *native_json_member(void *object, const char *name);
void *native_json_index(void *array, u32 index);
u32 native_json_size(void *value);
const char *native_json_string(void *value);
int native_json_value_as_string(NativeGstdString *out, void *value);
int native_json_is_array(void *value);
int native_json_bool(void *value);
int native_json_read_int64(void *value, s64 *number);

class NativeJsonMemberNames {
   public:
    explicit NativeJsonMemberNames(void *object);
    ~NativeJsonMemberNames();
    NativeJsonMemberNames(const NativeJsonMemberNames &) = delete;
    NativeJsonMemberNames &operator=(const NativeJsonMemberNames &) = delete;
    NativeGstdString *begin() const {
        return reinterpret_cast<NativeGstdString *>(names_.begin);
    }
    NativeGstdString *end() const {
        return reinterpret_cast<NativeGstdString *>(names_.end);
    }
    unsigned size() const {
        return (names_.end - names_.begin) / sizeof(NativeGstdString);
    }

   private:
    NativeVector names_{};
};

#endif
