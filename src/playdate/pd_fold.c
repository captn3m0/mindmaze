#include <stdint.h>
#include <string.h>
#include "pd_priv.h"

static const char *const latin1_fold[64] = {
    "A", "A", "A", "A", "A", "A", "AE", "C", "E", "E", "E", "E", "I", "I", "I", "I",
    "D", "N", "O", "O", "O", "O", "O", "x", "O", "U", "U", "U", "U", "Y", "Th", "ss",
    "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
    "d", "n", "o", "o", "o", "o", "o", "/", "o", "u", "u", "u", "u", "y", "th", "y",
};

static const char ext_a_fold[] =
    "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlLlLl"
    "NnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";

static int decode(const unsigned char *s, int n, uint32_t *cp)
{
    unsigned c = s[0];
    int need = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
    if (need < 0 || need >= n + (need == 0)) {
        *cp = 0xffffffffu;
        return 1;
    }
    uint32_t v = need == 0 ? c : c & (0x3f >> need);
    for (int i = 1; i <= need; i++) {
        if ((s[i] & 0xc0) != 0x80) {
            *cp = 0xffffffffu;
            return 1;
        }
        v = (v << 6) | (s[i] & 0x3f);
    }
    *cp = v;
    return need + 1;
}

static int put(char *out, int pos, int cap, const char *s)
{
    for (; *s && pos < cap - 1; s++) out[pos++] = *s;
    return pos;
}

static int supported(unsigned caps, uint32_t cp)
{
    if (cp < 0x80) return 1;
    if ((caps & FC_LATIN1) && ((cp >= 0xc0 && cp <= 0xff && cp != 0xd7 && cp != 0xf7) || (cp >= 0x100 && cp <= 0x17f && cp != 0x132 && cp != 0x133 && cp != 0x138 && cp != 0x149)))
        return 1;
    if ((caps & FC_QUOTES) && (cp == 0x2018 || cp == 0x2019 || cp == 0x201c || cp == 0x201d)) return 1;
    if ((caps & FC_DASHES) && (cp == 0x2013 || cp == 0x2014)) return 1;
    if ((caps & FC_BUTTONS) && (cp == 0x24b6 || cp == 0x24b7)) return 1;
    return (caps & FC_ELLIPSIS) && cp == 0x2026;
}

static const char *substitute(uint32_t cp)
{
    switch (cp) {
    case 0xa0: return " ";
    case 0xa1: return "!";
    case 0xa2: return "c";
    case 0xa3: return "L";
    case 0xab: case 0xbb: case 0x201c: case 0x201d: return "\"";
    case 0xb0: return "o";
    case 0xb7: return ".";
    case 0x3c0: return "pi";
    case 0x2013: case 0x2014: case 0x2212: return "-";
    case 0x2018: case 0x2019: return "'";
    case 0x2022: return "*";
    case 0x2026: return "...";
    case 0x24b6: return "A";
    case 0x24b7: return "B";
    default: break;
    }
    if (cp >= 0xc0 && cp <= 0xff) return latin1_fold[cp - 0xc0];
    return "?";
}

int pd_fold_ex(unsigned caps, unsigned fbcaps, const char *in, int len, char *out, int outcap, char *mark)
{
    const unsigned char *s = (const unsigned char *)in;
    int pos = 0, i = 0;
    if (len < 0) len = (int)strlen(in);
    while (i < len && pos < outcap - 1) {
        uint32_t cp;
        int n = decode(s + i, len - i, &cp);
        int start = pos;
        if (supported(caps, cp) || (fbcaps && supported(fbcaps, cp))) {
            char fb = !supported(caps, cp);
            for (int k = 0; k < n && pos < outcap - 1; k++) {
                if (mark) mark[pos] = fb;
                out[pos++] = (char)s[i + k];
            }
        } else if (cp >= 0x100 && cp <= 0x17f) {
            char one[2] = { ext_a_fold[cp - 0x100], 0 };
            pos = put(out, pos, outcap, one);
            if (mark) memset(mark + start, 0, (size_t)(pos - start));
        } else {
            pos = put(out, pos, outcap, substitute(cp));
            if (mark) memset(mark + start, 0, (size_t)(pos - start));
        }
        i += n;
    }
    out[pos] = 0;
    return pos;
}

int pd_fold(unsigned caps, const char *in, int len, char *out, int outcap)
{
    return pd_fold_ex(caps, 0, in, len, out, outcap, NULL);
}
