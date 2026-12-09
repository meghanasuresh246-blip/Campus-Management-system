#include "campus.h"

/* Files (one record per line, fields separated by '|'):
   students.txt   id|name|department|cgpa
   books.txt      id|title|author|total|available
   loans.txt      book|student
   requests.txt   book|student
   waiting.txt    book|student|offered      (in arrival order)
   complaints.txt id|student|priority|status|category|text */

static FILE *openW(const char *name) {
    FILE *f = fopen(name, "w");
    if (!f) perror(name);
    return f;
}

void saveAll(void) {
    FILE *f;
    if ((f = openW("students.txt"))) {
        for (int i = 0; i < HASH; i++)
            for (const Student *s = table[i]; s; s = s->next)
                fprintf(f, "%d|%s|%s|%.2f\n", s->id, s->name, s->dept, s->cgpa);
        fclose(f);
    }
    if ((f = openW("books.txt"))) {
        for (const Book *b = books; b; b = b->next)
            fprintf(f, "%d|%s|%s|%d|%d\n", b->id, b->title, b->author, b->total, b->available);
        fclose(f);
    }
    if ((f = openW("loans.txt"))) {
        for (const Link *l = loans.head; l; l = l->next) fprintf(f, "%d|%d\n", l->book, l->student);
        fclose(f);
    }
    if ((f = openW("requests.txt"))) {
        for (const Link *l = requests.head; l; l = l->next) fprintf(f, "%d|%d\n", l->book, l->student);
        fclose(f);
    }
    if ((f = openW("waiting.txt"))) {
        for (const Book *b = books; b; b = b->next)
            for (const Entry *e = b->wHead; e; e = e->next) fprintf(f, "%d|%d|%d\n", b->id, e->student, e->offered);
        fclose(f);
    }
    if ((f = openW("complaints.txt"))) {
        for (const Complaint *c = complaints; c; c = c->next)
            fprintf(f, "%d|%d|%d|%d|%d|%s\n", c->id, c->student, c->priority, c->status, c->category, c->text);
        fclose(f);
    }
}

/* Every record is validated; bad lines are skipped with a warning so one damaged
   line cannot corrupt the rest of the data. */
static void warn(const char *file, int line, const char *why) {
    printf("Data warning: %s line %d skipped (%s).\n", file, line, why);
}

static int getLine(FILE *f, char *line, size_t n) {
    if (!fgets(line, (int)n, f)) return 0;
    line[strcspn(line, "\r\n")] = 0;
    return 1;
}

void loadAll(void) {
    FILE *f;
    char line[512];
    int ln;

    if ((f = fopen("students.txt", "r"))) {
        ln = 0;
        while (getLine(f, line, sizeof line)) {
            Student s = {0};
            ln++;
            if (!*line) continue;
            if (sscanf(line, "%d|%63[^|]|%63[^|]|%f", &s.id, s.name, s.dept, &s.cgpa) != 4 ||
                s.id <= 0 || s.cgpa < 0 || s.cgpa > 10) warn("students.txt", ln, "invalid record");
            else if (!insertStudent(s)) warn("students.txt", ln, "duplicate ID");
        }
        fclose(f);
    }

    if ((f = fopen("books.txt", "r"))) {
        ln = 0;
        while (getLine(f, line, sizeof line)) {
            Book b = {0};
            int avail;
            ln++;
            if (!*line) continue;
            if (sscanf(line, "%d|%63[^|]|%63[^|]|%d|%d", &b.id, b.title, b.author, &b.total, &avail) != 5 ||
                b.id <= 0 || b.total < 0 || b.total > 1000000) { warn("books.txt", ln, "invalid record"); continue; }
            if (findBook(b.id)) { warn("books.txt", ln, "duplicate ID"); continue; }
            Book *n = malloc(sizeof *n);
            if (!n) exit(1);
            *n = b;
            n->available = b.total;      /* recomputed below from loans and offers */
            addBookUnsorted(n);
        }
        fclose(f);
        sortBooks();
    }

    if ((f = fopen("loans.txt", "r"))) {
        ln = 0;
        while (getLine(f, line, sizeof line)) {
            int bk = 0, st = 0;
            ln++;
            if (!*line) continue;
            Book *b = sscanf(line, "%d|%d", &bk, &st) == 2 ? findBook(bk) : NULL;
            if (!b || !findStudent(st)) warn("loans.txt", ln, "unknown book or student");
            else if (lhas(&loans, bk, st)) warn("loans.txt", ln, "duplicate");
            else { lpush(&loans, bk, st); b->tmp++; }
        }
        fclose(f);
    }

    if ((f = fopen("requests.txt", "r"))) {
        ln = 0;
        while (getLine(f, line, sizeof line)) {
            int bk = 0, st = 0;
            ln++;
            if (!*line) continue;
            Book *b = sscanf(line, "%d|%d", &bk, &st) == 2 ? findBook(bk) : NULL;
            if (!b || !findStudent(st)) warn("requests.txt", ln, "unknown book or student");
            else if (lhas(&loans, bk, st) || lhas(&requests, bk, st)) warn("requests.txt", ln, "duplicate");
            else lpush(&requests, bk, st);
        }
        fclose(f);
    }

    if ((f = fopen("waiting.txt", "r"))) {
        ln = 0;
        while (getLine(f, line, sizeof line)) {
            int bk = 0, st = 0, off = 0;
            ln++;
            if (!*line) continue;
            Book *b = sscanf(line, "%d|%d|%d", &bk, &st, &off) >= 2 ? findBook(bk) : NULL;
            if (!b || !findStudent(st)) warn("waiting.txt", ln, "unknown book or student");
            else if (lhas(&loans, bk, st) || hasWaiting(b, st)) warn("waiting.txt", ln, "duplicate");
            else { addWaiting(b, st, off == 1); if (off == 1) b->tmp++; }
        }
        fclose(f);
    }

    /* available = total - copies on loan - copies held for offers (never negative) */
    for (Book *b = books; b; b = b->next) {
        if (b->tmp > b->total) {
            printf("Data warning: book %d has more copies out than its total; total raised to %d.\n", b->id, b->tmp);
            b->total = b->tmp;
        }
        b->available = b->total - b->tmp;
        b->tmp = 0;
    }

    if ((f = fopen("complaints.txt", "r"))) {
        ln = 0;
        while (getLine(f, line, sizeof line)) {
            Complaint c = {0};
            ln++;
            if (!*line) continue;
            int n = sscanf(line, "%d|%d|%d|%d|%d|%63[^\n]", &c.id, &c.student, &c.priority, &c.status, &c.category, c.text);
            if (n != 6) {                                    /* older format without a category */
                c.category = 6;
                n = sscanf(line, "%d|%d|%d|%d|%63[^\n]", &c.id, &c.student, &c.priority, &c.status, c.text) + 1;
            }
            if (n != 6 || c.id <= 0 || c.priority < 1 || c.priority > 4 || c.status < 0 || c.status > 2 ||
                c.category < 1 || c.category > 6) warn("complaints.txt", ln, "invalid record");
            else if (!findStudent(c.student)) warn("complaints.txt", ln, "unknown student");
            else insertComplaint(c);
        }
        fclose(f);
    }
}
