#include "game.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static const char *LNAME[2] = { "Liga Inggris (Liga Primer)", "Liga Spanyol (LaLiga)" };
static const struct { const char *n; int r; } LG[2][NCL] = {
 {{"Arsenal",86},{"Aston Villa",80},{"Bournemouth",76},{"Brentford",75},{"Brighton",77},{"Chelsea",82},{"Coventry City",69},{"Crystal Palace",76},{"Everton",76},{"Fulham",76},{"Hull City",68},{"Ipswich Town",70},{"Leeds United",74},{"Liverpool",85},{"Manchester City",86},{"Manchester United",81},{"Newcastle",80},{"Nottingham Forest",76},{"Sunderland",73},{"Tottenham",80}},
 {{"Alaves",74},{"Athletic Bilbao",81},{"Atletico Madrid",84},{"Barcelona",88},{"Celta Vigo",76},{"Deportivo La Coruna",71},{"Elche",72},{"Espanyol",75},{"Getafe",74},{"Levante",72},{"Malaga",70},{"Osasuna",76},{"Racing Santander",71},{"Rayo Vallecano",75},{"Real Betis",80},{"Real Madrid",89},{"Real Sociedad",78},{"Sevilla",76},{"Valencia",76},{"Villarreal",81}}
};
const char *g_league_name(int l) { return LNAME[l & 1]; }
const char *g_club_name(int l, int i) { return LG[l & 1][i].n; }
int g_club_rating(int l, int i) { return LG[l & 1][i].r; }
const char *g_grp_name(int g) { static const char *n[4] = { "GK", "DF", "MF", "FW" }; return n[g & 3]; }

static unsigned rnd(Game *g) { unsigned x = g->seed ? g->seed : 2463534242u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; g->seed = x; return x; }
static double rndf(Game *g) { return (rnd(g) >> 8) / 16777216.0; }
static int poisson(Game *g, double l) { double L = exp(-l), p = 1; int k = 0; do { k++; p *= rndf(g); } while (p > L && k < 12); return k - 1; }

static void make_fixtures(Game *g) {
  int t[NCL], r, m, i;
  for (i = 0; i < NCL; i++) t[i] = i;
  for (r = 0; r < NCL - 1; r++) {
    for (m = 0; m < NCL / 2; m++) {
      int a = t[m], b = t[NCL - 1 - m];
      if ((r + m) % 2) { int x = a; a = b; b = x; }
      g->fix[r][m][0] = a; g->fix[r][m][1] = b;
      g->fix[r + NCL - 1][m][0] = b; g->fix[r + NCL - 1][m][1] = a;
    }
    { int last = t[NCL - 1]; for (i = NCL - 1; i > 1; i--) t[i] = t[i - 1]; t[1] = last; }
  }
}

static void mk_blank(Club *c) {
  static const int cnt[4] = { 2, 6, 6, 4 };
  static const char *det[4][6] = {{"GK","GK"},{"CB","CB","LB","RB","CB","RB"},{"CM","CM","DM","AM","CM","LM"},{"ST","LW","RW","ST"}};
  int gr, j;
  c->n = 0;
  for (gr = 0; gr < 4; gr++) for (j = 0; j < cnt[gr]; j++) {
    Player *p = &c->p[c->n++];
    memset(p, 0, sizeof *p);
    snprintf(p->name, sizeof p->name, "(kosong) %s%d", g_grp_name(gr), j + 1);
    strncpy(p->det, det[gr][j], 3);
    p->grp = (unsigned char)gr; p->gen = 1; p->born = 2000;
    { int o = c->rating - 8 - j; p->ovr = (unsigned char)(o < 45 ? 45 : o); }
  }
}

void g_new(Game *g, int league, int me, unsigned seed) {
  int i;
  memset(g, 0, sizeof *g);
  g->magic = SAVE_MAGIC; g->league = league & 1; g->me = me; g->season = 2026; g->seed = seed ? seed : 12345u;
  for (i = 0; i < NCL; i++) {
    strncpy(g->c[i].name, LG[g->league][i].n, 23);
    g->c[i].rating = (unsigned char)LG[g->league][i].r;
    mk_blank(&g->c[i]);
  }
  make_fixtures(g);
  g->lastweek = -1;
}

/* ---- impor CSV: nama,posisi,rating,tahun,klub,negara ---- */
static void fold(const char *in, char *out, int cap) {
  static const char *LO = "aaaaaaaceeeeiiiidnooooo?ouuuuyty", *UP = "AAAAAAACEEEEIIIIDNOOOOO?OUUUUYTs";
  int o = 0;
  while (*in && o < cap - 1) {
    unsigned char c = (unsigned char)*in++;
    if (c < 0x80) { if (c >= 32 || c == '\t') out[o++] = (char)c; }
    else if (c == 0xC3 && *in) { unsigned char d = (unsigned char)*in++; out[o++] = d >= 0xA0 ? LO[d - 0xA0] : d >= 0x80 ? UP[d - 0x80] : '?'; }
    else if ((c == 0xC4 || c == 0xC5) && *in) { unsigned char d = (unsigned char)*in++; out[o++] = c == 0xC5 && (d == 0xA1 || d == 0xA0) ? (d == 0xA1 ? 's' : 'S') : c == 0xC5 && (d == 0xBE || d == 0xBD) ? (d == 0xBE ? 'z' : 'Z') : c == 0xC4 && (d == 0x8D || d == 0x87) ? 'c' : '?'; }
    else if (c >= 0xC0) { while (((unsigned char)*in & 0xC0) == 0x80) in++; out[o++] = '?'; }
  }
  out[o] = 0;
}
static int ieq(const char *a, const char *b) { for (; *a && *b; a++, b++) if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0; return *a == *b; }
static int pos_group(const char *s, char det[4]) {
  static const struct { const char *p; int g; } M[] = {{"GK",0},{"CB",1},{"LB",1},{"RB",1},{"LWB",1},{"RWB",1},{"DF",1},{"DM",2},{"CM",2},{"AM",2},{"LM",2},{"RM",2},{"MF",2},{"LW",3},{"RW",3},{"ST",3},{"CF",3},{"SS",3},{"FW",3}};
  unsigned i;
  for (i = 0; i < sizeof M / sizeof M[0]; i++) if (ieq(s, M[i].p)) {
    const char *d = ieq(s, "CF") ? "ST" : s;
    if (!strcmp(d, "DF")) d = "CB"; else if (!strcmp(d, "MF")) d = "CM"; else if (!strcmp(d, "FW")) d = "ST";
    { int k; for (k = 0; k < 3 && d[k]; k++) det[k] = (char)toupper((unsigned char)d[k]); det[k] = 0; }
    return M[i].g;
  }
  return -1;
}

int g_import(Game *g, const char *text, int *skipped) {
  char line[256], buf[256], *f[7];
  const char *p = text;
  int ok = 0, bad = 0;
  while (*p) {
    int n = 0, k;
    while (*p && *p != '\n' && n < 255) line[n++] = *p++;
    while (*p && *p != '\n') p++;
    if (*p == '\n') p++;
    line[n] = 0;
    fold(line, buf, sizeof buf);
    { char *q = buf; int nf = 0; for (k = 0; k < 7; k++) f[k] = (char *)"";
      f[nf++] = q;
      for (; *q && nf < 7; q++) if (*q == ',' || *q == ';' || *q == '\t') { *q = 0; f[nf++] = q + 1; }
      for (k = 0; k < 7; k++) { char *s = f[k]; while (*s == ' ') s++; f[k] = s; { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\r')) *--e = 0; } }
    }
    if (!f[0][0]) continue;
    if (ieq(f[0], "nama")) continue;
    { int grp, ci = -1, ovr = atoi(f[2]), born = atoi(f[3]); char det[4] = {0};
      grp = pos_group(f[1], det);
      for (k = 0; k < NCL; k++) if (ieq(f[4], g->c[k].name)) ci = k;
      if (grp < 0 || ci < 0 || ovr < 40 || ovr > 99) { bad++; continue; }
      { Club *c = &g->c[ci]; int j, slot = -1, same = -1;
        for (j = 0; j < c->n; j++) if (ieq(c->p[j].name, f[0])) same = j;
        if (same >= 0) slot = same;
        else { int low = 999; for (j = 0; j < c->n; j++) if (c->p[j].gen && c->p[j].grp == grp && c->p[j].ovr < low) { low = c->p[j].ovr; slot = j; } }
        if (slot < 0) { if (c->n >= MAXP) { bad++; continue; } slot = c->n++; }
        { Player *pl = &c->p[slot]; memset(pl, 0, sizeof *pl); strncpy(pl->name, f[0], 23); strcpy(pl->det, det); pl->grp = (unsigned char)grp; pl->ovr = (unsigned char)ovr; pl->born = (short)(born > 1970 ? born : 2000); }
        ok++;
      }
    }
  }
  /* buang slot kosong yang berlebih setelah impor */
  { int ci; static const int minp[4] = { 2, 5, 4, 3 };
    for (ci = 0; ci < NCL; ci++) { Club *c = &g->c[ci]; int gr, j;
      for (gr = 0; gr < 4; gr++) { int real = 0, keep, seen = 0;
        for (j = 0; j < c->n; j++) if (c->p[j].grp == gr && !c->p[j].gen) real++;
        keep = minp[gr] - real; if (keep < 0) keep = 0;
        for (j = 0; j < c->n; ) { if (c->p[j].grp == gr && c->p[j].gen && ++seen > keep) { memmove(&c->p[j], &c->p[j + 1], (size_t)(c->n - j - 1) * sizeof(Player)); c->n--; } else j++; }
      } } }
  if (skipped) *skipped = bad;
  return ok;
}

/* ---- susunan & kekuatan ---- */
int g_xi(const Club *c, int out[11]) {
  static const int need[4] = { 1, 4, 3, 3 };
  int n = 0, gr, k;
  for (gr = 0; gr < 4; gr++) for (k = 0; k < need[gr]; k++) {
    int best = -1, j;
    for (j = 0; j < c->n; j++) { int u = 0, m; if (c->p[j].grp != gr) continue; for (m = 0; m < n; m++) if (out[m] == j) u = 1; if (!u && (best < 0 || c->p[j].ovr > c->p[best].ovr)) best = j; }
    if (best >= 0) out[n++] = best;
  }
  return n;
}
static void strength(const Club *c, double *att, double *def) {
  int xi[11], n = g_xi(c, xi), j; double s[4] = {0, 0, 0, 0}; int k[4] = {0, 0, 0, 0};
  for (j = 0; j < n; j++) { s[c->p[xi[j]].grp] += c->p[xi[j]].ovr; k[c->p[xi[j]].grp]++; }
  for (j = 0; j < 4; j++) s[j] = k[j] ? s[j] / k[j] : 40;
  *att = 0.6 * s[G_FW] + 0.4 * s[G_MF];
  *def = 0.3 * s[G_GK] + 0.5 * s[G_DF] + 0.2 * s[G_MF];
}
static void score(Game *g, Club *c, int goals) {
  int xi[11], n = g_xi(c, xi), j;
  static const double w[4] = { 0, 0.7, 2.0, 5.0 };
  while (goals-- > 0 && n > 0) {
    double tot = 0, r; for (j = 0; j < n; j++) tot += w[c->p[xi[j]].grp] * c->p[xi[j]].ovr / 70.0;
    r = rndf(g) * tot;
    for (j = 0; j < n; j++) { r -= w[c->p[xi[j]].grp] * c->p[xi[j]].ovr / 70.0; if (r <= 0) break; }
    if (j >= n) j = n - 1;
    c->p[xi[j]].goals++;
  }
}
static void play(Game *g, int h, int a, Res *out) {
  Club *H = &g->c[h], *A = &g->c[a]; double ah, dh, aa, da, lh, la; int hg, ag;
  strength(H, &ah, &dh); strength(A, &aa, &da);
  lh = 1.45 * exp((ah - da) / 28.0); la = 1.15 * exp((aa - dh) / 28.0);
  lh = lh < 0.15 ? 0.15 : lh > 4.5 ? 4.5 : lh;
  la = la < 0.15 ? 0.15 : la > 4.5 ? 4.5 : la;
  hg = poisson(g, lh); ag = poisson(g, la);
  H->pl++; A->pl++; H->gf += hg; H->ga += ag; A->gf += ag; A->ga += hg;
  if (hg > ag) { H->w++; A->l++; H->pts += 3; } else if (hg < ag) { A->w++; H->l++; A->pts += 3; } else { H->d++; A->d++; H->pts++; A->pts++; }
  score(g, H, hg); score(g, A, ag);
  out->h = (short)h; out->a = (short)a; out->hg = (short)hg; out->ag = (short)ag;
}
void g_play_week(Game *g) {
  int m;
  if (g->week >= NWK) return;
  for (m = 0; m < NCL / 2; m++) play(g, g->fix[g->week][m][0], g->fix[g->week][m][1], &g->last[m]);
  g->lastweek = g->week; g->week++;
}
void g_table(const Game *g, int idx[NCL]) {
  int i, j;
  for (i = 0; i < NCL; i++) idx[i] = i;
  for (i = 1; i < NCL; i++) { int v = idx[i]; j = i - 1;
    while (j >= 0) { const Club *x = &g->c[idx[j]], *y = &g->c[v];
      int sx = x->pts * 10000 + (x->gf - x->ga + 500) * 10 + x->gf / 100, sy = y->pts * 10000 + (y->gf - y->ga + 500) * 10 + y->gf / 100;
      if (sx >= sy) break;
      idx[j + 1] = idx[j]; j--; }
    idx[j + 1] = v; }
}
int g_finished(const Game *g) { return g->week >= NWK; }
void g_next_season(Game *g) {
  int i, j;
  g->season++; g->week = 0; g->lastweek = -1;
  for (i = 0; i < NCL; i++) { Club *c = &g->c[i]; c->pts = c->pl = c->w = c->d = c->l = c->gf = c->ga = 0; for (j = 0; j < c->n; j++) c->p[j].goals = 0; }
  make_fixtures(g);
}
int g_save(const Game *g, const char *path) { FILE *f = fopen(path, "wb"); size_t n; if (!f) return 0; n = fwrite(g, sizeof *g, 1, f); fclose(f); return n == 1; }
int g_load(Game *g, const char *path) {
  FILE *f = fopen(path, "rb"); size_t n; Game *t; if (!f) return 0;
  t = (Game *)malloc(sizeof *t); if (!t) { fclose(f); return 0; }
  n = fread(t, sizeof *t, 1, f); fclose(f);
  if (n == 1 && t->magic == SAVE_MAGIC) { memcpy(g, t, sizeof *g); free(t); return 1; }
  free(t); return 0;
}
