#include "native_event.h"
#include "../util/native_json.h"

namespace {

struct NativeEventProperty {
    NativeEventTreeNode node;
    NativeGstdString key;
    u32 reserved14;
    NativeGstdString name;
    u32 reserved1c;
    alignas(8) u8 value[0x10];
};

struct NativeEventMeasurement {
    NativeEventProperty property;
    s32 count;
    u8 aggregation;
    u8 reserved35[3];
};

static_assert(sizeof(NativeEventProperty) == 0x30);
static_assert(offsetof(NativeEventProperty, key) == 0x10);
static_assert(offsetof(NativeEventProperty, value) == 0x20);
static_assert(offsetof(NativeEventMeasurement, count) == 0x30);
static_assert(offsetof(NativeEventMeasurement, aggregation) == 0x34);
static_assert(sizeof(NativeEventMeasurement) == 0x38);

NativeEventTreeNode *next_node(NativeEventTreeNode *node, const NativeEventTreeNode *header) {
    if (node->right) {
        node = node->right;
        while (node->left) {
            node = node->left;
        }
        return node;
    }
    auto *parent = node->parent;
    while (parent != header && node == parent->right) {
        node = parent;
        parent = parent->parent;
    }
    return parent;
}

}

void native_event_properties_json(NativeJsonValue &out, const NativeEvent &event) {
    reinterpret_cast<void (*)(void *, int)>(SEAM_Tag_constructByType)(&out, 0);
    const auto *header = event.properties.header;
    for (auto *node = header->left; node != header; node = next_node(node, header)) {
        const auto &property = *reinterpret_cast<const NativeEventProperty *>(node);
        native_json_value_assign(native_json_value_insert(&out, &property.key), property.value);
    }
}

void native_event_measurements_json(NativeJsonValue &out, const NativeEvent &event) {
    reinterpret_cast<void (*)(void *, int)>(SEAM_Tag_constructByType)(&out, 0);
    const auto *header = event.measurements.header;
    for (auto *node = header->left; node != header; node = next_node(node, header)) {
        auto &measurement = *reinterpret_cast<NativeEventMeasurement *>(node);
        void *destination = native_json_value_insert(&out, &measurement.property.key);
        if (measurement.aggregation != 4) {
            native_json_value_assign(destination, measurement.property.value);
            continue;
        }
        alignas(8) NativeJsonValue value;
        if (!measurement.count) {
            native_json_value_construct_int(&value, 0);
        } else {
            const float total = static_cast<float>(native_json_value_as_double(measurement.property.value));
            native_json_value_construct_double(&value, total / static_cast<float>(measurement.count));
        }
        native_json_value_assign(destination, &value);
        native_json_release(&value);
    }
}
