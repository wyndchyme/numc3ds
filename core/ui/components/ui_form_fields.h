#ifndef NUMC3DS_UI_FORM_FIELDS_H
#define NUMC3DS_UI_FORM_FIELDS_H

#include <array>
#include "ui_form_screen.h"

struct UiFormField;

class UiFormFields {
   public:
    UiFormFields() = default;
    UiFormFields(const UiFormFields &) = delete;
    UiFormFields &operator=(const UiFormFields &) = delete;
    UiFormFields(UiFormFields &&other) noexcept;
    UiFormFields &operator=(UiFormFields &&other) noexcept;
    ~UiFormFields();

    bool ensure(unsigned index);
    void clear() noexcept;
    UiFormField &operator[](unsigned index) noexcept;
    const UiFormField &operator[](unsigned index) const noexcept;

   private:
    static constexpr unsigned fields_per_page = 8;
    std::array<UiFormField *, (UI_FORM_MAX_FIELDS + fields_per_page - 1) / fields_per_page> pages{};
};

#endif
