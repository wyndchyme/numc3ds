#include "heliboard_history.h"
#include "heliboard_storage.h"
#include "dictionary/header/header_policy.h"
#include "dictionary/header/header_read_write_utils.h"
#include "dictionary/property/historical_info.h"
#include "dictionary/structure/pt_common/dynamic_pt_writing_utils.h"
#include "dictionary/structure/v4/ver4_dict_buffers.h"
#include "dictionary/structure/v4/ver4_patricia_trie_policy.h"
#include "dictionary/utils/format_utils.h"
#include "dictionary/utils/mmapped_buffer.h"
#include "utils/time_keeper.h"
#include "utils/char_utils.h"
#include <algorithm>
#include <string>

namespace latinime {
std::unique_ptr<Dictionary> openKeyboardHistory(const char *path, const DictionaryHeaderStructurePolicy *mainHeader) {
    TimeKeeper::setCurrentTime();
    if (!heliboard_storage_recover(path)) {
        throw HeliBoardStorageFailure{};
    }
    auto header = MmappedBuffer::openBuffer(path, Ver4DictConstants::HEADER_FILE_EXTENSION, true);
    if (header) {
        const auto view = header->getReadOnlyByteArrayView();
        if (FormatUtils::detectFormatVersion(view) == FormatUtils::VERSION_403 &&
            HeaderReadWriteUtils::isValidHeader(view)) {
            auto buffers = Ver4DictBuffers::openVer4DictBuffers(path, std::move(header), FormatUtils::VERSION_403);
            if (buffers && buffers->isValid()) {
                DictionaryStructureWithBufferPolicy::StructurePolicyPtr policy(
                    new Ver4PatriciaTriePolicy(std::move(buffers)));
                return std::unique_ptr<Dictionary>(new Dictionary(std::move(policy)));
            }
        }
    }
    DictionaryHeaderStructurePolicy::AttributeMap attributes;
    HeaderReadWriteUtils::setBoolAttribute(&attributes, "USES_FORGETTING_CURVE", true);
    HeaderReadWriteUtils::setBoolAttribute(&attributes, "HAS_HISTORICAL_INFO", true);
    // bound the on-device history using upstream entry-count and collection controls
    const int counts[] = {2000, 4000, 4000, 4000};
    const char *const keys[] = {"MAX_UNIGRAM_ENTRY_COUNT", "MAX_BIGRAM_ENTRY_COUNT", "MAX_TRIGRAM_ENTRY_COUNT",
                                "MAX_QUADGRAM_ENTRY_COUNT"};
    for (unsigned i = 0; i < sizeof(counts) / sizeof(counts[0]); i++) {
        HeaderReadWriteUtils::setIntAttribute(&attributes, keys[i], counts[i]);
    }
    HeaderPolicy historyHeader(FormatUtils::VERSION_403, *mainHeader->getLocale(), &attributes);
    auto buffers = Ver4DictBuffers::createVer4DictBuffers(&historyHeader, HELIBOARD_HISTORY_FILE_LIMIT);
    if (!DynamicPtWritingUtils::writeEmptyDictionary(buffers->getWritableTrieBuffer(), 0)) {
        return nullptr;
    }
    DictionaryStructureWithBufferPolicy::StructurePolicyPtr policy(new Ver4PatriciaTriePolicy(std::move(buffers)));
    return std::unique_ptr<Dictionary>(new Dictionary(std::move(policy)));
}

bool learnKeyboardWord(Dictionary *history, const Dictionary *main, const NgramContext &context, const int *word,
                       unsigned length) {
    if (!history || !main || !length || length > MAX_WORD_LENGTH) {
        return false;
    }
    std::vector<int> normalized(word, word + length);
    std::vector<int> lower(normalized);
    std::transform(lower.begin(), lower.end(), lower.begin(), CharUtils::toLowerCase);
    int frequency = main->getProbability(CodePointArrayView(normalized));
    const int lowerFrequency = main->getProbability(CodePointArrayView(lower));
    constexpr int capitalizedFormMaxProbabilityForInsert = 140;
    if (frequency < lowerFrequency && lowerFrequency >= capitalizedFormMaxProbabilityForInsert) {
        normalized.swap(lower);
        frequency = lowerFrequency;
    }
    CodePointArrayView input(normalized);
    TimeKeeper::setCurrentTime();
    return history->updateEntriesForWordWithNgramContext(&context, input, frequency > 0,
                                                         HistoricalInfo(TimeKeeper::peekCurrentTime(), 0, 1));
}
}  // namespace latinime
