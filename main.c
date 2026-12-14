// ROBLOX PSP Edition - port nativo (PSPSDK). 4 mapas, 480x272.
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

PSP_MODULE_INFO("RobloxPSP", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define SCR_W 480
#define SCR_H 272
#define BUF_W 512
#define FB1 0x88000
#define MAXB 320
#define MAXP 8
#define DT (1.0f / 60.0f)
#define HW 0.56f
#define CH 3.25f
#define VF (GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D)
#define TXT(x, y, ...) do { pspDebugScreenSetXY(x, y); pspDebugScreenPrintf(__VA_ARGS__); } while (0)

static unsigned int __attribute__((aligned(16))) list[262144];
typedef struct { unsigned int c; float x, y, z; } Vtx;
typedef struct { float x, y, z, w, h, d; unsigned int col; int type; float bx, amp, spd, ph, dx; } Box; // type: 0 solido, 1 lava, 2 movel
typedef struct { float x, y, z; int kind; float cool; } Pk; // 0 speed, 1 gravity, 2 robux, 3 trofeu, 4 portal

static Box B[MAXB]; static int nB;
static Pk P[MAXP]; static int nP;
static float CP[8][3]; static int nCP;
static float px, py, pz, vx, vy, vz, pyaw, wt, spx, spy, spz;
static int ground, coil, have, stage = 1, running = 1, state = 0, map = 0, robux = 450, wins = 0;
static float cyaw = 0, cpitch = 0.32f, gt = 0, trun = 0, wl = -3, nt = 6, msgT = 0;
static int nphase = 0, ndied = 0, skinI = 0, shirtI = 0, pantsI = 0;
static char msgS[48];

static const unsigned SKIN[4] = {0xF5CD30, 0xFFCCB3, 0xD2996C, 0x6B4423};
static const unsigned SHIRT[4] = {0x0D69AC, 0xC4281C, 0x1F2937, 0x16A34A};
static const unsigned PANTS[4] = {0xA4BD47, 0x1E3A8A, 0x18181B, 0x78350F};
static const unsigned PKC[5] = {0xEF4444, 0x3B82F6, 0x22C55E, 0xFACC15, 0x38BDF8};
static const char *MAPN[4] = {"Natural Disaster Survival", "Mapa das Caixas", "Mega Rainbow Obby", "Speed Run 4"};
static const char *COILN[3] = {"Nenhum", "Speed Coil", "Gravity Coil"};

static unsigned rgb(unsigned c) { return 0xFF000000 | ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF); }

static unsigned shade(unsigned c, float f) {
    unsigned r = (c & 0xFF) * f, g = ((c >> 8) & 0xFF) * f, b = ((c >> 16) & 0xFF) * f;
    return 0xFF000000 | (b << 16) | (g << 8) | r;
}

static void msg(const char *s) { snprintf(msgS, sizeof(msgS), "%s", s); msgT = 2.5f; }

/* ---------- Render ---------- */
static void drawBox(float x, float y, float z, float yaw, float ox, float oy, float oz, float w, float h, float d, unsigned col) {
    static const int F[6][4] = {{2, 3, 7, 6}, {0, 1, 5, 4}, {4, 5, 7, 6}, {0, 1, 3, 2}, {1, 5, 7, 3}, {0, 4, 6, 2}};
    static const float SHD[6] = {1.0f, 0.5f, 0.85f, 0.7f, 0.8f, 0.65f};
    static const int T[6] = {0, 1, 2, 0, 2, 3};
    float s = sinf(yaw), c = cosf(yaw), cx = ox * c + oz * s, cz = -ox * s + oz * c, X[8], Y[8], Z[8];
    for (int i = 0; i < 8; i++) {
        float lx = ((i & 1) ? w : -w) * 0.5f, ly = ((i & 2) ? h : -h) * 0.5f, lz = ((i & 4) ? d : -d) * 0.5f;
        X[i] = x + cx + lx * c + lz * s; Y[i] = y + oy + ly; Z[i] = z + cz - lx * s + lz * c;
    }
    Vtx *v = (Vtx *)sceGuGetMemory(36 * sizeof(Vtx)); int n = 0;
    for (int f = 0; f < 6; f++) {
        unsigned fc = shade(col, SHD[f]);
        for (int k = 0; k < 6; k++) { int i = F[f][T[k]]; v[n].c = fc; v[n].x = X[i]; v[n].y = Y[i]; v[n].z = Z[i]; n++; }
    }
    sceGumDrawArray(GU_TRIANGLES, VF, 36, 0, v);
}

static void drawRig(float x, float y, float z, float yaw, float t, int moving) {
    float sw = moving ? sinf(t) * 0.5f : 0;
    unsigned sk = rgb(SKIN[skinI]), sh = rgb(SHIRT[shirtI]), pa = rgb(PANTS[pantsI]), bk = rgb(0x111111);
    drawBox(x, y, z, yaw, -0.31f, 0.625f, sw, 0.58f, 1.25f, 0.58f, pa);
    drawBox(x, y, z, yaw, 0.31f, 0.625f, -sw, 0.58f, 1.25f, 0.58f, pa);
    drawBox(x, y, z, yaw, 0, 1.875f, 0, 1.2f, 1.25f, 0.62f, sh);
    drawBox(x, y, z, yaw, -0.9f, 1.875f, -sw, 0.56f, 1.25f, 0.58f, sk);
    drawBox(x, y, z, yaw, 0.9f, 1.875f, sw, 0.56f, 1.25f, 0.58f, sk);
    drawBox(x, y, z, yaw, 0, 2.92f, 0, 0.8f, 0.78f, 0.8f, sk);
    drawBox(x, y, z, yaw, -0.18f, 3.0f, 0.41f, 0.1f, 0.2f, 0.04f, bk);
    drawBox(x, y, z, yaw, 0.18f, 3.0f, 0.41f, 0.1f, 0.2f, 0.04f, bk);
    drawBox(x, y, z, yaw, 0, 2.8f, 0.41f, 0.3f, 0.06f, 0.04f, bk);
}

static void render(void) {
    ScePspFVector3 eye, ctr, up = {0, 1, 0};
    if (state == 0) { eye = (ScePspFVector3){0, 2.6f, 7.5f}; ctr = (ScePspFVector3){0, 1.8f, 0}; }
    else {
        ctr = (ScePspFVector3){px, py + 2.5f, pz};
        eye = (ScePspFVector3){ctr.x + sinf(cyaw) * cosf(cpitch) * 11.5f, ctr.y + sinf(cpitch) * 11.5f, ctr.z + cosf(cyaw) * cosf(cpitch) * 11.5f};
    }
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(65.0f, (float)SCR_W / SCR_H, 0.5f, 400.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity(); sceGumLookAt(&eye, &ctr, &up);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();

    if (state == 0) {
        drawBox(0, -0.5f, 0, 0, 0, 0, 0, 12, 1, 12, rgb(0x4B974B));
        drawRig(0, 0, 0, gt, 0, 0);
        return;
    }
    for (int i = 0; i < nB; i++) {
        Box *b = &B[i];
        if (fabsf(b->x - px) - b->w / 2 > 140 || fabsf(b->z - pz) - b->d / 2 > 140) continue;
        drawBox(b->x, b->y, b->z, 0, 0, 0, 0, b->w, b->h, b->d, b->col);
    }
    for (int i = 0; i < nP; i++) if (P[i].cool <= 0) drawBox(P[i].x, P[i].y, P[i].z, gt * 2.6f, 0, 0, 0, 1.2f, 1.2f, 1.2f, rgb(PKC[P[i].kind]));
    if (map == 0) {
        drawBox(0, -2.7f, 0, 0, 0, 0, 0, 400, 0.2f, 400, rgb(0x0D69AC));
        drawBox(0, wl - 4, 0, 0, 0, 0, 0, 130, 8, 130, rgb(0x0284C7));
    }
    drawRig(px, py, pz, pyaw, wt, ground && hypotf(vx, vz) > 0.6f);
}

/* ---------- Mundo ---------- */
static Box *add(float x, float y, float z, float w, float h, float d, unsigned hex, int type) {
    Box *b = &B[nB < MAXB ? nB++ : MAXB - 1];
    b->x = x; b->y = y; b->z = z; b->w = w; b->h = h; b->d = d; b->col = rgb(hex); b->type = type; b->bx = x; b->amp = 0; b->dx = 0;
    return b;
}
static void pk(float x, float y, float z, int k) { if (nP < MAXP) { P[nP].x = x; P[nP].y = y; P[nP].z = z; P[nP].kind = k; P[nP].cool = 0; nP++; } }
static void cp(float x, float y, float z) { if (nCP < 8) { CP[nCP][0] = x; CP[nCP][1] = y; CP[nCP][2] = z; nCP++; } }

static void box4(float cx, float cz, float s, float h, float t, unsigned c) {
    float y = 0.4f + h / 2;
    add(cx, y, cz + s / 2 - t / 2, s, h, t, c, 0);
    add(cx, y, cz - s / 2 + t / 2, s, h, t, c, 0);
    add(cx - s / 2 + t / 2, y, cz, t, h, s - 2 * t, c, 0);
    add(cx + s / 2 - t / 2, y, cz, t, h, s - 2 * t, c, 0);
    add(cx, 0.6f, cz, s - 2 * t, 0.4f, s - 2 * t, c, 0);
}

static void build(int m) {
    nB = nP = nCP = 0; coil = have = 0; stage = 1; wl = -3; nt = 6; nphase = 0; ndied = 0; trun = 0; vx = vy = vz = 0; cyaw = 0; msgT = 0;
    if (m == 0) { // Natural Disaster Survival (tsunami)
        add(0, -0.5f, 0, 58, 2, 58, 0x4B974B, 0); add(0, -1.2f, 0, 64, 1.5f, 64, 0x78350F, 0);
        add(-12, 0.6f, -10, 14, 0.4f, 14, 0xA3A2A5, 0);
        static const float PL[4][2] = {{-18, -16}, {-6, -16}, {-18, -4}, {-6, -4}};
        for (int i = 0; i < 4; i++) { add(PL[i][0], 3.6f, PL[i][1], 1.2f, 5.6f, 1.2f, 0x635F62, 0); add(PL[i][0], 9.4f, PL[i][1], 1.2f, 5.6f, 1.2f, 0x635F62, 0); }
        for (int i = 0; i < 6; i++) { add(-20.2f, 1.0f + i * 0.9f, -15 + i * 1.8f, 2.6f, 0.9f, 2.0f, 0xDA8541, 0); add(-3.8f, 6.9f + i * 0.9f, -5 - i * 1.8f, 2.6f, 0.9f, 2.0f, 0xDA8541, 0); }
        add(-12, 6.4f, -10, 14, 0.5f, 14, 0xCDCDCD, 0); add(-12, 12.2f, -10, 15, 0.6f, 15, 0xC4281C, 0);
        add(14, 0.6f, -8, 14, 0.4f, 12, 0xA3A2A5, 0); add(14, 3.4f, -13.6f, 14, 5.2f, 0.8f, 0xA34B4B, 0);
        add(7.4f, 3.4f, -8, 0.8f, 5.2f, 12, 0xA34B4B, 0); add(20.6f, 3.4f, -8, 0.8f, 5.2f, 12, 0xA34B4B, 0);
        add(10.2f, 3.4f, -2.4f, 5.5f, 5.2f, 0.8f, 0xA34B4B, 0); add(17.8f, 3.4f, -2.4f, 5.5f, 5.2f, 0.8f, 0xA34B4B, 0);
        add(14, 6.3f, -8, 15.2f, 0.7f, 13.2f, 0x6B3226, 0);
        for (int i = 0; i < 3; i++) { float tx = (i - 1) * 18.0f; add(tx, 2.2f, 14, 1.5f, 4.4f, 1.5f, 0x694028, 0); add(tx, 5.5f, 14, 5.5f, 4.2f, 5.5f, 0x287F47, 0); }
        spx = 0; spy = 2; spz = 6;
    } else if (m == 1) { // Mapa das Caixas
        add(0, -0.5f, 0, 120, 1.5f, 120, 0x635F62, 0); add(0, 0.3f, 0, 44, 0.2f, 44, 0x4B974B, 0);
        add(-44, 14, -36, 22, 28, 18, 0xDA8541, 0); add(42, 18, -38, 24, 36, 20, 0x0D69AC, 0);
        add(-46, 12, 28, 20, 24, 20, 0xA3A2A5, 0); add(44, 10, 32, 18, 20, 18, 0xC4281C, 0);
        box4(-10, 4, 13, 7.5f, 1, 0xEAB308);   // Doge
        box4(12, 6, 14, 8.5f, 1, 0xFACC15);    // Minion
        box4(0, -18, 14, 9.5f, 1, 0xEC4899);   // Nyan Cat
        for (int i = 0; i < 8; i++) add(-21 + i * 1.15f, 0.8f + i * 0.9f, 4, 1.6f, 0.8f, 4.5f, 0xDA8541, 0);
        for (int i = 0; i < 9; i++) add(24 - i * 1.15f, 0.8f + i * 0.95f, 6, 1.6f, 0.8f, 4.5f, 0x0D69AC, 0);
        add(-7, 8.2f, -7, 3.2f, 0.6f, 14, 0xF5CD30, 0); add(8, 8.8f, -6, 3.2f, 0.6f, 14, 0x38BDF8, 0);
        pk(-10, 2.2f, 4, 0); pk(12, 2.2f, 6, 1); pk(0, 2.5f, -18, 2);
        spx = 0; spy = 1; spz = 20;
    } else if (m == 2) { // Mega Rainbow Obby
        static const unsigned BC[6] = {0xC4281C, 0xDA8541, 0xF5CD30, 0x4B974B, 0x0D69AC, 0x6B327C};
        add(0, 0, 0, 16, 1.5f, 16, 0xA3A2A5, 0); cp(0, 0.75f, 0);
        for (int i = 0; i < 6; i++) add(sinf(i * 0.45f) * 3.5f, 0.5f + i * 0.45f, -12 - i * 6.5f, 5.4f, 1, 4.4f, BC[i], 0);
        add(0, 3.0f, -52, 12, 1.5f, 12, 0xCDCDCD, 0); cp(0, 3.75f, -52);
        add(0, 3.0f, -66, 9, 1.2f, 16, 0x635F62, 0);
        for (int i = 0; i < 3; i++) add(0, 3.75f, -62 - i * 4, 9, 0.35f, 1.4f, 0xFF0000, 1);
        add(0, 3.0f, -80, 12, 1.5f, 12, 0xCDCDCD, 0); cp(0, 3.75f, -80);
        Box *m1 = add(0, 3.0f, -91, 6, 1, 5.5f, 0x0D69AC, 2); m1->bx = 0; m1->amp = 5.5f; m1->spd = 1.7f; m1->ph = 0;
        Box *m2 = add(0, 3.0f, -101, 6, 1, 5.5f, 0xC4281C, 2); m2->bx = 0; m2->amp = 5.5f; m2->spd = 1.9f; m2->ph = 3.14159f;
        add(0, 3.0f, -112, 12, 1.5f, 12, 0xCDCDCD, 0); cp(0, 3.75f, -112);
        add(-2.2f, 3.1f, -125, 2, 1, 14, 0xF5CD30, 0); add(2.2f, 3.1f, -138, 2, 1, 14, 0x4B974B, 0);
        add(0, 3.5f, -154, 18, 1.5f, 18, 0xF5CD30, 0); cp(0, 4.25f, -154);
        pk(0, 5.8f, -156, 3);
        spx = 0; spy = 1; spz = 0;
    } else { // Speed Run 4
        static const unsigned NC[7] = {0xEF4444, 0xF97316, 0xFACC15, 0x22C55E, 0x06B6D4, 0x3B82F6, 0xEC4899};
        add(0, 0, 0, 16, 1.5f, 16, 0x1E293B, 0);
        float cx = 0, cy = 0, cz = -14;
        for (int i = 0; i < 24; i++) {
            add(cx, cy, cz, 7.5f, 1, 9.5f, NC[i % 7], 0);
            cx += sinf(i * 0.55f) * 5.2f; cy += (i % 4 == 0 ? 0.6f : -0.15f); cz -= 12.2f;
        }
        add(cx, cy + 0.5f, cz - 6, 18, 1.5f, 18, 0xEC4899, 0);
        pk(cx, cy + 4.5f, cz - 8, 4);
        coil = 1; have = 2;
        spx = 0; spy = 1; spz = 0;
    }
    px = spx; py = spy; pz = spz;
}

/* ---------- Fisica ---------- */
static void die(void) {
    px = spx; py = spy; pz = spz; vx = vy = vz = 0;
    if (map == 0 && nphase == 1) ndied = 1;
    msg("OOF!");
}

static int hit(const Box *b) {
    return px + HW > b->x - b->w / 2 && px - HW < b->x + b->w / 2 && pz + HW > b->z - b->d / 2 && pz - HW < b->z + b->d / 2 &&
           py + CH > b->y - b->h / 2 && py < b->y + b->h / 2;
}

static void cycleCoil(void) {
    for (int i = 1; i <= 3; i++) { int c = (coil + i) % 3; if (c == 0 || (have & (1 << c))) { coil = c; break; } }
}

static void physics(float ax, float ay, int jump) {
    float fx = -sinf(cyaw), fz = -cosf(cyaw), rx = cosf(cyaw), rz = -sinf(cyaw);
    float mx = rx * ax - fx * ay, mz = rz * ax - fz * ay, l = sqrtf(mx * mx + mz * mz);
    if (l > 1) { mx /= l; mz /= l; }
    float ws = 10.8f, jp = 13.8f;
    if (coil == 1) ws = 19.5f;
    if (coil == 2) jp = 21.5f;
    vx += (mx * ws - vx) * DT * 14; vz += (mz * ws - vz) * DT * 14;
    if (jump && ground) { vy = jp; ground = 0; }
    vy -= 30 * DT;

    px += vx * DT;
    for (int i = 0; i < nB; i++) if (hit(&B[i])) {
        if (B[i].type == 1) { die(); return; }
        if (vx > 0) px = B[i].x - B[i].w / 2 - HW; else if (vx < 0) px = B[i].x + B[i].w / 2 + HW;
        vx = 0;
    }
    pz += vz * DT;
    for (int i = 0; i < nB; i++) if (hit(&B[i])) {
        if (B[i].type == 1) { die(); return; }
        if (vz > 0) pz = B[i].z - B[i].d / 2 - HW; else if (vz < 0) pz = B[i].z + B[i].d / 2 + HW;
        vz = 0;
    }
    py += vy * DT; ground = 0;
    for (int i = 0; i < nB; i++) if (hit(&B[i])) {
        if (B[i].type == 1) { die(); return; }
        if (vy <= 0) { py = B[i].y + B[i].h / 2; vy = 0; ground = 1; }
        else { py = B[i].y - B[i].h / 2 - CH; vy = 0; }
    }
    if (py < -4.5f) { die(); return; }
    if (hypotf(vx, vz) > 0.6f) { pyaw = atan2f(vx, vz); wt += DT * hypotf(vx, vz) * 1.25f; }
}

static void play(const SceCtrlData *pad, unsigned pr) {
    float ax = (pad->Lx - 128) / 128.0f, ay = (pad->Ly - 128) / 128.0f;
    if (fabsf(ax) < 0.2f) ax = 0;
    if (fabsf(ay) < 0.2f) ay = 0;
    if (pad->Buttons & PSP_CTRL_LTRIGGER) cyaw += 2.2f * DT;
    if (pad->Buttons & PSP_CTRL_RTRIGGER) cyaw -= 2.2f * DT;
    if (pad->Buttons & PSP_CTRL_LEFT) cyaw += 2.2f * DT;
    if (pad->Buttons & PSP_CTRL_RIGHT) cyaw -= 2.2f * DT;
    if (pad->Buttons & PSP_CTRL_UP) cpitch += 1.5f * DT;
    if (pad->Buttons & PSP_CTRL_DOWN) cpitch -= 1.5f * DT;
    if (cpitch < 0.08f) cpitch = 0.08f;
    if (cpitch > 1.25f) cpitch = 1.25f;
    if (pr & PSP_CTRL_START) { state = 0; return; }
    if (pr & PSP_CTRL_CIRCLE) { cycleCoil(); msg(COILN[coil]); }
    if (pr & PSP_CTRL_TRIANGLE) die();

    for (int i = 0; i < nB; i++) if (B[i].type == 2) {
        float nx = B[i].bx + sinf(gt * B[i].spd + B[i].ph) * B[i].amp;
        B[i].dx = nx - B[i].x; B[i].x = nx;
        if (ground && fabsf(py - (B[i].y + B[i].h / 2)) < 0.3f && fabsf(px - B[i].x) < B[i].w / 2 + HW && fabsf(pz - B[i].z) < B[i].d / 2 + HW) px += B[i].dx;
    }
    physics(ax, ay, (pad->Buttons & PSP_CTRL_CROSS) != 0);
    if (msgT > 0) msgT -= DT;

    if (map == 0) {
        nt -= DT;
        if (nphase == 0) {
            wl += (-3 - wl) * DT * 2;
            if (nt <= 0) { nphase = 1; nt = 22; ndied = 0; msg("TSUNAMI! Suba na torre!"); }
        } else {
            wl += ((nt > 4 ? 7.5f : -3.0f) - wl) * DT * 0.9f;
            if (!ndied && py + 1.5f < wl) die();
            if (nt <= 0) {
                nphase = 0; nt = 6;
                if (!ndied) { robux += 50; wins++; msg("SOBREVIVEU! +50 R$"); }
                px = spx; py = spy; pz = spz; vx = vy = vz = 0;
            }
        }
    }
    if (map == 2) for (int i = 0; i < nCP; i++)
        if (i + 1 > stage && hypotf(px - CP[i][0], pz - CP[i][2]) < 3.5f && fabsf(py - CP[i][1]) < 3) {
            stage = i + 1; spx = CP[i][0]; spy = CP[i][1] + 0.3f; spz = CP[i][2]; msg("CHECKPOINT!");
        }
    if (map == 3) trun += DT;

    for (int i = 0; i < nP; i++) {
        Pk *k = &P[i];
        if (k->cool > 0) { k->cool -= DT; continue; }
        float dx = px - k->x, dy = py + 1.5f - k->y, dz = pz - k->z;
        if (dx * dx + dy * dy + dz * dz > 7.8f) continue;
        if (k->kind == 0) { have |= 2; coil = 1; msg("Speed Coil equipada!"); }
        else if (k->kind == 1) { have |= 4; coil = 2; msg("Gravity Coil equipada!"); }
        else if (k->kind == 2) { robux += 50; wins++; k->cool = 5; msg("SEGREDO! +50 R$"); }
        else if (k->kind == 3) { robux += 75; wins++; k->cool = 4; msg("VENCEU O OBBY! +75 R$"); spx = 0; spy = 1; spz = 0; stage = 1; px = spx; py = spy; pz = spz; vx = vy = vz = 0; }
        else { robux += 80; wins++; k->cool = 4; msg("SPEED RUN COMPLETO! +80 R$"); trun = 0; px = spx; py = spy; pz = spz; vx = vy = vz = 0; }
    }
}

static void menu(unsigned pr) {
    if (pr & PSP_CTRL_UP) map = (map + 3) % 4;
    if (pr & PSP_CTRL_DOWN) map = (map + 1) % 4;
    if (pr & PSP_CTRL_SQUARE) shirtI = (shirtI + 1) % 4;
    if (pr & PSP_CTRL_TRIANGLE) pantsI = (pantsI + 1) % 4;
    if (pr & PSP_CTRL_CIRCLE) skinI = (skinI + 1) % 4;
    if (pr & PSP_CTRL_CROSS) { build(map); state = 1; }
}

/* ---------- HUD (texto) ---------- */
static void hud(void) {
    pspDebugScreenSetTextColor(0xFFFFFFFF);
    if (state == 0) {
        TXT(2, 1, "ROBLOX  PSP  Edition");
        for (int i = 0; i < 4; i++) TXT(2, 4 + i * 2, "%c %s", i == map ? '>' : ' ', MAPN[i]);
        TXT(2, 27, "Cima/Baixo: mapa     X: jogar");
        TXT(2, 29, "Quadrado: camisa  Triangulo: calca  O: pele");
        TXT(2, 32, "R$ %d    Vitorias: %d", robux, wins);
        return;
    }
    TXT(1, 0, "%s", MAPN[map]);
    if (map == 0) TXT(1, 1, "%s %d s", nphase ? "TSUNAMI!" : "Intermissao", (int)nt + 1);
    else if (map == 2) TXT(1, 1, "Stage %d/5", stage);
    else if (map == 3) TXT(1, 1, "Tempo %.1f s", trun);
    else TXT(1, 1, "Pegue as Coils e suba nas caixas!");
    if (msgT > 0) TXT(30 - (int)strlen(msgS) / 2, 14, "%s", msgS);
    TXT(1, 32, "R$ %d  Wins %d  Coil: %s", robux, wins, COILN[coil]);
    TXT(1, 33, "X pula | O coil | Tri reset | L/R camera | Start menu");
}

/* ---------- Init ---------- */
static int exitCb(int a, int b, void *c) { running = 0; return 0; }
static int cbThread(SceSize args, void *argp) {
    int id = sceKernelCreateCallback("exit", exitCb, NULL);
    sceKernelRegisterExitCallback(id);
    sceKernelSleepThreadCB();
    return 0;
}

static void initGu(void) {
    sceGuInit();
    sceGuStart(GU_DIRECT, list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, BUF_W);
    sceGuDispBuffer(SCR_W, SCR_H, (void *)FB1, BUF_W);
    sceGuDepthBuffer((void *)(FB1 * 2), BUF_W);
    sceGuOffset(2048 - SCR_W / 2, 2048 - SCR_H / 2);
    sceGuViewport(2048, 2048, SCR_W, SCR_H);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, SCR_W, SCR_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuDisable(GU_CULL_FACE);
    sceGuShadeModel(GU_FLAT);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

int main(void) {
    int t = sceKernelCreateThread("cb", cbThread, 0x11, 0xFA0, 0, NULL);
    if (t >= 0) sceKernelStartThread(t, 0, NULL);
    pspDebugScreenInit();
    pspDebugScreenEnableBackColor(0);
    initGu();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    SceCtrlData pad; unsigned prev = 0; int cur = 0;
    while (running) {
        sceCtrlPeekBufferPositive(&pad, 1);
        unsigned pr = pad.Buttons & ~prev; prev = pad.Buttons;
        if (state == 0) menu(pr); else play(&pad, pr);
        gt += DT;

        sceGuStart(GU_DIRECT, list);
        sceGuClearColor(state && map == 3 ? rgb(0x05070D) : rgb(0x6EB5FF));
        sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
        render();
        sceGuFinish();
        sceGuSync(0, 0);

        pspDebugScreenSetOffset(cur);
        hud();
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();
        cur ^= FB1;
    }
    sceGuTerm();
    sceKernelExitGame();
    return 0;
}
