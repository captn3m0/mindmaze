// Host test for pd_fold: accents, quotes and invalid UTF-8 fold consistently
#include <stdio.h>
#include <string.h>
#include "pd_priv.h"

static int fails;

static void check(unsigned caps, const char *in, const char *want)
{
    char out[128];
    pd_fold(caps, in, -1, out, sizeof out);
    if (strcmp(out, want)) {
        printf("fold FAIL: \"%s\" -> \"%s\", wanted \"%s\"\n", in, out, want);
        fails++;
    }
}

int main(void)
{
    check(0, "Caf\xc3\xa9 M\xc3\xbcller, Se\xc3\xb1or Dvo\xc5\x99\xc3\xa1k \xc3\x9f", "Cafe Muller, Senor Dvorak ss");
    check(FC_LATIN1, "Caf\xc3\xa9 \xc5\x99", "Caf\xc3\xa9 \xc5\x99");
    check(0, "\xe2\x80\x9cquote\xe2\x80\x9d \xe2\x80\x94 it\xe2\x80\x99s \xe2\x80\xa6", "\"quote\" - it's ...");
    check(FC_QUOTES | FC_ELLIPSIS, "\xe2\x80\x9cq\xe2\x80\x9d \xe2\x80\xa6 \xe2\x80\x94", "\xe2\x80\x9cq\xe2\x80\x9d \xe2\x80\xa6 -");
    check(FC_LATIN1, "bad \xff\xfe end \xe4\xb8\xad \xc3", "bad ?? end ? ?");
    check(FC_LATIN1, "60\xc2\xb0, \xcf\x80, \xc2\xa3", "60o, pi, L");
    check(0, "\xc3\x85ngstr\xc3\xb6m \xc2\xbd \xc3\x97", "Angstrom ? x");
    {
        char out[64], mk[64];
        int n = pd_fold_ex(FC_QUOTES, FC_LATIN1, "a\xc3\xa9\xc5\x99\xe4\xb8\xad b", -1, out, sizeof out, mk);
        if (n != 8 || strcmp(out, "a\xc3\xa9\xc5\x99? b") || mk[0] || !mk[1] || !mk[2] || !mk[3] || !mk[4] || mk[5] || mk[6] || mk[7]) {
            printf("fold FAIL: fallback marks n=%d\n", n);
            fails++;
        }
    }
    check(FC_BUTTONS, "\xe2\x92\xb6 go", "\xe2\x92\xb6 go");
    check(0, "\xe2\x92\xb7 back \xe2\x92\xb6", "B back A");
    check(0, "", "");
    {
        char small[6];
        int n = pd_fold(0, "\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9", 12, small, sizeof small);
        if (n != 5 || small[5]) {
            printf("fold FAIL: truncation n=%d\n", n);
            fails++;
        }
    }
    if (!fails) printf("fold_test: ok\n");
    return fails != 0;
}
