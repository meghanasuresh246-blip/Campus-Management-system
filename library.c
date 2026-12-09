#include "campus.h"

/*
 * Books: hash table by ID (fast search) + linked list sorted by title (catalog order).
 * Each book owns a FIFO queue of reservations.
 * Loans and pending requests are FIFO lists with a tail pointer (O(1) append).
 *
 * Invariant for every book: total = copies on loan + copies held for offers + available.
 */
Book *books;
Book *btable[BHASH];
LinkList loans, requests;

/* ---------- FIFO list of (book, student) ---------- */
void lpush(LinkList *l, int book, int student) {
    Link *n = malloc(sizeof *n);
    if (!n) exit(1);
    n->book = book; n->student = student; n->next = NULL;
    if (l->tail) l->tail->next = n; else l->head = n;
    l->tail = n;
}

int lremove(LinkList *l, int book, int student) {
    Link *prev = NULL;
    for (Link *p = l->head; p; prev = p, p = p->next)
        if (p->book == book && p->student == student) {
            if (prev) prev->next = p->next; else l->head = p->next;
            if (l->tail == p) l->tail = prev;
            free(p);
            return 1;
        }
    return 0;
}

int lhas(const LinkList *l, int book, int student) {
    for (const Link *p = l->head; p; p = p->next)
        if (p->book == book && p->student == student) return 1;
    return 0;
}

/* removes every entry matching the book and/or student (0 = any) */
static void lpurge(LinkList *l, int book, int student) {
    Link *prev = NULL, *p = l->head;
    while (p) {
        Link *next = p->next;
        if ((!book || p->book == book) && (!student || p->student == student)) {
            if (prev) prev->next = next; else l->head = next;
            if (l->tail == p) l->tail = prev;
            free(p);
        } else prev = p;
        p = next;
    }
}

/* ---------- books: hash table and title-sorted list ---------- */
static unsigned bucket(int id) { return (unsigned)id % BHASH; }

Book *findBook(int id) {
    for (Book *b = btable[bucket(id)]; b; b = b->hnext)
        if (b->id == id) return b;
    return NULL;
}

static int titleLess(const Book *a, const Book *b) {
    int r = cmpNoCase(a->title, b->title);
    return r ? r < 0 : a->id < b->id;
}

static void hashInsert(Book *b) { unsigned h = bucket(b->id); b->hnext = btable[h]; btable[h] = b; }
static void hashRemove(Book *b) {
    Book **p = &btable[bucket(b->id)];
    while (*p != b) p = &(*p)->hnext;
    *p = b->hnext;
}
static void listInsert(Book *b) {
    Book **p = &books;
    while (*p && titleLess(*p, b)) p = &(*p)->next;
    b->next = *p; *p = b;
}
static void listRemove(Book *b) {
    Book **p = &books;
    while (*p != b) p = &(*p)->next;
    *p = b->next;
}

/* bulk loading: O(1) per book, then sortBooks() once */
void addBookUnsorted(Book *b) { hashInsert(b); b->next = books; books = b; }
void insertBookSorted(Book *b) { hashInsert(b); listInsert(b); }

static Book *mergeLists(Book *a, Book *b) {
    Book head, *t = &head;
    head.next = NULL;
    while (a && b) {
        if (titleLess(b, a)) { t->next = b; b = b->next; }
        else { t->next = a; a = a->next; }
        t = t->next;
    }
    t->next = a ? a : b;
    return head.next;
}
static Book *msort(Book *h) {
    if (!h || !h->next) return h;
    Book *slow = h, *fast = h->next;
    while (fast && fast->next) { slow = slow->next; fast = fast->next->next; }
    Book *mid = slow->next;
    slow->next = NULL;
    return mergeLists(msort(h), msort(mid));
}
/* Merge sort of the linked list by title: O(b log b) */
void sortBooks(void) { books = msort(books); }

Book *nextTitleMatch(Book *from, const char *needle) {
    for (; from; from = from->next)
        if (containsNoCase(from->title, needle)) return from;
    return NULL;
}

/* ---------- reservation queue of one book ---------- */
static Entry *findEntry(const Book *b, int student) {
    for (Entry *e = b->wHead; e; e = e->next)
        if (e->student == student) return e;
    return NULL;
}
int hasWaiting(const Book *b, int student) { return findEntry(b, student) != NULL; }

int addWaiting(Book *b, int student, int offered) {
    Entry *e = calloc(1, sizeof *e);
    if (!e) exit(1);
    e->student = student; e->offered = offered;
    if (b->wTail) b->wTail->next = e; else b->wHead = e;
    b->wTail = e;
    return 1;
}

static void unlinkEntry(Book *b, Entry *prev, Entry *e) {
    if (prev) prev->next = e->next; else b->wHead = e->next;
    if (b->wTail == e) b->wTail = prev;
    free(e);
}

/* returns -1 if the student is not waiting, otherwise the entry's offered flag */
static int removeEntry(Book *b, int student) {
    Entry *prev = NULL;
    for (Entry *e = b->wHead; e; prev = e, e = e->next)
        if (e->student == student) {
            int o = e->offered;
            unlinkEntry(b, prev, e);
            return o;
        }
    return -1;
}

static int waitingCount(const Book *b) {
    int n = 0;
    for (const Entry *e = b->wHead; e; e = e->next) n++;
    return n;
}

/* Offer free copies to waiting students in arrival order. An offered copy is
   held (removed from "available") until the student accepts or it is cancelled. */
static void offerNext(Book *b) {
    Entry *prev = NULL, *e = b->wHead;
    while (e && b->available > 0) {
        Entry *next = e->next;
        if (!e->offered) {
            if (!findStudent(e->student) || lhas(&loans, b->id, e->student)) {   /* invalid request */
                unlinkEntry(b, prev, e);
                e = next;
                continue;
            }
            e->offered = 1;
            b->available--;
            printf("A copy of book %d (%s) is now offered to student %d, first in the waiting list.\n",
                   b->id, b->title, e->student);
        }
        prev = e;
        e = next;
    }
}

static int cancelReservation(Book *b, int student) {
    int o = removeEntry(b, student);
    if (o < 0) return 0;
    if (o == 1) { b->available++; offerNext(b); }   /* release the held copy to the next student */
    return 1;
}

static void issueCopy(Book *b, int student) {
    b->available--;
    lpush(&loans, b->id, student);
    printf("Book %d (%s) issued to student %d.\n", b->id, b->title, student);
}

static void deleteBook(Book *b) {
    listRemove(b);
    hashRemove(b);
    while (b->wHead) unlinkEntry(b, NULL, b->wHead);
    lpurge(&requests, b->id, 0);
    free(b);
}

int studentHasLoans(int student) {
    for (const Link *p = loans.head; p; p = p->next)
        if (p->student == student) return 1;
    return 0;
}

void purgeStudentLibrary(int student) {
    lpurge(&requests, 0, student);
    for (Book *b = books; b; b = b->next) cancelReservation(b, student);
}

/* ---------- display ---------- */
static const char *studentName(int id) {
    Student *s = findStudent(id);
    return s ? s->name : "(not registered)";
}

static void showBook(const Book *b) {
    printf("%-8d %-30s %-20s total %-3d available %d\n", b->id, b->title, b->author, b->total, b->available);
}

void listBooks(int onlyAvailable) {
    int n = 0;
    for (const Book *b = books; b; b = b->next)
        if (!onlyAvailable || b->available > 0) { showBook(b); n++; }
    if (!n) printf(onlyAvailable ? "No books are available right now.\n" : "No books.\n");
}

void listLoans(void) {
    int n = 0;
    for (const Link *p = loans.head; p; p = p->next) {
        const Book *b = findBook(p->book);
        printf("%d) Book %d (%s) -> student %d %s\n", ++n, p->book, b ? b->title : "?", p->student, studentName(p->student));
    }
    if (!n) printf("No books are issued.\n");
}

void listRequests(void) {
    int n = 0;
    for (const Link *p = requests.head; p; p = p->next) {
        const Book *b = findBook(p->book);
        printf("%d) Book %d (%s) requested by student %d %s\n", ++n, p->book, b ? b->title : "?", p->student, studentName(p->student));
    }
    if (!n) printf("No pending requests.\n");
}

/* only = NULL lists the queues of all books */
void listWaiting(const Book *only) {
    int n = 0;
    for (const Book *b = only ? only : books; b; b = only ? NULL : b->next) {
        if (!b->wHead) continue;
        printf("Book %d (%s):\n", b->id, b->title);
        int pos = 0;
        for (const Entry *e = b->wHead; e; e = e->next) {
            printf("  %d) student %d %s  [%s]\n", ++pos, e->student, studentName(e->student),
                   e->offered ? "copy offered, waiting to be issued" : "waiting");
            n++;
        }
    }
    if (!n) printf("No reservations.\n");
}

void librarySummary(void) {
    int titles = 0, copies = 0, avail = 0, held = 0, res = 0, onLoan = 0, req = 0;
    for (const Book *b = books; b; b = b->next) {
        titles++; copies += b->total; avail += b->available;
        for (const Entry *e = b->wHead; e; e = e->next) { res++; held += e->offered; }
    }
    for (const Link *p = loans.head; p; p = p->next) onLoan++;
    for (const Link *p = requests.head; p; p = p->next) req++;
    printf("Book titles %d | copies %d | available %d | issued %d | held for offers %d\n", titles, copies, avail, onLoan, held);
    printf("Pending requests %d | reservations %d\n", req, res);
}

static void myStatus(int s) {
    int n = 0;
    printf("Borrowed books:\n");
    for (const Link *p = loans.head; p; p = p->next)
        if (p->student == s) { const Book *b = findBook(p->book); printf("  Book %d (%s)\n", p->book, b ? b->title : "?"); n++; }
    if (!n) printf("  none\n");
    n = 0;
    printf("Pending requests (waiting for the administrator):\n");
    for (const Link *p = requests.head; p; p = p->next)
        if (p->student == s) { const Book *b = findBook(p->book); printf("  Book %d (%s)\n", p->book, b ? b->title : "?"); n++; }
    if (!n) printf("  none\n");
    n = 0;
    printf("Reservations:\n");
    for (const Book *b = books; b; b = b->next) {
        int pos = 0;
        for (const Entry *e = b->wHead; e; e = e->next) {
            pos++;
            if (e->student == s) {
                printf("  Book %d (%s): position %d%s\n", b->id, b->title, pos,
                       e->offered ? " - A COPY IS OFFERED TO YOU, choose 'Accept offered copy'" : "");
                n++;
            }
        }
    }
    if (!n) printf("  none\n");
}

/* ---------- actions ---------- */
static Book *askBook(void) {
    Book *b = findBook(readInt("Book ID: ", 1, INT_MAX));
    if (!b) printf("Book not found.\n");
    return b;
}

static void searchTitle(void) {
    char t[LEN];
    int found = 0;
    readStr("Title or part of title: ", t);
    for (Book *b = nextTitleMatch(books, t); b; b = nextTitleMatch(b->next, t)) { showBook(b); found = 1; }
    if (!found) printf("Not found.\n");
}

/* common checks before a student may join any queue for a book; returns 1 if allowed */
static int canQueue(Book *b, int s) {
    if (!findStudent(s)) printf("Student not registered.\n");
    else if (lhas(&loans, b->id, s)) printf("This student has already borrowed this book.\n");
    else if (lhas(&requests, b->id, s)) printf("A request for this book is already pending.\n");
    else if (hasWaiting(b, s)) printf("Already on the waiting list for this book.\n");
    else return 1;
    return 0;
}

static void requestBook(Book *b, int s) {
    if (!canQueue(b, s)) return;
    if (b->available <= 0) { printf("No copy is free right now. Use 'Reserve book' to join the waiting list.\n"); return; }
    lpush(&requests, b->id, s);
    printf("Request submitted. The administrator will process it.\n");
}

static void reserveBook(Book *b, int s) {
    if (!canQueue(b, s)) return;
    if (b->available > 0) { printf("Copies are available. Use 'Request book' instead.\n"); return; }
    addWaiting(b, s, 0);
    printf("All copies are issued. Added to the waiting list at position %d.\n", waitingCount(b));
}

static void acceptOffer(Book *b, int s) {
    Entry *e = findEntry(b, s);
    if (!e || !e->offered) { printf("No copy is currently offered to this student for this book.\n"); return; }
    removeEntry(b, s);
    lpush(&loans, b->id, s);     /* the copy was already held, so availability is unchanged */
    printf("Book %d (%s) issued to student %d.\n", b->id, b->title, s);
}

static void cancelQueued(Book *b, int s) {
    if (lremove(&requests, b->id, s)) printf("Request cancelled.\n");
    else if (cancelReservation(b, s)) printf("Reservation cancelled.\n");
    else printf("No such request or reservation.\n");
}

static void processRequest(void) {
    Link *r = requests.head;
    if (!r) { printf("No pending requests.\n"); return; }
    int bid = r->book, s = r->student;
    lremove(&requests, bid, s);
    Book *b = findBook(bid);
    if (!b || !findStudent(s) || lhas(&loans, bid, s)) { printf("Invalid request discarded.\n"); return; }
    if (b->available > 0) issueCopy(b, s);
    else if (!hasWaiting(b, s)) {
        addWaiting(b, s, 0);
        printf("No copy is free any more. Student %d moved to the waiting list at position %d.\n", s, waitingCount(b));
    }
}

static void returnBook(void) {
    Book *b = askBook();
    if (!b) return;
    int s = readInt("Student ID: ", 1, INT_MAX);
    if (!lremove(&loans, b->id, s)) { printf("This student has not borrowed that book.\n"); return; }
    b->available++;
    printf("Returned.\n");
    offerNext(b);
}

static void addBook(void) {
    int id = readInt("Book ID: ", 1, INT_MAX);
    if (findBook(id)) { printf("ID already exists.\n"); return; }
    Book *b = calloc(1, sizeof *b);
    if (!b) exit(1);
    b->id = id;
    readStr("Title: ", b->title);
    readStr("Author: ", b->author);
    b->total = b->available = readInt("Total copies: ", 1, 1000000);
    insertBookSorted(b);
    printf("Added.\n");
}

static void updateBook(Book *b) {
    int out = b->total - b->available;     /* issued or held copies */
    char title[LEN], author[LEN];
    readStr("Title: ", title);
    readStr("Author: ", author);
    int total = readInt("Total copies: ", out > 1 ? out : 1, 1000000);
    listRemove(b);
    strcpy(b->title, title); strcpy(b->author, author);
    b->total = total; b->available = total - out;
    listInsert(b);
    offerNext(b);
    printf("Updated.\n");
}

static void removeBook(Book *b) {
    if (b->available != b->total) { printf("Cannot remove: copies are issued or held for waiting students.\n"); return; }
    deleteBook(b);
    printf("Removed.\n");
}

static void studentLibrary(int me) {
    for (;;) {
        printf("\n-- Library --\n1.Catalog 2.Search by ID 3.Search by title 4.Request book\n"
               "5.Reserve book (all copies issued) 6.Accept offered copy\n"
               "7.Cancel my request/reservation 8.My loans, requests and reservations 0.Back\n");
        int c = readInt("Choice: ", 0, 8);
        if (c == 0) return;
        if (c == 1) listBooks(0);
        else if (c == 3) searchTitle();
        else if (c == 8) myStatus(me);
        else {
            Book *b = askBook();
            if (b) {
                if (c == 2) showBook(b);
                if (c == 4) requestBook(b, me);
                if (c == 5) reserveBook(b, me);
                if (c == 6) acceptOffer(b, me);
                if (c == 7) cancelQueued(b, me);
            }
        }
        saveAll();
    }
}

static void adminLibrary(void) {
    for (;;) {
        printf("\n-- Library (administrator) --\n1.Catalog 2.Search by ID 3.Search by title 4.Add book 5.Update book 6.Remove book\n"
               "7.Process next request 8.Pending requests 9.Return book 10.Waiting list of a book\n"
               "11.Issue offered copy 12.Cancel request/reservation 13.Issued books 0.Back\n");
        int c = readInt("Choice: ", 0, 13);
        if (c == 0) return;
        if (c == 1) listBooks(0);
        else if (c == 3) searchTitle();
        else if (c == 4) addBook();
        else if (c == 7) processRequest();
        else if (c == 8) listRequests();
        else if (c == 9) returnBook();
        else if (c == 13) listLoans();
        else {
            Book *b = askBook();
            if (b) {
                if (c == 2) showBook(b);
                if (c == 5) updateBook(b);
                if (c == 6) removeBook(b);
                if (c == 10) listWaiting(b);
                if (c == 11) acceptOffer(b, readInt("Student ID: ", 1, INT_MAX));
                if (c == 12) cancelQueued(b, readInt("Student ID: ", 1, INT_MAX));
            }
        }
        saveAll();
    }
}

void libraryMenu(int admin, int me) {
    if (admin) adminLibrary(); else studentLibrary(me);
}
