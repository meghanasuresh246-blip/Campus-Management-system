#include "campus.h"

/* Priority queue as a linked list kept sorted by (priority, ID).
   IDs grow with submission time, so equal priorities stay in order of submission. */
Complaint *complaints;
static const char *PR[] = {"", "Critical", "High", "Medium", "Low"};
static const char *ST[] = {"Pending", "In progress", "Resolved"};
const char *CATEGORY[] = {"", "Classroom", "Electrical equipment", "Water supply", "Laboratory", "Library", "Other"};

static int nextId(void) {
    static int next = 0;
    if (!next) {
        next = 1;
        for (const Complaint *c = complaints; c; c = c->next)
            if (c->id >= next) next = c->id + 1;
    }
    return next++;
}

void insertComplaint(Complaint c) {
    Complaint *n = malloc(sizeof *n), **p = &complaints;
    if (!n) exit(1);
    *n = c;
    while (*p && ((*p)->priority < c.priority ||
                  ((*p)->priority == c.priority && (*p)->id < c.id))) p = &(*p)->next;
    n->next = *p;
    *p = n;
}

static void show(const Complaint *c) {
    printf("#%-4d student %-11d %-9s %-12s %-20s %s\n", c->id, c->student, PR[c->priority], ST[c->status],
           CATEGORY[c->category], c->text);
}

void listComplaints(int status) {
    int n = 0;
    for (const Complaint *c = complaints; c; c = c->next)
        if (c->status == status) { show(c); n++; }
    if (!n) printf("None.\n");
}

void listComplaintsAll(void) {
    if (!complaints) printf("None.\n");
    for (const Complaint *c = complaints; c; c = c->next) show(c);
}

void complaintCounts(int out[3]) {
    out[0] = out[1] = out[2] = 0;
    for (const Complaint *c = complaints; c; c = c->next) out[c->status]++;
}

void purgeComplaints(int student) {
    for (Complaint **p = &complaints; *p;) {
        if ((*p)->student == student) { Complaint *d = *p; *p = d->next; free(d); }
        else p = &(*p)->next;
    }
}

static Complaint *findComplaint(int id) {
    for (Complaint *c = complaints; c; c = c->next)
        if (c->id == id) return c;
    return NULL;
}

static void studentComplaints(int me) {
    for (;;) {
        printf("\n-- Complaints --\n1.Submit a complaint 2.My complaints and their status 0.Back\n");
        int c = readInt("Choice: ", 0, 2);
        if (c == 0) return;
        if (c == 1) {
            Complaint n = {0};
            n.student = me;
            printf("Category: ");
            for (int i = 1; i <= 6; i++) printf("%d=%s%s", i, CATEGORY[i], i < 6 ? ", " : "\n");
            n.category = readInt("Category: ", 1, 6);
            readStr("Describe the problem: ", n.text);
            n.priority = readInt("Priority 1=Critical 2=High 3=Medium 4=Low: ", 1, 4);
            n.id = nextId();
            insertComplaint(n);
            printf("Submitted as #%d.\n", n.id);
        } else {
            int k = 0;
            for (const Complaint *x = complaints; x; x = x->next)
                if (x->student == me) { show(x); k++; }
            if (!k) printf("You have no complaints.\n");
        }
        saveAll();
    }
}

static void adminComplaints(void) {
    for (;;) {
        printf("\n-- Complaints (administrator) --\n1.Pending (by priority) 2.Take next for action 3.Change status\n4.Change priority 5.All complaints 0.Back\n");
        int c = readInt("Choice: ", 0, 5);
        if (c == 0) return;
        if (c == 1) listComplaints(0);
        else if (c == 5) listComplaintsAll();
        else if (c == 2) {
            Complaint *x = complaints;
            while (x && x->status != 0) x = x->next;
            if (!x) printf("No pending complaints.\n");
            else { x->status = 1; printf("Now in progress: "); show(x); }
        } else {
            Complaint *x = findComplaint(readInt("Complaint ID: ", 1, INT_MAX));
            if (!x) printf("Not found.\n");
            else if (c == 3) { x->status = readInt("0=Pending 1=In progress 2=Resolved: ", 0, 2); printf("Updated.\n"); }
            else {
                Complaint copy = *x, **p = &complaints;
                copy.priority = readInt("New priority 1=Critical 2=High 3=Medium 4=Low: ", 1, 4);
                while (*p != x) p = &(*p)->next;
                *p = x->next;
                free(x);
                insertComplaint(copy);     /* keeps its original ID, so its place among equals is fair */
                printf("Updated.\n");
            }
        }
        saveAll();
    }
}

void complaintMenu(int admin, int me) {
    if (admin) adminComplaints(); else studentComplaints(me);
}
