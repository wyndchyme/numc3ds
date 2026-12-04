#include "heliboard.h"
#include "heliboard_history.h"
#include "heliboard_storage.h"
#include <array>
#include <string>
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <new>
#include "dictionary/property/ngram_context.h"
#include "dictionary/structure/v2/patricia_trie_policy.h"
#include "dictionary/utils/format_utils.h"
#include "dictionary/utils/mmapped_buffer.h"
#include "suggest/core/dictionary/dictionary.h"
#include "suggest/core/layout/proximity_info.h"
#include "suggest/core/result/suggestion_results.h"
#include "suggest/core/session/dic_traverse_session.h"
#include "suggest/core/suggest_options.h"

using namespace latinime;
#if defined(__arm__)
extern "C" int heliboard_platform_initialize();
#endif

namespace latinime {
MmappedBuffer::~MmappedBuffer() {
    std::free(mMmappedBuffer);
}
}  // namespace latinime

namespace {
constexpr int grid_width = 16, grid_height = 12;
struct Decoder {
    std::unique_ptr<Dictionary> dictionary;
    std::unique_ptr<ProximityInfo> proximity;
    DicTraverseSession session{true};
    std::unique_ptr<Dictionary> history;
    std::unique_ptr<DicTraverseSession> historySession{new DicTraverseSession(false)};
    std::string historyPath;
    bool historyDirty = false;
    int words[HELIBOARD_RESULTS * 2][HELIBOARD_WORD_LIMIT];
    std::array<int, HELIBOARD_RESULTS * 2> scores, types;
};

std::unique_ptr<ProximityInfo> make_proximity(const HeliBoardKey *keys, unsigned count) {
    int x[HELIBOARD_KEYS]{}, y[HELIBOARD_KEYS]{}, w[HELIBOARD_KEYS]{}, h[HELIBOARD_KEYS]{}, codes[HELIBOARD_KEYS]{};
    int neighbors[grid_width * grid_height * MAX_PROXIMITY_CHARS_SIZE];
    std::fill(std::begin(neighbors), std::end(neighbors), NOT_A_CODE_POINT);
    for (unsigned i = 0; i < count; i++) {
        codes[i] = keys[i].code;
        x[i] = keys[i].x;
        y[i] = keys[i].y;
        w[i] = keys[i].width;
        h[i] = keys[i].height;
    }
    for (int cy = 0; cy < grid_height; cy++) {
        for (int cx = 0; cx < grid_width; cx++) {
            int n = 0;
            for (unsigned i = 0; i < count && n < MAX_PROXIMITY_CHARS_SIZE; i++) {
                int dx = cx * 20 + 10 - (x[i] + w[i] / 2);
                int dy = cy * 20 + 10 - (y[i] + h[i] / 2);
                if (dx * dx + dy * dy <= (w[i] * w[i] + h[i] * h[i])) {
                    neighbors[(cy * grid_width + cx) * MAX_PROXIMITY_CHARS_SIZE + n++] = codes[i];
                }
            }
        }
    }
    return std::unique_ptr<ProximityInfo>(new ProximityInfo(320, 240, grid_width, grid_height, 24, 24, neighbors, count,
                                                            x, y, w, h, codes, nullptr, nullptr, nullptr));
}
}  // namespace

extern "C" void *heliboard_open(void *bytes, unsigned size, const HeliBoardKey *keys, unsigned count) {
#if defined(__arm__)
    if (!heliboard_platform_initialize()) {
        std::free(bytes);
        return nullptr;
    }
#endif
    std::unique_ptr<void, decltype(&std::free)> owned(bytes, &std::free);
    try {
        if (!bytes || !keys || !count || count > HELIBOARD_KEYS || size > 0x7fffffff) {
            return nullptr;
        }
        auto buffer = MmappedBuffer::fromOwnedBytes(static_cast<uint8_t *>(bytes), size);
        owned.release();
        if (FormatUtils::detectFormatVersion(buffer->getReadOnlyByteArrayView()) != FormatUtils::VERSION_202) {
            return nullptr;
        }
        std::unique_ptr<Decoder> decoder(new Decoder);
        DictionaryStructureWithBufferPolicy::StructurePolicyPtr policy(new PatriciaTriePolicy(std::move(buffer)));
        decoder->dictionary.reset(new Dictionary(std::move(policy)));
        decoder->proximity = make_proximity(keys, count);
        return decoder.release();
    } catch (const std::bad_alloc &) {
        return nullptr;
    }
}

extern "C" void heliboard_close(void *value) {
    delete static_cast<Decoder *>(value);
}

namespace {
NgramContext make_context(const int previous[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT],
                          const int lengths[HELIBOARD_CONTEXT]) {
    bool beginning[HELIBOARD_CONTEXT]{};
    unsigned count = 0;
    while (count < HELIBOARD_CONTEXT && lengths[count] > 0 && lengths[count] <= HELIBOARD_WORD_LIMIT) {
        count++;
    }
    if (!count) {
        return NgramContext(previous[0], 0, true);
    }
    return NgramContext(previous, lengths, beginning, count);
}

void query_dictionary(Dictionary *dictionary, ProximityInfo *proximity, DicTraverseSession *session, const int *word,
                      unsigned length, const NgramContext &context, SuggestionResults *results) {
    if (!length) {
        dictionary->getPredictions(&context, results);
        return;
    }
    int input[HELIBOARD_WORD_LIMIT]{}, x[HELIBOARD_WORD_LIMIT], y[HELIBOARD_WORD_LIMIT];
    int times[HELIBOARD_WORD_LIMIT]{}, pointers[HELIBOARD_WORD_LIMIT]{};
    std::copy(word, word + length, input);
    std::fill(std::begin(x), std::end(x), NOT_A_COORDINATE);
    std::fill(std::begin(y), std::end(y), NOT_A_COORDINATE);
    enum Option { Gesture, FullEditDistance, BlockOffensiveWords, SpaceAwareGesture, LocaleWeight, OptionCount };
    int options[OptionCount]{};
    options[FullEditDistance] = 1;
    options[BlockOffensiveWords] = 0;
    options[LocaleWeight] = 1000;
    const SuggestOptions settings(options, OptionCount);
    dictionary->getSuggestions(proximity, session, x, y, times, pointers, input, length, &context, &settings,
                               NOT_A_WEIGHT_OF_LANG_MODEL_VS_SPATIAL_MODEL, results);
}
}  // namespace

extern "C" int heliboard_history_open(void *value, const char *path) {
    if (!value || !path) {
        return -1;
    }
    try {
        auto &decoder = *static_cast<Decoder *>(value);
        decoder.history =
            openKeyboardHistory(path, decoder.dictionary->getDictionaryStructurePolicy()->getHeaderStructurePolicy());
        decoder.historyPath = path;
        decoder.historyDirty = false;
        return decoder.history ? 0 : -1;
    } catch (const std::bad_alloc &) {
        return -1;
    } catch (const HeliBoardStorageFailure &) {
        return -1;
    }
}

extern "C" int heliboard_flush(void *value) {
    if (!value) {
        return 0;
    }
    try {
        auto &decoder = *static_cast<Decoder *>(value);
        if (!decoder.historyDirty) {
            return 0;
        }
        if (!decoder.history->flushWithGC(decoder.historyPath.c_str())) {
            return -1;
        }
        auto saved =
            openKeyboardHistory(decoder.historyPath.c_str(),
                                decoder.dictionary->getDictionaryStructurePolicy()->getHeaderStructurePolicy());
        if (!saved) {
            return -1;
        }
        decoder.history = std::move(saved);
        decoder.historySession.reset(new DicTraverseSession(false));
        decoder.historyDirty = false;
        return 0;
    } catch (const std::bad_alloc &) {
        return -1;
    } catch (const HeliBoardStorageFailure &) {
        return -1;
    }
}

extern "C" int heliboard_learn(void *value, const int *word, unsigned length,
                               const int previous[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT],
                               const int lengths[HELIBOARD_CONTEXT]) {
    if (!value || !word || !length || length > HELIBOARD_WORD_LIMIT || !previous || !lengths) {
        return -1;
    }
    try {
        auto &decoder = *static_cast<Decoder *>(value);
        if (!decoder.history) {
            return -1;
        }
        if (decoder.history->needsToRunGC(true) && heliboard_flush(value) < 0) {
            return -1;
        }
        int contextWords[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT]{};
        int contextLengths[HELIBOARD_CONTEXT]{};
        for (unsigned i = 0; i < HELIBOARD_CONTEXT; i++) {
            std::copy(previous[i], previous[i] + HELIBOARD_WORD_LIMIT, contextWords[i]);
        }
        std::copy(lengths, lengths + HELIBOARD_CONTEXT, contextLengths);
        unsigned begin = 0;
        while (begin < length) {
            while (begin < length && (word[begin] == KEYCODE_SPACE || word[begin] == '\t')) {
                begin++;
            }
            unsigned end = begin;
            while (end < length && word[end] != KEYCODE_SPACE && word[end] != '\t') {
                end++;
            }
            if (begin == end) {
                break;
            }
            if (!learnKeyboardWord(decoder.history.get(), decoder.dictionary.get(),
                                   make_context(contextWords, contextLengths), word + begin, end - begin)) {
                return -1;
            }
            decoder.historyDirty = true;
            for (unsigned i = HELIBOARD_CONTEXT - 1; i; i--) {
                std::copy(contextWords[i - 1], contextWords[i - 1] + HELIBOARD_WORD_LIMIT, contextWords[i]);
                contextLengths[i] = contextLengths[i - 1];
            }
            std::fill(contextWords[0], contextWords[0] + HELIBOARD_WORD_LIMIT, 0);
            std::copy(word + begin, word + end, contextWords[0]);
            contextLengths[0] = end - begin;
            begin = end;
        }
        return 0;
    } catch (const std::bad_alloc &) {
        return -1;
    } catch (const HeliBoardStorageFailure &) {
        return -1;
    }
}

extern "C" int heliboard_query(void *value, const int *word, unsigned length,
                               const int previous[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT],
                               const int lengths[HELIBOARD_CONTEXT], HeliBoardResults *output) {
    if (!value || (!word && length) || length > HELIBOARD_WORD_LIMIT || !previous || !lengths || !output) {
        return -1;
    }
    output->count = 0;
#if defined(__arm__)
    if (!heliboard_platform_initialize()) {
        return -1;
    }
#endif
    try {
        auto &decoder = *static_cast<Decoder *>(value);
        const NgramContext context = make_context(previous, lengths);
        SuggestionResults results(HELIBOARD_RESULTS * 2);
        query_dictionary(decoder.dictionary.get(), decoder.proximity.get(), &decoder.session, word, length, context,
                         &results);
        if (decoder.history) {
            query_dictionary(decoder.history.get(), decoder.proximity.get(), decoder.historySession.get(), word, length,
                             context, &results);
        }
        const unsigned count = results.takeSuggestions(decoder.words, decoder.scores.data(), decoder.types.data());
        for (unsigned index = 0; index < count && output->count < HELIBOARD_RESULTS; index++) {
            const auto &candidate = decoder.words[index];
            bool duplicate = false;
            for (unsigned previous = 0; previous < output->count; previous++) {
                duplicate |= std::equal(std::begin(candidate), std::end(candidate), output->words[previous]);
            }
            if (duplicate) {
                continue;
            }
            const unsigned position = output->count++;
            std::copy(std::begin(candidate), std::end(candidate), output->words[position]);
            output->scores[position] = decoder.scores[index];
            output->types[position] = decoder.types[index];
        }
        return 0;
    } catch (const std::bad_alloc &) {
        output->count = 0;
        return -1;
    }
}
