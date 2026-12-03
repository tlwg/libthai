/* -*- Mode: C; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */
/*
 * libthai - Thai Language Support Library
 * Copyright (C) 2001-2026 Theppitak Karoonboonyanan <theppitak@gmail.com>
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
 * brk-common.c - Common code for word break backends
 * Created: 2014-08-03
 * Author:  Theppitak Karoonboonyanan <theppitak@gmail.com>
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <wchar.h>
#include <datrie/trie.h>
#include <thai/tis.h>
#include <thai/unicode.h>
#include <thai/thctype.h>
#include "utils/priv-utils.h"
#include "brk-common.h"

#if defined (_WIN32) && !defined (__CYGWIN__)
#include <wchar.h>
#include "utils/win-utils.h"
/* turns a narrow string-literal macro into a wide one */
#define WIDEN_(s) L ## s
#define WIDEN(s) WIDEN_(s)
#endif

#define DICT_NAME   "thbrk"

static char *
full_path (const char *path, const char *name, const char *ext)
{
    int full_size = strlen (path) + strlen (name) + strlen (ext) + 2;
    char *full_path_buff = (char *) malloc (full_size);
    if (LIKELY (full_path_buff)) {
        sprintf (full_path_buff, "%s/%s%s", path, name, ext);
    }
    return full_path_buff;
}

#if defined (_WIN32) && !defined (__CYGWIN__)
static wchar_t *
wfull_path (const wchar_t *path, const wchar_t *name, const wchar_t *ext)
{
    size_t full_size = wcslen (path) + wcslen (name) + wcslen (ext) + 2;
    wchar_t *full_path_buff = (wchar_t *) malloc (full_size * sizeof (wchar_t));
    if (LIKELY (full_path_buff)) {
        /* Use wcscat; avoid swprintf inconsistency between Windows versions */
        wcscpy (full_path_buff, path);
        wcscat (full_path_buff, L"\\");
        wcscat (full_path_buff, name);
        wcscat (full_path_buff, ext);
    }
    return full_path_buff;
}
#endif

Trie *
brk_load_default_dict ()
{
    const char *dict_dir;
    Trie       *dict_trie = NULL;

    /* Try LIBTHAI_DICTDIR env first */
    dict_dir = getenv ("LIBTHAI_DICTDIR");
    if (dict_dir) {
        char *path = full_path (dict_dir, DICT_NAME, ".tri");
        if (LIKELY (path)) {
            dict_trie = trie_new_from_file (path);
            free (path);
        }
    }

#if defined (_WIN32) && !defined (__CYGWIN__)
    /* Try to find dict under the base dir used to install the DLL */
    if (!dict_trie) {
        wchar_t *basedir = win_inst_dir ();
        if (basedir) {
            static const wchar_t sharename[] =
                L"share\\libthai\\" WIDEN (DICT_NAME);
            wchar_t *filepath = wfull_path (basedir, sharename, L".tri");
            if (filepath) {
                FILE *f = _wfopen (filepath, L"rb");
                if (f) {
                    dict_trie = trie_fread (f);
                    fclose (f);
                }
                free (filepath);
            }
        }
    }
#endif

    /* Then, fall back to default DICT_DIR macro */
    if (!dict_trie) {
        dict_trie = trie_new_from_file (DICT_DIR "/" DICT_NAME ".tri");
    }

    return dict_trie;
}

void
brk_brkpos_hints (const thchar_t *str, int len, char *hints)
{
    int  i;

    if (len < 0)
        len = strlen ((const char *)str);

    memset (hints, 0, len);

    for (i = 0; i < len; /* nop */) {
        if (th_isthcons (str[i])) {
            if (i+1 < len && str[i+1] == TIS_THANTHAKHAT) {
                i += 2; /* the cons + THANTHAKHAT */
            } else if (i+2 < len && str[i+2] == TIS_THANTHAKHAT) {
                i += 3; /* the cons + intermediate char + THANTHAKHAT */
            } else if (i+2 < len
                       && str[i] != TIS_KO_KAI && str[i+1] == TIS_MAITAIKHU
                       && (str[i+2] == TIS_O_ANG || str[i+2] == TIS_WO_WAEN))
            {
                hints[i] = 1;
                i += 4; /* the cons + MAITAIKHU + OANG/WOWAEN + cons */
            } else if ((i > 0
                        && (str[i-1] == TIS_MAI_HAN_AKAT
                            || str[i-1] == TIS_SARA_UEE))
                       || (i > 1 && th_isthtone (str[i-1])
                           && (str[i-2] == TIS_MAI_HAN_AKAT
                               || str[i-2] == TIS_SARA_UEE)))
            {
                i++;
            } else {
                hints[i++] = 1;
            }
        } else if (str[i] == TIS_SARA_E || str[i] == TIS_SARA_AE) {
            hints[i] = 1; /* sara e/ae */
            i += 2; /* sara e/ae + the supposedly cons */
            if (i >= len)
                break;
            if (str[i] == TIS_MAITAIKHU) {
                i += 2; /* MAITAIKHU + the supposedly cons */
            } else if (th_isupvowel (str[i])) {
                i++; /* the upper vowel, as part of composite vowel */
                if (i < len && th_isthtone (str[i]))
                    i++;
                i++; /* the supposedly cons */
            } else if (i+2 < len
                       && ((str[i+1] == TIS_SARA_AA && str[i+2] == TIS_SARA_A)
                            || (str[i] != TIS_KO_KAI
                                && str[i+1] == TIS_MAITAIKHU
                                && str[i+2] != TIS_O_ANG
                                && str[i+2] != TIS_WO_WAEN)))
            {
                i += 3; /* 2nd cons + SARA_AA + SARA_A, or
                         * 2nd cons + MAITAIKHU + final cons
                         */
            }
        } else if (th_isldvowel (str[i])) {
            hints[i] = 1; /* the ldvowel */
            i += 2; /* the ldvowel + the supposedly cons */
        } else if (str[i] == TIS_RU || str[i] == TIS_LU) {
            hints[i++] = 1;
        } else {
            i++;
        }
    }
}

static int
is_wc_thcons (thwchar_t wc)
{
    return (UNI_KO_KAI <= wc && wc <= UNI_HO_NOKHUK
            && wc != UNI_RU && wc != UNI_LU);
}

static int
is_wc_thtone (thwchar_t wc)
{
    return (UNI_MAI_EK <= wc && wc <= UNI_MAI_CHATTAWA);
}

static int
is_wc_upvowel (thwchar_t wc)
{
    return (wc == UNI_MAI_HAN_AKAT
            || (UNI_SARA_I <= wc && wc <= UNI_SARA_UEE));
}

static int
is_wc_ldvowel (thwchar_t wc)
{
    return (UNI_SARA_E <= wc && wc <= UNI_SARA_AI_MAIMALAI);
}

void
brk_wc_brkpos_hints (const thwchar_t *ws, int len, char *hints)
{
    int i;

    if (len < 0)
        len = (int) wcslen (ws);

    memset (hints, 0, len);

    for (i = 0; i < len; /* nop */) {
        if (is_wc_thcons (ws[i])) {
            if (i+1 < len && ws[i+1] == UNI_THANTHAKHAT) {
                i += 2; /* the cons + THANTHAKHAT */
            } else if (i+2 < len && ws[i+2] == UNI_THANTHAKHAT) {
                i += 3; /* the cons + intermediate char + THANTHAKHAT */
            } else if (i+2 < len
                       && ws[i] != UNI_KO_KAI && ws[i+1] == UNI_MAITAIKHU
                       && (ws[i+2] == UNI_O_ANG || ws[i+2] == UNI_WO_WAEN))
            {
                hints[i] = 1;
                i += 4; /* the cons + MAITAIKHU + OANG/WOWAEN + cons */
            } else if ((i > 0
                        && (ws[i-1] == UNI_MAI_HAN_AKAT
                            || ws[i-1] == UNI_SARA_UEE))
                       || (i > 1 && is_wc_thtone (ws[i-1])
                           && (ws[i-2] == UNI_MAI_HAN_AKAT
                               || ws[i-2] == UNI_SARA_UEE)))
            {
                i++;
            } else {
                hints[i++] = 1;
            }
        } else if (ws[i] == UNI_SARA_E || ws[i] == UNI_SARA_AE) {
            hints[i] = 1; /* sara e/ae */
            i += 2; /* sara e/ae + the supposedly cons */
            if (i >= len)
                break;
            if (ws[i] == UNI_MAITAIKHU) {
                i += 2; /* MAITAIKHU + the supposedly cons */
            } else if (is_wc_upvowel (ws[i])) {
                i++; /* the upper vowel, as part of composite vowel */
                if (i < len && is_wc_thtone (ws[i]))
                    i++;
                i++; /* the supposedly cons */
            } else if (i+2 < len
                       && ((ws[i+1] == UNI_SARA_AA && ws[i+2] == UNI_SARA_A)
                            || (ws[i] != UNI_KO_KAI
                                && ws[i+1] == UNI_MAITAIKHU
                                && ws[i+2] != UNI_O_ANG
                                && ws[i+2] != UNI_WO_WAEN)))
            {
                i += 3; /* 2nd cons + SARA_AA + SARA_A, or
                         * 2nd cons + MAITAIKHU + final cons
                         */
            }
        } else if (is_wc_ldvowel (ws[i])) {
            hints[i] = 1; /* the ldvowel */
            i += 2; /* the ldvowel + the supposedly cons */
        } else if (ws[i] == UNI_RU || ws[i] == UNI_LU) {
            hints[i++] = 1;
        } else {
            i++;
        }
    }
}

/*
vi:ts=4:ai:expandtab
*/
