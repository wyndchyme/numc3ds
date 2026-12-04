#ifndef NUMC3DS_COMMAND_LOOKUP_H
#define NUMC3DS_COMMAND_LOOKUP_H

#include "../native_types.h"
#include <string>
#include <vector>

namespace command_parser {

std::vector<std::string> alphabetical_lookup(void *parser, void *origin);
std::vector<std::string> registered_names(void *parser);
void alphabetical_lookup_native(NativeVector &out, void *parser, void *origin) noexcept;

}  // namespace command_parser

#endif
