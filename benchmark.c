/* Performance study. Build: make bench    Run: ./bench
   Times the application's own functions with 1,000 / 10,000 / 100,000 records.
   Every figure is the median of 5 runs. */
#include <time.h>
#include "campus.h"

void saveAll(void) {}      /* the benchmark never touches the data files */

#define RUNS 5
#define BASE 2102500000    /* roll-number style IDs */

static volatile long sink;
static unsigned long long rs = 88172645463325252ULL;
static unsigned rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (unsigned)(rs >> 11); }
static double now(void) { return (double)clock() / CLOCKS_PER_SEC; }
static int cmpd(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }
static double median(double *v) { qsort(v, RUNS, sizeof *v, cmpd); return v[RUNS / 2]; }

static void freeStudents(void) {
    for (int i = 0; i < HASH; i++) {
        for (Student *s = table[i]; s;) { Student *n = s->next; free(s); s = n; }
        table[i] = NULL;
    }
}
static void freeBooks(void) {
    for (Book *b = books; b;) { Book *n = b->next; free(b); b = n; }
    books = NULL;
    memset(btable, 0, sizeof btable);
}
static void rawStudent(int id) {
    Student *s = calloc(1, sizeof *s);
    if (!s) exit(1);
    s->id = id; s->cgpa = 8;
    sprintf(s->name, "N%09u", rnd() % 1000000000u);
    strcpy(s->dept, "CSE");
    s->next = table[(unsigned)id % HASH];
    table[(unsigned)id % HASH] = s;
}

/* average microseconds per student lookup */
static double lookupStudents(const int *ids, int q, int reps) {
    double t[RUNS];
    for (int r = 0; r < RUNS; r++) {
        double s = now();
        for (int k = 0; k < reps; k++)
            for (int i = 0; i < q; i++) sink += findStudent(ids[i])->id;
        t[r] = (now() - s) / ((double)reps * q) * 1e6;
    }
    return median(t);
}

int main(void) {
    int sizes[] = {1000, 10000, 100000}, q = 2000, ql = 200;
    printf("n,student_hash_us,student_hash_worst_us,student_array_scan_us,book_hash_us,book_list_scan_us,book_title_scan_ms,sort_students_ms,sort_books_ms\n");
    for (int k = 0; k < 3; k++) {
        int n = sizes[k];
        int *ids = malloc((size_t)q * sizeof *ids);
        double t[RUNS], hashUs, worstUs, scanUs, bookHash, bookScan, titleScan, sortS, sortB;

        /* students with sequential roll numbers */
        for (int i = 0; i < n; i++) rawStudent(BASE + i);
        for (int i = 0; i < q; i++) ids[i] = BASE + (int)(rnd() % (unsigned)n);
        hashUs = lookupStudents(ids, q, 100);

        /* the same records in a plain array, searched linearly */
        Student *arr = malloc((size_t)n * sizeof *arr);
        int c = 0;
        for (int i = 0; i < HASH; i++)
            for (Student *s = table[i]; s; s = s->next) arr[c++] = *s;
        for (int r = 0; r < RUNS; r++) {
            double s0 = now();
            for (int i = 0; i < ql; i++)
                for (int j = 0; j < n; j++) if (arr[j].id == ids[i]) { sink += j; break; }
            t[r] = (now() - s0) / ql * 1e6;
        }
        scanUs = median(t);
        free(arr);

        /* sorting students by name (the application's own sortedStudents) */
        for (int r = 0; r < RUNS; r++) {
            double s0 = now();
            int m;
            Student **a = sortedStudents(1, &m);
            t[r] = (now() - s0) * 1e3;
            sink += a[0]->id;
            free(a);
        }
        sortS = median(t);
        freeStudents();

        /* worst case: every ID falls in the same bucket (multiples of 10007) */
        for (int i = 1; i <= n; i++) rawStudent(i * HASH);
        for (int i = 0; i < ql; i++) ids[i] = ((int)(rnd() % (unsigned)n) + 1) * HASH;
        worstUs = lookupStudents(ids, ql, 1);
        freeStudents();

        /* books */
        Book **bp = malloc((size_t)n * sizeof *bp);
        for (int i = 0; i < n; i++) {
            Book *b = calloc(1, sizeof *b);
            if (!b) return 1;
            b->id = 100000 + i * 3; b->total = b->available = 1;
            sprintf(b->title, "T%09u", rnd() % 1000000000u);
            strcpy(b->author, "A");
            addBookUnsorted(b);
            bp[i] = b;
        }
        for (int i = 0; i < q; i++) ids[i] = 100000 + (int)(rnd() % (unsigned)n) * 3;
        for (int r = 0; r < RUNS; r++) {
            double s0 = now();
            for (int k2 = 0; k2 < 100; k2++)
                for (int i = 0; i < q; i++) sink += findBook(ids[i])->id;
            t[r] = (now() - s0) / (100.0 * q) * 1e6;
        }
        bookHash = median(t);
        for (int r = 0; r < RUNS; r++) {          /* what a plain list would cost */
            double s0 = now();
            for (int i = 0; i < ql; i++)
                for (Book *b = books; b; b = b->next) if (b->id == ids[i]) { sink += b->id; break; }
            t[r] = (now() - s0) / ql * 1e6;
        }
        bookScan = median(t);
        for (int r = 0; r < RUNS; r++) {          /* title search scans every title */
            double s0 = now();
            sink += nextTitleMatch(books, "zzz") != NULL;
            t[r] = (now() - s0) * 1e3;
        }
        titleScan = median(t);
        for (int r = 0; r < RUNS; r++) {          /* merge sort of the list, from a shuffled order */
            for (int i = n - 1; i > 0; i--) { int j = (int)(rnd() % (unsigned)(i + 1)); Book *x = bp[i]; bp[i] = bp[j]; bp[j] = x; }
            for (int i = 0; i < n; i++) bp[i]->next = i + 1 < n ? bp[i + 1] : NULL;
            books = bp[0];
            double s0 = now();
            sortBooks();
            t[r] = (now() - s0) * 1e3;
        }
        sortB = median(t);
        free(bp);
        freeBooks();
        free(ids);
        printf("%d,%.4f,%.2f,%.2f,%.4f,%.2f,%.3f,%.2f,%.2f\n", n, hashUs, worstUs, scanUs, bookHash, bookScan, titleScan, sortS, sortB);
        fflush(stdout);
    }

    /* complaints: cost of inserting into the priority-ordered list */
    printf("\ncomplaints,insert_us_avg\n");
    int cs[] = {1000, 5000, 20000};
    for (int k = 0; k < 3; k++) {
        double t[RUNS];
        for (int r = 0; r < RUNS; r++) {
            double s0 = now();
            for (int i = 0; i < cs[k]; i++) {
                Complaint c = {0};
                c.id = i + 1; c.student = 1; c.priority = 1 + (int)(rnd() % 4); c.category = 1;
                insertComplaint(c);
            }
            t[r] = (now() - s0) / cs[k] * 1e6;
            for (Complaint *p = complaints; p;) { Complaint *n = p->next; free(p); p = n; }
            complaints = NULL;
        }
        printf("%d,%.2f\n", cs[k], median(t));
    }
    return 0;
}
