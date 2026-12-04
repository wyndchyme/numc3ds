#ifndef NUMC3DS_COMMAND_CHAT_TARGETS_H
#define NUMC3DS_COMMAND_CHAT_TARGETS_H

#include <string>
#include <string_view>

namespace command_parser {

std::string expand_chat_targets(void *origin, void *level, std::string_view message);

}

#endif
