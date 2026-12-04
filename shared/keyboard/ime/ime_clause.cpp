/* Phrase rules and scoring ported from OpenWnnClauseConverterJAJP, AOSP 5067ec8
 * Copyright (C) 2008-2012 OMRON SOFTWARE Co., Ltd. Apache-2.0.
 * Ancillary paths with identical future connectivity are represented as bitsets
 */
#include "ime_internal.h"
extern NJ_UINT8 *con_data[];
struct SuffixContext {
    unsigned start, end, n;
    int terminal;
};
static int ancillary(ImeSession *s, const ImeWord *word, void *opaque) {
    SuffixContext *c = static_cast<SuffixContext *>(opaque);
    NJ_UINT8 *bits = nullptr;
    NJ_UINT16 lc, rc;
    njd_r_get_count(con_data[0], &lc, &rc);
    if (word->left == 0 || word->right == 0 || word->right > rc) {
        return 0;
    }
    int accepted = c->end == c->n
                       ? ime_connect(word->right, c->terminal)
                       : !!(s->suffix_connect[c->end][(word->right - 1) / 8] & (128 >> ((word->right - 1) % 8)));
    if (!accepted) {
        return 0;
    }
    if (njd_r_get_connect(con_data[0], word->left, NJ_RULE_TYPE_FTOB, &bits) < 0 || !bits) {
        return 0;
    }
    for (unsigned i = 0; i < (static_cast<unsigned>(rc) + 7) / 8; i++) {
        s->suffix_connect[c->start][i] |= bits[i];
    }
    return 0;
}
struct ClauseContext {
    const NJ_CHAR *reading;
    unsigned split, n, offset;
    int terminal, all, have;
    ImeWord best;
};
static int stem(ImeSession *s, const ImeWord *word, void *opaque) {
    ClauseContext *c = static_cast<ClauseContext *>(opaque);
    if (c->split == c->n) {
        if (!ime_connect(word->right, c->terminal)) {
            return 0;
        }
    } else if (word->right == 0 || word->right > IME_POS_BYTES * 8 ||
               !(s->suffix_connect[c->offset + c->split][(word->right - 1) / 8] & (128 >> ((word->right - 1) % 8)))) {
        return 0;
    }
    ImeWord clause = *word;
    unsigned length = ime_units(word->text);
    unsigned tail = c->n - c->split;
    if (length + tail > 50) {
        return 0;
    }
    for (unsigned i = 0; i < tail; i++) {
        clause.text[length + i] = c->reading[c->split + i];
    }
    clause.text[length + tail] = 0;
    ime_copy(clause.reading, c->reading, c->n);
    int learned_score = ime_learning_score(s, &clause);
    int score = learned_score && learned_score > clause.score ? learned_score : clause.score;
    if (!c->have || score > c->best.score) {
        c->best = clause;
        c->best.score = score;
        c->have = 1;
    }
    if (c->all) {
        return ime_offer(s, &clause, 1);
    }
    return 0;
}
static int build_suffix(ImeSession *s, const NJ_CHAR *reading, int terminal) {
    unsigned n = ime_units(reading);
    NJ_UINT16 lc, rc;
    njd_r_get_count(con_data[0], &lc, &rc);
    if (rc > IME_POS_BYTES * 8) {
        return s->error = -5;
    }
    ime_zero(s->suffix_connect, sizeof(s->suffix_connect));
    for (int start = static_cast<int>(n) - 1; start >= 0; start--) {
        for (unsigned end = static_cast<unsigned>(start) + 1; end <= n; end++) {
            if (!ime_boundary(reading, static_cast<unsigned>(start)) || !ime_boundary(reading, end)) {
                continue;
            }
            NJ_CHAR key[51];
            ime_copy(key, reading + start, end - static_cast<unsigned>(start));
            SuffixContext c = {static_cast<unsigned>(start), end, n, terminal};
            if (ime_scan(s, key, NJ_CUR_OP_COMP, 6, 6, nullptr, ancillary, &c) < 0) {
                return s->error;
            }
        }
    }
    return 0;
}
static int evaluate_clause(ImeSession *s, const NJ_CHAR *reading, unsigned n, unsigned offset, int terminal, int all,
                           ImeWord *best) {
    ClauseContext c;
    c.reading = reading;
    c.n = n;
    c.offset = offset;
    c.terminal = terminal;
    c.all = all;
    c.have = 0;
    for (c.split = 1; c.split <= n; c.split++) {
        if (!ime_boundary(reading, c.split)) {
            continue;
        }
        NJ_CHAR key[51];
        ime_copy(key, reading, c.split);
        if (ime_scan(s, key, NJ_CUR_OP_COMP, 4, 5, nullptr, stem, &c) < 0) {
            return s->error;
        }
        ImeWord literal;
        ime_zero(&literal, sizeof(literal));
        ime_copy(literal.text, key, c.split);
        ime_copy(literal.reading, key, c.split);
        literal.left = njd_r_get_hinsi(con_data[0], NJ_HINSI_MEISI_F);
        literal.right = njd_r_get_hinsi(con_data[0], NJ_HINSI_MEISI_B);
        literal.score = -1001 * static_cast<int>(c.split);
        if (stem(s, &literal, &c) < 0) {
            return s->error;
        }
    }
    if (!c.have) {
        ime_zero(&c.best, sizeof(c.best));
        ime_copy(c.best.text, reading, n);
        ime_copy(c.best.reading, reading, n);
        c.best.score = -1001 * static_cast<int>(n);
    }
    if (best) {
        *best = c.best;
    }
    return 0;
}
int ime_best_clause(ImeSession *s, const NJ_CHAR *reading, int terminal, ImeWord *best) {
    if (build_suffix(s, reading, terminal) < 0) {
        return s->error;
    }
    return evaluate_clause(s, reading, ime_units(reading), 0, terminal, 0, best);
}
int ime_clause_candidates(ImeSession *s, const NJ_CHAR *reading, int terminal, int all) {
    if (build_suffix(s, reading, terminal) < 0) {
        return s->error;
    }
    return evaluate_clause(s, reading, ime_units(reading), 0, terminal, all, nullptr);
}
/* return segments for a reading range, earlier committed segment choices are untouched */
int ime_convert_range(ImeSession *s, unsigned from, unsigned length, unsigned output) {
    unsigned n = length;
    if (!n) {
        return 0;
    }
    ime_zero(s->valid, sizeof(s->valid));
    /* reuse ancillary connectivity for every clause sharing an end position */
    for (unsigned end = 1; end <= n; end++) {
        if (!ime_boundary(s->reading, from + end)) {
            continue;
        }
        unsigned first = end > 20 ? end - 20 : 0;
        if (!ime_boundary(s->reading, from + first)) {
            first++;
        }
        NJ_CHAR window[51];
        ime_copy(window, s->reading + from + first, end - first);
        int terminal = njd_r_get_hinsi(con_data[0], from + end == s->length ? NJ_HINSI_V1_F : NJ_HINSI_V3_F);
        if (build_suffix(s, window, terminal) < 0) {
            return s->error;
        }
        for (unsigned start = first; start < end; start++) {
            if (!ime_boundary(s->reading, from + start)) {
                continue;
            }
            if (start && !s->valid[start - 1]) {
                continue;
            }
            ImeWord best;
            if (evaluate_clause(s, s->reading + from + start, end - start, start - first, terminal, 0, &best) < 0) {
                return s->error;
            }
            int score = best.score - 1000 + (start ? s->sentence_score[start - 1] : 0);
            if (!s->valid[end - 1] || score > s->sentence_score[end - 1]) {
                s->sentence_word[end - 1] = best;
                s->sentence_score[end - 1] = score;
                s->predecessor[end - 1] = static_cast<unsigned char>(start);
                s->valid[end - 1] = 1;
            }
        }
    }
    unsigned ends[51];
    unsigned count = 0;
    unsigned end = n;
    while (end) {
        ends[count++] = end;
        end = s->predecessor[end - 1];
    }
    for (unsigned i = 0; i < count; i++) {
        end = ends[count - 1 - i];
        unsigned start = s->predecessor[end - 1];
        ImeSegment *seg = &s->segments[output + i];
        seg->start = from + start;
        seg->length = end - start;
        seg->word = s->sentence_word[end - 1];
    }
    return static_cast<int>(count);
}
int ime_prepare_segment(ImeSession *s) {
    s->count = 0;
    s->selected = 0;
    s->bar_count = 0;
    s->bar_touch_origin = s->bar_pressed = 0;
    ImeSegment *seg = &s->segments[s->active_segment];
    NJ_CHAR key[51];
    ime_copy(key, s->reading + seg->start, seg->length);
    int terminal =
        njd_r_get_hinsi(con_data[0], s->active_segment + 1 == s->segment_count ? NJ_HINSI_V1_F : NJ_HINSI_V3_F);
    if (ime_clause_candidates(s, key, terminal, 1) < 0) {
        return s->error;
    }
    ime_history_suggestions(s, key, 2);
    if (ime_katakana(s, key) < 0 || ime_half_katakana(s, key) < 0) {
        return s->error;
    }
    ime_literal(s, key, 0);
    for (unsigned i = 0; i < s->count; i++) {
        if (ime_equal(s->candidate_words[i].text, seg->word.text)) {
            s->selected = i;
            break;
        }
    }
    return static_cast<int>(s->count);
}
