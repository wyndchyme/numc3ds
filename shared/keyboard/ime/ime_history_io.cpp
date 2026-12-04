#include "ime_internal.h"

enum {
    HISTORY_HEADER = 20,
    HISTORY_RECORD = 420,
    HISTORY_MAGIC = 0x31484d49u,
    HISTORY_COUNT_OFFSET = 4,
    HISTORY_CLOCK_OFFSET = 8,
    HISTORY_SIZE_OFFSET = 12,
    HISTORY_CHECKSUM_OFFSET = 16,
    HISTORY_TEXT_UNITS = 51,
    HISTORY_TEXT_BYTES = 102,
    HISTORY_WORD_TEXT_OFFSET = 102,
    HISTORY_PREVIOUS_READING_OFFSET = 204,
    HISTORY_PREVIOUS_TEXT_OFFSET = 306,
    HISTORY_LEFT_OFFSET = 408,
    HISTORY_RIGHT_OFFSET = 410,
    HISTORY_HITS_OFFSET = 412,
    HISTORY_STAMP_OFFSET = 416
};

static_assert(sizeof(NJ_CHAR) == 2, "History stores two-byte character units");
static_assert(HISTORY_TEXT_BYTES == HISTORY_TEXT_UNITS * sizeof(NJ_CHAR), "History text field layout");
static_assert(HISTORY_RECORD == HISTORY_STAMP_OFFSET + sizeof(unsigned), "History record layout");
static void put32(unsigned char *p, unsigned v) {
    for (unsigned i = 0; i < 4; i++) {
        p[i] = static_cast<unsigned char>(v >> (i * 8));
    }
}
static unsigned get32(const unsigned char *p) {
    return static_cast<unsigned>(p[0]) | (static_cast<unsigned>(p[1]) << 8) | (static_cast<unsigned>(p[2]) << 16) |
           (static_cast<unsigned>(p[3]) << 24);
}
static unsigned hash(const unsigned char *p, unsigned n) {
    unsigned h = 2166136261u;
    while (n--) {
        h = (h ^ *p++) * 16777619u;
    }
    return h;
}
unsigned ime_japanese_history_bytes(const void *memory) {
    const ImeSession *s = static_cast<const ImeSession *>(memory);
    return s ? HISTORY_HEADER + ime_japanese_history_count(s) * HISTORY_RECORD : 0;
}
static void write_text(unsigned char *p, const NJ_CHAR *text) {
    unsigned n = ime_units(text);
    for (unsigned i = 0; i < HISTORY_TEXT_BYTES; i++) {
        p[i] = i < (n + 1) * 2 ? reinterpret_cast<const unsigned char *>(text)[i] : 0;
    }
}
int ime_japanese_history_export(const void *memory, void *destination, unsigned capacity) {
    const ImeSession *s = static_cast<const ImeSession *>(memory);
    if (!s || s->magic != 0x494d4531 || !destination) {
        return -1;
    }
    unsigned count = s->history_count;
    unsigned size = HISTORY_HEADER + count * HISTORY_RECORD;
    if (capacity < size) {
        return -1;
    }
    unsigned char *p = static_cast<unsigned char *>(destination);
    put32(p, HISTORY_MAGIC);
    put32(p + HISTORY_COUNT_OFFSET, count);
    put32(p + HISTORY_CLOCK_OFFSET, s->clock);
    put32(p + HISTORY_SIZE_OFFSET, size);
    unsigned output = 0;
    for (unsigned i = 0; i < s->history_count; i++) {
        const ImeLearned *h = &s->history[i];
        unsigned char *q = p + HISTORY_HEADER + output++ * HISTORY_RECORD;
        write_text(q, h->word.reading);
        write_text(q + HISTORY_WORD_TEXT_OFFSET, h->word.text);
        write_text(q + HISTORY_PREVIOUS_READING_OFFSET, h->previous_reading);
        write_text(q + HISTORY_PREVIOUS_TEXT_OFFSET, h->previous_text);
        q[HISTORY_LEFT_OFFSET] = static_cast<unsigned char>(h->word.left);
        q[HISTORY_LEFT_OFFSET + 1] = static_cast<unsigned char>(h->word.left >> 8);
        q[HISTORY_RIGHT_OFFSET] = static_cast<unsigned char>(h->word.right);
        q[HISTORY_RIGHT_OFFSET + 1] = static_cast<unsigned char>(h->word.right >> 8);
        put32(q + HISTORY_HITS_OFFSET, h->hits);
        put32(q + HISTORY_STAMP_OFFSET, h->stamp);
    }
    put32(p + HISTORY_CHECKSUM_OFFSET, hash(p + HISTORY_HEADER, size - HISTORY_HEADER));
    return static_cast<int>(size);
}
static int valid_text(const unsigned char *p, int required) {
    NJ_CHAR text[HISTORY_TEXT_UNITS];
    for (unsigned i = 0; i < HISTORY_TEXT_BYTES; i++) {
        reinterpret_cast<unsigned char *>(text)[i] = p[i];
    }
    unsigned n = 0;
    while (n < HISTORY_TEXT_UNITS && text[n]) {
        n++;
    }
    if (n == HISTORY_TEXT_UNITS || (required && !n)) {
        return 0;
    }
    for (unsigned i = (n + 1) * 2; i < HISTORY_TEXT_BYTES; i++) {
        if (p[i]) {
            return 0;
        }
    }
    char utf8[IME_UTF8_CAPACITY];
    return ime_encode(text, utf8, sizeof(utf8)) >= 0;
}
int ime_japanese_history_import(void *memory, const void *source, unsigned size) {
    ImeSession *s = static_cast<ImeSession *>(memory);
    const unsigned char *p = static_cast<const unsigned char *>(source);
    if (!s || s->magic != 0x494d4531 || !p || size < HISTORY_HEADER || get32(p) != HISTORY_MAGIC) {
        return -1;
    }
    unsigned count = get32(p + HISTORY_COUNT_OFFSET);
    unsigned clock = get32(p + HISTORY_CLOCK_OFFSET);
    if (count > IME_JAPANESE_HISTORY_CAPACITY || size != HISTORY_HEADER + count * HISTORY_RECORD ||
        get32(p + HISTORY_SIZE_OFFSET) != size ||
        get32(p + HISTORY_CHECKSUM_OFFSET) != hash(p + HISTORY_HEADER, size - HISTORY_HEADER)) {
        return -1;
    }
    /* Validate the entire payload before replacing live learning state */
    for (unsigned i = 0; i < count; i++) {
        const unsigned char *q = p + HISTORY_HEADER + i * HISTORY_RECORD;
        if (!valid_text(q, 1) || !valid_text(q + HISTORY_WORD_TEXT_OFFSET, 1) ||
            !valid_text(q + HISTORY_PREVIOUS_READING_OFFSET, 0) || !valid_text(q + HISTORY_PREVIOUS_TEXT_OFFSET, 0) ||
            !get32(q + HISTORY_HITS_OFFSET) || !get32(q + HISTORY_STAMP_OFFSET) ||
            get32(q + HISTORY_STAMP_OFFSET) > clock) {
            return -2;
        }
        if ((!!(q[HISTORY_PREVIOUS_READING_OFFSET] | q[HISTORY_PREVIOUS_READING_OFFSET + 1])) !=
            (!!(q[HISTORY_PREVIOUS_TEXT_OFFSET] | q[HISTORY_PREVIOUS_TEXT_OFFSET + 1]))) {
            return -2;
        }
    }
    for (unsigned i = 0; i < count; i++) {
        const unsigned char *q = p + HISTORY_HEADER + i * HISTORY_RECORD;
        ImeLearned *h = &s->history[i];
        ime_zero(h, sizeof(*h));
        for (unsigned j = 0; j < HISTORY_TEXT_BYTES; j++) {
            reinterpret_cast<unsigned char *>(h->word.reading)[j] = q[j];
            reinterpret_cast<unsigned char *>(h->word.text)[j] = q[HISTORY_WORD_TEXT_OFFSET + j];
            reinterpret_cast<unsigned char *>(h->previous_reading)[j] = q[HISTORY_PREVIOUS_READING_OFFSET + j];
            reinterpret_cast<unsigned char *>(h->previous_text)[j] = q[HISTORY_PREVIOUS_TEXT_OFFSET + j];
        }
        h->word.left = static_cast<unsigned short>(q[HISTORY_LEFT_OFFSET] |
                                                   (static_cast<unsigned>(q[HISTORY_LEFT_OFFSET + 1]) << 8));
        h->word.right = static_cast<unsigned short>(q[HISTORY_RIGHT_OFFSET] |
                                                    (static_cast<unsigned>(q[HISTORY_RIGHT_OFFSET + 1]) << 8));
        h->hits = get32(q + HISTORY_HITS_OFFSET);
        h->stamp = get32(q + HISTORY_STAMP_OFFSET);
    }
    s->history_count = count;
    if (clock > s->clock) {
        s->clock = clock;
    }
    s->dirty = 0;
    if (s->language == IME_JAPANESE) {
        ime_context_reset(s);
    }
    return 0;
}
