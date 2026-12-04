#ifndef NUMC3DS_INTELLISENSE_INFORMATION_H
#define NUMC3DS_INTELLISENSE_INFORMATION_H

#include <string>
#include <vector>

namespace command_parser {

struct IntellisenseInformation {
    std::string text;
    unsigned start{};
    unsigned length{};
};

struct IntellisenseInformationResult {
    bool valid{};
    std::vector<IntellisenseInformation> entries;
};

IntellisenseInformationResult get_intellisense_information(void *parser, void *origin, const std::string &input,
                                                           unsigned cursor);

}

#endif
