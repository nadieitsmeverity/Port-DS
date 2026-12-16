// Super Momos Crushers - port DS (libnds)
// Pantalla de inicio, seleccion de personaje, 3 escenarios y peleas (J1 vs CPU).
// Controles: D-pad mover | A atacar | X smash | B especial | Y saltar | L/R escudo
#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "anims.h"
#include "assets.h"

#define FX(v) ((int)((v) * 256))
#define PXL(v) ((v) >> 8)
#define NCH 5
#define MAXP 16

static const char *CHN[NCH] = {"Amogus", "Toy Chica", "CTM", "La Grasa", "Smurf Cat"};
static const char *STN[3] = {"Bosque", "Colina", "Playa"};
// Descripciones (UpB, SideB, DownB, NeutralB)
static const char *SPN[NCH][4] = {
    {"Trampilla", "Circulo", "Twerk Sus", "Objetos Sospechosos"},
    {"Estatica", "Jumpscare", "Deimos", "Cupcake"},
    {"Inflacion", "Chicle", "Pisoton", "Globo"},
    {"Lanzamiento", "Tilinazo", "Cigarro", "Globo de Texto"},
    {"Hongos", "Hoja", "We Live", "Caracol"}};
// stats: velocidad, salto, peso, ancho/alto hurtbox
static const int SPD[NCH] = {FX(1.5), FX(1.6), FX(1.4), FX(1.2), FX(1.7)};
static const int JMP[NCH] = {FX(5.0), FX(5.2), FX(4.9), FX(4.6), FX(5.3)};
static const int WGT[NCH] = {95, 85, 100, 125, 80};
static const int HBW[NCH] = {16, 16, 18, 20, 16};
static const int HBH[NCH] = {24, 34, 30, 28, 26};

typedef struct { int x, y, w, soft; } Plat;
static const Plat PL[3] = {{40, 136, 176, 0}, {52, 96, 56, 1}, {148, 96, 56, 1}};

enum { S_IDLE, S_ATK, S_SP, S_HURT, S_SHIELD, S_DEAD, S_TRAP, S_FREEZE };
enum { MV_JAB, MV_FTILT, MV_UTILT, MV_DTILT, MV_FAIR, MV_UAIR, MV_DAIR, MV_SF, MV_SU, MV_SD, MV_DASH, MV_COUNT };
typedef struct { u8 start, active, total, anim; s8 dmg; u8 bkb, kbg; s16 ang; s16 hx, hy; u8 hw, hh; } Mv;
static const Mv MV[MV_COUNT] = {
    /*JAB  */ {3, 3, 14, A_JAB, 3, 12, 10, 25, 6, -20, 18, 10},
    /*FTILT*/ {6, 4, 22, A_FTILT, 7, 25, 35, 35, 6, -22, 24, 12},
    /*UTILT*/ {5, 4, 20, A_UTILT, 6, 25, 35, 90, -10, -46, 22, 20},
    /*DTILT*/ {5, 3, 18, A_DTILT, 5, 20, 25, 70, 6, -8, 28, 8},
    /*FAIR */ {5, 6, 24, A_FAIR, 8, 28, 40, 40, 6, -26, 26, 16},
    /*UAIR */ {5, 5, 22, A_UAIR, 7, 28, 40, 90, -12, -46, 24, 16},
    /*DAIR */ {7, 5, 26, A_DAIR, 8, 25, 45, 270, -10, 0, 20, 14},
    /*SF   */ {12, 4, 38, A_FTILT, 13, 40, 85, 38, 6, -24, 28, 16},
    /*SU   */ {12, 4, 36, A_UTILT, 12, 40, 85, 90, -12, -50, 24, 22},
    /*SD   */ {12, 4, 36, A_DTILT, 12, 40, 80, 35, -26, -10, 52, 10},
    /*DASH */ {0, 255, 255, A_SIDEB, 10, 35, 55, 40, 0, -28, 26, 24}};

enum { K_NORM, K_BOUNCE, K_BALLOON, K_SMOKE, K_FREEZE, K_ZONE };
typedef struct {
    int on, owner, x, y, vx, vy, w, h, dmg, bkb, kbg, ang, life, kind, pal, grav, bounces;
} Pr;

typedef struct {
    int ch, x, y, vx, vy, face;
    int dmg, stocks;
    int st, t, mv, sp;
    int ground, airJ, usedUp, drop;
    int stun, invuln, lag, rehit, hitDone;
    int reflect, buff, buffCool, trap, dotT, dotDmg;
    int a, b, c, gmul, nograv, hide, ghost;
    int cool[4];
    int respawn, lastFrame, cpu, aiT;
    u32 aiHeld, aiDown;
} F;

static F pl[2];
static Pr pr[MAXP];
static int stage = 0, frameCnt = 0, paused = 0, winner = -1;
static PrintConsole conTop, conBot;
static int bgMain, bgSub;
static u16 *gfxP[2], *gfxBall;
static int musCh = -1;
enum { ST_TITLE, ST_SELECT, ST_STAGE, ST_DIFF, ST_FIGHT, ST_RESULT };
static int state = ST_TITLE;
static int selCh = 0, selStage = 0, p2ch = 1, diff = 1;
static const char *DFN[3] = {"Facil", "Normal", "Dificil"};
// parametros de la IA por dificultad: retraso de reaccion, % ataque, % especial a distancia, % escudo, % recuperacion
static const int AI_DELAY[3] = {16, 6, 1};
static const int AI_ATK[3] = {45, 70, 95};
static const int AI_SPC[3] = {4, 12, 22};
static const int AI_SHD[3] = {0, 10, 55};
static const int AI_REC[3] = {55, 90, 100};

// ---------------------------------------------------------------- audio
static void music(int which) {
    if (musCh >= 0) soundKill(musCh);
    if (which == 0) musCh = soundPlaySample(mus_menu_bin, SoundFormat_8Bit, mus_menu_bin_size, 11025, 90, 64, true, 0);
    else musCh = soundPlaySample(mus_battle_bin, SoundFormat_8Bit, mus_battle_bin_size, 11025, 90, 64, true, 0);
}
static void sfx(int ch, int n) {
    soundPlaySample(SFX[ch][n].d, SoundFormat_8Bit, SFX[ch][n].n, 11025, 120, 64, false, 0);
}

// ---------------------------------------------------------------- graficos
static void putpx(u16 *vram, int x, int y, int c) {
    int i = y * 128 + (x >> 1);
    u16 v = vram[i];
    if (x & 1) v = (v & 0x00FF) | (c << 8); else v = (v & 0xFF00) | c;
    vram[i] = v;
}
static void rect_outline(u16 *vram, int x, int y, int w, int h, int c) {
    for (int i = 0; i < w; i++) { putpx(vram, x + i, y, c); putpx(vram, x + i, y + h - 1, c); putpx(vram, x + i, y + 1, c); putpx(vram, x + i, y + h - 2, c); }
    for (int j = 0; j < h; j++) { putpx(vram, x, y + j, c); putpx(vram, x + w - 1, y + j, c); putpx(vram, x + 1, y + j, c); putpx(vram, x + w - 2, y + j, c); }
}
static void load_bg(int main, const u8 *g, const u8 *p) {
    int id = main ? bgMain : bgSub;
    dmaCopy(g, bgGetGfxPtr(id), 256 * 192);
    u16 *pal = main ? BG_PALETTE : BG_PALETTE_SUB;
    dmaCopy(p, pal, 512);
    pal[255] = RGB15(31, 31, 31);
    pal[201] = RGB15(3, 2, 6);
    pal[202] = RGB15(31, 28, 0);
}
static void init_ball(void) {
    // circulo 16x16 4bpp (1 = relleno, 2 = borde)
    u8 *g = (u8 *)gfxBall;
    u8 buf[128];
    memset(buf, 0, sizeof(buf));
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            int dx = x * 2 - 15, dy = y * 2 - 15, d = dx * dx + dy * dy;
            int c = 0;
            if (d <= 14 * 14) c = 1;
            if (d <= 15 * 15 && d > 12 * 12) c = 2;
            int tile = (y / 8) * 2 + (x / 8);
            int idx = tile * 32 + (y % 8) * 4 + (x % 8) / 2;
            if (x & 1) buf[idx] |= c << 4; else buf[idx] |= c;
        }
    dmaCopy(buf, g, 128);
}
static void set_pals(void) {
    dmaCopy(CHAR_PAL[pl[0].ch], &SPRITE_PALETTE[0], 32);
    dmaCopy(CHAR_PAL[pl[1].ch], &SPRITE_PALETTE[16], 32);
    SPRITE_PALETTE[32 + 1] = RGB15(31, 24, 4); SPRITE_PALETTE[32 + 2] = RGB15(20, 8, 0);   // naranja
    SPRITE_PALETTE[48 + 1] = RGB15(10, 28, 8); SPRITE_PALETTE[48 + 2] = RGB15(2, 12, 2);   // verde
    SPRITE_PALETTE[64 + 1] = RGB15(31, 14, 24); SPRITE_PALETTE[64 + 2] = RGB15(18, 2, 10); // rosa
    SPRITE_PALETTE[80 + 1] = RGB15(18, 26, 31); SPRITE_PALETTE[80 + 2] = RGB15(4, 10, 24); // azul
}

// ---------------------------------------------------------------- fisica / combate
static void spawn_ko_text(const char *s) { consoleSelect(&conTop); consoleClear(); iprintf("\x1b[10;10H%s", s); }

static Pr *spawn(int owner, int x, int y, int vx, int vy, int w, int h, int dmg, int bkb, int kbg, int ang, int life, int kind, int pal, int grav) {
    for (int i = 0; i < MAXP; i++)
        if (!pr[i].on) {
            Pr *p = &pr[i];
            p->on = 1; p->owner = owner; p->x = x; p->y = y; p->vx = vx; p->vy = vy; p->w = w; p->h = h;
            p->dmg = dmg; p->bkb = bkb; p->kbg = kbg; p->ang = ang; p->life = life; p->kind = kind; p->pal = pal; p->grav = grav; p->bounces = 0;
            return p;
        }
    return NULL;
}
static int overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
    return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}
static void hurtbox(F *f, int *x, int *y, int *w, int *h) {
    *w = HBW[f->ch]; *h = HBH[f->ch];
    *x = PXL(f->x) - *w / 2; *y = PXL(f->y) - *h;
}
static void lose_stock(F *f, int idx) {
    f->stocks--;
    f->st = S_DEAD; f->t = 0; f->vx = f->vy = 0; f->hide = 1; f->dmg = 0;
    f->reflect = f->buff = f->trap = f->dotT = 0; f->ghost = 0;
    sfx(f->ch, 1);
    (void)idx;
}
static void knock(F *tgt, int kb, int ang, int dir) {
    kb = kb * 100 / WGT[tgt->ch];
    int v = kb * 256 / 10;
    tgt->vx = (cosLerp(degreesToAngle(ang)) * v / 4096) * dir;
    tgt->vy = -(sinLerp(degreesToAngle(ang)) * v / 4096);
    tgt->stun = 6 + kb / 6; if (tgt->stun > 42) tgt->stun = 42;
    tgt->st = S_HURT; tgt->t = 0; tgt->ground = 0; tgt->lag = 0;
}
// devuelve 1 si el golpe conecta
static int apply_hit(F *att, F *tgt, int dmg, int bkb, int kbg, int ang, int dir) {
    if (tgt->invuln > 0 || tgt->st == S_DEAD || tgt->hide == 1 || tgt->ghost) return 0;
    if (tgt->st == S_SHIELD) return 1;
    if (att && att->buff > 0) dmg = dmg * 5 / 4;
    tgt->dmg += dmg;
    int kb = bkb + (tgt->dmg * kbg) / 64;
    knock(tgt, kb, ang, dir);
    sfx(tgt->ch, 1);
    return 1;
}
static void hit_rect(F *a, F *o, int bx, int by, int bw, int bh, int dmg, int bkb, int kbg, int ang, int dir) {
    int hx, hy, hw, hh;
    hurtbox(o, &hx, &hy, &hw, &hh);
    if (overlap(bx, by, bw, bh, hx, hy, hw, hh)) apply_hit(a, o, dmg, bkb, kbg, ang, dir);
}
static void do_mv_hit(F *f, F *o, const Mv *m) {
    int px = PXL(f->x), py = PXL(f->y);
    int bx = f->face > 0 ? px + m->hx : px - m->hx - m->hw;
    int by = py + m->hy;
    int hx, hy, hw, hh;
    hurtbox(o, &hx, &hy, &hw, &hh);
    if (!f->hitDone && overlap(bx, by, m->hw, m->hh, hx, hy, hw, hh)) {
        if (apply_hit(f, o, m->dmg, m->bkb, m->kbg, m->ang, f->face)) f->hitDone = 1;
    }
}

// ---------------------------------------------------------------- especiales
static void sp_start(F *f, int sp) {
    f->st = S_SP; f->sp = sp; f->t = 0; f->a = f->b = f->c = 0; f->hitDone = 0; f->rehit = 0;
    f->cool[sp] = 25;
    f->lag = 0;
    if (sp == 0) f->usedUp = 1;
    sfx(f->ch, 2 + sp);
}
static void end_sp(F *f) { f->st = S_IDLE; f->t = 0; f->ghost = 0; f->hide = 0; f->lag = 0; }

static void sp_update(F *f, F *o, u32 held) {
    int ch = f->ch, sp = f->sp, t = f->t;
    int px = PXL(f->x), py = PXL(f->y), dir = f->face;
    switch (ch * 4 + sp) {
    // ---------------- Amogus
    case 0: // Trampilla: se esconde y reaparece mas arriba
        f->nograv = 1; f->vx = f->vy = 0;
        if (t == 10) { f->hide = 1; f->ghost = 1; }
        if (t == 18) { f->y -= FX(64); f->hide = 0; f->ghost = 0; f->vy = -FX(1.5); }
        if (t >= 26) end_sp(f);
        break;
    case 1: // Circulo: mantener B para cargar, soltar para dañar
        f->vx = 0;
        if (f->a == 0) {
            if ((held & KEY_B) && f->c < 90) f->c++;
            else if (t >= 8) { f->a = 1; f->b = t;
                spawn(f - pl, px + dir * 42, py - 18, 0, 0, 44, 44, 4 + f->c / 12, 25, 40, 45, 6, K_ZONE, 2, 0); }
        } else if (t >= f->b + 14) end_sp(f);
        break;
    case 2: // Twerk Sus: mantener B para dañar alrededor
        f->vx = 0;
        if (((held & KEY_B) && t < 180) || t < 10) {
            if (t % 12 == 6) hit_rect(f, o, px - 24, py - 28, 48, 28, 2, 14, 5, 80, dir);
        } else end_sp(f);
        break;
    case 3: // Objetos Sospechosos: proyectil aleatorio
        if (t == 8) {
            int r = rand() % 3;
            if (r == 0) spawn(f - pl, px + dir * 14, py - 18, dir * FX(5), 0, 12, 10, 4, 18, 20, 20, 60, K_NORM, 2, 0);
            else if (r == 1) spawn(f - pl, px + dir * 14, py - 22, dir * FX(3), -FX(3), 14, 14, 8, 28, 30, 45, 90, K_NORM, 4, FX(0.2));
            else spawn(f - pl, px + dir * 14, py - 20, dir * FX(2), 0, 16, 16, 10, 35, 55, 35, 80, K_NORM, 3, 0);
        }
        if (t >= 22) end_sp(f);
        break;
    // ---------------- Toy Chica
    case 4: // Estatica: teletransporte hacia arriba
        f->nograv = 1; f->vx = f->vy = 0;
        f->hide = (t / 2) & 1;
        if (t == 12) { f->y -= FX(58); f->ghost = 0; }
        if (t < 12) f->ghost = 1;
        if (t >= 20) { f->hide = 0; end_sp(f); f->vy = -FX(1); }
        break;
    case 5: // Jumpscare: embestida
        if (t < 6) { f->vx = 0; f->nograv = 1; f->vy = 0; }
        else if (t < 24) { f->vx = dir * FX(5.5); f->nograv = 1; f->vy = 0; do_mv_hit(f, o, &MV[MV_DASH]); }
        else if (t >= 34) end_sp(f); else f->vx = f->vx * 3 / 4;
        break;
    case 6: // Deimos: refleja proyectiles
        f->vx = 0; f->reflect = (t < 45);
        if (t >= 55) { f->reflect = 0; end_sp(f); }
        break;
    case 7: // Cupcake (Carl): proyectil que muerde
        if (t == 10) spawn(f - pl, px + dir * 14, py - 16, dir * FX(2.4), 0, 18, 18, 8, 25, 30, 30, 70, K_NORM, 2, 0);
        if (t >= 26) end_sp(f);
        break;
    // ---------------- CTM
    case 8: // Inflacion: vuela un rato con un chicle gigante
        f->gmul = FX(0.2);
        if (held & KEY_LEFT) { f->vx = -FX(1.6); f->face = -1; } else if (held & KEY_RIGHT) { f->vx = FX(1.6); f->face = 1; } else f->vx = f->vx * 9 / 10;
        if (held & (KEY_UP | KEY_Y | KEY_A)) { if (f->vy > -FX(2.2)) f->vy -= FX(0.35); }
        if (t >= 90 || ((held & KEY_DOWN) && t > 10)) end_sp(f);
        break;
    case 9: // Chicle: proyectil
        if (t == 8) spawn(f - pl, px + dir * 14, py - 18, dir * FX(4), 0, 12, 12, 6, 20, 30, 30, 55, K_NORM, 4, 0);
        if (t >= 22) end_sp(f);
        break;
    case 10: // Pisoton: onda rosa que congela
        if (f->a == 0) { f->vx = 0; if (t == 6) { if (f->ground) f->a = 2; else { f->a = 1; f->vy = FX(8); } } }
        if (f->a == 1 && f->ground) f->a = 2;
        if (f->a == 2) {
            spawn(f - pl, px + 10, py - 6, FX(3.5), 0, 20, 10, 4, 5, 0, 60, 34, K_FREEZE, 4, 0);
            spawn(f - pl, px - 10, py - 6, -FX(3.5), 0, 20, 10, 4, 5, 0, 60, 34, K_FREEZE, 4, 0);
            f->a = 3; f->b = t;
        }
        if (f->a == 3 && t >= f->b + 16) end_sp(f);
        if (t > 60) end_sp(f);
        break;
    case 11: // Globo: atrapa y lanza
        if (t == 10) spawn(f - pl, px + dir * 14, py - 20, dir * FX(2.6), 0, 20, 20, 3, 5, 0, 80, 60, K_BALLOON, 4, 0);
        if (t >= 28) end_sp(f);
        break;
    // ---------------- La Grasa
    case 12: // Lanzamiento: sube con mucha fuerza
        if (t == 6) { f->vy = -FX(9.5); f->vx = ((held & KEY_LEFT) ? -FX(2) : (held & KEY_RIGHT) ? FX(2) : 0); }
        if (t >= 6 && t < 20) f->nograv = 1;
        if (t >= 30) end_sp(f);
        break;
    case 13: // Tilinazo: embestida
        if (t < 8) { f->vx = 0; f->nograv = 1; f->vy = 0; }
        else if (t < 28) { f->vx = dir * FX(4.5); f->nograv = 1; f->vy = 0; do_mv_hit(f, o, &MV[MV_DASH]); }
        else if (t >= 38) end_sp(f); else f->vx = f->vx * 3 / 4;
        break;
    case 14: // Cigarro: humo que daña con el tiempo
        f->vx = 0;
        if (t == 10) spawn(f - pl, px + dir * 14, py - 22, dir * FX(2.2), 0, 18, 18, 1, 8, 0, 40, 45, K_SMOKE, 3, 0);
        if (t >= 26) end_sp(f);
        break;
    case 15: // Globo de texto: rebota por las paredes
        if (t == 10) spawn(f - pl, px + dir * 14, py - 24, dir * FX(3.5), -FX(1), 16, 16, 5, 15, 25, 40, 150, K_BOUNCE, 2, FX(0.15));
        if (t >= 24) end_sp(f);
        break;
    // ---------------- Smurf Cat
    case 16: // Hongos: rebota en hongos en el aire
        if (t == 0) f->vy = 0;
        if (t == 8) f->vy = -FX(7.5);
        if (t == 36) f->vy = -FX(6.5);
        if (t >= 8 && t < 14) f->nograv = 1;
        if (t >= 50) end_sp(f);
        break;
    case 17: // Hoja: empuja en el suelo / planea en el aire
        if (f->ground) {
            f->vx = 0;
            if (t >= 8 && t < 22) hit_rect(f, o, dir > 0 ? px + 6 : px - 34, py - 22, 28, 20, 2, 60, 10, 5, dir);
            if (t >= 30) end_sp(f);
        } else {
            f->gmul = FX(0.08); if (f->vy > FX(0.7)) f->vy = FX(0.7);
            f->vx = dir * FX(1.8);
            if (t >= 50) end_sp(f);
        }
        break;
    case 18: // We Live: mejora estadisticas
        f->vx = f->vx * 3 / 4;
        if (t == 8) { f->buff = 360; f->buffCool = 700; }
        if (t >= 22) end_sp(f);
        break;
    case 19: // Caracol: parabola
        if (t == 8) spawn(f - pl, px + dir * 12, py - 22, dir * FX(2.8), -FX(3.8), 14, 14, 8, 30, 35, 45, 100, K_NORM, 3, FX(0.22));
        if (t >= 22) end_sp(f);
        break;
    }
}

// ---------------------------------------------------------------- proyectiles
static void proj_update(void) {
    for (int i = 0; i < MAXP; i++) {
        Pr *p = &pr[i];
        if (!p->on) continue;
        p->life--;
        p->vy += p->grav;
        p->x += p->vx; p->y += p->vy;
        int px = PXL(p->x), py = PXL(p->y);
        if (p->kind == K_BOUNCE) {
            if (px < 4 || px > 252) { p->vx = -p->vx; p->bounces++; }
            if (py >= PL[0].y - 8 && px > PL[0].x && px < PL[0].x + PL[0].w && p->vy > 0) { p->vy = -FX(2.6); p->bounces++; }
            if (p->bounces > 5) p->life = 0;
        }
        if (p->life <= 0 || px < -30 || px > 290 || py < -50 || py > 230) { p->on = 0; continue; }
        // reflejo (Deimos)
        for (int k = 0; k < 2; k++) {
            F *f = &pl[k];
            if (k == p->owner || !f->reflect) continue;
            int hx, hy, hw, hh; hurtbox(f, &hx, &hy, &hw, &hh);
            if (overlap(px - p->w / 2, py - p->h / 2, p->w, p->h, hx - 6, hy, hw + 12, hh)) {
                p->owner = k; p->vx = -p->vx * 5 / 4; p->life += 20; if (p->kind == K_NORM) p->dmg += 2;
            }
        }
        F *t = &pl[1 - p->owner];
        int hx, hy, hw, hh; hurtbox(t, &hx, &hy, &hw, &hh);
        if (overlap(px - p->w / 2, py - p->h / 2, p->w, p->h, hx, hy, hw, hh)) {
            int dir = p->vx > 0 ? 1 : (p->vx < 0 ? -1 : pl[p->owner].face);
            if (t->invuln > 0 || t->hide || t->st == S_DEAD || t->ghost) continue;
            if (p->kind == K_FREEZE) {
                if (t->st != S_SHIELD) { t->dmg += p->dmg; t->st = S_FREEZE; t->t = 0; t->stun = 70; t->vx = 0; sfx(t->ch, 1); }
            } else if (p->kind == K_BALLOON) {
                if (t->st != S_SHIELD) { t->dmg += p->dmg; t->st = S_TRAP; t->t = 0; t->stun = 75; t->vx = 0; t->vy = 0; t->a = dir; sfx(t->ch, 1); }
            } else if (p->kind == K_SMOKE) {
                if (apply_hit(&pl[p->owner], t, p->dmg, p->bkb, p->kbg, p->ang, dir)) { t->dotT = 160; t->dotDmg = 1; }
            } else apply_hit(&pl[p->owner], t, p->dmg, p->bkb, p->kbg, p->ang, dir);
            p->on = 0;
        }
    }
}

// ---------------------------------------------------------------- jugador
static void start_attack(F *f, int mv) {
    f->st = S_ATK; f->mv = mv; f->t = 0; f->hitDone = 0;
}
static void fighter_update(F *f, F *o, u32 held, u32 down) {
    int idx = f - pl;
    f->nograv = 0; f->gmul = 256;
    for (int i = 0; i < 4; i++) if (f->cool[i] > 0) f->cool[i]--;
    if (f->invuln > 0) f->invuln--;
    if (f->buff > 0) f->buff--;
    if (f->buffCool > 0) f->buffCool--;
    if (f->rehit > 0) f->rehit--;
    if (f->dotT > 0) { f->dotT--; if (f->dotT % 20 == 0) f->dmg += f->dotDmg; }
    if (f->drop > 0) f->drop--;
    int spd = SPD[f->ch]; if (f->buff > 0) spd = spd * 5 / 4;
    f->t++;

    switch (f->st) {
    case S_DEAD:
        f->hide = 1; f->vx = f->vy = 0; f->nograv = 1;
        if (f->stocks <= 0) break;
        if (f->t > 80) {
            f->x = FX(128); f->y = FX(-30); f->hide = 0; f->st = S_IDLE; f->invuln = 150; f->airJ = 1; f->face = 1; f->usedUp = 0;
        }
        break;
    case S_HURT:
        if (f->t >= f->stun) { f->st = S_IDLE; f->t = 0; }
        if (f->ground) f->vx = f->vx * 9 / 10;
        break;
    case S_FREEZE:
        f->vx = 0; if (f->t >= f->stun) { f->st = S_IDLE; f->t = 0; }
        break;
    case S_TRAP:
        f->nograv = 1; f->vx = 0; f->vy = -FX(0.4);
        if (f->t >= f->stun) knock(f, 55 + f->dmg / 4, 80, f->a ? f->a : 1);
        break;
    case S_SHIELD:
        f->vx = 0;
        if (!(held & (KEY_L | KEY_R)) || f->t > 180) { f->st = S_IDLE; f->t = 0; f->lag = 6; }
        break;
    case S_ATK: {
        const Mv *m = &MV[f->mv];
        if (f->mv == MV_JAB || f->mv >= MV_SF) { if (f->ground) f->vx = f->vx * 3 / 4; }
        else if (f->ground) f->vx = f->vx * 3 / 4;
        if (f->t >= m->start && f->t < m->start + m->active) do_mv_hit(f, o, m);
        if (f->t >= m->total || (f->mv >= MV_FAIR && f->mv <= MV_DAIR && f->ground && f->t > 3)) {
            f->st = S_IDLE; f->t = 0; if (f->ground && f->mv >= MV_FAIR && f->mv <= MV_DAIR) f->lag = 6;
        }
        break;
    }
    case S_SP:
        sp_update(f, o, held);
        break;
    case S_IDLE: default: {
        if (f->lag > 0) { f->lag--; if (f->ground) f->vx = f->vx * 3 / 4; break; }
        // movimiento
        if (held & KEY_LEFT) { f->face = -1; if (f->ground) f->vx = -spd; else if (f->vx > -spd) f->vx -= FX(0.18); }
        else if (held & KEY_RIGHT) { f->face = 1; if (f->ground) f->vx = spd; else if (f->vx < spd) f->vx += FX(0.18); }
        else if (f->ground) f->vx = f->vx * 4 / 5; else f->vx = f->vx * 62 / 64;
        if (f->vx > spd && !(f->ground == 0)) f->vx = spd;
        // saltar
        if (down & KEY_Y) {
            if (f->ground) { f->vy = -JMP[f->ch]; f->ground = 0; sfx(f->ch, 0); }
            else if (f->airJ > 0) { f->vy = -JMP[f->ch] * 9 / 10; f->airJ--; sfx(f->ch, 0); }
        }
        if ((held & KEY_DOWN) && f->ground && f->y < FX(PL[0].y - 1) ) f->drop = 12;
        // escudo
        if ((held & (KEY_L | KEY_R)) && f->ground) { f->st = S_SHIELD; f->t = 0; break; }
        // ataques
        if (down & (KEY_A | KEY_X)) {
            int smash = (down & KEY_X) && f->ground;
            if (f->ground) {
                if (smash) start_attack(f, (held & KEY_UP) ? MV_SU : (held & KEY_DOWN) ? MV_SD : MV_SF);
                else if (held & KEY_UP) start_attack(f, MV_UTILT);
                else if (held & KEY_DOWN) start_attack(f, MV_DTILT);
                else if (held & (KEY_LEFT | KEY_RIGHT)) start_attack(f, MV_FTILT);
                else start_attack(f, MV_JAB);
            } else {
                if (held & KEY_UP) start_attack(f, MV_UAIR);
                else if (held & KEY_DOWN) start_attack(f, MV_DAIR);
                else start_attack(f, MV_FAIR);
            }
            break;
        }
        if (down & KEY_B) {
            int sp = (held & KEY_UP) ? 0 : (held & KEY_DOWN) ? 2 : (held & (KEY_LEFT | KEY_RIGHT)) ? 1 : 3;
            if (f->cool[sp] > 0) break;
            if (sp == 0 && f->usedUp && !f->ground) break;
            if (f->ch == 4 && sp == 2 && (f->buff > 0 || f->buffCool > 0)) break;
            sp_start(f, sp);
        }
        break;
    }
    }
    // fisica
    int prevY = f->y;
    if (!f->nograv) { f->vy += FX(0.32) * f->gmul / 256; if (f->vy > FX(6.5)) f->vy = FX(6.5); }
    f->x += f->vx; f->y += f->vy;
    f->ground = 0;
    if (f->vy >= 0) {
        for (int i = 0; i < 3; i++) {
            const Plat *p = &PL[i];
            if (p->soft && f->drop > 0) continue;
            int xx = PXL(f->x);
            if (xx >= p->x && xx <= p->x + p->w && prevY <= FX(p->y) && f->y >= FX(p->y)) {
                f->y = FX(p->y); f->vy = 0; f->ground = 1; f->airJ = 1; f->usedUp = 0; break;
            }
        }
    }
    // KO
    int px = PXL(f->x), py = PXL(f->y);
    if (f->st != S_DEAD && (px < -50 || px > 306 || py < -70 || py > 240)) lose_stock(f, idx);
}

// ---------------------------------------------------------------- CPU
static void ai(F *me, F *en, u32 *held, u32 *down) {
    u32 h = 0, d = 0;
    int mx = PXL(me->x), my = PXL(me->y), ex = PXL(en->x), ey = PXL(en->y);
    int dx = ex - mx;
    if (me->st == S_DEAD) { *held = 0; *down = 0; return; }
    if (mx < 40 || mx > 216 || my > 150) {
        // recuperacion: volver al centro
        h |= (mx < 128) ? KEY_RIGHT : KEY_LEFT;
        if (rand() % 100 < AI_REC[diff]) {
            if (!me->ground && me->vy > 0 && (frameCnt % 10) == 0) d |= KEY_Y;
            if (my > 150 && me->airJ == 0 && !me->usedUp && me->st == S_IDLE) { h |= KEY_UP; d |= KEY_B; }
        }
    } else {
        if (me->aiT > 0) { me->aiT--; h = me->aiHeld; d = 0; }
        else {
            me->aiHeld = 0;
            int want = (abs(dx) > 20) ? (dx > 0 ? 1 : -1) : 0;
            // no caminar hacia el vacio
            if (me->ground && ((want < 0 && mx < 56) || (want > 0 && mx > 200))) want = 0;
            if (want) me->aiHeld |= (want > 0 ? KEY_RIGHT : KEY_LEFT);
            h = me->aiHeld;
            int r = rand() % 100;
            int inward = (mx < 128) ? KEY_RIGHT : KEY_LEFT;
            int close = abs(dx) <= 32 && abs(ey - my) < 30;
            if (close && en->st == S_ATK && me->ground && rand() % 100 < AI_SHD[diff]) {
                h = KEY_L; me->aiT = 10 + rand() % 10; me->aiHeld = KEY_L;   // escudo
            } else if (close) {
                if (r < AI_ATK[diff]) {
                    int k = rand() % 100;
                    if (k < 55) d |= KEY_A; else if (k < 75) d |= KEY_X; else d |= KEY_B;
                    if (diff == 2 && (rand() % 3) == 0) h |= (dx > 0 ? KEY_RIGHT : KEY_LEFT);
                }
                me->aiT = AI_DELAY[diff] + 6 + rand() % 8;
            } else if (abs(dx) > 70 && r < AI_SPC[diff]) { d |= KEY_B; h = 0; me->aiT = 20; }
            else if (ey < my - 24 && r < 10 + diff * 15) { d |= KEY_Y; }
            if (me->ground && r > 96 - diff * 2) d |= KEY_Y;
            if ((d & KEY_B) && (h & (KEY_LEFT | KEY_RIGHT)) == 0 && (mx < 70 || mx > 186)) h |= inward;
            if (me->aiT == 0) me->aiT = AI_DELAY[diff] + 2 + rand() % 4;
        }
    }
    *held = h; *down = d;
}

// ---------------------------------------------------------------- render
static void draw_fighter(int i) {
    F *f = &pl[i];
    int slot = A_STAND;
    int hide = f->hide;
    if (f->st == S_DEAD) hide = 1;
    const AnimInfo *ai_;
    int frame = 0;
    switch (f->st) {
    case S_HURT: case S_FREEZE: case S_TRAP: slot = A_HURT; break;
    case S_ATK: slot = MV[f->mv].anim; break;
    case S_SP: slot = (f->sp == 0) ? A_UPB : (f->sp == 1) ? A_SIDEB : (f->sp == 2) ? A_DOWNB : A_NEUTRALB; break;
    case S_SHIELD: slot = A_STAND; break;
    default:
        if (!f->ground) slot = (f->vy < FX(0.5)) ? A_JUMP : A_FALL;
        else slot = (abs(f->vx) > FX(0.3)) ? A_RUN : A_STAND;
    }
    ai_ = &ANIMS[f->ch][slot];
    if (f->st == S_ATK) { int tot = MV[f->mv].total; if (tot > 60) tot = 40; frame = f->t * ai_->count / tot; if (frame >= ai_->count) frame = ai_->count - 1; }
    else if (f->st == S_SP) { int span = 24; frame = f->t * ai_->count / span; if (frame >= ai_->count) frame = ai_->count - 1; }
    else frame = (frameCnt / ai_->ticks) % ai_->count;
    int fi = ai_->first + frame;
    if (fi != f->lastFrame || (frameCnt % 120) == 0) {
        dmaCopy(CHAR_FRAMES[f->ch] + fi * 2048, gfxP[i], 2048);
        f->lastFrame = fi;
    }
    int blink = (f->invuln > 0 && (frameCnt & 4)) ? 1 : 0;
    oamSet(&oamMain, i, PXL(f->x) - 32, PXL(f->y) - 52, 0, i, SpriteSize_64x64, SpriteColorFormat_16Color,
           gfxP[i], -1, false, hide || blink, f->face < 0, false, false);
}
static void draw_projs(void) {
    for (int i = 0; i < MAXP; i++) {
        Pr *p = &pr[i];
        int id = 2 + i;
        if (!p->on) { oamSet(&oamMain, id, 0, 0, 0, 2, SpriteSize_16x16, SpriteColorFormat_16Color, gfxBall, -1, false, true, false, false, false); continue; }
        oamSet(&oamMain, id, PXL(p->x) - 8, PXL(p->y) - 8, 0, p->pal, SpriteSize_16x16, SpriteColorFormat_16Color, gfxBall, -1, false, false, false, false, false);
    }
}
static void hud(void) {
    consoleSelect(&conBot);
    iprintf("\x1b[2J");
    for (int i = 0; i < 2; i++) {
        F *f = &pl[i];
        if (i == 0) iprintf("\x1b[%d;1HJ1 %s", 2 + i * 6, CHN[f->ch]); else iprintf("\x1b[%d;1HCPU (%s) %s", 2 + i * 6, DFN[diff], CHN[f->ch]);
        iprintf("\x1b[%d;1H  Dano: %3d%%   Vidas: %d", 3 + i * 6, f->dmg, f->stocks);
        if (f->buff > 0) iprintf("\x1b[%d;1H  [We Live activo]", 4 + i * 6);
        if (f->dotT > 0) iprintf("\x1b[%d;1H  [Quemando]", 4 + i * 6);
    }
    iprintf("\x1b[15;1HA atacar X smash B especial");
    iprintf("\x1b[16;1HY saltar L/R escudo START pausa");
}

// ---------------------------------------------------------------- estados
static void setup_fight(void) {
    memset(pr, 0, sizeof(pr));
    for (int i = 0; i < 2; i++) {
        F *f = &pl[i];
        int ch = (i == 0) ? selCh : p2ch;
        memset(f, 0, sizeof(F));
        f->ch = ch; f->stocks = 3; f->face = i == 0 ? 1 : -1; f->x = FX(i == 0 ? 80 : 176); f->y = FX(40); f->airJ = 1;
        f->cpu = i; f->lastFrame = -1; f->gmul = 256;
    }
    set_pals();
    load_bg(1, STAGE_GFX[stage], STAGE_PAL[stage]);
    bgHide(bgSub);
    consoleSelect(&conTop); consoleClear();
    music(1);
    winner = -1; paused = 0;
    hud();
}
static void show_title(void) {
    state = ST_TITLE;
    for (int i = 0; i < 20; i++) oamSet(&oamMain, i, 0, 0, 0, 0, SpriteSize_16x16, SpriteColorFormat_16Color, gfxBall, -1, false, true, false, false, false);
    load_bg(1, bg_title_bin, bg_title_pal_bin);
    bgHide(bgSub);
    consoleSelect(&conTop); consoleClear();
    consoleSelect(&conBot); consoleClear();
    iprintf("\x1b[8;4HSUPER MOMOS CRUSHERS");
    iprintf("\x1b[12;7HPulsa START o A");
    iprintf("\x1b[20;2HPort de peleas para Nintendo DS");
    music(0);
}
static const int ICX[5] = {24, 104, 184, 64, 144}, ICY[5] = {40, 40, 40, 112, 112};
static void sel_draw_cursor(int old, int cur) {
    u16 *v = (u16 *)bgGetGfxPtr(bgSub);
    rect_outline(v, ICX[old] - 7, ICY[old] - 7, 66, 66, 201);
    rect_outline(v, ICX[cur] - 7, ICY[cur] - 7, 66, 66, 202);
}
static void sel_info(void) {
    consoleSelect(&conTop); consoleClear();
    iprintf("\x1b[1;1H== %s ==", CHN[selCh]);
    for (int i = 0; i < 4; i++) {
        const char *lab[4] = {"Arriba+B", "Lado+B", "Abajo+B", "B"};
        iprintf("\x1b[%d;1H%s: %s", 4 + i * 2, lab[i], SPN[selCh][i]);
    }
    // sprite de vista previa
    dmaCopy(CHAR_FRAMES[selCh] + ANIMS[selCh][A_STAND].first * 2048, gfxP[0], 2048);
    dmaCopy(CHAR_PAL[selCh], &SPRITE_PALETTE[0], 32);
    oamSet(&oamMain, 0, 96, 110, 0, 0, SpriteSize_64x64, SpriteColorFormat_16Color, gfxP[0], -1, false, false, false, false, false);
}
static void show_select(void) {
    state = ST_SELECT;
    load_bg(0, bg_select_bin, bg_select_pal_bin);
    bgShow(bgSub);
    load_bg(1, bg_title_bin, bg_title_pal_bin);
    for (int i = 1; i < 20; i++) oamSet(&oamMain, i, 0, 0, 0, 0, SpriteSize_16x16, SpriteColorFormat_16Color, gfxBall, -1, false, true, false, false, false);
    consoleSelect(&conBot); consoleClear();
    sel_draw_cursor(selCh, selCh);
    sel_info();
    music(0);
}
static void show_stage(void) {
    state = ST_STAGE;
    load_bg(0, bg_stagesel_bin, bg_stagesel_pal_bin);
    bgShow(bgSub);
    consoleSelect(&conBot); consoleClear();
    consoleSelect(&conTop); consoleClear();
    iprintf("\x1b[2;1HEscenario: %s", STN[selStage]);
    oamSet(&oamMain, 0, 0, 0, 0, 0, SpriteSize_16x16, SpriteColorFormat_16Color, gfxBall, -1, false, true, false, false, false);
    load_bg(1, STAGE_GFX[selStage], STAGE_PAL[selStage]);
    u16 *v = (u16 *)bgGetGfxPtr(bgSub);
    for (int k = 0; k < 3; k++) rect_outline(v, 10 + k * 82 - 5, 60 - 5, 82, 82, k == selStage ? 202 : 201);
    music(0);
}

static void diff_draw(void) {
    consoleSelect(&conBot); consoleClear();
    iprintf("\x1b[4;6HELIGE LA DIFICULTAD");
    for (int i = 0; i < 3; i++) iprintf("\x1b[%d;10H%s %s", 9 + i * 2, i == diff ? ">" : " ", DFN[i]);
    iprintf("\x1b[19;4HA: pelear   B: volver");
}
static void show_diff(void) {
    state = ST_DIFF;
    bgHide(bgSub);
    diff_draw();
    music(0);
}

#define BOOT_LOG 1   // pon 0 para quitar los mensajes de arranque
static void bootmsg(const char *m) {
#if BOOT_LOG
    iprintf("%s\n", m);
    for (int i = 0; i < 45; i++) swiWaitForVBlank();
#else
    (void)m;
#endif
}

int main(void) {
    consoleDemoInit();
    bootmsg("MomosDS 1/6: inicio");
    lcdMainOnTop();
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankB(VRAM_B_MAIN_SPRITE);
    vramSetBankC(VRAM_C_SUB_BG);
    videoSetMode(MODE_5_2D | DISPLAY_BG0_ACTIVE | DISPLAY_BG3_ACTIVE | DISPLAY_SPR_ACTIVE);
    videoSetModeSub(MODE_5_2D | DISPLAY_BG0_ACTIVE | DISPLAY_BG3_ACTIVE);
    bgMain = bgInit(3, BgType_Bmp8, BgSize_B8_256x256, 1, 0);
    bgSub = bgInitSub(3, BgType_Bmp8, BgSize_B8_256x256, 1, 0);
    consoleInit(&conTop, 0, BgType_Text4bpp, BgSize_T_256x256, 7, 0, true, true);
    consoleInit(&conBot, 0, BgType_Text4bpp, BgSize_T_256x256, 7, 0, false, true);
    bgHide(bgSub);
    consoleSelect(&conBot);
    bootmsg("MomosDS 2/6: video ok");
    oamInit(&oamMain, SpriteMapping_1D_32, false);
    gfxP[0] = oamAllocateGfx(&oamMain, SpriteSize_64x64, SpriteColorFormat_16Color);
    gfxP[1] = oamAllocateGfx(&oamMain, SpriteSize_64x64, SpriteColorFormat_16Color);
    gfxBall = oamAllocateGfx(&oamMain, SpriteSize_16x16, SpriteColorFormat_16Color);
    init_ball();
    bootmsg("MomosDS 3/6: sprites ok");
    soundEnable();
    init_sfx();
    bootmsg("MomosDS 4/6: sonido ok");
    memset(pl, 0, sizeof(pl));
    pl[0].ch = 0; pl[1].ch = 1;
    set_pals();
    bootmsg("MomosDS 5/6: paletas ok");
    show_title();

    while (1) {
        swiWaitForVBlank();
        oamUpdate(&oamMain);
        scanKeys();
        u32 down = keysDown(), held = keysHeld();
        touchPosition tp; if (held & KEY_TOUCH) touchRead(&tp);
        frameCnt++;

        if (state == ST_TITLE) {
            if (down & (KEY_START | KEY_A | KEY_TOUCH)) { srand(frameCnt); show_select(); }
        } else if (state == ST_SELECT) {
            int old = selCh;
            if (down & KEY_RIGHT) selCh = (selCh + 1) % NCH;
            if (down & KEY_LEFT) selCh = (selCh + NCH - 1) % NCH;
            if (down & KEY_DOWN) selCh = (selCh < 3) ? (selCh + 3 > 4 ? 4 : selCh + 3) : selCh;
            if (down & KEY_UP) selCh = (selCh >= 3) ? selCh - 3 : selCh;
            if (down & KEY_TOUCH) for (int i = 0; i < NCH; i++)
                if (tp.px >= ICX[i] && tp.px < ICX[i] + 52 && tp.py >= ICY[i] && tp.py < ICY[i] + 52) {
                    if (selCh == i) down |= KEY_A; else selCh = i;
                }
            if (selCh != old) { sel_draw_cursor(old, selCh); sel_info(); }
            if (down & KEY_B) show_title();
            else if (down & (KEY_A | KEY_START)) { p2ch = rand() % NCH; if (p2ch == selCh) p2ch = (p2ch + 1) % NCH; show_stage(); }
        } else if (state == ST_STAGE) {
            int old = selStage;
            if (down & KEY_RIGHT) selStage = (selStage + 1) % 3;
            if (down & KEY_LEFT) selStage = (selStage + 2) % 3;
            if (down & KEY_TOUCH) for (int k = 0; k < 3; k++) {
                int x = 10 + k * 82;
                if (tp.px >= x && tp.px < x + 72 && tp.py >= 60 && tp.py < 132) { if (selStage == k) down |= KEY_A; else selStage = k; }
            }
            if (selStage != old) {
                u16 *v = (u16 *)bgGetGfxPtr(bgSub);
                rect_outline(v, 10 + old * 82 - 5, 55, 82, 82, 201);
                rect_outline(v, 10 + selStage * 82 - 5, 55, 82, 82, 202);
                load_bg(1, STAGE_GFX[selStage], STAGE_PAL[selStage]);
                consoleSelect(&conTop); consoleClear(); iprintf("\x1b[2;1HEscenario: %s", STN[selStage]);
            }
            if (down & KEY_B) show_select();
            else if (down & (KEY_A | KEY_START)) show_diff();
        } else if (state == ST_DIFF) {
            int old = diff;
            if (down & KEY_DOWN) diff = (diff + 1) % 3;
            if (down & KEY_UP) diff = (diff + 2) % 3;
            if (diff != old) diff_draw();
            if (down & KEY_B) show_stage();
            else if (down & (KEY_A | KEY_START)) { setup_fight(); state = ST_FIGHT; }
        } else if (state == ST_FIGHT) {
            if (down & KEY_START) { paused = !paused; consoleSelect(&conTop); consoleClear(); if (paused) iprintf("\x1b[10;12HPAUSA"); }
            if (paused) { if (down & KEY_SELECT) show_select(); continue; }
            u32 h2, d2;
            ai(&pl[1], &pl[0], &h2, &d2);
            fighter_update(&pl[0], &pl[1], held, down);
            fighter_update(&pl[1], &pl[0], h2, d2);
            proj_update();
            draw_fighter(0); draw_fighter(1); draw_projs();
            if ((frameCnt % 6) == 0) hud();
            if (winner < 0) {
                if (pl[0].stocks <= 0) winner = 1; else if (pl[1].stocks <= 0) winner = 0;
                if (winner >= 0) { spawn_ko_text(winner == 0 ? "GANAS J1!" : "GANA LA CPU"); state = ST_RESULT; pl[0].t = 0; }
            }
        } else if (state == ST_RESULT) {
            draw_fighter(0); draw_fighter(1);
            pl[0].t++;
            if (pl[0].t == 40) { consoleSelect(&conTop); iprintf("\x1b[14;5HPulsa A para continuar"); }
            if (pl[0].t > 40 && (down & (KEY_A | KEY_START))) show_select();
        }
    }
    return 0;
}
