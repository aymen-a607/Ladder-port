// Ladders port (stage 1, no animations yet)
// Original CLEO mod by Junior_Djjr - MixMods.com.br
#include <mod/amlmod.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

MYMOD(net.me.ladders, LaddersPort, 0.1, Me)

#define BASE "/storage/emulated/0/Android/data/com.rockstargames.gtasa/files/"

struct Vec { float x, y, z; };
struct Ladder { float bx, by, bz, bm, tx, ty, tz, tm, angle, speed; };

static Ladder ladders[256];
static int count = 0, active = -1;
static float climbZ = 0;
static double lastTime = 0;

static void* (*FindPlayerPed)(int);
static void* (*GetPad)(int);
static short (*WalkUpDown)(void*);

static void Log(const char* msg, int n = 0)
{
    FILE* f = fopen(BASE "ladders.log", "a");
    if(f) { fprintf(f, "%s %d\n", msg, n); fclose(f); }
}

static void LoadIni()
{
    static const char* keys[10] = { "BottomX", "BottomY", "BottomZ", "BottomMargin",
        "TopX", "TopY", "TopZ", "TopMargin", "Angle", "MoveSpeed" };
    FILE* f = fopen(BASE "Ladders.ini", "r");
    if(!f) { Log("Ladders.ini not found"); return; }
    char line[128], key[32];
    float v;
    while(fgets(line, sizeof(line), f))
    {
        if(line[0] == '[' && count < 256) { memset(&ladders[count++], 0, sizeof(Ladder)); continue; }
        if(!count || sscanf(line, " %31[A-Za-z] = %f", key, &v) != 2) continue;
        for(int i = 0; i < 10; ++i)
            if(!strcmp(key, keys[i])) ((float*)&ladders[count - 1])[i] = v;
    }
    fclose(f);
    Log("ladders loaded:", count);
}

// 64-bit: CEntity::m_matrix at 0x18, position inside matrix at 0x30
static Vec* PedPos(void* ped)
{
    char* matrix = *(char**)((char*)ped + 0x18);
    return matrix ? (Vec*)(matrix + 0x30) : NULL;
}

static bool Near(const Vec& p, float x, float y, float z, float r)
{
    float dx = p.x - x, dy = p.y - y, dz = p.z - z;
    return dx * dx + dy * dy < r * r && dz > -1.5f && dz < 1.5f;
}

static void Update()
{
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    double now = ts.tv_sec + ts.tv_nsec * 1e-9;
    float dt = (float)(now - lastTime);
    lastTime = now;
    if(dt > 0.05f) dt = 0.05f;

    void* ped = FindPlayerPed(0);
    void* pad = GetPad(0);
    if(!ped || !pad) { active = -1; return; }
    Vec* pos = PedPos(ped);
    if(!pos) return;

    short stick = WalkUpDown(pad); // negative = up
    int dir = stick < -40 ? 1 : (stick > 40 ? -1 : 0);

    if(active < 0)
    {
        for(int i = 0; i < count; ++i)
        {
            Ladder& l = ladders[i];
            if(dir > 0 && Near(*pos, l.bx, l.by, l.bz, l.bm)) climbZ = l.bz + 0.1f;
            else if(dir < 0 && Near(*pos, l.tx, l.ty, l.tz, l.tm)) climbZ = l.tz - 0.1f;
            else continue;
            active = i;
            Log("start ladder", i + 1);
            break;
        }
        return;
    }

    Ladder& l = ladders[active];
    // if the player is far away (death, teleport, mission) stop climbing
    float dx = pos->x - l.bx, dy = pos->y - l.by;
    if(dx * dx + dy * dy > 25.0f) { active = -1; return; }

    climbZ += dir * l.speed * 3.0f * dt; // change 3.0f to tune speed

    if(climbZ >= l.tz)      { *pos = { l.tx, l.ty, l.tz }; active = -1; }
    else if(climbZ <= l.bz) { *pos = { l.bx, l.by, l.bz }; active = -1; }
    else                    { *pos = { l.bx, l.by, climbZ }; }
}

DECL_HOOKv(GameProcess)
{
    GameProcess();
    Update();
}

ON_MOD_LOAD()
{
    void* h = aml->GetLibHandle("libGTASA.so");
    if(!h) { Log("libGTASA not found"); return; }

    FindPlayerPed = (void*(*)(int))aml->GetSym(h, "_Z13FindPlayerPedi");
    GetPad = (void*(*)(int))aml->GetSym(h, "_ZN4CPad6GetPadEi");
    WalkUpDown = (short(*)(void*))aml->GetSym(h, "_ZN4CPad16GetPedWalkUpDownEv");

    Log("FindPlayerPed", FindPlayerPed != NULL);
    Log("GetPad", GetPad != NULL);
    Log("WalkUpDown", WalkUpDown != NULL);
    if(!FindPlayerPed || !GetPad || !WalkUpDown) return;

    LoadIni();
    HOOKSYM(GameProcess, h, "_ZN5CGame7ProcessEv");
    Log("mod ready");
}
