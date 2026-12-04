#include "ime_internal.h"
extern NJ_UINT8 *dic_data[], *con_data[];
int ime_connect(int right, int left) {
    NJ_UINT8 *bits = nullptr;
    NJ_UINT16 lc, rc;
    njd_r_get_count(con_data[0], &lc, &rc);
    if (left <= 0 || left > lc || right <= 0 || right > rc) {
        return 0;
    }
    if (njd_r_get_connect(con_data[0], left, NJ_RULE_TYPE_FTOB, &bits) < 0 || !bits) {
        return 0;
    }
    return !!(bits[(right - 1) / 8] & (128 >> ((right - 1) % 8)));
}
/* Iterate lexical entries without a fixed intermediate candidate array */
int ime_scan(ImeSession *s, const NJ_CHAR *key, int operation, int first, int last, const ImeWord *previous,
             ImeVisitor visit, void *context) {
    if (s->language != IME_JAPANESE || !dic_data[0] || !con_data[0]) {
        return s->error = IME_INVALID_ARGUMENT;
    }
    NJ_CURSOR cursor;
    NJ_RESULT result;
    NJ_CHARSET charset;
    NJ_DIC_SET dictionaries;
    ime_zero(&cursor, sizeof(cursor));
    ime_zero(&charset, sizeof(charset));
    ime_zero(&dictionaries, sizeof(dictionaries));
    for (int i = first; i <= last; i++) {
        if (first == 0 && i == 1 && ime_units(key) == 1) {
            continue;
        }
        NJ_DIC_INFO *d = &dictionaries.dic[i];
        d->handle = dic_data[i];
        d->dic_freq[0].base = i == 4 ? 0 : 100;
        d->dic_freq[0].high = i == 4 ? 10 : 400;
        if (i >= 5) {
            d->dic_freq[0].base = 400;
            d->dic_freq[0].high = 500;
        }
        if (i == 2 && first == 0) {
            d->dic_freq[0].base = d->dic_freq[0].high = 245;
        }
        if (i == 3 && first == 0) {
            d->dic_freq[0].base = 100;
            d->dic_freq[0].high = 244;
        }
    }
    dictionaries.rHandle[0] = con_data[0];
    cursor.cond.ds = &dictionaries;
    cursor.cond.yomi = const_cast<NJ_CHAR *>(key);
    cursor.cond.charset = &charset;
    cursor.cond.operation = static_cast<NJ_UINT8>(operation);
    cursor.cond.mode = NJ_CUR_MODE_FREQ;
    if (previous) {
        cursor.cond.yomi = const_cast<NJ_CHAR *>(previous->reading);
        cursor.cond.kanji = const_cast<NJ_CHAR *>(previous->text);
    }
    int rc = njx_search_word(&s->engine, &cursor);
    if (rc < 0) {
        return s->error = rc;
    }
    while ((rc = njx_get_word(&s->engine, &cursor, &result)) > 0) {
        ImeWord word;
        ime_zero(&word, sizeof(word));
        if (njx_get_candidate(&s->engine, &result, word.text, 51) < 0 ||
            njx_get_stroke(&s->engine, &result, word.reading, 51) < 0) {
            return s->error = -4;
        }
        word.score = result.word.stem.hindo;
        word.left = NJ_GET_FPOS_FROM_STEM(&result.word);
        word.right = NJ_GET_BPOS_FROM_STEM(&result.word);
        int action = visit(s, &word, context);
        if (action < 0) {
            return s->error = action;
        }
        if (action > 0) {
            return 0;
        }
    }
    if (rc < 0) {
        return s->error = rc;
    }
    return 0;
}
