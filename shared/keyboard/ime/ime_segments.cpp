#include "ime_internal.h"
extern NJ_UINT8 *con_data[];
unsigned ime_segment_count(const void *memory) {
    const ImeSession *s = static_cast<const ImeSession *>(memory);
    return s ? s->segment_count : 0;
}
int ime_segment_active(const void *memory) {
    const ImeSession *s = static_cast<const ImeSession *>(memory);
    return s && s->segment_count ? static_cast<int>(s->active_segment) : -1;
}
int ime_segment_start(const void *memory, unsigned index) {
    const ImeSession *s = static_cast<const ImeSession *>(memory);
    return s && index < s->segment_count ? static_cast<int>(s->segments[index].start) : -1;
}
int ime_segment_length(const void *memory, unsigned index) {
    const ImeSession *s = static_cast<const ImeSession *>(memory);
    return s && index < s->segment_count ? static_cast<int>(s->segments[index].length) : -1;
}
const char *ime_segment_text(void *memory, unsigned index) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (!s || index >= s->segment_count) {
        return nullptr;
    }
    if (ime_encode(s->segments[index].word.text, s->segment_utf8, sizeof(s->segment_utf8)) < 0) {
        return nullptr;
    }
    return s->segment_utf8;
}
const char *ime_conversion_text(void *memory) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (!s) {
        return nullptr;
    }
    NJ_CHAR joined[51];
    unsigned n = 0;
    for (unsigned i = 0; i < s->segment_count; i++) {
        unsigned length = ime_units(s->segments[i].word.text);
        if (n + length > 50) {
            s->error = -3;
            return nullptr;
        }
        for (unsigned j = 0; j < length; j++) {
            joined[n++] = s->segments[i].word.text[j];
        }
    }
    joined[n] = 0;
    if (ime_encode(joined, s->output, sizeof(s->output)) < 0) {
        s->error = -4;
        return nullptr;
    }
    return s->output;
}
int ime_choose(void *memory, unsigned index) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (!s || index >= s->count) {
        return -1;
    }
    s->selected = index;
    if (s->mode == 1 && s->active_segment < s->segment_count) {
        s->segments[s->active_segment].word = s->candidate_words[index];
    }
    return 0;
}
int ime_segment_focus(void *memory, unsigned index) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (!s || s->mode != 1 || index >= s->segment_count) {
        return -1;
    }
    s->active_segment = index;
    return ime_prepare_segment(s);
}
int ime_segment_resize(void *memory, int direction) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (!s || s->mode != 1 || !s->segment_count || !direction) {
        return -1;
    }
    unsigned active = s->active_segment;
    unsigned start = s->segments[active].start;
    unsigned end = start + s->segments[active].length;
    if (direction > 0) {
        if (end >= s->length) {
            return static_cast<int>(s->count);
        }
        unsigned cp = ime_character_value(s->reading[end]);
        end += (cp >= 0xd800 && cp <= 0xdbff) ? 2 : 1;
    } else {
        if (end <= start + 1) {
            return static_cast<int>(s->count);
        }
        unsigned cp = ime_character_value(s->reading[end - 1]);
        end -= (cp >= 0xdc00 && cp <= 0xdfff) ? 2 : 1;
        if (end <= start) {
            return static_cast<int>(s->count);
        }
    }
    ImeSegment backup[51];
    unsigned count = s->segment_count;
    for (unsigned i = 0; i < count; i++) {
        backup[i] = s->segments[i];
    }
    NJ_CHAR key[51];
    ime_copy(key, s->reading + start, end - start);
    ImeWord best;
    int terminal = njd_r_get_hinsi(con_data[0], end == s->length ? NJ_HINSI_V1_F : NJ_HINSI_V3_F);
    if (ime_best_clause(s, key, terminal, &best) < 0) {
        return s->error;
    }
    int tail = ime_convert_range(s, end, s->length - end, active + 1);
    if (tail < 0) {
        for (unsigned i = 0; i < count; i++) {
            s->segments[i] = backup[i];
        }
        return s->error;
    }
    s->segments[active].start = start;
    s->segments[active].length = end - start;
    s->segments[active].word = best;
    s->segment_count = active + 1 + static_cast<unsigned>(tail);
    int rc = ime_prepare_segment(s);
    if (rc < 0) {
        for (unsigned i = 0; i < count; i++) {
            s->segments[i] = backup[i];
        }
        s->segment_count = count;
    }
    return rc;
}
int ime_commit(void *memory, unsigned index) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (!s || index >= s->count) {
        return -1;
    }
    if (s->mode == 1 && s->segment_count) {
        ime_choose(s, index);
        if (!ime_conversion_text(s)) {
            return s->error;
        }
        for (unsigned i = 0; i < s->segment_count; i++) {
            if (ime_learn(s, &s->segments[i].word) < 0) {
                s->error = IME_RESULT_ERROR;
            }
        }
    } else {
        ImeWord word = s->candidate_words[index];
        unsigned i = 0;
        do {
            s->output[i] = s->candidates[index][i];
        } while (s->candidates[index][i++]);
        if (ime_learn(s, &word) < 0) {
            s->error = IME_RESULT_ERROR;
        }
    }
    s->segment_count = 0;
    if (s->language == IME_JAPANESE) {
        s->count = 0;
        s->bar_count = 0;
    }
    s->bar_touch_origin = s->bar_pressed = 0;
    s->mode = 0;
    return 0;
}
const char *ime_output(const void *memory) {
    const ImeSession *s = static_cast<const ImeSession *>(memory);
    return s ? s->output : nullptr;
}
int ime_cancel(void *memory) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    if (!s || s->magic != 0x494d4531) {
        return -1;
    }
    char original[205];
    int length = ime_encode(s->original, original, sizeof(original));
    if (length < 0) {
        return length;
    }
    return ime_query(s, original, static_cast<unsigned>(length), 0);
}
