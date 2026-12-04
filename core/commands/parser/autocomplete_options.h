#ifndef NUMC3DS_AUTOCOMPLETE_OPTIONS_H
#define NUMC3DS_AUTOCOMPLETE_OPTIONS_H

#include "overload_format.h"
#include <optional>
#include <span>

namespace command_parser {

struct AutoCompleteOption {
    std::string text;
    std::string description;
    std::string replacement;
    unsigned match_start{};
    unsigned match_length{};
    unsigned replacement_start{};
};

struct AutoCompleteInformation {
    bool valid{};
    std::vector<AutoCompleteOption> entries;
    std::optional<IntellisenseParameter> parameter;
};

AutoCompleteInformation parameter_options(std::span<const IntellisenseParameter> parameters,
                                          std::span<const std::vector<std::string>> enumerations,
                                          std::span<const std::string> players, std::string fragment,
                                          unsigned input_length);
AutoCompleteInformation get_auto_complete_options(void *parser, void *origin, const std::string &input,
                                                  unsigned cursor);

}  // namespace command_parser

#endif
