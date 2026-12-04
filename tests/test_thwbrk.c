/* Test driver for thwbrk
 */

#define MAXLINELENGTH 1000

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <thai/thbrk.h>
#include <thai/thwchar.h>
#include <thai/thwbrk.h>
#include <wchar.h>

int main (int argc, char* argv[])
{
  thchar_t str[MAXLINELENGTH];
  thwchar_t ustr[MAXLINELENGTH], uout[MAXLINELENGTH], unicodeCutCode[6];

  thchar_t out1[MAXLINELENGTH*2+1];
  thchar_t out2[MAXLINELENGTH];
  int pos[MAXLINELENGTH];
  int outputLength, unicodeCutCodeLength;
  int numCut, i;
  ThBrk *brk;

  brk = th_brk_new (NULL);
  if (!brk) {
    printf ("Unable to create word breaker!\n");
    exit (-1);
  }

  strcpy ((char *)str, "สวัสดีครับ กอ.รมน. นี่เป็นการทดสอบตัวเอง");
  printf ("Testing with input string: %s\n", str);

  printf ("Converting to Unicode...\n");
  th_tis2uni_line (str, ustr, MAXLINELENGTH);

  printf ("Calling th_brk_wc_find_breaks()...\n");
  numCut = th_brk_wc_find_breaks (brk, ustr, pos, MAXLINELENGTH);

  printf ("Total %d cut points.", numCut);
  if (numCut > 0) {
    printf ("Cut points list: %d", pos[0]);
    for (i = 1; i < numCut; i++) {
      printf (", %d", pos[i]);
    }
  }
  printf ("\n");
  if (numCut != 7) {
    printf ("Error! Should have 7 cut points.\n"
            "Test th_brk_wc_find_breaks() failed...\n");
    exit (-1);
  }

  unicodeCutCodeLength = th_tis2uni_line ((const thchar_t *) "<WBR>",
                                          (thwchar_t*) unicodeCutCode, 6);
  if (unicodeCutCodeLength != strlen ("<WBR>")) {
    printf ("Warning! Expect th_tis2uni_line() returned length %ld, got %d\n",
            (long)strlen ("<WBR>"), unicodeCutCodeLength);
  }

  printf ("Calling th_brk_wc_insert_breaks() ....\n");
  outputLength = th_brk_wc_insert_breaks (brk, ustr,
                                          (thwchar_t*) uout, MAXLINELENGTH,
                                          unicodeCutCode);

  printf ("Return value from th_brk_wc_insert_breaks is %d\n", outputLength);
  printf ("Output string length is %ld\n", (long)wcslen(uout));
  if (outputLength != 75) {
    printf ("Error! Output string length != 75. "
            "Test th_brk_wc_insert_breaks() failed...\n");
    exit (-1);
  }

  printf ("Compare with result from th_brk_insert_breaks()..\n");
  th_brk_insert_breaks (brk, str, out1, MAXLINELENGTH*2+1, "<WBR>");
  th_uni2tis_line(uout, out2, MAXLINELENGTH);

  if (strcmp ((const char *)out1, (const char *)out2) == 0) {
    printf ("Correct! .. test th_brk_wc_insert_breaks() passed...\n");
  } else {
    printf ("Error! Comparison of results from th_brk_insert_breaks() "
            "and th_brk_wc_insert_breaks() failed.\n");
    printf ("th_brk_insert_breaks :\"%s\"\n", out1);
    printf ("th_brk_wc_insert_breaks:\"%s\"\n", out2);
    printf ("Test th_brk_wc_insert_breaks() failed...\n");
    exit (-1);
  }

  /* Unicode-native tests with non-TIS-620 characters */
  {
    /* 1. Smart quotes around Thai (U+201C + Thai + U+201D): break at 7 */
    static const thwchar_t q_str[] = {
      0x201c, 0x0e2a, 0x0e27, 0x0e31, 0x0e2a, 0x0e14, 0x0e35,
      0x0e04, 0x0e23, 0x0e31, 0x0e1a, 0x201d, 0
    };
    /* 2. Em-dash (U+2014) between Thai words: breaks at 4, 8, 10 */
    static const thwchar_t dash_str[] = {
      0x0e20, 0x0e32, 0x0e29, 0x0e32, 0x0e44, 0x0e17, 0x0e22, 0x2014,
      0x0e14, 0x0e35, 0x0e21, 0x0e32, 0x0e01, 0
    };
    /* 3. ZWSP (U+200B) & spaces (U+1680, U+205F) */
    static const thwchar_t zwsp_str[] = {
      'Z', 'W', 'S', 'P', 0x200b, 'b', 'r', 'e', 'a', 'k', 0
    };
    static const thwchar_t sp_str[] = {
      'a', 0x205f, 'b', 0x1680, 'c', 0
    };
    /* 4. NBSP (U+00A0) and Word Joiner (U+2060): 0 breaks */
    static const thwchar_t nbsp_str[] = {
      '1', '0', '0', 0x00a0, 'k', 'm', 0
    };
    static const thwchar_t wj_str[] = {
      'a', 0x2060, 'b', 0
    };
    /* 5. Accented Latin + Thai: caf + U+00E9 + s + Thai -> break at 5 */
    static const thwchar_t accent_str[] = {
      'c', 'a', 'f', 0x00e9, 's',
      0x0e2a, 0x0e27, 0x0e31, 0x0e2a, 0x0e14, 0x0e35, 0
    };
    /* 6. Non-TIS-620 currency (Euro U+20AC) + Thai: break at 4 */
    static const thwchar_t cur_str[] = {
      0x20ac, '1', '2', ' ', 0x0e1a, 0x0e32, 0x0e17, 0
    };
    /* 7. CJK / Hangul / Emoji break-after preservation */
    static const thwchar_t cjk_str[] = {
      0x4e2d, 0x6587, 'a', 'b', 0x4e2d, 0x6587, 0
    };
    static const thwchar_t hangul_str[] = {
      0xd55c, 0xae00, 'a', 0
    };
    static const thwchar_t jamo_str[] = {
      0x1100, 0x1161, 'a', 0
    };
    static const thwchar_t yi_str[] = {
      0xa000, 'a', 0
    };
    static const thwchar_t cjk_thai_str[] = {
      0x4e2d, 0x6587, 0x0e2a, 0x0e27, 0x0e31, 0x0e2a, 0x0e14, 0x0e35, 0
    };
    static const thwchar_t cjk_punct_str[] = {
      'a', 0x3002, 'b', 0x3001, 'c', 0
    };
    static const thwchar_t cjk_bracket_str[] = {
      0x300c, 'a', 0x300d, 'b', 0
    };
    static const thwchar_t vs16_bmp_str[] = {
      0x2764, 0xfe0f, 'a', 0
    };
#if defined(WCHAR_MAX) && (WCHAR_MAX > 0xffff)
    static const thwchar_t emoji_str[] = {
      0x1f600, 'a', 'b', 0
    };
    static const thwchar_t zwj_couple_str[] = {
      0x1f468, 0x200d, 0x1f469, 0
    };
    static const thwchar_t zwj_couple_a_str[] = {
      0x1f468, 0x200d, 0x1f469, 'a', 0
    };
    static const thwchar_t zwj_family_str[] = {
      0x1f468, 0x200d, 0x1f469, 0x200d, 0x1f467, 0x200d, 0x1f466, 'a', 0
    };
    static const thwchar_t vs16_thumb_str[] = {
      0x1f44d, 0xfe0f, 'a', 0
    };
    static const thwchar_t heart_fire_str[] = {
      0x2764, 0xfe0f, 0x200d, 0x1f525, 'a', 0
    };
    static const thwchar_t tangut_str[] = {
      0x17000, 'a', 0
    };
    static const thwchar_t cjk_extb_str[] = {
      0x20000, 'a', 0
    };
#endif
    /* 8. TIS-620 gap bytes, 0x85 vs U+0085 (NEL), & NBSP shim parity */
    static const thchar_t  tis_gap_str[] = { 0xdb, 'a', 0 };
    static const thchar_t  tis_nbsp_str[] = { '1', '0', 0xa0, 'k', 'm', 0 };
    static const thwchar_t uni_nel_close_str[] = { 0x0085, ')', 0 };
    static const thchar_t  tis_85_close_str[] = { 0x85, ')', 0 };
    static const thchar_t  tis_85_a_str[] = { 0x85, 'a', 0 };
    /* 9. Empty string, small pos_sz truncation, & insert_breaks e2e */
    static const thwchar_t empty_str[] = { 0 };
    static const thwchar_t trunc_thai_str[] = {
      0x0e2a, 0x0e27, 0x0e31, 0x0e2a, 0x0e14, 0x0e35,
      0x0e04, 0x0e23, 0x0e31, 0x0e1a, ' ',
      0x0e20, 0x0e32, 0x0e29, 0x0e32, 0x0e44, 0x0e17, 0x0e22, 0
    };
    static const thwchar_t ins_delim[] = { '|', 0 };
    static const thwchar_t ins_expected[] = {
      0x201c, 0x0e2a, 0x0e27, 0x0e31, 0x0e2a, 0x0e14, 0x0e35, '|',
      0x0e04, 0x0e23, 0x0e31, 0x0e1a, 0x201d, 0
    };
    thwchar_t ins_out[32];
    int       ins_len;
    /* 10. Long chunk (> 256 chars) to test heap fallback in both APIs */
    static const thwchar_t thai_word[] = {
      0x0e20, 0x0e32, 0x0e29, 0x0e32, 0x0e44, 0x0e17, 0x0e22
    };
    thwchar_t long_wstr[400];
    thchar_t  long_tstr[400];
    int       long_wpos[400], long_tpos[400];
    int       wn, tn, k;

    printf ("Testing Unicode-native non-TIS-620 cases...\n");

    numCut = th_brk_wc_find_breaks (brk, q_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 7) {
      printf ("Error! Smart-quote Thai test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, dash_str, pos, MAXLINELENGTH);
    if (numCut != 3 || pos[0] != 4 || pos[1] != 8 || pos[2] != 10) {
      printf ("Error! Em-dash Thai test failed (numCut=%d)\n", numCut);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, zwsp_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 5) {
      printf ("Error! ZWSP test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, sp_str, pos, MAXLINELENGTH);
    if (numCut != 2 || pos[0] != 2 || pos[1] != 4) {
      printf ("Error! Unicode space test failed (numCut=%d)\n", numCut);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, nbsp_str, pos, MAXLINELENGTH);
    if (numCut != 0) {
      printf ("Error! NBSP test failed (numCut=%d)\n", numCut);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, wj_str, pos, MAXLINELENGTH);
    if (numCut != 0) {
      printf ("Error! Word Joiner test failed (numCut=%d)\n", numCut);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, accent_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 5) {
      printf ("Error! Accented Latin + Thai test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, cur_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 4) {
      printf ("Error! Euro currency + Thai test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, cjk_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 2) {
      printf ("Error! CJK break-after test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, hangul_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 2) {
      printf ("Error! Hangul break-after test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, cjk_thai_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 2) {
      printf ("Error! CJK + Thai test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, jamo_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 2) {
      printf ("Error! Hangul Jamo break-after test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, yi_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 1) {
      printf ("Error! Yi break-after test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, cjk_punct_str, pos, MAXLINELENGTH);
    if (numCut != 2 || pos[0] != 2 || pos[1] != 4) {
      printf ("Error! CJK punctuation break-after test failed (numCut=%d)\n", numCut);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, cjk_bracket_str, pos, MAXLINELENGTH);
    if (numCut != 2 || pos[0] != 1 || pos[1] != 3) {
      printf ("Error! CJK bracket break-after test failed (numCut=%d)\n", numCut);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, vs16_bmp_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 2) {
      printf ("Error! BMP VS16 test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

#if defined(WCHAR_MAX) && (WCHAR_MAX > 0xffff)
    numCut = th_brk_wc_find_breaks (brk, emoji_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 1) {
      printf ("Error! Emoji break-after test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, zwj_couple_str, pos, MAXLINELENGTH);
    if (numCut != 0) {
      printf ("Error! Emoji ZWJ join test failed (numCut=%d)\n", numCut);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, zwj_couple_a_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 3) {
      printf ("Error! Emoji ZWJ break-after test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, zwj_family_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 7) {
      printf ("Error! Emoji ZWJ family test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, vs16_thumb_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 2) {
      printf ("Error! Emoji VS16 test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, heart_fire_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 4) {
      printf ("Error! Emoji VS16+ZWJ test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, tangut_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 1) {
      printf ("Error! Tangut break-after test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, cjk_extb_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 1) {
      printf ("Error! CJK Ext B break-after test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }
#endif

    numCut = th_brk_find_breaks (brk, tis_gap_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 1) {
      printf ("Error! TIS-620 gap byte parity test failed (numCut=%d)\n", numCut);
      exit (-1);
    }

    numCut = th_brk_find_breaks (brk, tis_nbsp_str, pos, MAXLINELENGTH);
    if (numCut != 0) {
      printf ("Error! TIS-620 NBSP parity test failed (numCut=%d)\n", numCut);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, uni_nel_close_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 1) {
      printf ("Error! Unicode U+0085 (NEL) test failed (numCut=%d)\n", numCut);
      exit (-1);
    }

    numCut = th_brk_find_breaks (brk, tis_85_close_str, pos, MAXLINELENGTH);
    if (numCut != 0) {
      printf ("Error! TIS-620 0x85 NBB parity test failed (numCut=%d)\n", numCut);
      exit (-1);
    }

    numCut = th_brk_find_breaks (brk, tis_85_a_str, pos, MAXLINELENGTH);
    if (numCut != 1 || pos[0] != 1) {
      printf ("Error! TIS-620 0x85 break-after test failed (numCut=%d)\n", numCut);
      exit (-1);
    }

    if (th_brk_wc_find_breaks (brk, empty_str, pos, MAXLINELENGTH) != 0 ||
        th_brk_wc_find_breaks (brk, q_str, pos, 0) != 0)
    {
      printf ("Error! Empty / zero-cap test failed\n");
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, trunc_thai_str, pos, 1);
    if (numCut != 1 || pos[0] != 6) {
      printf ("Error! Small pos_sz=1 truncation test failed (numCut=%d, pos[0]=%d)\n",
              numCut, numCut > 0 ? pos[0] : -1);
      exit (-1);
    }

    numCut = th_brk_wc_find_breaks (brk, trunc_thai_str, pos, 2);
    if (numCut != 2 || pos[0] != 6 || pos[1] != 11) {
      printf ("Error! Small pos_sz=2 truncation test failed (numCut=%d)\n", numCut);
      exit (-1);
    }

    ins_len = th_brk_wc_insert_breaks (brk, q_str, ins_out, 32, ins_delim);
    if (ins_len != 13 || wcscmp (ins_out, ins_expected) != 0) {
      printf ("Error! th_brk_wc_insert_breaks non-TIS-620 test failed (len=%d)\n",
              ins_len);
      exit (-1);
    }

    /* 50 * 7 = 350 continuous Thai code points (> 256 stack threshold) */
    for (k = 0; k < 50; ++k) {
      int m;
      for (m = 0; m < 7; ++m)
        long_wstr[k * 7 + m] = thai_word[m];
    }
    long_wstr[350] = 0;
    th_uni2tis_line (long_wstr, long_tstr, sizeof (long_tstr));

    wn = th_brk_wc_find_breaks (brk, long_wstr, long_wpos, 400);
    tn = th_brk_find_breaks (brk, long_tstr, long_tpos, 400);
    if (wn != 99 || wn != tn) {
      printf ("Error! Long chunk break count mismatch (wn=%d, tn=%d)\n", wn, tn);
      exit (-1);
    }
    for (k = 0; k < wn; ++k) {
      if (long_wpos[k] != long_tpos[k]) {
        printf ("Error! Long chunk break pos[%d] mismatch (%d != %d)\n",
                k, long_wpos[k], long_tpos[k]);
        exit (-1);
      }
    }
    printf ("Unicode-native non-TIS-620 & long-chunk tests passed!\n");
  }

  th_brk_delete (brk);

  return 0;
}
