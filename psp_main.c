/* Bos Bola untuk PSP: tampilan teks memakai pspDebugScreen (tanpa library grafis). */
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"

PSP_MODULE_INFO("BosBola", 0, 1, 1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

#define P pspDebugScreenPrintf
#define COL(c) pspDebugScreenSetTextColor(c)
#define WHITE 0xFFFFFFFF
#define YELLOW 0xFF00FFFF
#define CYAN 0xFFFFFF00
#define GREY 0xFF999999
#define RED 0xFF5555FF
#define GREEN 0xFF55FF55

static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; sceKernelExitGame(); return 0; }
static int cb_thread(SceSize args, void *argp) { int id = sceKernelCreateCallback("Exit", exit_cb, NULL); (void)args; (void)argp; sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }
static void setup_callbacks(void) { int t = sceKernelCreateThread("cb", cb_thread, 0x11, 0xFA0, 0, 0); if (t >= 0) sceKernelStartThread(t, 0, 0); }

enum { ST_TITLE, ST_LEAGUE, ST_CLUB, ST_HOME, ST_TABLE, ST_SQUAD, ST_RESULTS };
static char base[256], msg[96];
static Game G;
static int state = ST_TITLE, sel = 0, scroll = 0, league = 0, have_game = 0, have_save = 0;

static void path(char *out, const char *name) { snprintf(out, 300, "%s%s", base, name); }
static int file_exists(const char *name) { char p[300]; FILE *f; path(p, name); f = fopen(p, "rb"); if (f) fclose(f); return f != NULL; }

static void do_import(void) {
  char p[300]; FILE *f; long n; char *buf; int ok, bad = 0;
  path(p, "pemain.csv");
  f = fopen(p, "rb");
  if (!f) f = fopen("disc0:/PSP_GAME/USRDIR/pemain.csv", "rb");
  if (!f) { snprintf(msg, sizeof msg, "pemain.csv tidak ditemukan; memakai pemain kosong"); return; }
  fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
  if (n <= 0 || n > 600000) { fclose(f); snprintf(msg, sizeof msg, "pemain.csv kosong atau terlalu besar"); return; }
  buf = (char *)malloc((size_t)n + 1);
  if (!buf) { fclose(f); snprintf(msg, sizeof msg, "memori tidak cukup"); return; }
  n = (long)fread(buf, 1, (size_t)n, f); buf[n] = 0; fclose(f);
  ok = g_import(&G, buf, &bad); free(buf);
  snprintf(msg, sizeof msg, "Impor: %d pemain masuk, %d baris dilewati", ok, bad);
}

static void header(const char *t) { pspDebugScreenClear(); pspDebugScreenSetXY(0, 0); COL(CYAN); P(" BOS BOLA  -  %s\n", t); COL(GREY); P("--------------------------------------------------------------------\n"); COL(WHITE); }
static void footer(const char *keys) { pspDebugScreenSetXY(0, 32); COL(GREY); P("%s", keys); pspDebugScreenSetXY(0, 33); COL(YELLOW); P("%.66s", msg); COL(WHITE); }

static void draw_title(void) {
  static const char *it[3] = { "Lanjutkan", "Permainan baru", "Cara impor pemain" };
  int i;
  header("MENU UTAMA");
  P("\n   Manajer sepak bola: Liga Inggris dan Liga Spanyol\n\n");
  for (i = 0; i < 3; i++) { if (i == 0 && !have_save) COL(GREY); else COL(i == sel ? YELLOW : WHITE); P("   %c %s\n", i == sel ? '>' : ' ', it[i]); }
  COL(GREY);
  P("\n   Pemain diisi dari file pemain.csv di folder game:\n   nama,posisi,rating,tahun lahir,klub,negara\n   Tanpa file itu, semua slot diisi pemain \"(kosong)\".\n");
  footer("Atas/Bawah: pilih   X: oke   HOME: keluar");
}
static void draw_league(void) {
  int i; header("PILIH LIGA");
  P("\n"); for (i = 0; i < 2; i++) { COL(i == sel ? YELLOW : WHITE); P("   %c %s\n", i == sel ? '>' : ' ', g_league_name(i)); }
  footer("Atas/Bawah: pilih   X: oke   O: kembali");
}
static void draw_club(void) {
  int i; header("PILIH KLUB");
  for (i = 0; i < NCL; i++) { COL(i == sel ? YELLOW : WHITE); P(" %c %-22s %d\n", i == sel ? '>' : ' ', g_club_name(league, i), g_club_rating(league, i)); }
  footer("Atas/Bawah: pilih   X: latih klub ini   O: kembali");
}
static void draw_home(void) {
  static const char *it[6] = { "Mainkan pekan", "Klasemen", "Skuad", "Hasil pekan lalu", "Impor ulang pemain.csv", "Simpan dan menu utama" };
  int i, idx[NCL], pos = 0; char buf[40];
  header(G.c[G.me].name);
  g_table(&G, idx); for (i = 0; i < NCL; i++) if (idx[i] == G.me) pos = i + 1;
  P("\n   Musim %d   Pekan %d/%d   Peringkat %d   Poin %d\n\n", G.season, G.week, NWK, pos, G.c[G.me].pts);
  if (!g_finished(&G)) { int m; for (m = 0; m < NCL / 2; m++) if (G.fix[G.week][m][0] == G.me || G.fix[G.week][m][1] == G.me) { P("   Laga berikut: %s vs %s\n\n", g_club_name(league, G.fix[G.week][m][0]), g_club_name(league, G.fix[G.week][m][1])); } }
  else { COL(GREEN); P("   MUSIM SELESAI. Juara: %s\n\n", G.c[idx[0]].name); COL(WHITE); }
  for (i = 0; i < 6; i++) { snprintf(buf, sizeof buf, "%s", i == 0 && g_finished(&G) ? "Mulai musim baru" : it[i]); COL(i == sel ? YELLOW : WHITE); P("   %c %s\n", i == sel ? '>' : ' ', buf); }
  footer("Atas/Bawah: pilih   X: oke");
}
static void draw_table(void) {
  int i, idx[NCL]; header("KLASEMEN");
  COL(GREY); P("  #  Klub                  M  M  S  K  GM  GK   P\n"); g_table(&G, idx);
  for (i = 0; i < NCL; i++) { const Club *c = &G.c[idx[i]]; COL(idx[i] == G.me ? YELLOW : i < 4 ? GREEN : i >= NCL - 3 ? RED : WHITE);
    P(" %2d  %-20.20s %2d %2d %2d %2d %3d %3d %3d\n", i + 1, c->name, c->pl, c->w, c->d, c->l, c->gf, c->ga, c->pts); }
  footer("O: kembali");
}
static void draw_squad(void) {
  const Club *c = &G.c[G.me]; int xi[11], nx = g_xi(c, xi), i, r = 0; header("SKUAD");
  COL(GREY); P("    Pos  Nama                        Rtg Umur Gol   (* = susunan utama)\n");
  for (i = scroll; i < c->n && r < 26; i++, r++) { int k, in = 0; for (k = 0; k < nx; k++) if (xi[k] == i) in = 1;
    COL(c->p[i].gen ? GREY : in ? YELLOW : WHITE);
    P("  %c %-3s  %-26.26s %3d  %3d %3d\n", in ? '*' : ' ', c->p[i].det, c->p[i].name, c->p[i].ovr, G.season - c->p[i].born, c->p[i].goals); }
  footer("Atas/Bawah: gulir   O: kembali");
}
static void draw_results(void) {
  int m; header("HASIL PEKAN LALU");
  if (G.lastweek < 0) { P("\n   Belum ada pertandingan.\n"); }
  else { P("\n   Pekan %d\n\n", G.lastweek + 1);
    for (m = 0; m < NCL / 2; m++) { const Res *r = &G.last[m]; COL(r->h == G.me || r->a == G.me ? YELLOW : WHITE);
      P("   %-20.20s %d - %d  %-20.20s\n", G.c[r->h].name, r->hg, r->ag, G.c[r->a].name); } }
  footer("O: kembali");
}

static void goto_state(int s) { state = s; sel = 0; scroll = 0; msg[0] = 0; }

static void do_save(void) {
  char p[300]; int ok;
  path(p, "save.dat"); ok = g_save(&G, p);
  if (ok) have_save = 1;
  snprintf(msg, sizeof msg, ok ? "Tersimpan." : "Gagal menyimpan.");
}

static void on_press(unsigned b) {
  int up = b & PSP_CTRL_UP, dn = b & PSP_CTRL_DOWN, ok = b & PSP_CTRL_CROSS, back = b & PSP_CTRL_CIRCLE;
  switch (state) {
  case ST_TITLE:
    if (up && sel > 0) sel--;
    if (dn && sel < 2) sel++;
    if (ok) {
      if (sel == 0 && have_save) { char p[300]; path(p, "save.dat"); if (g_load(&G, p)) { league = G.league; have_game = 1; goto_state(ST_HOME); } else snprintf(msg, sizeof msg, "Simpanan rusak."); }
      else if (sel == 1) goto_state(ST_LEAGUE);
      else if (sel == 2) { snprintf(msg, sizeof msg, "Taruh pemain.csv di folder yang sama dengan EBOOT.PBP"); }
    }
    break;
  case ST_LEAGUE:
    if (up && sel > 0) sel--;
    if (dn && sel < 1) sel++;
    if (ok) { league = sel; goto_state(ST_CLUB); }
    if (back) goto_state(ST_TITLE);
    break;
  case ST_CLUB:
    if (up && sel > 0) sel--;
    if (dn && sel < NCL - 1) sel++;
    if (ok) { g_new(&G, league, sel, (unsigned)sceKernelGetSystemTimeLow() | 1u); have_game = 1; do_import(); { char keep[96]; strcpy(keep, msg); state = ST_HOME; sel = 0; strcpy(msg, keep); } }
    if (back) goto_state(ST_LEAGUE);
    break;
  case ST_HOME:
    if (up && sel > 0) sel--;
    if (dn && sel < 5) sel++;
    if (ok) {
      if (sel == 0) { if (g_finished(&G)) { g_next_season(&G); snprintf(msg, sizeof msg, "Musim %d dimulai.", G.season); } else { g_play_week(&G); snprintf(msg, sizeof msg, "Pekan %d dimainkan.", G.lastweek + 1); } }
      else if (sel == 1) goto_state(ST_TABLE);
      else if (sel == 2) goto_state(ST_SQUAD);
      else if (sel == 3) goto_state(ST_RESULTS);
      else if (sel == 4) do_import();
      else if (sel == 5) { do_save(); { char keep[96]; strcpy(keep, msg); goto_state(ST_TITLE); strcpy(msg, keep); } }
    }
    break;
  case ST_SQUAD:
    if (up && scroll > 0) scroll--;
    if (dn && scroll < G.c[G.me].n - 1) scroll++;
    if (back) { state = ST_HOME; sel = 2; msg[0] = 0; }
    break;
  case ST_TABLE: if (back) { state = ST_HOME; sel = 1; msg[0] = 0; } break;
  case ST_RESULTS: if (back) { state = ST_HOME; sel = 3; msg[0] = 0; } break;
  }
}

int main(int argc, char **argv) {
  SceCtrlData pad; unsigned prev = 0; int dirty = 1, hold = 0; char *s;
  setup_callbacks();
  pspDebugScreenInit();
  sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
  /* Dari ISO/UMD (disc0:) folder game hanya-baca, jadi simpanan dan pemain.csv ada di memory stick. */
  if (argc > 0 && argv[0] && strncmp(argv[0], "disc0:", 6) != 0 && (s = strrchr(argv[0], '/')) != NULL) { size_t n = (size_t)(s - argv[0]) + 1; if (n > 250) n = 250; memcpy(base, argv[0], n); base[n] = 0; }
  else { strcpy(base, "ms0:/PSP/GAME/BosBola/"); sceIoMkdir("ms0:/PSP/GAME", 0777); sceIoMkdir(base, 0777); }
  have_save = file_exists("save.dat");
  for (;;) {
    unsigned now, press;
    sceCtrlReadBufferPositive(&pad, 1);
    now = pad.Buttons; press = now & ~prev;
    if (now & (PSP_CTRL_UP | PSP_CTRL_DOWN)) { if (++hold > 20 && (hold % 3) == 0) press |= now & (PSP_CTRL_UP | PSP_CTRL_DOWN); } else hold = 0;
    if (press) { on_press(press); dirty = 1; }
    prev = now;
    if (dirty) {
      switch (state) { case ST_TITLE: draw_title(); break; case ST_LEAGUE: draw_league(); break; case ST_CLUB: draw_club(); break;
        case ST_HOME: draw_home(); break; case ST_TABLE: draw_table(); break; case ST_SQUAD: draw_squad(); break; default: draw_results(); }
      dirty = 0;
    }
    sceDisplayWaitVblankStart();
  }
  (void)have_game;
  return 0;
}
