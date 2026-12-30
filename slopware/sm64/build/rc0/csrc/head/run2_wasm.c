/* runs the original's src/goddard and draws its display lists: run FRAMES OUTFOLDER KIND(2 title, 3 game over) [keys] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <PR/gbi.h>
#include <PR/os_cont.h>
extern void gdm_init(void *, unsigned); extern void gdm_setup(void); extern void gdm_maketestdl(int); extern Gfx *gdm_gettestdl(int); extern void gd_vblank(void); extern void gd_copy_p1_contpad(OSContPad *);
typedef float M[4][4];
static M P, S[32]; static int sp; static M MVP;
static Lights7 L; static int nl; static float LC[8][3], LD[8][3], AMB[3];
static struct { float x, y, z, w; float s, t; float c[4]; } V[64];
static uint8_t img[240][320][3]; static float zb[240][320];
static unsigned geom; static int tex_on; static float ts, tt; static const uint8_t *timg; static int tfmt, tsiz, tw = 32, th = 32;
static int unknown[256]; static float tox, toy, prim[4], env[4], fill[3]; static int zcmp, lit; static long tris; static uint64_t comb; static uint32_t other, fillc;
static FILE *dump;
static void mul(M o, M a, M b) { M r; int i, j, k; for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) { r[i][j] = 0; for (k = 0; k < 4; k++) r[i][j] += a[i][k] * b[k][j]; } memcpy(o, r, sizeof(M)); }
static void unmtx(M o, const Mtx *m) { const int32_t *a = (const int32_t *) m; int i, j; for (i = 0; i < 4; i++) for (j = 0; j < 2; j++) { int32_t hi = a[i * 2 + j], lo = a[8 + i * 2 + j]; o[i][2 * j] = ((int32_t) ((hi & 0xffff0000) | ((uint32_t) lo >> 16))) / 65536.f; o[i][2 * j + 1] = ((int32_t) (((uint32_t) hi << 16) | (lo & 0xffff))) / 65536.f; } }
static void texel(float s, float t, float *c) {
    int x = ((int) floorf(s) % tw + tw) % tw, y = ((int) floorf(t) % th + th) % th;
    c[0] = c[1] = c[2] = c[3] = 1;
    if (!timg) return;
    if (tfmt == 0) { unsigned v = timg[2 * (y * tw + x)] << 8 | timg[2 * (y * tw + x) + 1]; c[0] = (v >> 11 & 31) / 31.f; c[1] = (v >> 6 & 31) / 31.f; c[2] = (v >> 1 & 31) / 31.f; c[3] = v & 1; }
    else { unsigned v = timg[y * tw + x]; c[0] = c[1] = c[2] = (v >> 4) / 15.f; c[3] = (v & 15) / 15.f; }
}
static const uint8_t *texs[64]; static int ntex;
static int texid(void) { int i; for (i = 0; i < ntex && texs[i] != timg; i++); if (i == ntex && ntex < 63) { texs[ntex++] = timg; } return i; }
static void tri(int a, int b, int c) {
    float x[3], y[3], z[3]; int v[3] = { a, b, c }, i, X, Y;
    tris++;
    if (dump) for (i = 0; i < 3; i++) { float o[7] = { V[v[i]].x, V[v[i]].y, V[v[i]].w, V[v[i]].c[0], V[v[i]].c[1], V[v[i]].c[2], tex_on ? (tfmt == 0 ? 100 + texid() : 1 + tfmt) : 0 }; fwrite(o, 4, 7, dump); }
    for (i = 0; i < 3; i++) { if (V[v[i]].w <= 0) return; x[i] = 160 + 160 * V[v[i]].x / V[v[i]].w; y[i] = 120 - 120 * V[v[i]].y / V[v[i]].w; z[i] = V[v[i]].z / V[v[i]].w; }
    float A = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if ((geom & G_CULL_BACK) && A > 0) return;
    if (A == 0) return;
    int x0 = fmaxf(0, floorf(fminf(x[0], fminf(x[1], x[2])))), x1 = fminf(319, ceilf(fmaxf(x[0], fmaxf(x[1], x[2])))), y0 = fmaxf(0, floorf(fminf(y[0], fminf(y[1], y[2])))), y1 = fminf(239, ceilf(fmaxf(y[0], fmaxf(y[1], y[2]))));
    for (Y = y0; Y <= y1; Y++) for (X = x0; X <= x1; X++) {
        float px = X + .5f, py = Y + .5f, u, w1, w2, w0, Z, col[4], tx[4];
        w1 = ((px - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (py - y[0])) / A; w2 = ((x[1] - x[0]) * (py - y[0]) - (px - x[0]) * (y[1] - y[0])) / A; w0 = 1 - w1 - w2;
        if (w0 < 0 || w1 < 0 || w2 < 0) continue;
        Z = w0 * z[0] + w1 * z[1] + w2 * z[2];
        if ((geom & G_ZBUFFER) && Z > zb[Y][X]) continue;
        for (i = 0; i < 4; i++) col[i] = w0 * V[a].c[i] + w1 * V[b].c[i] + w2 * V[c].c[i];
        if (tex_on) { texel((w0 * V[a].s + w1 * V[b].s + w2 * V[c].s) / 32 - tox, (w0 * V[a].t + w1 * V[b].t + w2 * V[c].t) / 32 - toy, tx);
            if (tfmt == 3) { for (i = 0; i < 3; i++) col[i] = fminf(1, col[i] + (prim[i] - col[i]) * tx[0]); }      /* the shine */
            else { if (tx[3] < .5f) continue; for (i = 0; i < 3; i++) col[i] = tx[i]; } }
        for (i = 0; i < 3; i++) img[Y][X][i] = fminf(255, 255 * col[i]);
        if (geom & G_ZBUFFER) zb[Y][X] = Z;
    }
}

static void run(const Gfx *g) {
    int i, j, k;
    for (;; g++) {
        uintptr_t a = g->words.w0, b = g->words.w1; unsigned op = a >> 24 & 255;
        switch (op) {
            case G_DL & 255: run((const Gfx *) b); if (a >> 16 & 255) return; break;
            case G_ENDDL & 255: return;
            case G_MTX & 255: { M m; unsigned f = (a & 255) ^ G_MTX_PUSH; unmtx(m, (const Mtx *) b);
                if (f & G_MTX_PROJECTION) { if (f & G_MTX_LOAD) memcpy(P, m, sizeof m); else mul(P, m, P); }
                else { if (f & G_MTX_PUSH) { memcpy(S[sp + 1], S[sp], sizeof m); sp++; } if (f & G_MTX_LOAD) memcpy(S[sp], m, sizeof m); else mul(S[sp], m, S[sp]); } break; }
            case G_POPMTX & 255: sp -= b / 64; if (sp < 0) sp = 0; break;
            case G_MOVEMEM & 255: { unsigned idx = a & 255, off = (a >> 8 & 255) * 8;
                if (idx == G_MV_LIGHT) { int n = off / 24 - 2; const Light *l = (const Light *) b; if (n >= 0 && n < 8) { for (i = 0; i < 3; i++) { LC[n][i] = l->l.col[i] / 255.f; LD[n][i] = l->l.dir[i] / 127.f; } } else { static int once; if (!once++) printf("lookat %d\n", n); } } break; }
            case G_MOVEWORD & 255: { unsigned idx = a >> 16 & 255; if (idx == G_MW_NUMLIGHT) nl = b / 24; break; }
            case G_GEOMETRYMODE & 255: geom = (geom & (a & 0xffffff)) | b; break;
            case G_TEXTURE & 255: tex_on = (a >> 1 & 127) != 0; ts = (b >> 16 & 65535) / 65536.f; tt = (b & 65535) / 65536.f; break;
            case G_SETTIMG & 255: timg = (const uint8_t *) b; tfmt = a >> 21 & 7; tsiz = a >> 19 & 3; break;
            case G_VTX & 255: { int n = a >> 12 & 255, v0 = (a >> 1 & 127) - n; const Vtx *v = (const Vtx *) b; M m; mul(m, S[sp], P);
                for (i = 0; i < n; i++, v++) { float p[4] = { v->v.ob[0], v->v.ob[1], v->v.ob[2], 1 }, o[4]; k = v0 + i;
                    for (j = 0; j < 4; j++) o[j] = p[0] * m[0][j] + p[1] * m[1][j] + p[2] * m[2][j] + p[3] * m[3][j];
                    V[k].x = o[0]; V[k].y = o[1]; V[k].z = o[2]; V[k].w = o[3]; V[k].s = v->v.tc[0] * ts; V[k].t = v->v.tc[1] * tt; V[k].c[3] = 1;
                    if (geom & G_LIGHTING) { float N[3], q; int l; for (j = 0; j < 3; j++) N[j] = v->n.n[0] * S[sp][0][j] + v->n.n[1] * S[sp][1][j] + v->n.n[2] * S[sp][2][j];
                        q = sqrtf(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]); if (q) for (j = 0; j < 3; j++) N[j] /= q;
                        for (j = 0; j < 3; j++) V[k].c[j] = LC[nl][j];
                        for (l = 0; l < nl; l++) { float d = N[0] * LD[l][0] + N[1] * LD[l][1] + N[2] * LD[l][2]; if (d > 0) for (j = 0; j < 3; j++) V[k].c[j] += d * LC[l][j]; }
                        if (geom & G_TEXTURE_GEN) { V[k].s = (N[0] + 1) * 16 * 32; V[k].t = (N[1] + 1) * 16 * 32; }
                    } else for (j = 0; j < 3; j++) V[k].c[j] = v->v.cn[j] / 255.f;
                    for (j = 0; j < 3; j++) if (V[k].c[j] > 1) V[k].c[j] = 1; }
                break; }
            case G_TRI1 & 255: tri((a >> 16 & 255) / 2, (a >> 8 & 255) / 2, (a & 255) / 2); break;
            case G_TRI2 & 255: tri((a >> 16 & 255) / 2, (a >> 8 & 255) / 2, (a & 255) / 2); tri((b >> 16 & 255) / 2, (b >> 8 & 255) / 2, (b & 255) / 2); break;
            case G_SETPRIMCOLOR & 255: for (i = 0; i < 3; i++) prim[i] = (b >> (24 - 8 * i) & 255) / 255.f; break;
            case G_SETTILESIZE & 255: tox = (a >> 12 & 4095) / 4.f; toy = (a & 4095) / 4.f; break;
            default: unknown[op]++;
        }
    }
}
#include "src/goddard/gd_types.h"
extern struct GdObj *gGdObjectList; extern struct GdControl gGdCtrl;
extern void grabbable_joint_update_func(struct ObjJoint *), eye_joint_update_func(struct ObjJoint *);
static struct ObjJoint *J[32]; static int nj;
static void joints(void) { struct GdObj *o; for (o = gGdObjectList; o; o = o->next) if (o->type == OBJ_TYPE_JOINTS && (((struct ObjJoint *) o)->updateFunc == grabbable_joint_update_func || ((struct ObjJoint *) o)->updateFunc == eye_joint_update_func)) { J[nj++] = (struct ObjJoint *) o; } }
static char pool[0x100000 * 8];
int main(int c, char **v) {
    int n = atoi(v[1]), kind = atoi(v[3]), f, i; OSContPad pad; char name[300]; FILE *key = c > 4 ? fopen(v[4], "r") : 0;
    memset(&pad, 0, sizeof pad);
    gdm_init(pool, sizeof pool); { static char more[0x400000]; extern void *gd_add_mem_to_heap(unsigned, void *, unsigned char); gd_add_mem_to_heap(sizeof more, more, 0x0F); } gdm_setup(); gdm_maketestdl(kind);
    for (f = 0; f < n; f++) {
        if (key) { int b, x, y; if (fscanf(key, "%d %d %d", &b, &x, &y) == 3) { pad.button = b; pad.stick_x = x; pad.stick_y = y; } }
        if (c > 6) { /* which joint; it is held at 80 across, or (which + 100) 80 up */
            int w = atoi(v[6]), side = w == -2 ? 80 : -80;
            if (!nj) { joints(); if (w < 0) { for (i = 0; i < nj; i++) printf("joint %d %s %g %g %g\n", i, J[i]->updateFunc == eye_joint_update_func ? "eye" : "grab", J[i]->initPos.x, J[i]->initPos.y, J[i]->initPos.z); } }
            pad.button = f > 5 && w != -3 ? 0x8000 : 0; pad.stick_x = f < 40 && w != -3 ? side : 0; pad.stick_y = f < 40 && w != -3 ? -80 : 0;
            if (w >= 0) { struct ObjJoint *q = J[w % 100]; q->mat128[3][0] = q->initPos.x + (w < 100 ? 80 : 0); q->mat128[3][1] = q->initPos.y + (w >= 100 ? 80 : 0); q->velocity.x = q->velocity.y = q->velocity.z = 0; if (f == n - 1) printf("held\n"); }
        }
        gd_copy_p1_contpad(&pad);
        Gfx *g = gdm_gettestdl(kind);
        if (c > 7) { struct GdObj *o; static FILE *lf; if (!lf) lf = fopen(v[7], "w");
            if (f == 0 || f == 3) for (o = gGdObjectList; o; o = o->next) if (o->type == OBJ_TYPE_CAMERAS) { struct ObjCamera *q = (void *) o; printf("camera f%x zoom %d of %d turn %g %g smooth %g:", q->flags, q->zoomLevel, q->maxZoomLevel, q->unk134.x, q->unk134.y, q->unk17C); for (i = 0; i < 4; i++) printf(" (%g %g %g)", q->zoomPositions[i].x, q->zoomPositions[i].y, q->zoomPositions[i].z); puts(""); }
            fprintf(lf, "%d", f);
            for (o = gGdObjectList; o; o = o->next) { if (o->type == OBJ_TYPE_CAMERAS) { struct ObjCamera *q = (void *) o; fprintf(lf, " C %g %g %g", q->unk40.x, q->unk40.y, q->unk40.z); }
                if (o->type == OBJ_TYPE_LIGHTS) { struct ObjLight *l = (void *) o; fprintf(lf, " L %x %g %g %g %g %g %g %g", l->flags, l->position.x, l->position.y, l->position.z, l->colour.r, l->colour.g, l->colour.b, l->unk30); }
                if (o->type == OBJ_TYPE_PARTICLES && ((struct ObjParticle *) o)->unk60 == 3) { struct ObjParticle *q = (void *) o; fprintf(lf, " P %d %g %g %g", (int) q->unk64, q->pos.x, q->pos.y, q->pos.z); } }
            fprintf(lf, "\n"); }
        memset(img, 40, sizeof img); for (i = 0; i < 240 * 320; i++) zb[0][i] = 1e9f;
        tris = 0; sp = 0; { static long at; int z = 0; if (c > 5) { if (!dump) dump = fopen(v[5], "wb"); at = ftell(dump); fwrite(&z, 4, 1, dump); } run(g); if (dump) { z = tris; fseek(dump, at, 0); fwrite(&z, 4, 1, dump); fseek(dump, 0, 2); } }
        if (f % 10 == 0 || f == n - 1) { sprintf(name, "%s/%04d.ppm", v[2], f); FILE *o = fopen(name, "wb"); fprintf(o, "P6 320 240 255\n"); fwrite(img, 1, sizeof img, o); fclose(o); }
        if (f < 3) printf("frame %d: %ld triangles\n", f, tris);
        if (c > 6 && atoi(v[6]) >= 0 && f == n - 1) { struct ObjJoint *q = J[atoi(v[6]) % 100]; printf("offset %g %g %g\n", q->mat128[3][0] - q->initPos.x, q->mat128[3][1] - q->initPos.y, q->mat128[3][2] - q->initPos.z); }
        gd_vblank(); gd_vblank();
    }
    for (i = 0; i < 256; i++) if (unknown[i]) printf("op %02x %d  ", i, unknown[i]);
    puts(""); return 0;
}
