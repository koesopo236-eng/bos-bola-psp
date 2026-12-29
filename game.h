#ifndef GAME_H
#define GAME_H
#define NCL 20
#define MAXP 34
#define NWK 38
#define SAVE_MAGIC 0x42423031
enum { G_GK, G_DF, G_MF, G_FW };
typedef struct { char name[24]; char det[4]; unsigned char grp, ovr, gen; short born, goals; } Player;
typedef struct { char name[24]; unsigned char rating, n; short pts, pl, w, d, l, gf, ga; Player p[MAXP]; } Club;
typedef struct { short h, a, hg, ag; } Res;
typedef struct {
  int magic, league, me, season, week;
  unsigned seed;
  short fix[NWK][NCL / 2][2];
  Res last[NCL / 2];
  int lastweek;
  Club c[NCL];
} Game;

void g_new(Game *g, int league, int me, unsigned seed);
const char *g_league_name(int league);
const char *g_club_name(int league, int i);
int g_club_rating(int league, int i);
int g_import(Game *g, const char *text, int *skipped);
void g_play_week(Game *g);
void g_table(const Game *g, int idx[NCL]);
int g_xi(const Club *c, int out[11]);
int g_finished(const Game *g);
void g_next_season(Game *g);
int g_save(const Game *g, const char *path);
int g_load(Game *g, const char *path);
const char *g_grp_name(int grp);
#endif
