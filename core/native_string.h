#ifndef NUMC3DS_NATIVE_STRING_H
#define NUMC3DS_NATIVE_STRING_H

#include "rt.h"

struct NativeGstdString {
    u32 handle;
};

struct NativeStringVector {
    NativeGstdString *begin;
    NativeGstdString *end;
    NativeGstdString *capacity;
};
static_assert(sizeof(NativeStringVector) == 12, "NativeStringVector size");

static inline void native_string_construct(NativeGstdString *out, const char *text) {
    u32 scratch = 0;
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(out, text, &scratch);
}

static inline void native_string_release(NativeGstdString *value) {
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(value);
}

static inline void native_string_assign(NativeGstdString *out, const NativeGstdString *value) {
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(out, value);
}

static inline void native_string_append(NativeGstdString *out, const NativeGstdString *value) {
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_gstd_string_append)(out, value);
}

static inline int native_string_view(const NativeGstdString *value, const char **bytes, u32 *length) {
    u32 handle;
    if (!value || !bytes || !length || !(handle = value->handle)) {
        return 0;
    }
    *bytes = reinterpret_cast<const char *>(handle);
    *length = *reinterpret_cast<const u32 *>(handle - 4u);
    return 1;
}

class NativeOwnedString {
   public:
    explicit NativeOwnedString(const char *text = "") {
        native_string_construct(&value_, text);
    }
    ~NativeOwnedString() {
        if (value_.handle) {
            native_string_release(&value_);
        }
    }
    NativeOwnedString(const NativeOwnedString &) = delete;
    NativeOwnedString &operator=(const NativeOwnedString &) = delete;
    NativeGstdString *get() {
        return &value_;
    }
    const NativeGstdString *get() const {
        return &value_;
    }
    NativeGstdString *out() {
        if (value_.handle) {
            native_string_release(&value_);
        }
        value_ = {};
        return &value_;
    }
    const char *c_str() const {
        return reinterpret_cast<const char *>(value_.handle);
    }

   private:
    NativeGstdString value_;
};
static_assert(sizeof(NativeOwnedString) == sizeof(NativeGstdString));

class NativeOwnedStringVector {
   public:
    NativeOwnedStringVector() = default;
    ~NativeOwnedStringVector() {
        for (auto *entry = value_.begin; entry != value_.end; entry++) {
            native_string_release(entry);
        }
        if (value_.begin) {
            reinterpret_cast<void (*)(void *, u32, int)>(SEAM_gstd_allocator_deallocate)(
                value_.begin, value_.capacity - value_.begin, 0);
        }
    }
    NativeOwnedStringVector(const NativeOwnedStringVector &) = delete;
    NativeOwnedStringVector &operator=(const NativeOwnedStringVector &) = delete;
    NativeStringVector *get() {
        return &value_;
    }
    const NativeGstdString *begin() const {
        return value_.begin;
    }
    const NativeGstdString *end() const {
        return value_.end;
    }

   private:
    NativeStringVector value_{};
};
static_assert(sizeof(NativeOwnedStringVector) == sizeof(NativeStringVector));

#endif
