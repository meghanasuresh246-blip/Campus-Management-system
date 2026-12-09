#include "campus.h"
#include <ctype.h>
#include <errno.h>

static void flushLine(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {}
}

/* Reads a whole line and repeats until a number in [lo, hi] is entered */
int readInt(const char *msg, int lo, int hi) {
    char buf[LEN + 2], *end;
    for (;;) {
        printf("%s", msg);
        if (!fgets(buf, sizeof buf, stdin)) { saveAll(); exit(0); }
        if (!strchr(buf, '\n') && !feof(stdin)) {
            flushLine();
            printf("Input too long.\n");
            continue;
        }
        errno = 0;
        long v = strtol(buf, &end, 10);
        while (isspace((unsigned char)*end)) end++;
        if (end != buf && *end == 0 && errno == 0 && v >= lo && v <= hi) return (int)v;
        printf("Invalid input. Enter a number from %d to %d.\n", lo, hi);
    }
}

/* Non-empty text of at most 63 characters without '|' (the file field separator) */
void readStr(const char *msg, char *out) {
    char buf[LEN + 2];
    for (;;) {
        printf("%s", msg);
        if (!fgets(buf, sizeof buf, stdin)) { saveAll(); exit(0); }
        if (!strchr(buf, '\n') && !feof(stdin)) {
            flushLine();
            printf("Too long (maximum %d characters).\n", LEN - 1);
            continue;
        }
        buf[strcspn(buf, "\r\n")] = 0;
        char *s = buf;
        while (isspace((unsigned char)*s)) s++;
        size_t n = strlen(s);
        while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
        if (n >= LEN) { printf("Too long (maximum %d characters).\n", LEN - 1); continue; }
        if (n && !strchr(s, '|')) { strcpy(out, s); return; }
        printf("Cannot be empty or contain '|'.\n");
    }
}

int cmpNoCase(const char *a, const char *b) {
    while (*a && *b) {
        int x = tolower((unsigned char)*a), y = tolower((unsigned char)*b);
        if (x != y) return x - y;
        a++; b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

int containsNoCase(const char *hay, const char *needle) {
    size_t m = strlen(needle);
    if (!m) return 1;
    for (; *hay; hay++) {
        size_t i = 0;
        while (i < m && hay[i] &&
               tolower((unsigned char)hay[i]) == tolower((unsigned char)needle[i])) i++;
        if (i == m) return 1;
    }
    return 0;
}
