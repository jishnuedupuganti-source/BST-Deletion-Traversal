/*
 * Flood Warning Network - CS101ES Additional Assignment (Q1-Q5 code parts)
 * Compile: gcc -Wall -Wextra -o flood flood_warning.c -lm
 */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdint.h>


/* ================= Q1: earliest t in [0,24] with a t^2 + b t + c = H ================= */
#define LIM 1000000          /* precondition: |a|,|b|,|c|,|H| <= 1e6 */
#define EPS 1e-9

static void consider(double r, int *found, double *best) {
    if (r >= -EPS && r <= 24.0 + EPS) {
        if (r < 0.0) r = 0.0;
        if (r > 24.0) r = 24.0;
        if (!*found || r < *best) { *best = r; *found = 1; }
    }
}


/* returns -1 invalid input, 0 no crossing in [0,24], 1 found (time in *t) */
int first_threshold_time(int a, int b, int c, int H, double *t) {
    if (a < -LIM || a > LIM || b < -LIM || b > LIM ||
        c < -LIM || c > LIM || H < -LIM || H > LIM) return -1;

    if (c == H) { *t = 0.0; return 1; }          /* time-zero priority */

    int64_t k = (int64_t)c - H;                  /* solve a t^2 + b t + k = 0 */
    int found = 0; double best = 0.0;

    if (a == 0) {
        if (b == 0) return 0;
        consider(-(double)k / b, &found, &best);
    } else {
        /* int64 math: b*b <= 1e12, 4*a*k <= 8e12 -> no overflow */
        int64_t D = (int64_t)b * b - 4 * (int64_t)a * k;
        if (D < 0) return 0;
        double s = sqrt((double)D);
        /* stable form: avoid subtracting close values */
        double q = -0.5 * ((double)b + (b >= 0 ? s : -s));
        if (q != 0.0) {
            consider(q / a, &found, &best);
            consider((double)k / q, &found, &best);
        }
    }
    if (found) *t = best;

    return found;
}


/* ================= Q2: alerts, group-local counters ================= */
#define NSEC 8
#define MAXR 8
typedef struct { int sector; int n; int depth[MAXR]; int rise[MAXR]; } Group;

/* 0 = normal, 1 = amber, 2 = critical; -1 (missing) never lowers the level */
int reading_alert(int depth, int rise) {
    int lvl = 0;
    if (depth != -1) { if (depth >= 5) lvl = 2; else if (depth >= 3) lvl = 1; }
    if (rise  != -1) {
        int r = (rise >= 2) ? 2 : (rise >= 1 ? 1 : 0);
        if (r > lvl) lvl = r;
    }

    return lvl;
}


void aggregate(const Group *g, int ng, int sectorMax[NSEC], int groupCritical[]) {
    for (int s = 0; s < NSEC; s++) sectorMax[s] = 0;
    for (int i = 0; i < ng; i++) {
        int crit = 0;                          /* group-local: reset here only */
        int j = 0;
        while (j < g[i].n) {
            int lvl = reading_alert(g[i].depth[j], g[i].rise[j]);
            if (lvl == 2) crit++;
            if (lvl > sectorMax[g[i].sector]) sectorMax[g[i].sector] = lvl;
            j++;
        }
        groupCritical[i] = crit;
    }
}


/* ================= Q3: one-index-array ranking (stable insertion sort) ================= */
#define MS 8
#define MH 8
static int sector_total(const int row[MH], int hours, int *valid) {
    int sum = 0; *valid = 0;
    for (int h = 0; h < hours; h++)
        if (row[h] != -1) { sum += row[h]; *valid = 1; }

    return sum;
}

/* does sector i rank ahead of sector j? */
static int better(const int m[MS][MH], int hours, int i, int j) {
    int vi, vj, ti = sector_total(m[i], hours, &vi), tj = sector_total(m[j], hours, &vj);
    if (vi && !vj) return 1;
    if (vi && vj)  return ti > tj;             /* strict '>' keeps ties in original order */

    return 0;
}

/* Invariant: idx[0..k-1] is a permutation of 0..k-1 sorted by rank; m is never modified. */
void rank_sectors(const int m[MS][MH], int sectors, int hours, int idx[MS]) {
    for (int i = 0; i < sectors; i++) idx[i] = i;
    for (int k = 1; k < sectors; k++) {
        int key = idx[k], j = k - 1;
        while (j >= 0 && better(m, hours, key, idx[j])) { idx[j + 1] = idx[j]; j--; }
        idx[j + 1] = key;
    }
}


/* ================= Q4: bounded string handling (capacity 32 incl. '\0') ================= */
#define CAP 32
/* copy a label with spaces (stops at newline); reject if >= CAP chars */
int parse_label(const char *line, char out[CAP]) {
    size_t n = 0;
    while (line[n] != '\0' && line[n] != '\n') n++;
    if (n >= CAP) return -1;
    memcpy(out, line, n); out[n] = '\0';

    return 0;
}

/* append src to dest; dest is left untouched on failure */
int safe_append(char *dest, size_t cap, const char *src) {
    size_t dl = strlen(dest), sl = strlen(src);
    if (dl + sl + 1 > cap) return -1;
    memcpy(dest + dl, src, sl + 1);

    return 0;
}


/* ================= Q5: independent functions, pointer outputs, no static state ================= */
int validate_record(const int hourly[], int n) {      /* 1 if at least one valid reading */
    if (n <= 0) return 0;
    for (int i = 0; i < n; i++) if (hourly[i] != -1) return 1;

    return 0;
}

int detect_peak(const int hourly[], int n, int *peak_hour, int *peak_val) {
    int best = -1, h = -1;
    for (int i = 0; i < n; i++)
        if (hourly[i] != -1 && hourly[i] > best) { best = hourly[i]; h = i; }
    if (h < 0) return 0;
    *peak_hour = h; *peak_val = best;

    return 1;
}

void alert_level(int peak_val, int rise, int *level) { *level = reading_alert(peak_val, rise); }

/* commits peak hour and level together, only on success */
int analyze_sector(const int hourly[], int n, int rise, int *peak_hour, int *level) {
    int h, v, lv;
    if (!validate_record(hourly, n) || !detect_peak(hourly, n, &h, &v)) return 0;
    alert_level(v, rise, &lv);
    *peak_hour = h; *level = lv;

    return 1;
}


/* ================= Demo / tests ================= */
int main(void) {
    double t;

    puts("--- Q1 ---");
    int r = first_threshold_time(1, 2, 0, 3, &t);
    printf("(1,2,0,3)   -> %d t=%.6f (expect 1)\n", r, t);
    first_threshold_time(3, 6, 0, 9, &t);
    printf("(3,6,0,9)   -> t=%.6f (scaled x3, same t: metamorphic)\n", t);
    first_threshold_time(1, -5, 7, 7, &t);
    printf("c==H        -> t=%.1f (time-zero priority)\n", t);
    r = first_threshold_time(1, 1000000, 1, 0, &t);
    printf("(1,1000000,1,0): status=%d (roots lie outside [0,24])\n", r);
    printf("out of range -> %d\n", first_threshold_time(2000000, 0, 0, 0, &t));

    puts("--- Q2 ---");
    Group g[3] = {
        {0, 3, {1, 3, -1}, {0, 0, -1}},
        {1, 1, {5}, {-1}},
        {0, 4, {-1, 2, 2, -1}, {2, 0, 1, -1}}
    };
    int mx[NSEC], gc[3];
    aggregate(g, 3, mx, gc);
    printf("sector0=%d sector1=%d | group critical counts: %d %d %d\n", mx[0], mx[1], gc[0], gc[1], gc[2]);

    puts("--- Q3 ---");
    int m[MS][MH] = {{2, 3, -1}, {-1, -1, -1}, {4, 1, 0}, {5, 0, 0}};
    int idx[MS];
    rank_sectors(m, 4, 3, idx);
    printf("rank order (sector ids): %d %d %d %d (expect 0 2 3 1: tie 5=5 keeps order, all-missing last)\n",
           idx[0], idx[1], idx[2], idx[3]);

    puts("--- Q4 ---");
    int lens[4] = {0, 1, 31, 32};
    for (int k = 0; k < 4; k++) {
        char src[64], dest[CAP] = "";
        memset(src, 'A', lens[k]); src[lens[k]] = '\0';
        printf("%2d visible chars -> %s\n", lens[k], safe_append(dest, CAP, src) == 0 ? "accepted" : "rejected");
    }
    char a[CAP], b[CAP];
    parse_label("North Gate\n", a); parse_label("North Bridge\n", b);
    printf("same first word, whole-label compare: %s\n", strcmp(a, b) == 0 ? "equal" : "different");

    puts("--- Q5 ---");
    int r1[4] = {1, 6, 2, -1}, r2[4] = {-1, -1, -1, -1}, hr = -99, lv = -99;
    int ok = analyze_sector(r1, 4, 0, &hr, &lv);
    printf("sector A: %d hour=%d level=%d\n", ok, hr, lv);
    ok = analyze_sector(r2, 4, 0, &hr, &lv);
    printf("sector B (all missing): %d (outputs untouched: hour=%d level=%d)\n", ok, hr, lv);

    return 0;
}

