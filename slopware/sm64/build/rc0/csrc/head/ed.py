p='/path/to/sm64/build/p14/head/run2.c'; s=open(p).read()
def r(a,b):
    global s
    assert s.count(a)==1,(a,s.count(a)); s=s.replace(a,b)
r("static void tri(int a, int b, int c) {","""static const uint8_t *texs[64]; static int ntex;
static int texid(void) { int i; for (i = 0; i < ntex && texs[i] != timg; i++); if (i == ntex && ntex < 63) { texs[ntex++] = timg; } return i; }
static void tri(int a, int b, int c) {""")
r("tex_on ? 1 + tfmt : 0 }","tex_on ? (tfmt == 0 ? 100 + texid() : 1 + tfmt) : 0 }")
r("static char pool[","""#include "src/goddard/gd_types.h"
extern struct GdObj *gGdObjectList; extern struct GdControl gGdCtrl;
extern void grabbable_joint_update_func(struct ObjJoint *), eye_joint_update_func(struct ObjJoint *);
static struct ObjJoint *J[32]; static int nj;
static void joints(void) { struct GdObj *o; for (o = gGdObjectList; o; o = o->next) if (o->type == OBJ_TYPE_JOINTS && (((struct ObjJoint *) o)->updateFunc == grabbable_joint_update_func || ((struct ObjJoint *) o)->updateFunc == eye_joint_update_func)) { J[nj++] = (struct ObjJoint *) o; } }
static char pool[""")
r("        gd_copy_p1_contpad(&pad);\n","""        if (c > 6) { /* which joint; it is held at 80 across, or (which + 100) 80 up */
            int w = atoi(v[6]);
            if (!nj) { joints(); if (w < 0) { for (i = 0; i < nj; i++) printf("joint %d %s %g %g %g\\n", i, J[i]->updateFunc == eye_joint_update_func ? "eye" : "grab", J[i]->initPos.x, J[i]->initPos.y, J[i]->initPos.z); } }
            pad.button = f > 5 && w != -3 ? 0x8000 : 0; pad.stick_x = f < 40 ? -80 : 0; pad.stick_y = f < 40 ? -80 : 0;
            if (w >= 0) { struct ObjJoint *q = J[w % 100]; q->mat128[3][0] = q->initPos.x + (w < 100 ? 80 : 0); q->mat128[3][1] = q->initPos.y + (w >= 100 ? 80 : 0); q->velocity.x = q->velocity.y = q->velocity.z = 0; if (f == n - 1) printf("held\\n"); }
        }
        gd_copy_p1_contpad(&pad);
""")
r("        gd_vblank(); gd_vblank();\n","        if (c > 6 && atoi(v[6]) >= 0 && f == n - 1) { struct ObjJoint *q = J[atoi(v[6]) % 100]; printf(\"offset %g %g %g\\n\", q->mat128[3][0] - q->initPos.x, q->mat128[3][1] - q->initPos.y, q->mat128[3][2] - q->initPos.z); }\n        gd_vblank(); gd_vblank();\n")
r("        Gfx *g = gdm_gettestdl(kind);\n","""        Gfx *g = gdm_gettestdl(kind);
        if (c > 7) { struct GdObj *o; static FILE *lf; if (!lf) lf = fopen(v[7], "w");
            if (f == 0 || f == 3) for (o = gGdObjectList; o; o = o->next) if (o->type == OBJ_TYPE_CAMERAS) { struct ObjCamera *q = (void *) o; printf("camera f%x zoom %d of %d turn %g %g smooth %g:", q->flags, q->zoomLevel, q->maxZoomLevel, q->unk134.x, q->unk134.y, q->unk17C); for (i = 0; i < 4; i++) printf(" (%g %g %g)", q->zoomPositions[i].x, q->zoomPositions[i].y, q->zoomPositions[i].z); puts(""); }
            fprintf(lf, "%d", f);
            for (o = gGdObjectList; o; o = o->next) { if (o->type == OBJ_TYPE_CAMERAS) { struct ObjCamera *q = (void *) o; fprintf(lf, " C %g %g %g", q->unk40.x, q->unk40.y, q->unk40.z); }
                if (o->type == OBJ_TYPE_LIGHTS) { struct ObjLight *l = (void *) o; fprintf(lf, " L %x %g %g %g %g %g %g %g", l->flags, l->position.x, l->position.y, l->position.z, l->colour.r, l->colour.g, l->colour.b, l->unk30); }
                if (o->type == OBJ_TYPE_PARTICLES && ((struct ObjParticle *) o)->unk60 == 3) { struct ObjParticle *q = (void *) o; fprintf(lf, " P %d %g %g %g", (int) q->unk64, q->pos.x, q->pos.y, q->pos.z); } }
            fprintf(lf, "\\n"); }
""")
r("int w = atoi(v[6]);","int w = atoi(v[6]), side = w == -2 ? 80 : -80;")
r("pad.stick_x = f < 40 ? -80 : 0; pad.stick_y = f < 40 ? -80 : 0;","pad.stick_x = f < 40 && w != -3 ? side : 0; pad.stick_y = f < 40 && w != -3 ? -80 : 0;")
open(p,'w').write(s)
