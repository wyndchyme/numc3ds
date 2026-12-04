#include "ui_form_fields.h"
#include "ui_form_internal.h"
#include "ui_heap.h"
#include <memory>
#include <utility>

UiFormFields::UiFormFields(UiFormFields &&other) noexcept : pages(std::exchange(other.pages, {})) {
}

UiFormFields &UiFormFields::operator=(UiFormFields &&other) noexcept {
    if (this != &other) {
        clear();
        pages = std::exchange(other.pages, {});
    }
    return *this;
}

UiFormFields::~UiFormFields() {
    clear();
}

bool UiFormFields::ensure(unsigned index) {
    if (index >= UI_FORM_MAX_FIELDS) {
        return false;
    }
    UiFormField *&page = pages[index / fields_per_page];
    if (!page) {
        page = static_cast<UiFormField *>(ui_heap_alloc(fields_per_page * sizeof(UiFormField)));
        if (!page) {
            return false;
        }
        std::uninitialized_value_construct_n(page, fields_per_page);
    }
    return true;
}

void UiFormFields::clear() noexcept {
    for (UiFormField *&page : pages) {
        if (page) {
            std::destroy_n(page, fields_per_page);
            ui_heap_free(std::exchange(page, nullptr));
        }
    }
}
