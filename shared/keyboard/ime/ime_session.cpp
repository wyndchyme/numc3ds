#include "ime_internal.h"
unsigned ime_session_size() {
    return sizeof(ImeSession);
}

void ime_set_alphabetic_query(void *memory, ImeAlphabeticQuery query) {
    ImeSession *session = static_cast<ImeSession *>(memory);
    if (session) {
        session->alphabetic_query = query;
    }
}
int ime_set_language(void *memory, unsigned language) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (!s || s->magic != 0x494d4531 || language >= IME_LANGUAGE_COUNT) {
        return -1;
    }
    if (s->language != language) {
        s->language = language;
        s->count = s->bar_count = s->segment_count = 0;
        s->bar_touch_origin = s->bar_pressed = 0;
        ime_context_reset(s);
    }
    return 0;
}
int ime_initialize(void *memory, unsigned bytes) {
    if (!memory || bytes < sizeof(ImeSession) || (reinterpret_cast<__UINTPTR_TYPE__>(memory) & 7)) {
        return -1;
    }
    ImeSession *s = static_cast<ImeSession *>(memory);
    ime_zero(s, sizeof(*s));
    if (njx_init(&s->engine) < 0) {
        return -1;
    }
    s->magic = 0x494d4531;
    ime_bar_bounds(s, 3, 59, 314, 20);
    return 0;
}
void ime_normalize(NJ_CHAR *text) {
    for (unsigned i = 0; text[i]; i++) {
        unsigned char *b = reinterpret_cast<unsigned char *>(&text[i]);
        unsigned cp = (static_cast<unsigned>(b[0]) << 8) | b[1];
        if (cp >= 0x30a1 && cp <= 0x30f6) {
            cp -= 0x60;
            b[0] = static_cast<unsigned char>(cp >> 8);
            b[1] = static_cast<unsigned char>(cp);
        }
    }
}
/* keep the best display candidates while dictionary iteration remains unbounded
 * Lexical POS alternatives are processed before surface-text deduplication */
int ime_offer(ImeSession *s, const ImeWord *word, int learned) {
    ImeWord value = *word;
    if (learned) {
        int learned_score = ime_learning_score(s, word);
        if (learned_score && learned_score > value.score) {
            value.score = learned_score;
        }
        value.recent = ime_learning_recency(s, word);
    }
    char text[205];
    if (ime_encode(value.text, text, sizeof(text)) < 0) {
        return -4;
    }
    unsigned duplicate = s->count;
    for (unsigned i = 0; i < s->count; i++) {
        if (ime_equal(value.text, s->candidate_words[i].text)) {
            duplicate = i;
            break;
        }
    }
    if (duplicate < s->count) {
        if ((s->candidate_words[duplicate].score > value.score ||
             (s->candidate_words[duplicate].score == value.score &&
              s->candidate_words[duplicate].recent >= value.recent))) {
            return 0;
        }
        for (unsigned i = duplicate + 1; i < s->count; i++) {
            s->candidate_words[i - 1] = s->candidate_words[i];
            for (unsigned j = 0; j < 205; j++) {
                s->candidates[i - 1][j] = s->candidates[i][j];
            }
        }
        s->count--;
    }
    unsigned pos = 0;
    while (pos < s->count &&
           (s->candidate_words[pos].score > value.score ||
            (s->candidate_words[pos].score == value.score && s->candidate_words[pos].recent >= value.recent))) {
        pos++;
    }
    if (pos >= 100) {
        return 0;
    }
    unsigned count = s->count < 100 ? s->count++ : 99;
    for (unsigned i = count; i > pos; i--) {
        s->candidate_words[i] = s->candidate_words[i - 1];
        for (unsigned j = 0; j < 205; j++) {
            s->candidates[i][j] = s->candidates[i - 1][j];
        }
    }
    s->candidate_words[pos] = value;
    unsigned j = 0;
    do {
        s->candidates[pos][j] = text[j];
    } while (text[j++]);
    return 0;
}
int ime_literal(ImeSession *s, const NJ_CHAR *text, int score) {
    ImeWord literal;
    ime_zero(&literal, sizeof(literal));
    ime_copy(literal.text, text, ime_units(text));
    ime_copy(literal.reading, text, ime_units(text));
    ime_normalize(literal.reading);
    literal.score = score;
    int rc = ime_offer(s, &literal, 1);
    if (rc < 0) {
        return rc;
    }
    for (unsigned i = 0; i < s->count; i++) {
        if (ime_equal(s->candidate_words[i].text, literal.text)) {
            return 0;
        }
    }
    /* the unconverted reading must remain selectable even for a saturated prefix */
    if (s->count == IME_CANDIDATES) {
        s->count--;
    }
    return ime_offer(s, &literal, 1);
}
static int prediction(ImeSession *s, const ImeWord *word, void *) {
    return ime_offer(s, word, 1);
}
void ime_clear_candidates(ImeSession *s) {
    s->count = s->selected = s->bar_first = s->bar_count = s->segment_count = s->active_segment = 0;
    s->bar_touch_origin = s->bar_pressed = 0;
}
int ime_query(void *memory, const char *text, unsigned bytes, int mode) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (!s || s->magic != 0x494d4531 || (!text && bytes)) {
        return -1;
    }
    s->error = 0;
    s->mode = mode;
    int n = ime_decode(text, bytes, s->reading);
    if (n < 0) {
        ime_clear_candidates(s);
        return s->error = n;
    }
    s->length = static_cast<unsigned>(n);
    ime_copy(s->original, s->reading, static_cast<unsigned>(n));
    if (s->language != IME_JAPANESE) {
        if (mode) {
            ime_clear_candidates(s);
            return s->error = -1;
        }
        return ime_english_query(s);
    }
    ime_clear_candidates(s);
    extern NJ_UINT8 *dic_data[], *con_data[];
    if (!dic_data[0] || !con_data[0]) {
        return s->length ? ime_literal(s, s->original, 0) : 0;
    }
    ime_normalize(s->reading);
    if (mode != 0 && mode != 1) {
        return s->error = -1;
    }
    if (!n) {
        if (mode == 0 && s->previous.text[0]) {
            if (ime_scan(s, s->reading, NJ_CUR_OP_LINK, 2, 3, &s->previous, prediction, nullptr) < 0) {
                return s->error;
            }
            ime_history_suggestions(s, s->reading, 1);
        }
        return static_cast<int>(s->count);
    }
    if (mode == 1) {
        int segments = ime_convert_range(s, 0, s->length, 0);
        if (segments < 0) {
            return s->error;
        }
        s->segment_count = static_cast<unsigned>(segments);
        return ime_prepare_segment(s);
    }
    if (ime_scan(s, s->reading, NJ_CUR_OP_FORE, 0, 3, nullptr, prediction, nullptr) < 0) {
        return s->error;
    }
    ime_history_suggestions(s, s->reading, 0);
    if (!s->count) {
        int segments = ime_convert_range(s, 0, s->length, 0);
        if (segments < 0) {
            return s->error;
        }
        s->segment_count = static_cast<unsigned>(segments);
        const char *converted = ime_conversion_text(s);
        if (converted) {
            ImeWord word;
            ime_zero(&word, sizeof(word));
            unsigned size = 0;
            while (converted[size]) {
                size++;
            }
            ime_decode(converted, size, word.text);
            ime_copy(word.reading, s->reading, s->length);
            word.score = 400;
            ime_offer(s, &word, 1);
        }
        s->segment_count = 0;
    }
    if (ime_katakana(s, s->reading) < 0 || ime_half_katakana(s, s->reading) < 0) {
        return s->error;
    }
    ime_literal(s, s->original, 0);
    return static_cast<int>(s->count);
}
int ime_count(const void *memory) {
    const ImeSession *s = static_cast<const ImeSession *>(memory);
    return s && s->magic == 0x494d4531 ? static_cast<int>(s->count) : 0;
}
const char *ime_candidate(const void *memory, unsigned i) {
    const ImeSession *s = static_cast<const ImeSession *>(memory);
    return s && s->magic == 0x494d4531 && i < s->count ? s->candidates[i] : nullptr;
}
int ime_status(const void *memory) {
    const ImeSession *s = static_cast<const ImeSession *>(memory);
    return s ? s->error : -1;
}
