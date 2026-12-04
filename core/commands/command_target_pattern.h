#ifndef NUMC3DS_COMMAND_TARGET_PATTERN_H
#define NUMC3DS_COMMAND_TARGET_PATTERN_H

inline constexpr char command_target_pattern[] =
    R"(((@([aepr])\[([+-]?\d{1,9}(?:\s*,\s*[+-]?\d{1,9}\s*){0,3})\])|(@([aepr]))(?:\[((?:\s*\w+\s*=\s*[!\w+-][^,]*?\s*)(?:,\s*\w+\s*=\s*[!\w+-][^,]*?\s*)*)?\])?|(\"((?:\\\"|.)*?)\"|([a-zA-Z_](?:[^ ,])*))))";

#endif
