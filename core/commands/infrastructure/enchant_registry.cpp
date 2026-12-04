#include "../enchant_registry.h"
#include "../native_types.h"
#include "../../internal.h"

enum {
    ENCHANTMENT_NAME = 0x1C,
};

using StringCompareFn = int (*)(const NativeGstdString *, const NativeGstdString *);

int native_enchant_id_from_name(const char *name) {
    NativeGstdString value;
    u32 scratch = 0;
    if (!name || !name[0]) {
        return -1;
    }
    zero(&value, sizeof(value));
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&value, name, &scratch);
    void **table = *reinterpret_cast<void ***>(SEAM_Enchant_registry);
    int id;
    for (id = 0; table && id < 27; id++) {
        void *enchant = table[id];
        if (enchant &&
            reinterpret_cast<StringCompareFn>(SEAM_gstd_string_compare)(
                &value, reinterpret_cast<NativeGstdString *>(static_cast<u8 *>(enchant) + ENCHANTMENT_NAME)) == 0) {
            break;
        }
    }
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&value);
    return id < 27 ? id : -1;
}
