/* My Friend Pedro (2014 Flash) - PSP port, alpha 1.21
 * Player model ported from the original ActionScript: rotating body, roll, wall jump,
 * rotating arms, frame-rate independent time step (timescale), menu. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "level.h"
#include "window.h"
#include "gang.h"
#include "player.h"
#include "stairs.h"

#define SW 480
#define SH 272
#define PI 3.14159265f
#define MAX_BULLETS 96
#define MAX_PART 200
#define RAD(d) ((d) * 0.017453292519943295f)

typedef struct { int mag, total, maxmag, pellets, power, spread10, sfx; float cd, mlen; } Weapon;
/* weapons 1..7: knife, pistol, dual pistols, uzi, dual uzi, shotgun, m16 */
static const Weapon WEAPONS[7] = {
    {0, 0, 0, 0, 0, 0, -1, 14, 30},
    {18, 36, 18, 1, 7, 10, 0, 8, 40},
    {36, 36, 36, 1, 7, 18, 0, 4, 40},
    {32, 64, 32, 1, 5, 30, 1, 3, 42},
    {64, 64, 64, 1, 5, 40, 1, 2, 42},
    {8, 16, 8, 10, 3, 70, 2, 20, 60},
    {30, 60, 30, 1, 7, 14, 3, 4, 62},
};

typedef struct { float x, y, vx, vy; int power, friendly, alive; } Bullet;
typedef struct { float x, y, vx, vy, life; int r, g, b; } Particle;
typedef struct {
    float x, y, vy, anim, gunTimer, aim, deadTimer, flash;
    int health, dead, dir, moving, engaged, deadKind;
} Enemy;
typedef struct {
    float x, y, fall, xs, xs2, rot, rs, rs2, jumpPower, lcf, bRot, sH, bX, bY;
    int onGround, aniOnGround, jumpReady, wallJumped, onGroundAfterWJ, kUpPressed, bTG, state, faceRight;
    int health, weapon, mag[7], total[7];
    float gunTimer, reloadTimer, flash, energy, aimx, aimy, lookx, looky;
} Player;

enum { ST_MENU, ST_CONTROLS, ST_PLAY };

static Player P;
static Enemy E[N_ENEMIES];
static Bullet B[MAX_BULLETS];
static Particle PT[MAX_PART];
static unsigned char *col;
static int tex_level[LV_TY][LV_TX], tex_gang, tex_pl[3], tex_menu;
static int sfx[4], sfx_hit, sfx_rico, sfx_slow, sfx_cock;
static float camx, camy, ts2 = 1.0f;     /* ts2 = slow-motion time scale (original: timescale2) */
static int kills = 0, won = 0, lost = 0, paused = 0, windowBroken = 0, gstate = ST_MENU, menuSel = 0, quitReq = 0;
static unsigned rngs = 12345u;
#ifdef HEADLESS
static int ev_walljump = 0, ev_roll = 0, ev_jump = 0;
#endif

static int rnd(int n) { rngs = rngs * 1664525u + 1013904223u; return (int)((rngs >> 8) % (unsigned)n); }
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

static int in_tri(float px, float py, float ax, float ay, float bx, float by, float cx, float cy) {
    float d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by);
    float d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy);
    float d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);
    int neg = (d1 < 0) || (d2 < 0) || (d3 < 0), pos = (d1 > 0) || (d2 > 0) || (d3 > 0);
    return !(neg && pos);
}

static int stairs_solid(float wx, float wy) {
    for (int i = 0; i < N_ST_RECT; i++)
        if (wx >= ST_RECT[i][0] && wx <= ST_RECT[i][2] && wy >= ST_RECT[i][1] && wy <= ST_RECT[i][3]) return 1;
    for (int i = 0; i < N_ST_FLIGHT; i++) {
        const float *f = ST_FLIGHT[i];
        if (wx < f[0] || wx > f[2]) continue;
        float t = (wx - f[0]) / (f[2] - f[0]), top = f[1] + t * (f[3] - f[1]);
        if (wy >= top && wy <= top + f[4]) return 1;
    }
    return 0;
}

static int solid(float wx, float wy) {
    if (stairs_solid(wx, wy)) return 1;
    if (wx >= ST_CLEAR_X0 && wx <= ST_CLEAR_X1 && wy >= ST_CLEAR_Y0 && wy <= ST_CLEAR_Y1) return 0;
    if (!windowBroken && wx >= WIN_X0 && wx <= WIN_X1 && wy >= WIN_Y0 && wy <= WIN_Y1) return 1;
    int px = (int)floorf((wx - LV_X0) * LV_S), py = (int)floorf((wy - LV_Y0) * LV_S);
    if (px < 0 || px >= LV_W || py < 0 || py >= LV_H) return 1;
    return (col[py * LV_STRIDE + (px >> 3)] >> (7 - (px & 7))) & 1;
}

static void spawn_part(float x, float y, int r, int g, int b, int n, float spd) {
    for (int k = 0; k < n; k++)
        for (int i = 0; i < MAX_PART; i++) if (PT[i].life <= 0) {
            PT[i].x = x; PT[i].y = y;
            PT[i].vx = ((rnd(200) - 100) / 100.0f) * spd; PT[i].vy = ((rnd(200) - 140) / 100.0f) * spd;
            PT[i].life = 12 + rnd(14); PT[i].r = r; PT[i].g = g; PT[i].b = b; break;
        }
}

static void fire_bullet(float x, float y, float ang, int power, int friendly) {
    for (int i = 0; i < MAX_BULLETS; i++) if (!B[i].alive) {
        B[i].x = x; B[i].y = y; B[i].vx = cosf(ang) * 14.0f; B[i].vy = sinf(ang) * 14.0f;
        B[i].power = power; B[i].friendly = friendly; B[i].alive = 1; return;
    }
}

static float enemy_feet(const Enemy *e) { return e->y + (float)(GA_GIDLE[0].h - GA_GIDLE[0].py) / LV_S; }

static void give_ammo(void) {  /* enemies drop ammo (alpha simplification) */
    for (int i = 1; i < 7; i++) { P.total[i] += WEAPONS[i].maxmag / 2 + 2; if (P.total[i] > 999) P.total[i] = 999; }
}

/* ------------------------------------------------------------------ player */
static void set_state(int s) {
    if (s == P.state) return;
    P.state = s; P.lcf = 1;
    if (s == 4) { P.sH = 40; P.y += 15; } else P.sH = 80;
}

static const int STATE_FRAMES[7] = {0, N_IDLE, N_RUN, N_AIR, N_ROLL, N_RUNB, N_CROUCH};

static void advance_legs(float ts) {
    P.lcf += ts <= 1.0f ? ts : 1.0f;
    int f = (int)floorf(P.lcf + 0.5f);
    switch (P.state) {
        case 1: if (P.lcf >= 30) P.lcf = 1; break;
        case 2: if (f >= 31) P.lcf = 6; break;
        case 5: if (f >= 30) P.lcf = 7; break;
        case 3: if (f >= 120) P.lcf = 13; break;
        case 4:
            if (f == 11) P.lcf = 9;
            if (f >= 15) P.sH = 80;
            if (f >= 19) set_state(1);
            break;
        case 6:
            if (f == 11) P.lcf = 6;
            if (f >= 15) set_state(1);
            break;
    }
}

static const PSpr *leg_sprite(int *tex) {
    int n = STATE_FRAMES[P.state], i = (int)floorf(P.lcf + 0.5f) - 1;
    if (i < 0) i = 0;
    if (i > n - 1) i = n - 1;
    switch (P.state) {
        case 2: *tex = tex_pl[0]; return &PL_RUN[i];
        case 5: *tex = tex_pl[0]; return &PL_RUNB[i];
        case 3: *tex = tex_pl[1]; return &PL_AIR[i];
        case 4: *tex = tex_pl[1]; return &PL_ROLL[i];
        case 6: *tex = tex_pl[1]; return &PL_CROUCH[i];
        default: *tex = tex_pl[0]; return &PL_IDLE[i];
    }
}

/* screen-pixel offset from the hips to a point given in upper-body local coordinates */
static void body_point(float lx, float ly, float *ox, float *oy) {
    int t; const PSpr *lg = leg_sprite(&t);
    float s = P.faceRight ? 1.0f : -1.0f;
    float Ox = s * lg->bx, Oy = lg->by;
    float r = RAD(P.rot + P.bRot), c = cosf(r), sn = sinf(r);
    float x = s * lx, y = ly;
    *ox = Ox + x * c - y * sn; *oy = Oy + x * sn + y * c;
}

static void player_tick(const Input *in, float ts, int kShift, float aimDeg) {
    int kUp = in->jump, kDown = in->crouch, kLeft = in->runx < 0, kRight = in->runx > 0;
    /* integrate (original lines: y += fallspeed*ts, fallspeed += 0.4*ts ...) */
    P.y += P.fall * ts; P.fall += 0.4f * ts; P.x += P.xs * ts;
    P.xs += (P.xs2 - P.xs) * 0.2f * ts; P.rs += (P.rs2 - P.rs) * 0.07f * ts; P.rot += P.rs * ts;
    while (P.rot > 180) P.rot -= 360;
    while (P.rot <= -180) P.rot += 360;
    P.aniOnGround = solid(P.x, P.y + P.sH / 2 + 10);
    P.bX = P.x + sinf(RAD(P.rot + 180)) * (P.sH / 2 + 10);
    P.bY = P.y - cosf(RAD(P.rot + 180)) * (P.sH / 2 + 10);

    /* ceiling */
    if (solid(P.x, P.y - P.sH / 2)) {
        for (int i = 1; i < P.sH / 3; i++)
            if (solid(P.x, P.y - P.sH / 2.3f + i)) { if (P.fall < 0) P.fall = 0; P.y += i; }
        if (solid(P.x, P.y + P.sH / 2)) { kDown = 1; kUp = 0; }
    } else if (P.state == 4 && P.rot > -fabsf(P.rs / 1.5f) && P.rot < fabsf(P.rs / 1.5f) && !kRight && !kLeft) {
        P.rot = 0; P.rs = 0; P.xs = P.xs2 = 0; set_state(6); P.lcf = 6;
    }
    float yOff = (P.aniOnGround && kDown && P.state != 4) ? 20.0f : 0.0f;
    /* right wall */
    if (solid(P.x + 10 + 20, P.y + yOff)) {
        for (int i = 1; i < 20; i++)
            if (solid(P.x + 20 - i, P.y)) { P.xs = 0; if (!P.onGround) P.xs2 = 0; P.x -= i; }
        if (!P.aniOnGround && !kShift) P.rot += (-70 - P.rot) * (0.05f * ts);
        if (kDown && kRight) kRight = 0;
        if (P.state == 4 && P.xs2 >= 0) { P.rot = 0; P.rs = 0; P.xs = P.xs2 = 0; set_state(6); P.lcf = 6; }
    }
    /* left wall */
    if (solid(P.x - 10 - 20, P.y + yOff)) {
        for (int i = 1; i < 20; i++)
            if (solid(P.x - 20 + i, P.y)) { P.xs = 0; if (!P.onGround) P.xs2 = 0; P.x += i; }
        if (!P.aniOnGround && !kShift) P.rot += (70 - P.rot) * (0.05f * ts);
        if (kDown && kLeft) kLeft = 0;
        if (P.state == 4 && P.xs2 <= 0) { P.rot = 0; P.rs = 0; P.xs = P.xs2 = 0; set_state(6); P.lcf = 6; }
    }
    /* ground */
    if (solid(P.x, P.y + P.sH / 2)) {
        P.onGround = 1; P.fall = 0;
        for (int i = 1; i < P.sH / 3; i++)
            if (solid(P.x, P.y + P.sH / 2 - i)) { P.fall = 0; P.y -= i; }
    } else P.onGround = 0;
    /* jump (original: jumpPower 5, x0.45 each tick while held) */
    if (kUp) { if (P.jumpReady) { P.fall -= P.jumpPower; P.jumpPower *= 0.45f; } }
    else if (!P.onGround) P.jumpReady = 0;

    if (P.onGround) {
        if (P.rot > 40 || P.rot < -40) {                 /* landed tilted: keep rolling */
            if (fabsf(P.xs2) < 2.5f) P.xs2 = (P.xs2 >= 0 ? 1 : -1) * 2.5f;
            if (fabsf(P.xs2) > 5) P.xs2 = (P.xs2 >= 0 ? 1 : -1) * 5.0f;
            if (P.aniOnGround) set_state(4);
            P.x += P.xs2 * 0.8f * ts;
            P.rs += (P.xs2 * 4 - P.rs) * 0.5f * ts;
        } else if (!kDown) {
            P.rs = P.rs2 = -P.rot * 0.1f;
            P.rot += -P.rot * (0.2f * ts);
            if (P.state != 4 && P.state != 6) {
                if (kRight) { P.xs2 = 6; set_state(P.faceRight ? 2 : 5); }
                else if (kLeft) { P.xs2 = -6; set_state(P.faceRight ? 5 : 2); }
                else { P.xs2 = 0; set_state(1); }
            } else if (P.lcf < 12) P.lcf = 12;           /* leave roll/crouch: play the stand-up frames */
        } else if (P.aniOnGround) {                      /* down held on the ground: crouch or roll */
            if (P.xs2 == 0 && P.rot > -10 && P.rot < 10) {
                set_state(6);
                if (kRight) { P.rot += 20; P.xs2 = 5; }
                else if (kLeft) { P.rot -= 20; P.xs2 = -5; }
            } else {
#ifdef HEADLESS
                if (P.state != 4) ev_roll++;
#endif
                set_state(4);
                P.rs += (P.xs2 * 4 - P.rs) * 0.5f * ts;
                if (fabsf(P.xs2) < 8) P.xs2 = (P.xs2 == 0 ? (P.faceRight ? 1 : -1) : (P.xs2 > 0 ? 1 : -1)) * 8.0f;
            }
        }
    } else {
        if (!kUp) P.jumpReady = 0;
        P.bTG = solid(P.bX, P.bY);
        if (P.state != 4) {
            if (kShift) {                                 /* bullet-time flip */
                if (kRight) { P.rs2 = 13; if (P.xs > 2.5f) P.xs2 += 0.04f * ts; else if (roundf(P.xs) >= 0) P.xs2 += 0.5f * ts; }
                else if (kLeft) { P.rs2 = -13; if (P.xs < -2.5f) P.xs2 -= 0.04f * ts; else if (roundf(P.xs) <= 0) P.xs2 -= 0.5f * ts; }
                else P.rs2 = 0;
            } else if (P.onGroundAfterWJ) {
                if (kRight) { if (P.rot > -5) P.rs2 = -1; else if (P.rot > -10 && P.rot < 10) P.rs2 = 0; P.xs2 += (5 - P.xs2) * (0.2f * ts); }
                else if (kLeft) { if (P.rot < 5) P.rs2 = 1; else if (P.rot > -10 && P.rot < 10) P.rs2 = 0; P.xs2 += (-5 - P.xs2) * (0.2f * ts); }
                else { P.rs2 = 0; P.xs2 += (-P.xs2) * (0.2f * ts); }
            }
        }
    }
    if (!P.aniOnGround) {
        if (!kShift && P.rot > -10 && P.rot < 10) P.rs += (-P.rs) * (0.2f * ts);
        if (kUp && !P.wallJumped && P.bTG && !P.jumpReady) {        /* wall jump */
            P.onGroundAfterWJ = 0;
            P.xs = P.xs2 = sinf(RAD(P.rot * 0.8f)) * 8;
            P.fall = cosf(RAD(P.rot * 0.8f)) * -8;
            P.lcf = 2;
            if (!kShift) P.rs2 = P.rot > 0 ? 10 : -10;
            P.wallJumped = 1;
#ifdef HEADLESS
            ev_walljump++;
#endif
        } else P.wallJumped = 0;
        if (P.state != 4) set_state(3);
        else if (P.lcf < 12) P.lcf = 12;
        if (!kUp) P.jumpPower = 0;
    } else {
        P.onGroundAfterWJ = 1;
        if (kUp) {
            if (!P.kUpPressed) {
                P.fall = -4; P.y -= 7; P.xs2 = P.xs;
#ifdef HEADLESS
                ev_jump++;
#endif
            }
            P.kUpPressed = 1;
        } else {
            P.kUpPressed = 0;
            if (P.fall >= 0) { P.jumpReady = 1; if (P.jumpPower < 5) P.jumpPower = 5; }
        }
    }

    /* facing and upper-body lean from the aim direction (mDir = opposite of aim) */
    float mDirR = aimDeg, mDir = aimDeg + 180;
    float d = fmodf(P.rot - mDir + 90 + 1080, 360);
    if (d > 0 && d < 180) {
        P.bRot += (mDir > 180 ? mDir - 360 : mDir) * 0.5f * 0.15f * ts - P.bRot * 0.15f * ts;
        if (P.state != 4) { if (P.onGround || (!kShift && P.rot > -13 && P.rot < 13)) P.faceRight = 0; }
    } else {
        P.bRot += (mDirR > 180 ? mDirR - 360 : mDirR) * 0.5f * 0.15f * ts - P.bRot * 0.15f * ts;
        if (P.state != 4) { if (P.onGround || (!kShift && P.rot > -13 && P.rot < 13)) P.faceRight = 1; }
    }
    P.bRot = clampf(P.bRot, -30, 30);
    advance_legs(ts);
    /* camera target leads towards the aim */
    float tx = in->aim ? P.aimx * 70 : 0, ty = in->aim ? P.aimy * 50 : 0;
    P.lookx += (tx - P.lookx) * 0.1f * ts; P.looky += (ty - P.looky) * 0.1f * ts;
}

static void player_fire(int fire, float ts) {
    int w = P.weapon; const Weapon *wd = &WEAPONS[w - 1];
    if (P.gunTimer > 0) P.gunTimer -= ts;
    if (P.flash > 0) P.flash -= ts;
    if (P.state == 4 || P.gunTimer > 0 || P.reloadTimer > 0 || !fire) return;
    float sx, sy; body_point(PL_ARM2[w - 1].bx, PL_ARM2[w - 1].by, &sx, &sy);
    float wx = P.x + sx / LV_S, wy = P.y + sy / LV_S;
    float ang = atan2f(P.aimy, P.aimx);
    if (w == 1) {  /* knife */
        P.gunTimer = wd->cd;
        for (int e = 0; e < N_ENEMIES; e++) if (!E[e].dead) {
            float dx = E[e].x - P.x;
            if (fabsf(dx) < 38 && fabsf(enemy_feet(&E[e]) - 30 - P.y) < 50 && dx * P.aimx >= 0) {
                E[e].health -= 12; spawn_part(E[e].x, E[e].y, 190, 0, 0, 8, 2.0f);
                if (E[e].health <= 0) { E[e].dead = 1; E[e].deadTimer = 400; E[e].anim = 0; E[e].deadKind = 0; kills++; P.energy = clampf(P.energy + 20, 0, 100); give_ammo(); }
            }
        }
        return;
    }
    if (P.mag[w - 1] <= 0) { if (sfx_cock >= 0) plat_play_sfx(sfx_cock, 70); P.gunTimer = 12; return; }
    P.mag[w - 1]--; P.gunTimer = wd->cd;
    for (int k = 0; k < wd->pellets; k++) {
        float spread = ((rnd(wd->spread10 * 2 + 1) - wd->spread10) / 10.0f) * PI / 180.0f;
        fire_bullet(wx + cosf(ang) * wd->mlen, wy + sinf(ang) * wd->mlen, ang + spread, wd->power, 1);
    }
    if (wd->sfx >= 0 && sfx[wd->sfx] >= 0) plat_play_sfx(sfx[wd->sfx], 100);
    spawn_part(wx + cosf(ang) * wd->mlen, wy + sinf(ang) * wd->mlen, 255, 190, 60, 3, 1.5f);
    P.flash = 5;
}

static void damage_player(int d) {
    P.health -= d; spawn_part(P.x, P.y - 10, 180, 0, 0, 8, 2.0f);
    if (sfx_hit >= 0) plat_play_sfx(sfx_hit, 90);
    if (P.health <= 0) { P.health = 0; lost = 1; }
}

static void init_game(void) {
    memset(&P, 0, sizeof P);
    P.x = PLAYER_X; P.y = PLAYER_Y; P.faceRight = 1; P.health = 100; P.weapon = 2; P.energy = 100;
    P.aimx = 1; P.aimy = 0; P.sH = 80; P.state = 1; P.lcf = 1; P.onGroundAfterWJ = 1;
    for (int i = 0; i < 7; i++) { P.mag[i] = WEAPONS[i].mag; P.total[i] = WEAPONS[i].total; }
    memset(B, 0, sizeof B); memset(PT, 0, sizeof PT);
    for (int i = 0; i < N_ENEMIES; i++) {
        memset(&E[i], 0, sizeof E[i]);
        E[i].x = ENEMY_POS[i][0]; E[i].y = ENEMY_POS[i][1]; E[i].health = 20;
        E[i].dir = -1; E[i].gunTimer = 20 + rnd(40);
    }
    kills = 0; won = lost = 0; paused = 0; windowBroken = 0; ts2 = 1.0f;
#ifdef HEADLESS
    { const char *st = getenv("START"); if (st) { float sx, sy; if (sscanf(st, "%f,%f", &sx, &sy) == 2) { P.x = sx; P.y = sy; } } }
#endif
}

/* ------------------------------------------------------------ bullets, enemies */
static void update_bullets(float ts) {
    for (int i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &B[i]; if (!b->alive) continue;
        for (int s = 0; s < 2 && b->alive; s++) {
            b->x += b->vx * ts / 2.0f; b->y += b->vy * ts / 2.0f;
            if (!windowBroken && b->friendly && b->x >= WIN_X0 && b->x <= WIN_X1 && b->y >= WIN_Y0 && b->y <= WIN_Y1) {
                windowBroken = 1; spawn_part(b->x, b->y, 200, 230, 255, 30, 4.0f); b->alive = 0; break;
            }
            if (solid(b->x, b->y)) {
                spawn_part(b->x, b->y, 255, 210, 80, 5, 3.0f);
                if (sfx_rico >= 0 && rnd(3) == 0) plat_play_sfx(sfx_rico, 50);
                b->alive = 0; break;
            }
            if (fabsf(b->x - P.x) > 520 || fabsf(b->y - P.y) > 420) { b->alive = 0; break; }
            if (b->friendly) {
                for (int e = 0; e < N_ENEMIES; e++) {
                    Enemy *en = &E[e]; if (en->dead) continue;
                    float feet = enemy_feet(en);
                    if (fabsf(b->x - en->x) < 16 && b->y > feet - 66 && b->y < feet) {
                        int dmg = b->power; if (b->y < feet - 50) dmg *= 3;  /* headshot */
                        en->health -= dmg;
                        spawn_part(b->x, b->y, 190, 0, 0, 10, 2.5f);
                        if (sfx_hit >= 0) plat_play_sfx(sfx_hit, 80);
                        if (en->health <= 0) {
                            en->dead = 1; en->deadTimer = 400; en->anim = 0; en->deadKind = (b->vx * en->dir < 0) ? 0 : 1;
                            kills++; P.energy = clampf(P.energy + 20, 0, 100); give_ammo();
                        }
                        b->alive = 0; break;
                    }
                }
            } else if (fabsf(b->x - P.x) < 16 && b->y > P.y - P.sH / 2 && b->y < P.y + P.sH / 2) {
                damage_player(b->power > 4 ? 4 : 2); b->alive = 0;
            }
        }
    }
}

static void update_enemies(float ts) {
    for (int i = 0; i < N_ENEMIES; i++) {
        Enemy *e = &E[i];
        float feet = enemy_feet(e);
        e->moving = 0;
        if (e->flash > 0) e->flash -= ts;
        if (e->aim > 0) e->aim -= ts;
        e->anim += e->dead ? ts / 2.0f : (e->moving ? ts / 3.0f : ts / 4.0f);
        if (e->dead && e->deadTimer > 0) e->deadTimer -= ts;
        if (!solid(e->x, feet + 1)) { e->vy += 0.3f * ts; e->y += e->vy * ts; }
        else { e->vy = 0; if (solid(e->x, feet - 1)) e->y -= 1; }
        if (e->dead) continue;
        float dx = P.x - e->x, dy = P.y - feet;
        e->dir = dx >= 0 ? 1 : -1;
        int close = fabsf(dx) < 460 && fabsf(dy) < 160;
        e->engaged = close;
        if (close) {
            if (fabsf(dx) > 230) {
                float nx = e->x + e->dir * 2.0f * ts;
                if (!solid(nx + e->dir * 12, feet - 12) && solid(nx, feet + 4)) { e->x = nx; e->moving = 1; }
            }
            e->gunTimer -= ts;
            if (e->gunTimer <= 0) {
                float ang = atan2f((P.y - 8) - (feet - 36), dx) + ((rnd(120) - 60) / 10.0f) * PI / 180.0f;
                fire_bullet(e->x + e->dir * 26, feet - 38, ang, 7, 0);
                if (sfx[0] >= 0) plat_play_sfx(sfx[0], 70);
                e->gunTimer = 45 + rnd(35); e->aim = 8; e->flash = 5;
            }
        }
    }
}

static void update_particles(float ts) {
    for (int i = 0; i < MAX_PART; i++) if (PT[i].life > 0) {
        PT[i].x += PT[i].vx * ts; PT[i].y += PT[i].vy * ts; PT[i].vy += 0.3f * ts; PT[i].life -= ts;
    }
}

/* ------------------------------------------------------------------ drawing */
static void blit(int tex, int x, int y, int w, int h, int px, int py, float sx, float sy, int flip, double angle, int alpha) {
    int dx = flip ? (int)sx - (w - px) : (int)sx - px, dy = (int)sy - py;
    plat_draw(tex, x, y, w, h, dx, dy, w, h, angle, flip ? w - px : px, py, flip, alpha);
}
static void draw_spr(int tex, const Spr *s, float wx, float wy, int flip, double angle, int alpha) {
    blit(tex, s->x, s->y, s->w, s->h, s->px, s->py, (wx - camx) * LV_S, (wy - camy) * LV_S, flip, angle, alpha);
}
static void draw_pspr(int tex, const PSpr *s, float sx, float sy, int flip, double angle) {
    blit(tex, s->x, s->y, s->w, s->h, s->px, s->py, sx, sy, flip, angle, 255);
}

static const char *GLYPHS =
 "111101101101111" "010110010010111" "111001111100111" "111001111001111" "101101111001001"
 "111100111001111" "111100111101111" "111001001001001" "111101111101111" "111101111001111"
 "111101111101101" "110101110101110" "111100100100111" "110101101101110" "111100110100111"
 "111100110100100" "111100101101111" "101101111101101" "111010010010111" "001001001101111"
 "101101110101101" "100100100100111" "101111111101101" "110101101101101" "111101101101111"
 "111101111100100" "111101101111001" "111101110101101" "111100111001111" "111010010010010"
 "101101101101111" "101101101101010" "101101111111101" "101101010101101" "101101010010010"
 "111001010100111" "001001010100100" "000010000010000" "010010010000010" "000000111000000" "000000000000010";
static const char *CHARSET = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ/:!-.";

static void text(int x, int y, const char *s, int sc, int r, int g, int b) {
    for (; *s; s++, x += 4 * sc) {
        const char *c = strchr(CHARSET, *s); if (!c || *s == 0) continue;
        const char *gl = GLYPHS + (c - CHARSET) * 15;
        for (int i = 0; i < 15; i++) if (gl[i] == '1') plat_rect(x + (i % 3) * sc, y + (i / 3) * sc, sc, sc, r, g, b, 255);
    }
}
static int text_w(const char *s, int sc) { return (int)strlen(s) * 4 * sc - sc; }
static void text_c(int cx, int y, const char *s, int sc, int r, int g, int b) { text(cx - text_w(s, sc) / 2, y, s, sc, r, g, b); }

static void draw_player(void) {
    if (lost) {  /* simple fall: last frame of the roll clip lying down */
        const PSpr *s = &PL_ROLL[N_ROLL - 1];
        draw_pspr(tex_pl[1], s, (P.x - camx) * LV_S, (P.y + 20 - camy) * LV_S, !P.faceRight, 80.0);
        return;
    }
    float hx = (P.x - camx) * LV_S, hy = (P.y - camy) * LV_S;
    int fl = !P.faceRight, t; const PSpr *lg = leg_sprite(&t);
    draw_pspr(t, lg, hx, hy, fl, P.rot);
    if (P.state == 4) return;                       /* the roll clip already contains the whole body */
    int w = P.weapon - 1, two = (P.weapon == 3 || P.weapon == 5 || P.weapon == 6 || P.weapon == 7);
    double th = atan2((double)P.aimy, (double)P.aimx) * 180.0 / PI;
    double aimAng = fl ? th - 180.0 : th;
    float ox, oy, ax, ay;
    body_point(PL_ARM1[w].bx, PL_ARM1[w].by, &ax, &ay);
    draw_pspr(tex_pl[2], &PL_ARM1[w], hx + ax, hy + ay, fl, two ? aimAng : P.rot + (fl ? -20.0 : 20.0));
    body_point(0, 0, &ox, &oy);
    draw_pspr(tex_pl[2], &PL_TORSO[w], hx + ox, hy + oy, fl, P.rot + P.bRot);
    body_point(PL_HEAD[w].bx, PL_HEAD[w].by, &ax, &ay);
    draw_pspr(tex_pl[2], &PL_HEAD[w], hx + ax, hy + ay, fl, P.rot + P.bRot);
    body_point(PL_ARM2[w].bx, PL_ARM2[w].by, &ax, &ay);
    draw_pspr(tex_pl[2], &PL_ARM2[w], hx + ax, hy + ay, fl, aimAng);
    if (P.flash > 0) {
        const Spr *mf = &GA_MUZ[(5 - (int)P.flash) >= 0 && (5 - (int)P.flash) < N_MUZ ? (5 - (int)P.flash) : N_MUZ - 1];
        float wx = P.x + (ax) / LV_S, wy = P.y + (ay) / LV_S, ml = WEAPONS[w].mlen, a = atan2f(P.aimy, P.aimx);
        draw_spr(tex_gang, mf, wx + cosf(a) * ml, wy + sinf(a) * ml, 0, a * 180.0 / PI, 255);
    }
}

static void render_game(void) {
    plat_clear(0, 0, 0);
    float vw = SW / LV_S, vh = SH / LV_S;
    float tx = P.x + P.lookx - vw / 2, ty = P.y + P.looky - vh / 2 - 20;
    camx += (tx - camx) * 0.1f; camy += (ty - camy) * 0.1f;   /* smooth follow (original: x 0.1) */
    float maxx = LV_X0 + LV_W / LV_S - vw, maxy = LV_Y0 + LV_H / LV_S - vh;
    camx = clampf(camx, LV_X0, maxx); camy = clampf(camy, LV_Y0, maxy);
    int offx = (int)((camx - LV_X0) * LV_S), offy = (int)((camy - LV_Y0) * LV_S);
    for (int ty = 0; ty < LV_TY; ty++)
        for (int tx = 0; tx < LV_TX; tx++) {
            int dx = tx * 512 - offx, dy = ty * 512 - offy;
            if (!LV_USED[ty][tx] || dx + 512 < 0 || dx > SW || dy + 512 < 0 || dy > SH) continue;
            plat_draw(tex_level[ty][tx], 0, 0, 512, 512, dx, dy, 512, 512, 0, 0, 0, 0, 255);
        }
    if (!windowBroken) {
        int wx = (int)((WIN_X0 - camx) * LV_S), wy = (int)((WIN_Y0 - camy) * LV_S);
        plat_rect(wx, wy, (int)((WIN_X1 - WIN_X0) * LV_S), (int)((WIN_Y1 - WIN_Y0) * LV_S), 150, 200, 230, 90);
    }
    for (int i = 0; i < N_ENEMIES; i++) {
        Enemy *e = &E[i];
        if (e->dead && e->deadTimer <= 0) continue;
        int flip = e->dir < 0, alpha = 255; const Spr *s;
        if (e->dead) {
            int n = e->deadKind ? N_GDEADF : N_GDEADB, k = (int)e->anim; if (k > n - 1) k = n - 1;
            s = e->deadKind ? &GA_GDEADF[k] : &GA_GDEADB[k];
            if (e->deadTimer < 60) alpha = (int)(e->deadTimer * 255 / 60);
        } else if (e->aim > 0 || (e->engaged && !e->moving)) s = &GA_GAIM[0];
        else if (e->moving) s = &GA_GWALK[((int)e->anim) % N_GWALK];
        else s = &GA_GIDLE[((int)e->anim) % N_GIDLE];
        draw_spr(tex_gang, s, e->x, e->y, flip, 0, alpha);
        if (e->flash > 0 && !e->dead) {
            const Spr *mf = &GA_MUZ[(5 - (int)e->flash) >= 0 && (5 - (int)e->flash) < N_MUZ ? (5 - (int)e->flash) : N_MUZ - 1];
            draw_spr(tex_gang, mf, e->x + e->dir * 26, enemy_feet(e) - 38, flip, 0, 255);
        }
    }
    draw_player();
    for (int i = 0; i < MAX_BULLETS; i++) if (B[i].alive) {
        int sx = (int)((B[i].x - camx) * LV_S), sy = (int)((B[i].y - camy) * LV_S);
        plat_rect(sx - 2, sy - 1, 4, 2, 255, B[i].friendly ? 230 : 120, 60, 255);
    }
    for (int i = 0; i < MAX_PART; i++) if (PT[i].life > 0) {
        int sx = (int)((PT[i].x - camx) * LV_S), sy = (int)((PT[i].y - camy) * LV_S);
        plat_rect(sx, sy, 2, 2, PT[i].r, PT[i].g, PT[i].b, 255);
    }
    {   /* aim reticle */
        float sx, sy; body_point(PL_ARM2[P.weapon - 1].bx, PL_ARM2[P.weapon - 1].by, &sx, &sy);
        int rx = (int)((P.x - camx) * LV_S + sx + P.aimx * 55), ry = (int)((P.y - camy) * LV_S + sy + P.aimy * 55);
        plat_rect(rx - 3, ry, 7, 1, 255, 140, 0, 255); plat_rect(rx, ry - 3, 1, 7, 255, 140, 0, 255);
    }
    plat_rect(6, 6, 104, 8, 40, 0, 0, 200); plat_rect(8, 8, P.health, 4, 230, 40, 20, 255);
    plat_rect(6, 17, 104, 6, 0, 0, 40, 200); plat_rect(8, 19, (int)P.energy, 2, 60, 150, 255, 255);
    char buf[48];
    snprintf(buf, sizeof buf, "%d/%d", P.mag[P.weapon - 1], P.total[P.weapon - 1]);
    if (P.weapon == 1) snprintf(buf, sizeof buf, "KNIFE");
    text(SW - 70, SH - 16, buf, 2, 255, 160, 20);
    snprintf(buf, sizeof buf, "W%d", P.weapon); text(SW - 70, SH - 30, buf, 2, 255, 160, 20);
    snprintf(buf, sizeof buf, "KILLS %d/%d", kills, N_ENEMIES); text(SW - 110, 6, buf, 2, 255, 160, 20);
    text(6, SH - 12, "ALPHA 1.21", 1, 160, 160, 160);
    if (P.reloadTimer > 0) text(SW / 2 - 28, SH - 40, "RELOAD", 2, 255, 160, 20);
    if (paused) text_c(SW / 2, SH / 2 - 10, "PAUSED", 2, 255, 255, 255);
    if (won) text_c(SW / 2, SH / 2 - 10, "LEVEL COMPLETE!", 2, 255, 220, 40);
    if (lost) text_c(SW / 2, SH / 2 - 10, "YOU DIED - SELECT", 2, 230, 40, 40);
    plat_present();
}

static void render_menu(void) {
    plat_clear(0, 0, 0);
    plat_draw(tex_menu, 0, 0, 480, 272, 0, 0, 480, 272, 0, 0, 0, 0, 255);
    plat_rect(0, 0, 480, 272, 0, 0, 0, 90);
    text_c(240, 28, "MY FRIEND", 5, 255, 238, 80);
    text_c(240, 62, "PEDRO", 5, 255, 238, 80);
    text_c(240, 96, "BLOOD. BULLETS. BANANAS.", 1, 220, 220, 200);
    if (gstate == ST_MENU) {
        static const char *items[3] = {"START GAME", "CONTROLS", "QUIT"};
        for (int i = 0; i < 3; i++) {
            int sel = (i == menuSel);
            if (sel) plat_rect(150, 150 + i * 26 - 4, 180, 22, 20, 20, 20, 190);
            text_c(240, 150 + i * 26, items[i], 2, sel ? 255 : 200, sel ? 238 : 200, sel ? 80 : 190);
        }
        text_c(240, 250, "D-PAD UP/DOWN   X OR START: SELECT", 1, 200, 200, 190);
    } else {
        plat_rect(40, 110, 400, 150, 0, 0, 0, 200);
        text(56, 118, "ANALOG L/R: RUN    UP: JUMP    DOWN: ROLL", 1, 255, 238, 80);
        text(56, 132, "FACE BUTTONS: AIM (TRIANGLE/CROSS/SQUARE/CIRCLE)", 1, 230, 230, 220);
        text(56, 146, "R: FIRE    L: SLOW-MO (HOLD, IN AIR + ANALOG = FLIP)", 1, 230, 230, 220);
        text(56, 160, "D-PAD L/R: CHANGE WEAPON    D-PAD DOWN: RELOAD", 1, 230, 230, 220);
        text(56, 174, "WALL JUMP: PRESS JUMP AGAIN WHEN FEET TOUCH A WALL", 1, 230, 230, 220);
        text(56, 188, "ROLL: PRESS DOWN WHILE RUNNING", 1, 230, 230, 220);
        text(56, 202, "SELECT: PAUSE / RESTART    START: BACK TO MENU", 1, 230, 230, 220);
        text_c(240, 238, "CIRCLE OR X: BACK", 1, 200, 200, 190);
    }
    plat_present();
}

/* ------------------------------------------------------------------- main */
static int edge(int now, int *last) { int e = now && !*last; *last = now; return e; }

int main(int argc, char **argv) {
    if (plat_init(argc > 0 ? argv[0] : "")) return 1;
    char path[256], name[64];
    plat_path(path, sizeof path, "level1.col");
    FILE *f = fopen(path, "rb"); if (!f) return 2;
    col = malloc((size_t)LV_STRIDE * LV_H);
    if (fread(col, 1, (size_t)LV_STRIDE * LV_H, f) != (size_t)LV_STRIDE * LV_H) return 3;
    fclose(f);
    for (int ty = 0; ty < LV_TY; ty++)
        for (int tx = 0; tx < LV_TX; tx++) {
            tex_level[ty][tx] = -1;
            if (LV_USED[ty][tx]) { snprintf(name, sizeof name, "lv1_%d_%d.png", ty, tx); tex_level[ty][tx] = plat_load_tex(name); }
        }
    tex_gang = plat_load_tex("gang.png"); tex_menu = plat_load_tex("menu.png");
    tex_pl[0] = plat_load_tex("pl_legs0.png"); tex_pl[1] = plat_load_tex("pl_legs1.png"); tex_pl[2] = plat_load_tex("pl_body.png");
    sfx[0] = plat_load_sfx("pistol.wav"); sfx[1] = plat_load_sfx("uzi.wav");
    sfx[2] = plat_load_sfx("shotgun.wav"); sfx[3] = plat_load_sfx("m16.wav");
    sfx_hit = plat_load_sfx("hit.wav"); sfx_rico = plat_load_sfx("ricochet.wav");
    sfx_slow = plat_load_sfx("slowdown.wav"); sfx_cock = plat_load_sfx("cock.wav");
    plat_play_music("music.wav");
    init_game();
    camx = P.x - SW / LV_S / 2; camy = P.y - SH / LV_S / 2;
    uint32_t last = plat_ticks(); int slowSnd = 0;
    int lUp = 0, lDown = 0, lAcc = 0, lBack = 0, lPause = 0, lNext = 0, lPrev = 0, lRel = 0, lStart = 0;
    Input in; memset(&in, 0, sizeof in);
    for (;;) {
        plat_poll(&in);
        uint32_t now = plat_ticks(); float dt = (now - last) / 1000.0f; last = now;
        if (dt > 0.1f) dt = 0.1f;
        float base = dt * 32.0f;                       /* original runs at 32 ticks/s: base = ticks elapsed */
        if (gstate == ST_MENU) {
            if (edge(in.up, &lUp)) menuSel = (menuSel + 2) % 3;
            if (edge(in.down, &lDown)) menuSel = (menuSel + 1) % 3;
            if (edge(in.accept, &lAcc)) {
                if (menuSel == 0) { init_game(); gstate = ST_PLAY; }
                else if (menuSel == 1) gstate = ST_CONTROLS;
                else quitReq = 1;
            }
            if (quitReq) break;
#ifdef HEADLESS
            if (in.quit) break;
#endif
            render_menu(); lStart = in.quit; continue;
        }
        if (gstate == ST_CONTROLS) {
            if (edge(in.accept, &lAcc) | edge(in.back, &lBack)) gstate = ST_MENU;
            render_menu(); continue;
        }
        /* playing */
        if (edge(in.quit, &lStart)) { gstate = ST_MENU; continue; }
        if (edge(in.pause, &lPause)) { if (lost || won) init_game(); else paused = !paused; }
        if (!paused) {
            int kShift = in.slow && P.energy > 0 && !lost;
            if (kShift) {
                P.energy -= 0.6f * base; if (P.energy < 0) P.energy = 0;
                if (!slowSnd && sfx_slow >= 0) { plat_play_sfx(sfx_slow, 100); slowSnd = 1; }
            } else slowSnd = 0;
            ts2 += ((kShift ? 0.3f : 1.0f) - ts2) * 0.1f * base;
            float ts = base * ts2;
            plat_music_volume((int)(ts2 * 100));
            /* aim: face buttons give 8 directions, otherwise along the facing direction */
            if (in.aim) { P.aimx = in.ax; P.aimy = in.ay; }
            else {
                if (in.runx) P.faceRight = in.runx > 0;
                P.aimx = P.faceRight ? 1.0f : -1.0f; P.aimy = 0;
            }
            float aimDeg = atan2f(P.aimy, P.aimx) * 180.0f / PI;
            /* weapon switching / reload */
            if (edge(in.nextw, &lNext)) { P.weapon = P.weapon % 7 + 1; P.reloadTimer = 0; }
            if (edge(in.prevw, &lPrev)) { P.weapon = (P.weapon + 5) % 7 + 1; P.reloadTimer = 0; }
            int wi = P.weapon - 1;
            if (edge(in.reload, &lRel) || (P.mag[wi] <= 0 && in.fire && P.total[wi] > 0 && P.weapon > 1))
                if (WEAPONS[wi].maxmag && P.mag[wi] < WEAPONS[wi].maxmag && P.total[wi] > 0 && P.reloadTimer <= 0) P.reloadTimer = 40;
            if (P.reloadTimer > 0) {
                P.reloadTimer -= ts;
                if (P.reloadTimer <= 0) {
                    int need = WEAPONS[wi].maxmag - P.mag[wi], take = need < P.total[wi] ? need : P.total[wi];
                    P.mag[wi] += take; P.total[wi] -= take; P.reloadTimer = 0;
                }
            }
            int steps = (int)ceilf(ts), s;      /* sub-steps keep collision stable at low frame rates */
            if (steps < 1) steps = 1;
            for (s = 0; s < steps; s++) {
                float st = ts / steps;
                if (!lost && !won) {
                    player_tick(&in, st, kShift, aimDeg);
                    player_fire(in.fire, st);
                    if (P.y > LV_Y0 + (LV_H / LV_S) - 20) { P.health = 0; lost = 1; }
                    if (kills == N_ENEMIES && P.x > LV_X0 + LV_W / LV_S - 300) won = 1;
                }
                update_enemies(st); update_bullets(st); update_particles(st);
            }
#ifdef HEADLESS
            static int fc = 0; fc++;
            if (fc % (getenv("TRACE") ? 8 : 100) == 0) printf("f%d player(%.0f,%.0f) st=%d rot=%.0f hp=%d ground=%d weapon=%d kills=%d ts=%.2f jumps=%d rolls=%d wj=%d\n",
                fc, P.x, P.y, P.state, P.rot, P.health, P.onGround, P.weapon, kills, ts2, ev_jump, ev_roll, ev_walljump);
#endif
        }
        render_game();
    }
    plat_shutdown();
    return 0;
}
