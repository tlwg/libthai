/* -*- Mode: C; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */
/*
 * libthai - Thai Language Support Library
 * Copyright (C) 2001  Theppitak Karoonboonyanan <theppitak@gmail.com>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 */

/*
 * thbrk.c - Thai word break routine
 * Created: 2006-08-20
 * Author:  Theppitak Karoonboonyanan <theppitak@gmail.com>
 */

#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <datrie/trie.h>
#include <thai/thwchar.h>
#include <thai/thbrk.h>
#include "thbrk-priv.h"
#include "utils/priv-utils.h"
#include "brk-ctype.h"
#include "brk-maximal.h"
#include "brk-common.h"

#define MAX_ACRONYM_FRAG_LEN  3
#define TIS_STACK_BUF_LEN     256

/**
 * @brief  Create a dictionary-based word breaker
 *
 * @param  dictpath : the dictionary path, or NULL for default
 *
 * @return  the created instance, or NULL on failure
 *
 * Loads the dictionary from the given file and returns the created word
 * breaker. If @a dictpath is NULL, first searches in the directory given
 * by the LIBTHAI_DICTDIR environment variable, then in the library
 * installation directory. Returns NULL if the dictionary file is not
 * found or cannot be loaded.
 *
 * The returned ThBrk object should be destroyed after use using
 * th_brk_delete().
 *
 * In multi-thread environments, th_brk_new() and th_brk_delete()
 * should be used to create and destroy a word breaker instance inside
 * critical sections (i.e. with mutex). And the word breaker methods
 * can then be safely called in parallel during its lifetime.
 *
 * (Available since version 0.1.25, libthai.so.0.3.0)
 */
ThBrk *
th_brk_new (const char *dictpath)
{
    ThBrk *     brk;
    Trie *      dict_trie;

    brk = (ThBrk *) malloc (sizeof (ThBrk));
    if (UNLIKELY (!brk)) {
        return NULL;
    }

    if (dictpath) {
        dict_trie = trie_new_from_file (dictpath);
    } else {
        dict_trie = brk_load_default_dict ();
    }
    if (UNLIKELY (!dict_trie)) {
        free (brk);
        return NULL;
    }

    brk->dict_trie = dict_trie;

    return brk;
}

/**
 * @brief  Delete a word breaker
 *
 * @param  brk : the word breaker
 *
 * Frees memory associated with the word breaker.
 *
 * (Available since version 0.1.25, libthai.so.0.3.0)
 */
void
th_brk_delete (ThBrk *brk)
{
    trie_free (brk->dict_trie);
    free (brk);
}

/**
 * @brief  Insert word delimitors in given string
 *
 * @param  brk : the word breaker
 * @param  in  : the input string to be processed
 * @param  out : the output buffer
 * @param  out_sz : the size of @a out
 * @param  delim  : the word delimitor to insert
 *
 * @return  the actual size of the processed string
 *
 * Analyzes the input string and store the string in output buffer
 * with the given word delimitor inserted at every word boundary.
 *
 * (Available since version 0.1.25, libthai.so.0.3.0)
 */
int
th_brk_insert_breaks (ThBrk *brk, const thchar_t *in,
                      thchar_t *out, size_t out_sz,
                      const char *delim)
{
    int        *brk_pos;
    size_t      n_brk_pos, i, j;
    int         delim_len;
    thchar_t   *p_out;

    n_brk_pos = strlen ((const char *) in);
    if (UNLIKELY (n_brk_pos > SIZE_MAX / sizeof (int)))
        return 0;
    brk_pos = (int *) malloc (n_brk_pos * sizeof (int));
    if (UNLIKELY (!brk_pos))
        return 0;

    n_brk_pos = th_brk_find_breaks (brk, in, brk_pos, n_brk_pos);

    delim_len = strlen (delim);
    for (i = j = 0, p_out = out; out_sz > 1 && i < n_brk_pos; i++) {
        while (out_sz > 1 && j < brk_pos[i]) {
            *p_out++ = in [j++];
            --out_sz;
        }
        if (out_sz > delim_len + 1) {
            strcpy ((char *) p_out, delim);
            p_out += delim_len;
            out_sz -= delim_len;
        }
    }
    while (out_sz > 1 && in [j]) {
        *p_out++ = in [j++];
        --out_sz;
    }
    *p_out = '\0';

    free (brk_pos);

    return p_out - out;
}

/**
 * @brief  Find word break positions in Thai string
 *
 * @param  brk : the word breaker
 * @param  s   : the input string to be processed
 * @param  pos : array to keep breaking positions
 * @param  pos_sz : size of @a pos[]
 *
 * @return  the actual number of breaking positions occurred
 *
 * Finds word break positions in Thai string @a s and stores at most @a pos_sz
 * breaking positions in @a pos[], from left to right.
 *
 * (Available since version 0.1.25, libthai.so.0.3.0)
 */
static void
tis_to_wc_for_brk (const thchar_t *s, thwchar_t *ws, size_t len)
{
    size_t i;

    /*
     * Preserve TIS-620 0xA0 as U+00A0 (NO-BREAK SPACE) since th_tis2uni(0xA0)
     * returns THWCHAR_ERR. Unencoded TIS-620 gap bytes (0x80-0x9F, 0xDB-0xDE,
     * 0xFC-0xFF) map to THWCHAR_ERR, which brk_wc_class() classifies as NBB.
     */
    for (i = 0; i < len; ++i) {
        thchar_t c = s[i];
        ws[i] = (c == 0xa0) ? (thwchar_t) 0x00a0 : th_tis2uni (c);
    }
    ws[len] = 0;
}

int
th_brk_find_breaks (ThBrk *brk, const thchar_t *s, int pos[], size_t pos_sz)
{
    thwchar_t  ws_stack[TIS_STACK_BUF_LEN + 1];
    thwchar_t *ws;
    size_t     len;
    int        ret;

    if (!*s || pos_sz == 0)
        return 0;

    len = strlen ((const char *) s);
    if (len <= TIS_STACK_BUF_LEN) {
        ws = ws_stack;
    } else {
        if (UNLIKELY (len >= SIZE_MAX / sizeof (thwchar_t)))
            return 0;
        ws = (thwchar_t *) malloc ((len + 1) * sizeof (thwchar_t));
        if (UNLIKELY (!ws))
            return 0;
    }

    tis_to_wc_for_brk (s, ws, len);
    ret = brk_wc_find_breaks (brk, ws, pos, pos_sz);

    if (ws != ws_stack)
        free (ws);

    return ret;
}

int
brk_wc_find_breaks (ThBrk *brk, const thwchar_t *s, int pos[], size_t pos_sz)
{
    BrkEnv          *env;
    brk_class_t      prev_class, effective_class;
    const thwchar_t *chunk, *acronym_end, *p;
    int              cur_pos;

    if (!*s || pos_sz == 0)
        return 0;

    p = chunk = acronym_end = s;
    prev_class = effective_class = brk_wc_class (*p);
    cur_pos = 0;
    env = NULL;

    while (*++p && (size_t) cur_pos < pos_sz) {
        brk_class_t  new_class;
        brk_op_t     op;

        new_class = brk_wc_class (*p);

        if (BRK_CLASS_THAI == prev_class || BRK_CLASS_ALPHA == prev_class) {
            /* handle acronyms */
            if ('.' == *p && p - acronym_end <= MAX_ACRONYM_FRAG_LEN) {
                /* the period after Thai/Alpha is part of the acronym */
                new_class = prev_class;
                acronym_end = p + 1;
            } else if (acronym_end > chunk) {
                /* an acronym was marked */
                if (new_class != prev_class
                    || p - acronym_end > MAX_ACRONYM_FRAG_LEN)
                {
                    /* end of Thai/Alpha chunk or entered non-acronym word,
                     * jump back to the acronym end */
                    prev_class = effective_class = brk_wc_class ('.');
                    p = chunk = acronym_end;
                    new_class = brk_wc_class (*p);
                }
            }

            /* break chunk if leaving Thai chunk */
            if (BRK_CLASS_THAI == prev_class && BRK_CLASS_THAI != new_class
                && p > chunk)
            {
                if (!env)
                    env = brk_env_new (brk ? brk : brk_get_shared_brk ());
                if (LIKELY (env)) {
                    int n_brk, i;

                    n_brk = brk_maximal_wc_do (chunk, (int) (p - chunk),
                                               pos + cur_pos, pos_sz - cur_pos,
                                               env);
                    for (i = 0; i < n_brk; i++)
                        pos [cur_pos + i] += (int) (chunk - s);
                    cur_pos += n_brk;

                    /* remove last break if at string end
                     * note that even if it's allowed, the table-lookup
                     * operation below will take care of it anyway
                     */
                    if (LIKELY (cur_pos > 0) && pos[cur_pos - 1] == p - s)
                        --cur_pos;

                    if ((size_t) cur_pos >= pos_sz)
                        break;
                }
            }
        }

        /* reset chunk on switching */
        if (new_class != prev_class)
            chunk = acronym_end = p;

        op = brk_op (effective_class, new_class);

        switch (op) {
        case BRK_OP_ALLOWED:
            if ('\n' == *p && '\r' == *(p - 1))
                break;

            pos [cur_pos++] = (int) (p - s);
            break;
        case BRK_OP_INDIRECT:
            /* assert (BRK_CLASS_SPACE != new_class); */
            if (BRK_CLASS_SPACE == prev_class)
                pos [cur_pos++] = (int) (p - s);
            break;
        default:
            break;
        }

        prev_class = new_class;
        if (BRK_OP_ALLOWED == op || BRK_CLASS_SPACE != new_class)
            effective_class = new_class;
    }

    /* break last Thai non-acronym chunk */
    if (BRK_CLASS_THAI == prev_class && acronym_end <= chunk
        && (size_t) cur_pos < pos_sz)
    {
        if (!env)
            env = brk_env_new (brk ? brk : brk_get_shared_brk ());
        if (LIKELY (env)) {
            int n_brk, i;

            n_brk = brk_maximal_wc_do (chunk, (int) (p - chunk),
                                       pos + cur_pos, pos_sz - cur_pos, env);
            for (i = 0; i < n_brk; i++)
                pos [cur_pos + i] += (int) (chunk - s);
            cur_pos += n_brk;

            /* remove last break if at string end */
            if (LIKELY (cur_pos > 0) && pos[cur_pos - 1] == p - s)
                --cur_pos;
        }
    }

    if (env)
        brk_env_free (env);

    return cur_pos;
}

/**
 * @brief  Insert word delimitors in given string
 *
 * @param  in  : the input string to be processed
 * @param  out : the output buffer
 * @param  out_sz : the size of @a out
 * @param  delim  : the word delimitor to insert
 *
 * @return  the actual size of the processed string
 *
 * Analyzes the input string and store the string in output buffer
 * with the given word delimitor inserted at every word boundary.
 * Uses the shared word breaker.
 *
 * (This function is deprecated since version 0.1.25, in favor of
 * th_brk_insert_breaks(), which is more thread-safe.)
 */
int
th_brk_line (const thchar_t *in, thchar_t *out, size_t out_sz,
             const char *delim)
{
    return th_brk_insert_breaks ((ThBrk *) NULL, in, out, out_sz, delim);
}

/**
 * @brief  Find word break positions in Thai string
 *
 * @param  s   : the input string to be processed
 * @param  pos : array to keep breaking positions
 * @param  pos_sz : size of @a pos[]
 *
 * @return  the actual number of breaking positions occurred
 *
 * Finds word break positions in Thai string @a s and stores at most @a n
 * breaking positions in @a pos[], from left to right.
 * Uses the shared word breaker.
 *
 * (This function is deprecated since version 0.1.25, in favor of
 * th_brk_find_breaks(), which is more thread-safe.)
 */
int
th_brk (const thchar_t *s, int pos[], size_t pos_sz)
{
    return th_brk_find_breaks ((ThBrk *) NULL, s, pos, pos_sz);
}

static ThBrk *brk_shared_brk = NULL;

ThBrk *
brk_get_shared_brk ()
{
    static int is_tried = 0;

    if (UNLIKELY (!brk_shared_brk && !is_tried)) {
        brk_shared_brk = th_brk_new (NULL);
        is_tried = 1;
    }

    return brk_shared_brk;
}

void
brk_free_shared_brk ()
{
    if (brk_shared_brk) {
        th_brk_delete (brk_shared_brk);
        brk_shared_brk = NULL;
    }
}

/*
vi:ts=4:ai:expandtab
*/
