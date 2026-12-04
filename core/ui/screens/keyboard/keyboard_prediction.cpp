#include <memory>
#include <atomic>
#include <cstdlib>
#include "keyboard_prediction.h"
#include "keyboard_dictionary_data.h"
#include "runtime/sdk_thread.h"
#include "runtime/worker_signal.h"
#include "state.h"
#include "../../../../diagnostics/ui/session_trace.h"
#include "../../../../shared/keyboard/keyboard_scene.h"
#include "../../../../shared/keyboard/keyboard_editor.h"

enum { PREDICTION_IDLE, PREDICTION_QUERY, PREDICTION_DONE };
enum {
    PREDICTION_STACK_BYTES = 32 * 1024,
    PREDICTION_LEARNING_CAPACITY = 16,
    REQUEST_LANGUAGE_BITS = 5,
    REQUEST_SEQUENCE_STEP = 1u << REQUEST_LANGUAGE_BITS,
    REQUEST_LANGUAGE_MASK = REQUEST_SEQUENCE_STEP - 1
};
static_assert(static_cast<unsigned>(KEYBOARD_LANGUAGE_COUNT) <= static_cast<unsigned>(REQUEST_LANGUAGE_MASK),
              "Request language field");

struct PredictionInput {
    int word[HELIBOARD_WORD_LIMIT];
    unsigned length;
    unsigned language;
    int previous[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT];
    int lengths[HELIBOARD_CONTEXT];
};

struct PredictionWorker {
    SdkThread thread;
    WorkerSignal request;
    std::atomic<u32> requested;
    std::atomic<u32> active;
    std::atomic<u32> query_state;
    std::atomic<u32> failed;
    std::atomic<u32> revision;
    std::atomic<u32> learned_written;
    std::atomic<u32> learned_read;
    std::atomic<u32> history_revision;
    u32 result_history_revision;
    PredictionInput learned[PREDICTION_LEARNING_CAPACITY];
    unsigned notified;
    void *decoder;
    void *japanese;
    int loaded;
    int committed_load;
    PredictionInput input;
    HeliBoardResults results;
    int result;
};

constinit static PredictionWorker *worker{};

static void release_dictionary(PredictionWorker *context) {
    unsigned language = context->active.load(std::memory_order_seq_cst) & REQUEST_LANGUAGE_MASK;
    std::atomic_store_explicit(&context->active, KEYBOARD_LANGUAGE_COUNT, std::memory_order_release);
    if (heliboard_flush(context->decoder) < 0) {
        diagnostic_keyboard_history_failed(language, KEYBOARD_HISTORY_SAVE);
    }
    heliboard_close(context->decoder);
    free(context->japanese);
    context->decoder = context->japanese = nullptr;
}

static void load_dictionary(PredictionWorker *context, u32 request, int committed) {
    context->committed_load = committed;
    unsigned language = request & REQUEST_LANGUAGE_MASK;
    unsigned size = 0;
    std::atomic<u32> retained = request;
    void *bytes = keyboard_dictionary_data_load(language, request, committed ? &retained : &context->requested, &size);
    if (bytes) {
        if (language == KEYBOARD_LANGUAGE_JAPANESE) {
            context->japanese = bytes;
        } else {
            HeliBoardKey keys[HELIBOARD_KEYS];
            unsigned count = 0;
            unsigned page = keyboard_language_first_page(language);
            for (unsigned index = 0; index < UI_KEYBOARD_MAIN_KEY_COUNT; index++) {
                UiKeyboardKeyLayout key = keyboard_layout_key(index, page, 0, language, 0);
                unsigned length;
                unsigned cp = keyboard_utf8_decode(key.label, &length);
                if (!length || key.label[length] || cp < 32 || count == HELIBOARD_KEYS) {
                    continue;
                }
                keys[count++] = (HeliBoardKey){
                    .code = static_cast<int>(cp), .x = key.x, .y = key.y, .width = key.width, .height = key.height};
            }
            context->decoder = heliboard_open(bytes, size, keys, count);
            static const char *const locales[KEYBOARD_LANGUAGE_COUNT] = {"en_US", "ja_JP", "en_GB", "fr_FR", "de_DE",
                                                                         "it_IT", "es_ES", "nl_NL", "pt_PT", "ru_RU",
                                                                         "fr_CA", "es_MX", "pt_BR"};
            char history[128];
            copy_text(history, "sdmc:/Minecraft 3DS/keyboard/history/", sizeof(history) - 1);
            if (!append_text_checked(history, sizeof(history), locales[language]) ||
                (context->decoder && heliboard_history_open(context->decoder, history) < 0)) {
                heliboard_close(context->decoder);
                context->decoder = nullptr;
            }
        }
    }
    context->loaded = context->decoder || context->japanese ? 1 : -1;
    if (std::atomic_load_explicit(&context->requested, std::memory_order_acquire) == request) {
        diagnostic_keyboard_dictionary_loaded(language, context->loaded, size);
    }
    context->query_state.store(PREDICTION_IDLE, std::memory_order_seq_cst);
    std::atomic_store_explicit(&context->active, request, std::memory_order_release);
    std::atomic_fetch_add_explicit(&context->revision, 1, std::memory_order_release);
}

static void execute(void *argument) {
    PredictionWorker *context = static_cast<PredictionWorker *>(argument);
    for (;;) {
        u32 request = std::atomic_load_explicit(&context->requested, std::memory_order_acquire);
        unsigned language = request & REQUEST_LANGUAGE_MASK;
        u32 active = std::atomic_load_explicit(&context->active, std::memory_order_acquire);
        u32 read = std::atomic_load_explicit(&context->learned_read, std::memory_order_relaxed);
        if (read != std::atomic_load_explicit(&context->learned_written, std::memory_order_acquire)) {
            const PredictionInput *input = &context->learned[read % PREDICTION_LEARNING_CAPACITY];
            if (active != input->language || (!context->decoder && !context->committed_load)) {
                release_dictionary(context);
                load_dictionary(context, input->language, 1);
                continue;
            }
            if (!context->decoder ||
                heliboard_learn(context->decoder, input->word, input->length, input->previous, input->lengths) < 0) {
                diagnostic_keyboard_history_failed(input->language & REQUEST_LANGUAGE_MASK, KEYBOARD_HISTORY_LEARN);
            }
            std::atomic_store_explicit(&context->learned_read, read + 1, std::memory_order_release);
            std::atomic_fetch_add_explicit(&context->history_revision, 1, std::memory_order_release);
            std::atomic_fetch_add_explicit(&context->revision, 1, std::memory_order_release);
            continue;
        }
        if (request != active) {
            release_dictionary(context);
            if (language < KEYBOARD_LANGUAGE_COUNT) {
                load_dictionary(context, request, 0);
            } else {
                std::atomic_store_explicit(&context->active, request, std::memory_order_release);
                std::atomic_store_explicit(&context->query_state, PREDICTION_IDLE, std::memory_order_release);
            }
            continue;
        }
        if (std::atomic_load_explicit(&context->query_state, std::memory_order_acquire) == PREDICTION_QUERY) {
            context->result = context->decoder && context->input.language == language
                                  ? heliboard_query(context->decoder, context->input.word, context->input.length,
                                                    context->input.previous, context->input.lengths, &context->results)
                                  : -1;
            context->result_history_revision = context->history_revision.load(std::memory_order_seq_cst);
            std::atomic_store_explicit(&context->query_state, PREDICTION_DONE, std::memory_order_release);
            std::atomic_fetch_add_explicit(&context->revision, 1, std::memory_order_release);
            continue;
        }
        if (!worker_signal_wait(&context->request, -1)) {
            context->failed.store(1, std::memory_order_seq_cst);
            return;
        }
    }
}

static int initialize() {
    if (worker) {
        return !worker->failed.load(std::memory_order_seq_cst);
    }
    PredictionWorker *created = static_cast<PredictionWorker *>(s->host.heap_alloc(sizeof(*created)));
    if (!created) {
        return 0;
    }
    std::construct_at(created);
    created->requested.store(KEYBOARD_LANGUAGE_COUNT, std::memory_order_relaxed);
    created->active.store(KEYBOARD_LANGUAGE_COUNT, std::memory_order_relaxed);
    if (!worker_signal_init(&created->request) ||
        !sdk_thread_start(&created->thread, &s->host, execute, created, PREDICTION_STACK_BYTES, 0x31,
                          SDK_THREAD_BACKGROUND_CORE)) {
        worker_signal_close(&created->request);
        s->host.heap_free(created);
        return 0;
    }
    worker = created;
    return 1;
}

static void request_language(unsigned language) {
    u32 previous = std::atomic_load_explicit(&worker->requested, std::memory_order_relaxed);
    u32 request = ((previous + REQUEST_SEQUENCE_STEP) & ~REQUEST_LANGUAGE_MASK) | language;
    std::atomic_store_explicit(&worker->requested, request, std::memory_order_release);
}

void *keyboard_prediction_prepare(unsigned language) {
    if (language >= KEYBOARD_LANGUAGE_COUNT || !initialize()) {
        return nullptr;
    }
    request_language(language);
    if (!worker_signal_notify(&worker->request)) {
        worker->failed.store(1, std::memory_order_seq_cst);
        return nullptr;
    }
    return worker;
}

void keyboard_prediction_close(void *context) {
    if (context == worker && worker) {
        request_language(KEYBOARD_LANGUAGE_COUNT);
        if (!worker_signal_notify(&worker->request)) {
            worker->failed.store(1, std::memory_order_seq_cst);
        }
    }
}

int keyboard_prediction_ready(void *context) {
    if (!worker || context != worker || worker->failed.load(std::memory_order_seq_cst)) {
        return -1;
    }
    unsigned desired = std::atomic_load_explicit(&worker->requested, std::memory_order_acquire);
    return (desired & REQUEST_LANGUAGE_MASK) < KEYBOARD_LANGUAGE_COUNT &&
                   std::atomic_load_explicit(&worker->active, std::memory_order_acquire) == desired
               ? worker->loaded
               : 0;
}

const void *keyboard_prediction_japanese(void *context) {
    return keyboard_prediction_ready(context) == 1 ? worker->japanese : nullptr;
}

int keyboard_prediction_query(void *context, const int *word, unsigned length,
                              const int previous[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT],
                              const int lengths[HELIBOARD_CONTEXT], HeliBoardResults *results) {
    if (!results || length > HELIBOARD_WORD_LIMIT || (length && !word) || !previous || !lengths) {
        return -1;
    }
    results->count = 0;
    int ready = keyboard_prediction_ready(context);
    if (ready != 1) {
        return ready < 0 ? -1 : 1;
    }
    u32 state = std::atomic_load_explicit(&worker->query_state, std::memory_order_acquire);
    if (state == PREDICTION_QUERY) {
        return 1;
    }
    unsigned language = worker->requested.load(std::memory_order_seq_cst) & REQUEST_LANGUAGE_MASK;
    if (state == PREDICTION_DONE &&
        worker->result_history_revision == worker->history_revision.load(std::memory_order_seq_cst) &&
        worker->input.language == language && worker->input.length == length &&
        bytes_equal(worker->input.word, word, length * sizeof(*word)) &&
        bytes_equal(worker->input.previous, previous, sizeof(worker->input.previous)) &&
        bytes_equal(worker->input.lengths, lengths, sizeof(worker->input.lengths))) {
        *results = worker->results;
        return worker->result;
    }
    worker->input.language = language;
    worker->input.length = length;
    cp(worker->input.word, word, length * sizeof(*word));
    cp(worker->input.previous, previous, sizeof(worker->input.previous));
    cp(worker->input.lengths, lengths, sizeof(worker->input.lengths));
    std::atomic_store_explicit(&worker->query_state, PREDICTION_QUERY, std::memory_order_release);
    if (!worker_signal_notify(&worker->request)) {
        worker->failed.store(1, std::memory_order_seq_cst);
        return -1;
    }
    return 1;
}

int keyboard_prediction_poll() {
    if (!worker || worker->failed.load(std::memory_order_seq_cst)) {
        return 0;
    }
    u32 revision = std::atomic_load_explicit(&worker->revision, std::memory_order_acquire);
    if (revision == worker->notified) {
        return 0;
    }
    worker->notified = revision;
    return 1;
}

int keyboard_prediction_learn(void *context, const int *word, unsigned length,
                              const int previous[HELIBOARD_CONTEXT][HELIBOARD_WORD_LIMIT],
                              const int lengths[HELIBOARD_CONTEXT]) {
    if (!worker || context != worker || worker->failed.load(std::memory_order_seq_cst) || !word || !length ||
        length > HELIBOARD_WORD_LIMIT || !previous || !lengths) {
        return -1;
    }
    u32 request = std::atomic_load_explicit(&worker->requested, std::memory_order_acquire);
    unsigned language = request & REQUEST_LANGUAGE_MASK;
    if (language >= KEYBOARD_LANGUAGE_COUNT || language == KEYBOARD_LANGUAGE_JAPANESE) {
        return -1;
    }
    u32 written = std::atomic_load_explicit(&worker->learned_written, std::memory_order_relaxed);
    if (written - std::atomic_load_explicit(&worker->learned_read, std::memory_order_acquire) >=
        PREDICTION_LEARNING_CAPACITY) {
        return -1;
    }
    PredictionInput *input = &worker->learned[written % PREDICTION_LEARNING_CAPACITY];
    input->length = length;
    input->language = request;
    cp(input->word, word, length * sizeof(*word));
    cp(input->previous, previous, sizeof(input->previous));
    cp(input->lengths, lengths, sizeof(input->lengths));
    std::atomic_store_explicit(&worker->learned_written, written + 1, std::memory_order_release);
    if (!worker_signal_notify(&worker->request)) {
        worker->failed.store(1, std::memory_order_seq_cst);
        return -1;
    }
    return 0;
}
