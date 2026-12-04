#ifndef NUMC3DS_TEXT_ENTRY_STATE_H
#define NUMC3DS_TEXT_ENTRY_STATE_H

#include <array>
#include "text_entry_session.h"
#include "ui_form_style.h"

struct UiTextEntryState {
    UiTextEntryComplete completion{};
    void *context{};
    UiTextEntryFilter filter{};
    void *filter_context{};
    bool started{};
    bool filtering{};
    bool filter_ready{};
    bool bottom_text{};
    char title[64]{};
    std::array<UiCachedText, 15> lines{};
    UiCachedText title_cache{};
    UiFormHeader header{};
};

UiTextEntryState *ui_text_entry_state();

#endif
