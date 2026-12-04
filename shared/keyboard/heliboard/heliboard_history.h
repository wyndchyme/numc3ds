#ifndef NUMC3DS_HELIBOARD_HISTORY_H
#define NUMC3DS_HELIBOARD_HISTORY_H
#include <memory>
#include "suggest/core/dictionary/dictionary.h"
namespace latinime {
std::unique_ptr<Dictionary> openKeyboardHistory(const char *path, const DictionaryHeaderStructurePolicy *header);
bool learnKeyboardWord(Dictionary *history, const Dictionary *main, const NgramContext &context, const int *word,
                       unsigned length);
}  // namespace latinime
#endif
