#ifndef CAMPUS_H
#define CAMPUS_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define LEN 64          /* text fields hold up to 63 characters */
#define HASH 10007      /* student hash buckets */
#define BHASH 4099      /* book hash buckets */

typedef struct Student {
    int id;
    char name[LEN], dept[LEN];
    float cgpa;
    struct Student *next;          /* hash chain */
} Student;

/* One reservation (waiting-list entry). offered = 1 means a copy is held for it */
typedef struct Entry {
    int student, offered;
    struct Entry *next;
} Entry;

typedef struct Book {
    int id, total, available, tmp;
    char title[LEN], author[LEN];
    Entry *wHead, *wTail;          /* this book's reservation queue (FIFO) */
    struct Book *next;             /* list kept sorted by title */
    struct Book *hnext;            /* hash chain (search by ID) */
} Book;

/* FIFO list of (book, student) pairs: loans and pending requests */
typedef struct Link {
    int book, student;
    struct Link *next;
} Link;
typedef struct { Link *head, *tail; } LinkList;

typedef struct Complaint {
    int id, student, priority, status, category; /* priority 1=critical..4=low */
    char text[LEN];
    struct Complaint *next;        /* sorted by (priority, id) */
} Complaint;

extern Student *table[HASH];
extern Book *books, *btable[BHASH];
extern LinkList loans, requests;
extern Complaint *complaints;
extern const char *CATEGORY[];

/* util.c */
int readInt(const char *msg, int lo, int hi);
void readStr(const char *msg, char *out);
int cmpNoCase(const char *a, const char *b);
int containsNoCase(const char *hay, const char *needle);

/* students.c */
Student *findStudent(int id);
int insertStudent(Student s);                 /* 0 if the ID already exists */
Student **sortedStudents(int order, int *n);  /* 1=name 2=department 3=CGPA; caller frees */
void listStudents(int order);
int countStudents(void);
void studentMenu(int admin, int me);

/* library.c */
Book *findBook(int id);
void addBookUnsorted(Book *b);
void insertBookSorted(Book *b);
void sortBooks(void);
Book *nextTitleMatch(Book *from, const char *needle);
void lpush(LinkList *l, int book, int student);
int lremove(LinkList *l, int book, int student);
int lhas(const LinkList *l, int book, int student);
int addWaiting(Book *b, int student, int offered);
int hasWaiting(const Book *b, int student);
int studentHasLoans(int student);
void purgeStudentLibrary(int student);
void listBooks(int onlyAvailable);
void listLoans(void);
void listRequests(void);
void listWaiting(const Book *only);
void librarySummary(void);
void libraryMenu(int admin, int me);

/* complaints.c */
void insertComplaint(Complaint c);
void listComplaints(int status);
void listComplaintsAll(void);
void complaintCounts(int out[3]);
void purgeComplaints(int student);
void complaintMenu(int admin, int me);

/* reports.c */
void reportMenu(void);

/* storage.c */
void loadAll(void);
void saveAll(void);
#endif
