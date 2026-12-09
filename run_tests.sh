#!/bin/sh
# Scenario tests for CampusAssist. Run with: make test
# Each scenario feeds menu choices to the program and checks the printed result.
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="${BIN:-$ROOT/campus}"
ok=0; bad=0

fresh() { D=$(mktemp -d); cp "$ROOT"/data/*.txt "$D"; cd "$D" || exit 1; }
run()   { printf '%s\n' "$@" | "$BIN" 2>&1; }             # inputs -> output on stdout
has()   { if printf '%s' "$2" | grep -qF -- "$3"; then ok=$((ok+1)); else bad=$((bad+1)); echo "FAIL: $1 (expected: $3)"; fi; }
hasnt() { if printf '%s' "$2" | grep -qF -- "$3"; then bad=$((bad+1)); echo "FAIL: $1 (unexpected: $3)"; else ok=$((ok+1)); fi; }
# line number of the first line containing a text
pos()   { printf '%s\n' "$1" | grep -nF -- "$2" | head -1 | cut -d: -f1; }
before(){ a=$(pos "$2" "$3"); b=$(pos "$2" "$4"); if [ -n "$a" ] && [ -n "$b" ] && [ "$a" -lt "$b" ]; then ok=$((ok+1)); else bad=$((bad+1)); echo "FAIL: $1 ($3 should come before $4)"; fi; }

# ---- 1. Request, administrator approval, issue (book 1 has a single copy) ----
fresh
o=$(run 2 101 2 4 1 8 0 0 0)
has "request submitted" "$o" "Request submitted"
has "request listed for student" "$o" "Pending requests (waiting for the administrator):"
o=$(run 2 101 2 4 1 0 0 0); has "duplicate request refused" "$o" "already pending"
o=$(run 1 admin123 2 8 7 13 0 0 0)
has "admin sees pending request" "$o" "requested by student 101"
has "admin approves: copy issued" "$o" "issued to student 101"
has "issued list shows borrower" "$o" "-> student 101 Asha Rao"
o=$(run 2 102 2 4 1 0 0 0)
has "request refused when no copy free" "$o" "No copy is free right now"

# ---- 2. Reservation queue, offer to next eligible student, accept ----
o=$(run 2 102 2 5 1 8 0 0 0)
has "reserve when all copies issued" "$o" "waiting list at position 1"
o=$(run 2 103 2 5 1 0 0 0); has "second student queued in order" "$o" "position 2"
o=$(run 2 101 2 5 1 0 0 0); has "borrower cannot reserve own book" "$o" "already borrowed"
o=$(run 1 admin123 2 9 1 101 10 1 0 0 0)
has "return offers copy to first in queue" "$o" "offered to student 102"
has "waiting list shows offered state" "$o" "copy offered"
o=$(run 2 103 2 6 1 0 0 0); has "later student cannot take the offer" "$o" "No copy is currently offered"
o=$(run 2 102 2 6 1 0 0 0); has "first student accepts offer" "$o" "issued to student 102"
o=$(run 1 admin123 2 1 0 0 0); has "available count updated" "$o" "total 1   available 0"

# ---- 3. Cancelling an offered copy passes it on / frees it; persistence ----
o=$(run 1 admin123 2 9 1 102 0 0 0); has "second offer after return" "$o" "offered to student 103"
o=$(run 1 admin123 2 12 1 103 1 0 0 0)
has "admin cancels reservation" "$o" "Reservation cancelled"
has "held copy released" "$o" "total 1   available 1"
o=$(run 1 admin123 2 1 0 0 0); has "data kept after restart" "$o" "total 1   available 1"

# ---- 4. Never negative; reserve vs request rules ----
fresh
o=$(run 2 101 2 5 2 0 0 0); has "reserve refused while copies are free" "$o" "Use 'Request book'"
run 2 101 2 4 1 0 0 0 >/dev/null; run 1 admin123 2 7 0 0 0 >/dev/null
run 2 102 2 4 2 0 0 0 >/dev/null; run 1 admin123 2 7 0 0 0 >/dev/null
o=$(run 1 admin123 2 2 2 0 0 0); has "book 2 (2 copies) one left" "$o" "available 1"

# ---- 5. Removing students ----
fresh
run 2 101 2 4 1 0 0 0 >/dev/null; run 1 admin123 2 7 0 0 0 >/dev/null
run 2 102 2 5 1 0 0 0 >/dev/null
run 2 102 3 1 1 "Tap leaking" 1 0 0 0 >/dev/null
o=$(run 1 admin123 1 7 101 0 0 0); has "cannot remove student with a loan" "$o" "Cannot remove"
o=$(run 1 admin123 1 7 102 0 0 0); has "student with reservation can be removed" "$o" "Removed"
o=$(run 1 admin123 2 10 1 0 0 0); has "reservation purged with student" "$o" "No reservations"
o=$(run 1 admin123 3 5 0 0 0);    has "complaint purged with student" "$o" "None."

# ---- 6. Student information: large roll numbers, sorting, privacy ----
fresh
o=$(run 1 admin123 1 5 2102508354 "K.Swathi" CSE 9.5 1 2102508354 0 0 0)
has "10-digit roll number registered" "$o" "Registered"
has "found by roll number" "$o" "K.Swathi"
o=$(run 2 2102508354 1 1 0 0 0); has "student logs in with roll number" "$o" "Welcome, K.Swathi"
o=$(run 2 101 1 1 0 0 0)
has "student sees own record" "$o" "Asha Rao"
hasnt "student cannot see others" "$o" "Ravi Kumar"
o=$(run 1 admin123 1 2 0 0 0);  before "students sorted by name" "$o" "Asha" "Meena"
o=$(run 1 admin123 1 2 0 0 0);  before "name order Meena before Ravi" "$o" "Meena" "Ravi"
o=$(run 1 admin123 1 4 0 0 0);  before "students by CGPA (highest first)" "$o" "Meena" "Asha"
o=$(run 1 admin123 1 3 0 0 0);  before "students by department" "$o" "Asha" "Ravi"
o=$(run 1 admin123 1 5 101 X Y 5 0 0 0); has "duplicate ID refused" "$o" "ID already exists"
o=$(run 1 admin123 1 5 105 X Y 11 7 0 0 0); has "CGPA validated" "$o" "Invalid CGPA"

# ---- 7. Books ----
o=$(run 1 admin123 2 3 data 0 0 0); has "title search ignores case" "$o" "Data Structures"
o=$(run 1 admin123 2 4 7 "Algorithms" "Cormen" 3 2 7 0 0 0)
has "book added" "$o" "Added"
has "search by ID" "$o" "Algorithms"
o=$(run 1 admin123 2 1 0 0 0); before "catalog in title order" "$o" "Algorithms" "C Programming"
o=$(run 1 admin123 2 5 7 "Algorithms 2e" "Cormen" 5 2 7 0 0 0)
has "book updated" "$o" "Updated"
o=$(run 1 admin123 2 6 7 2 7 0 0 0)
has "book removed" "$o" "Removed"
has "removed book not found" "$o" "Book not found"
fresh
run 2 101 2 4 1 0 0 0 >/dev/null; run 1 admin123 2 7 0 0 0 >/dev/null
o=$(run 1 admin123 2 6 1 0 0 0); has "cannot remove issued book" "$o" "Cannot remove"
o=$(run 1 admin123 2 9 1 101 0 0 0); o=$(run 1 admin123 2 9 1 101 0 0 0)
has "return of a book not borrowed" "$o" "has not borrowed"

# ---- 8. Complaints: category, priority order, fair order, status ----
fresh
run 2 101 3 1 1 "Fan broken" 3 0 0 0 >/dev/null
run 2 102 3 1 4 "Lab PC down" 1 0 0 0 >/dev/null
run 2 103 3 1 3 "No water" 3 0 0 0 >/dev/null
o=$(run 1 admin123 3 2 2 2 2 0 0 0)
first=$(printf '%s\n' "$o" | grep "Now in progress" | sed -n 1p)
second=$(printf '%s\n' "$o" | grep "Now in progress" | sed -n 2p)
third=$(printf '%s\n' "$o" | grep "Now in progress" | sed -n 3p)
has "critical complaint taken first" "$first" "student 102"
has "equal priority: earlier submission first" "$second" "student 101"
has "equal priority: later submission last" "$third" "student 103"
has "category stored" "$o" "Laboratory"
o=$(run 1 admin123 3 3 1 2 5 0 0 0); has "status updated to resolved" "$o" "Resolved"
o=$(run 2 101 3 2 0 0 0); has "student checks own complaint status" "$o" "Resolved"
hasnt "student sees only own complaints" "$o" "student 102"
o=$(run 1 admin123 3 4 1 1 5 0 0 0); has "priority changed" "$o" "Critical"

# ---- 9. Reports ----
o=$(run 1 admin123 4 1 0 0 0)
has "summary: students" "$o" "Registered students 3"
has "summary: complaints" "$o" "Complaints: pending"
o=$(run 1 admin123 4 12 0 0 0)
has "report: available books" "$o" "[Available books]"
has "report: reservation lists" "$o" "[Reservation lists]"
has "report: complaints by status" "$o" "[Complaints by status]"

# ---- 10. Damaged data files are handled safely ----
fresh
printf '1|Bad|X|1|5\n1|Dup|Y|2|2\nnot a record\n' > books.txt
printf '101|A|CSE|8\n101|B|ECE|9\nx|y\n' > students.txt
printf '1|999\n' > loans.txt
o=$(run 1 admin123 2 1 0 0 0)
has "duplicate book skipped" "$o" "duplicate ID"
has "invalid line skipped" "$o" "invalid record"
has "unknown student in loans skipped" "$o" "unknown book or student"
has "available recomputed from total" "$o" "total 1   available 1"
fresh
printf '1|Over|X|1|1\n' > books.txt
printf '1|101\n' > loans.txt; printf '1|102\n' >> loans.txt
o=$(run 1 admin123 2 1 0 0 0); has "loans above total repaired" "$o" "total raised to 2"

# ---- 11. Bad input never crashes or loops ----
fresh
o=$(run abc -1 99999999999 1 admin123 abc 0 0 0)
has "invalid menu input rejected" "$o" "Invalid input"
long=$(printf 'x%.0s' $(seq 1 200))
o=$(run "$long" 0)
has "overlong line rejected once" "$o" "Input too long"
o=$(printf '1\nadmin123\n2\n' | "$BIN" 2>&1); has "end of input exits cleanly" "$o" "Library (administrator)"

echo "Passed: $ok   Failed: $bad"
[ "$bad" -eq 0 ]
