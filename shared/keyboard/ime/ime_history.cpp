#include "ime_internal.h"
/* bounded learning store kept by the application, commit records keep previous-word relationships, as in OpenWnn's
   learnWord(word, previousWord) data model */
static int prefix(const NJ_CHAR *text, const NJ_CHAR *key) {
    while (*key) {
        if (*text++ != *key++) {
            return 0;
        }
    }
    return 1;
}
static int same_previous(const ImeSession *s, const ImeLearned *h) {
    return ime_equal(s->previous.text, h->previous_text) && ime_equal(s->previous.reading, h->previous_reading);
}
static int same_word(const ImeWord *a, const ImeWord *b) {
    return ime_equal(a->reading, b->reading) && ime_equal(a->text, b->text);
}
static int rank(const ImeSession *s, const ImeLearned *h) {
    return 600 + static_cast<int>(h->hits < 100 ? h->hits : 100) +
           (same_previous(s, h) && s->previous.text[0] ? 200 : 0);
}
int ime_learning_score(const ImeSession *s, const ImeWord *word) {
    if (s->language != IME_JAPANESE) {
        return 0;
    }
    int best = 0;
    for (unsigned i = 0; i < s->history_count; i++) {
        const ImeLearned *h = &s->history[i];
        if (same_word(&h->word, word)) {
            int score = rank(s, h);
            if (score > best) {
                best = score;
            }
        }
    }
    return best;
}
int ime_learn(ImeSession *s, const ImeWord *word) {
    if (!word->text[0] || !word->reading[0]) {
        return 0;
    }
    if (s->language != IME_JAPANESE) {
        unsigned length = ime_units(word->text);
        if (length > HELIBOARD_WORD_LIMIT || !s->alphabetic || !s->alphabetic_learn) {
            return 0;
        }
        int codepoints[HELIBOARD_WORD_LIMIT] = {};
        for (unsigned i = 0; i < length; i++) {
            codepoints[i] = ime_character_value(word->text[i]);
        }
        int result = s->alphabetic_learn(s->alphabetic, codepoints, length, s->alphabetic_words, s->alphabetic_lengths);
        if (result < 0) {
            return result;
        }
        s->previous = *word;
        return 0;
    }
    unsigned index = s->history_count;
    for (unsigned i = 0; i < s->history_count; i++) {
        ImeLearned *h = &s->history[i];
        if (same_word(&h->word, word) && same_previous(s, h)) {
            index = i;
            break;
        }
    }
    if (index == s->history_count) {
        if (index < IME_JAPANESE_HISTORY_CAPACITY) {
            s->history_count++;
        } else {
            index = 0;
            for (unsigned i = 1; i < s->history_count; i++) {
                if (s->history[i].stamp < s->history[index].stamp) {
                    index = i;
                }
            }
        }
        ime_zero(&s->history[index], sizeof(s->history[index]));
    }
    if (s->clock == 0xffffffffu) {
        for (unsigned i = 0; i < s->history_count; i++) {
            s->history[i].stamp >>= 1;
        }
        s->clock >>= 1;
    }
    ImeLearned *h = &s->history[index];
    h->word = *word;
    ime_copy(h->previous_text, s->previous.text, ime_units(s->previous.text));
    ime_copy(h->previous_reading, s->previous.reading, ime_units(s->previous.reading));
    if (h->hits < 0xffffffffu) {
        h->hits++;
    }
    h->stamp = ++s->clock;
    s->previous = *word;
    s->dirty = 1;
    return 0;
}
void ime_history_suggestions(ImeSession *s, const NJ_CHAR *key, int context_only) {
    if (s->language != IME_JAPANESE) {
        return;
    }
    /* Iterate oldest-to-newest so equal-frequency recent choices win stable ties */
    for (unsigned i = 0; i < s->history_count; i++) {
        ImeLearned *h = &s->history[i];
        if (context_only == 1) {
            if (!s->previous.text[0] || !same_previous(s, h)) {
                continue;
            }
        } else if (context_only == 2 ? !ime_equal(h->word.reading, key) : !prefix(h->word.reading, key)) {
            continue;
        }
        ImeWord word = h->word;
        word.score = rank(s, h);
        word.recent = h->stamp;
        ime_offer(s, &word, 0);
    }
}
void ime_context_reset(void *memory) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (s && s->magic == 0x494d4531) {
        ime_zero(&s->previous, sizeof(s->previous));
        ime_zero(s->alphabetic_words, sizeof(s->alphabetic_words));
        ime_zero(s->alphabetic_lengths, sizeof(s->alphabetic_lengths));
    }
}
unsigned ime_japanese_history_count(const void *memory) {
    const ImeSession *session = static_cast<const ImeSession *>(memory);
    return session ? session->history_count : 0;
}
int ime_japanese_history_dirty(const void *memory) {
    const ImeSession *session = static_cast<const ImeSession *>(memory);
    return session && session->dirty;
}
unsigned ime_japanese_history_revision(const void *memory) {
    const ImeSession *session = static_cast<const ImeSession *>(memory);
    return session ? session->clock ^ (session->history_count << 16) : 0;
}
void ime_japanese_history_saved(void *memory) {
    ImeSession *session = static_cast<ImeSession *>(memory);
    if (session) {
        session->dirty = 0;
    }
}

unsigned ime_learning_recency(const ImeSession *s, const ImeWord *word) {
    if (s->language != IME_JAPANESE) {
        return 0;
    }
    unsigned stamp = 0;
    for (unsigned i = 0; i < s->history_count; i++) {
        const ImeLearned *h = &s->history[i];
        if (same_word(&h->word, word) && h->stamp > stamp) {
            stamp = h->stamp;
        }
    }
    return stamp;
}
