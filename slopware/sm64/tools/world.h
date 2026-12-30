/* What tools/import_world.py makes and tools/build_world.c takes */
#define IMP_FLAG_DECAL 1
#define IMP_FLAG_DOUBLE 2
struct ImpTri { unsigned short v[3]; unsigned char color, flags, room, group; short tex; double uv[2][4]; }; /* u = uv[0] . (x, y, z, 1), in periods */
struct ImpTex { unsigned short id; unsigned char color[16]; }; /* which of textures.bin, its 16 colours here */
struct ImpLevel { const char *name; const short (*verts)[3]; const struct ImpTri *tris; const struct ImpTex *tex;
    unsigned short numVerts, numTris, numTex; unsigned char groundColor; unsigned short pal[192], sky[16]; };
