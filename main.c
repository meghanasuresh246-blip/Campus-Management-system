#include "campus.h"

#define ADMIN_PASSWORD "admin123"

static void roleMenu(int admin, int me) {
    for (;;) {
        printf("\n=== %s ===\n", admin ? "ADMINISTRATOR" : "STUDENT");
        printf(admin ? "1.Students 2.Library 3.Complaints 4.Reports 0.Logout\n"
                     : "1.My information 2.Library 3.Complaints 0.Logout\n");
        int c = readInt("Choice: ", 0, admin ? 4 : 3);
        if (c == 0) return;
        if (c == 1) studentMenu(admin, me);
        if (c == 2) libraryMenu(admin, me);
        if (c == 3) complaintMenu(admin, me);
        if (c == 4) reportMenu();
        saveAll();
    }
}

int main(void) {
    loadAll();
    for (;;) {
        printf("\n### CampusAssist ###\n1.Administrator 2.Student 0.Exit\n");
        int c = readInt("Choice: ", 0, 2);
        if (c == 0) break;
        if (c == 1) {
            char pw[LEN];
            readStr("Admin password: ", pw);
            if (strcmp(pw, ADMIN_PASSWORD) == 0) roleMenu(1, 0);
            else printf("Wrong password.\n");
        } else {
            int id = readInt("Your student ID: ", 1, INT_MAX);
            Student *s = findStudent(id);
            if (s) { printf("Welcome, %s.\n", s->name); roleMenu(0, id); }
            else printf("Not registered.\n");
        }
    }
    saveAll();
    return 0;
}
