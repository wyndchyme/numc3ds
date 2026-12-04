#include "ime_internal.h"

unsigned ime_character_value(NJ_CHAR c) {
    const unsigned char *p = reinterpret_cast<const unsigned char *>(&c);
    return (static_cast<unsigned>(p[0]) << 8) | p[1];
}
NJ_CHAR ime_character_unit(unsigned cp) {
    NJ_CHAR c;
    unsigned char *p = reinterpret_cast<unsigned char *>(&c);
    p[0] = static_cast<unsigned char>(cp >> 8);
    p[1] = static_cast<unsigned char>(cp);
    return c;
}
unsigned ime_english_case(const ImeSession *s) {
    unsigned first = ime_character_value(s->original[0]);
    unsigned second = s->length > 1 ? ime_character_value(s->original[1]) : 0;
    if (ime_character_lower(first) != first) {
        if (second && ime_character_lower(second) != second) {
            return 2;
        } else {
            return 1;
        }
    } else {
        return 0;
    }
}
void ime_english_shape(ImeWord *word, unsigned kind) {
    for (unsigned i = 0; word->text[i]; i++) {
        unsigned cp = ime_character_value(word->text[i]);
        if (kind == 2 || (kind == 1 && !i)) {
            cp = ime_character_upper(cp);
        }
        word->text[i] = ime_character_unit(cp);
    }
}
void ime_set_alphabetic(void *memory, void *dictionary) {
    ImeSession *session = static_cast<ImeSession *>(memory);
    if (session) {
        session->alphabetic = dictionary;
    }
}

void ime_alphabetic_context(void *memory, const int words[3][48], const int lengths[3]) {
    ImeSession *session = static_cast<ImeSession *>(memory);
    if (!session || !words || !lengths) {
        return;
    }
    ime_zero(session->alphabetic_words, sizeof(session->alphabetic_words));
    ime_zero(session->alphabetic_lengths, sizeof(session->alphabetic_lengths));
    ime_zero(&session->previous, sizeof(session->previous));
    for (unsigned index = 0; index < HELIBOARD_CONTEXT; index++) {
        if (lengths[index] < 0 || lengths[index] > HELIBOARD_WORD_LIMIT) {
            break;
        }
        session->alphabetic_lengths[index] = lengths[index];
        for (int pos = 0; pos < lengths[index]; pos++) {
            session->alphabetic_words[index][pos] = words[index][pos];
        }
        if (!index) {
            for (int pos = 0; pos < lengths[index]; pos++) {
                session->previous.text[pos] = ime_character_unit(words[index][pos]);
                session->previous.reading[pos] = ime_character_unit(ime_character_lower(words[index][pos]));
            }
        }
    }
}

int ime_english_query(ImeSession *session) {
    unsigned kind = ime_english_case(session);
    int input[HELIBOARD_WORD_LIMIT] = {};
    for (unsigned index = 0; index < session->length; index++) {
        unsigned cp = ime_character_value(session->reading[index]);
        if (cp == 0x2019) {
            cp = '\'';
        }
        session->reading[index] = ime_character_unit(ime_character_lower(cp));
        if (index < HELIBOARD_WORD_LIMIT) {
            input[index] = cp;
        }
    }
    HeliBoardResults results = {};
    int result = 0;
    if (session->alphabetic && session->length <= HELIBOARD_WORD_LIMIT &&
        (session->length || session->alphabetic_lengths[0])) {
        ImeAlphabeticQuery query = session->alphabetic_query ? session->alphabetic_query : heliboard_query;
        result = query(session->alphabetic, input, session->length, session->alphabetic_words,
                       session->alphabetic_lengths, &results);
        if (result > 0) {
            return static_cast<int>(session->count);
        }
    }
    ime_clear_candidates(session);
    if (result < 0) {
        return session->error = IME_RESULT_ERROR;
    }
    for (unsigned index = 0; index < results.count; index++) {
        ImeWord word = {};
        int supported = 1;
        for (unsigned pos = 0; pos < HELIBOARD_WORD_LIMIT && results.words[index][pos]; pos++) {
            unsigned cp = results.words[index][pos];
            if (cp > 0xffff || cp < 32) {
                supported = 0;
                break;
            }
            word.text[pos] = ime_character_unit(cp);
            word.reading[pos] = ime_character_unit(ime_character_lower(cp));
        }
        if (!supported) {
            continue;
        }
        if (kind) {
            ime_english_shape(&word, kind);
        }
        word.score = results.scores[index];
        if (ime_offer(session, &word, 0) < 0) {
            return session->error;
        }
    }
    if (session->length) {
        ime_literal(session, session->original, 0);
    }
    return static_cast<int>(session->count);
}

void ime_set_alphabetic_learn(void *memory, ImeAlphabeticLearn learn) {
    ImeSession *session = static_cast<ImeSession *>(memory);
    if (session) {
        session->alphabetic_learn = learn;
    }
}
int ime_learn_text(void *memory, const char *utf8, unsigned bytes) {
    ImeSession *session = static_cast<ImeSession *>(memory);
    if (!session || session->language == IME_JAPANESE) {
        return IME_INVALID_ARGUMENT;
    }
    ImeWord word = {};
    int length = ime_decode(utf8, bytes, word.text);
    if (length < 0) {
        return length;
    }
    ime_copy(word.reading, word.text, length);
    return ime_learn(session, &word);
}
