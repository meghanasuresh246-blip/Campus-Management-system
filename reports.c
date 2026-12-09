#include "campus.h"

static void summary(void) {
    int c[3];
    complaintCounts(c);
    printf("Registered students %d\n", countStudents());
    librarySummary();
    printf("Complaints: pending %d | in progress %d | resolved %d\n", c[0], c[1], c[2]);
}

static void byStatus(void) {
    static const char *name[] = {"Pending", "In progress", "Resolved"};
    for (int s = 0; s < 3; s++) {
        printf("%s:\n", name[s]);
        listComplaints(s);
    }
}

void reportMenu(void) {
    for (;;) {
        printf("\n-- Reports --\n1.Summary 2.Students by name 3.Students by department 4.Students by CGPA\n"
               "5.Books by title 6.Available books 7.Issued books 8.Pending requests\n"
               "9.Reservation lists 10.Complaints by priority 11.Complaints by status 12.Everything 0.Back\n");
        int c = readInt("Choice: ", 0, 12);
        if (c == 0) return;
        if (c == 1 || c == 12) { printf("\n[Summary]\n"); summary(); }
        if (c == 2 || c == 12) { printf("\n[Students by name]\n"); listStudents(1); }
        if (c == 3 || c == 12) { printf("\n[Students by department]\n"); listStudents(2); }
        if (c == 4 || c == 12) { printf("\n[Students by CGPA, highest first]\n"); listStudents(3); }
        if (c == 5 || c == 12) { printf("\n[Books by title]\n"); listBooks(0); }
        if (c == 6 || c == 12) { printf("\n[Available books]\n"); listBooks(1); }
        if (c == 7 || c == 12) { printf("\n[Issued books]\n"); listLoans(); }
        if (c == 8 || c == 12) { printf("\n[Pending requests]\n"); listRequests(); }
        if (c == 9 || c == 12) { printf("\n[Reservation lists]\n"); listWaiting(NULL); }
        if (c == 10 || c == 12) { printf("\n[Complaints by priority]\n"); listComplaintsAll(); }
        if (c == 11 || c == 12) { printf("\n[Complaints by status]\n"); byStatus(); }
    }
}
