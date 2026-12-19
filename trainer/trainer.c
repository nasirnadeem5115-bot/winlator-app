/* Stronghold Crusader trainer (single-player, personal use).
   Standalone Win32 .exe: run it in the SAME Winlator container as the game.
   It finds the game process, checks the exe is the expected build, and only then
   reads/writes memory. On a different build it changes nothing. */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>

typedef struct { const char *name; const char *icon; DWORD off; int give; int page; } Item;
/* off = offset from image base 0x400000 */
static Item items[] = {
 {"Gold",      "$",  0xDF2938, 1000, 0},
 {"Wood",      "W",  0xDF2904, 20, 0},
 {"Stone",     "S",  0xDF290C, 20, 0},
 {"Iron",      "I",  0xDF2914, 20, 0},
 {"Pitch",     "P",  0xDF2918, 8, 0},
 {"Hops",      "H",  0xDF2908, 10, 0},
 {"Wheat",     "Wh", 0xDF2920, 10, 1},
 {"Flour",     "Fl", 0xDF293C, 10, 1},
 {"Bread",     "Br", 0xDF2924, 20, 1},
 {"Cheese",    "Ch", 0xDF2928, 20, 1},
 {"Meat",      "Me", 0xDF292C, 20, 1},
 {"Fruit",     "Fr", 0xDF2930, 20, 1},
 {"Ale",       "Al", 0xDF2934, 10, 1},
 {"Bows",      "Bo", 0xDF2940, 5, 2},
 {"Crossbows", "Cb", 0xDF2944, 5, 2},
 {"Spears",    "Sp", 0xDF2948, 5, 2},
 {"Pikes",     "Pk", 0xDF294C, 5, 2},
 {"Maces",     "Mc", 0xDF2950, 5, 2},
 {"Swords",    "Sw", 0xDF2954, 5, 2},
 {"Leather Armour","La", 0xDF2958, 5, 2},
 {"Metal Armour",  "Ma", 0xDF295C, 5, 2},
};
#define N (int)(sizeof(items)/sizeof(items[0]))
#define FLOOR_TOTAL 9999   /* gold */
#define FLOOR_OTHER 50     /* every other resource */
#define ID_GIVE 1000
#define ID_ON   2000
#define ID_PAGE 3000
#define ID_ALLON 3100
#define ID_ALLOFF 3101
#define ID_SCAN 3200
#define ID_NEXT 3201
#define ID_EDIT 3202
#define IMAGE_BASE 0x400000u

static HWND g_edit, g_wnd, g_status, g_name[64], g_now[64], g_give[64], g_on[64], g_tab[3];
static int g_state[64], g_page = 0, g_ok = 0, g_hp_applied = 0;
static HBRUSH g_bg;
static HFONT g_font;
static HANDLE g_proc = 0;
static char g_gamedir[MAX_PATH] = "";
static DWORD g_pid = 0;
static char g_msg[160] = "Waiting for game...";

static DWORD find_game(void) {
    PROCESSENTRY32 pe; pe.dwSize = sizeof(pe);
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    DWORD pid = 0;
    if (s == INVALID_HANDLE_VALUE) return 0;
    if (Process32First(s, &pe)) do {
        char n[MAX_PATH]; int k;
        for (k = 0; pe.szExeFile[k] && k < MAX_PATH - 1; k++) n[k] = (char)tolower((unsigned char)pe.szExeFile[k]);
        n[k] = 0;
        if (strstr(n, "stronghold") && strstr(n, ".exe") && !strstr(n, "trainer")) { pid = pe.th32ProcessID; break; }
    } while (Process32Next(s, &pe));
    CloseHandle(s);
    return pid;
}

static int rd(DWORD va, void *buf, SIZE_T n) {
    SIZE_T got = 0;
    return g_proc && ReadProcessMemory(g_proc, (LPCVOID)(ULONG_PTR)va, buf, n, &got) && got == n;
}
static int wr(DWORD va, const void *buf, SIZE_T n) {
    SIZE_T got = 0;
    return g_proc && WriteProcessMemory(g_proc, (LPVOID)(ULONG_PTR)va, buf, n, &got) && got == n;
}
/* g_goldva != 0 means the gold address was found by scanning; other items sit at fixed distances from gold */
static DWORD g_goldva = 0;
static DWORD item_va(int i) {
    if (g_goldva) return g_goldva + (items[i].off - items[0].off);
    return IMAGE_BASE + items[i].off;
}
static int readv(int i, DWORD *v) { return rd(item_va(i), v, 4); }
static int writev(int i, DWORD v) { return wr(item_va(i), &v, 4); }

/* ---- Find Gold: scan writable memory for the gold number shown in the game ---- */
#define MAX_CAND 400000
static DWORD *g_cand = 0;
static int g_ncand = 0;

static void scan_first(DWORD val) {
    MEMORY_BASIC_INFORMATION mbi;
    ULONG_PTR a = 0x10000;
    static BYTE buf[1 << 16];
    g_ncand = 0;
    if (!g_cand) g_cand = (DWORD *)HeapAlloc(GetProcessHeap(), 0, MAX_CAND * sizeof(DWORD));
    if (!g_cand || !g_proc) return;
    while (a < 0x7FFE0000 && VirtualQueryEx(g_proc, (LPCVOID)a, &mbi, sizeof(mbi)) == sizeof(mbi)) {
        ULONG_PTR base = (ULONG_PTR)mbi.BaseAddress, end = base + mbi.RegionSize;
        DWORD pr = mbi.Protect;
        if (mbi.State == MEM_COMMIT && !(pr & (PAGE_GUARD | PAGE_NOACCESS)) &&
            (pr & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) {
            ULONG_PTR p;
            for (p = base; p < end; p += sizeof(buf)) {
                SIZE_T n = (SIZE_T)(end - p < sizeof(buf) ? end - p : sizeof(buf)), got = 0, k;
                if (!ReadProcessMemory(g_proc, (LPCVOID)p, buf, n, &got)) continue;
                for (k = 0; k + 4 <= got; k += 4)
                    if (*(DWORD *)(buf + k) == val && g_ncand < MAX_CAND) g_cand[g_ncand++] = (DWORD)(p + k);
            }
        }
        a = end;
    }
}

static void scan_next(DWORD val) {
    int i, j = 0;
    for (i = 0; i < g_ncand; i++) {
        DWORD v;
        if (rd(g_cand[i], &v, 4) && v == val) g_cand[j++] = g_cand[i];
    }
    g_ncand = j;
}

/* when few candidates remain, prefer the one inside the exe image (static data) */
static int pick_gold(void) {
    int i, best = -1;
    if (g_ncand < 1 || g_ncand > 8) return 0;
    for (i = 0; i < g_ncand; i++)
        if (g_cand[i] >= IMAGE_BASE && g_cand[i] < 0x2000000) { if (best >= 0) return 0; best = i; }
    if (best < 0) { if (g_ncand == 1) best = 0; else return 0; }
    g_goldva = g_cand[best];
    return 1;
}

/* Known builds (found by analysing both exes). In each, "mov [player-1 gold],eax" sits at sigva,
   and every resource of a player is a 4-byte field at a fixed distance from gold (item_va()). */
static const struct { const char *name; DWORD sigva; BYTE sig[5]; DWORD goldva; DWORD bldva; } builds[] = {
    {"Extreme",  0x40C5B8, {0xA3, 0x38, 0x29, 0x1F, 0x01}, 0x11F2938, 0xF989A0},
    {"Crusader", 0x40C5A8, {0xA3, 0xF8, 0xFC, 0x15, 0x01}, 0x115FCF8, 0xF98520},
};
static const char *g_build = "";
static DWORD g_bldva = 0;
static int verify(void) {
    int k; BYTE b[5];
    for (k = 0; k < (int)(sizeof(builds) / sizeof(builds[0])); k++) {
        if (rd(builds[k].sigva, b, 5) && memcmp(b, builds[k].sig, 5) == 0) {
            g_goldva = builds[k].goldva; g_bldva = builds[k].bldva; g_build = builds[k].name; return 1;
        }
    }
    return 0;
}

static void attach(void) {
    DWORD pid = find_game();
    if (pid == g_pid && g_proc) {
        DWORD code = 0;
        if (GetExitCodeProcess(g_proc, &code) && code == STILL_ACTIVE) return;
    }
    if (g_proc) { CloseHandle(g_proc); g_proc = 0; }
    g_pid = 0; g_ok = 0; g_goldva = 0; g_bldva = 0; g_hp_applied = 0; g_ncand = 0;
    if (!pid) { strcpy(g_msg, "Game not running. Start Stronghold first, then this trainer."); return; }
    g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!g_proc) { strcpy(g_msg, "Cannot open game process (run both in the same container)."); return; }
    g_pid = pid;
    { DWORD n = sizeof(g_gamedir); char *sl; g_gamedir[0] = 0;
      if (QueryFullProcessImageNameA(g_proc, 0, g_gamedir, &n)) { sl = strrchr(g_gamedir, 0x5C); if (sl) sl[1] = 0; else g_gamedir[0] = 0; } }
    g_ok = verify();
    if (g_ok) sprintf(g_msg, "Connected to Stronghold %s. Trainer ACTIVE.", g_build);
    else strcpy(g_msg, "Game found but build not recognised. Use Find gold below.");
}


/* ---- Bridge: the Winlator app overlay talks to us through C:\shtrainer\cmd.txt / status.txt ---- */
static const struct { const char *g; int a, b; } groups[] = {
    {"gold", 0, 0}, {"wood", 1, 1}, {"stone", 2, 2}, {"iron", 3, 3}, {"pitch", 4, 4},
    {"food", 5, 12}, {"weapons", 13, 20},
};
static const char *g_dir = "C:\\shtrainer\\";
static int g_bridge = 0;
static long g_seq = -1;


/* ---- Stats & unit health. Verified layout: every player stat sits at a fixed distance from gold
   (identical in both builds, same as the public Cheat Engine tables): popularity = gold-0x4AC (int, 0..10000 = 0..100%),
   peasant spawn counter = pop+0xC, housing capacity = pop+0x14, power bar (Extreme) = pop+0x3974 (int). ---- */
static int g_x_pop = 0, g_x_pop2 = 0, g_x_pow = 0, g_x_hp = 0;
static DWORD pop_va(void) { return g_goldva - 0x4AC; }
static int is_extreme(void) { return g_build && g_build[0] == 'E'; }

/* Unit-damage code (same instruction in both builds, found by byte search). kind 0: sub [edi+esi+9DC],eax  1: sub [esi+edi+9DC],ecx  2: sub [esi+9DC],eax */
typedef struct { DWORD va[3]; } HpSites;
static const HpSites hp_ex = {{0x5316D4, 0x532423, 0x532914}};
static const HpSites hp_cr = {{0x5312B4, 0x532003, 0x5324F4}};
static const BYTE hp_orig[3][7] = {
    {0x29,0x84,0x37,0xDC,0x09,0x00,0x00}, {0x29,0x8C,0x3E,0xDC,0x09,0x00,0x00}, {0x29,0x86,0xDC,0x09,0x00,0x00,0}};
static const int hp_len[3] = {7, 7, 6};
static BYTE g_hp_back[3][7];
static DWORD g_hp_stub[3];

static int hp_apply(int on) {
    const HpSites *s = is_extreme() ? &hp_ex : &hp_cr; int k;
    if (!g_proc) return 0;
    if (on && !g_hp_applied) {
        for (k = 0; k < 3; k++) {            /* check every site first */
            BYTE b[7];
            if (!rd(s->va[k], b, hp_len[k]) || memcmp(b, hp_orig[k], hp_len[k])) return 0;
        }
        for (k = 0; k < 3; k++) {
            BYTE code[40]; int n = 0; DWORD old; BYTE patch[7]; LONG rel;
            BYTE *stub = (BYTE *)VirtualAllocEx(g_proc, 0, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            if (!stub) return 0;
            g_hp_stub[k] = (DWORD)(DWORD_PTR)stub;
            rd(s->va[k], g_hp_back[k], hp_len[k]);
            /* cmp dword [unit+0x694],1  (owner == player 1) ; je skip ; <original sub> ; skip: jmp back */
            if (k == 0) { BYTE c[] = {0x83,0xBC,0x37,0x94,0x06,0,0,1}; memcpy(code + n, c, 8); n += 8; }
            if (k == 1) { BYTE c[] = {0x83,0xBC,0x3E,0x94,0x06,0,0,1}; memcpy(code + n, c, 8); n += 8; }
            if (k == 2) { BYTE c[] = {0x83,0xBE,0x94,0x06,0,0,1};      memcpy(code + n, c, 7); n += 7; }
            code[n++] = 0x74; code[n++] = (BYTE)hp_len[k];
            memcpy(code + n, hp_orig[k], hp_len[k]); n += hp_len[k];
            code[n++] = 0xE9;
            rel = (LONG)((s->va[k] + hp_len[k]) - ((DWORD)(DWORD_PTR)stub + n + 4));
            memcpy(code + n, &rel, 4); n += 4;
            WriteProcessMemory(g_proc, stub, code, n, 0);
            FlushInstructionCache(g_proc, stub, n);
            memset(patch, 0x90, 7); patch[0] = 0xE9;
            rel = (LONG)((DWORD)(DWORD_PTR)stub - (s->va[k] + 5)); memcpy(patch + 1, &rel, 4);
            VirtualProtectEx(g_proc, (LPVOID)(DWORD_PTR)s->va[k], 8, PAGE_EXECUTE_READWRITE, &old);
            WriteProcessMemory(g_proc, (LPVOID)(DWORD_PTR)s->va[k], patch, hp_len[k], 0);
            FlushInstructionCache(g_proc, (LPVOID)(DWORD_PTR)s->va[k], 8);
        }
        g_hp_applied = 1;
    } else if (!on && g_hp_applied) {
        for (k = 0; k < 3; k++) {
            DWORD old;
            VirtualProtectEx(g_proc, (LPVOID)(DWORD_PTR)s->va[k], 8, PAGE_EXECUTE_READWRITE, &old);
            WriteProcessMemory(g_proc, (LPVOID)(DWORD_PTR)s->va[k], g_hp_back[k], hp_len[k], 0);
            FlushInstructionCache(g_proc, (LPVOID)(DWORD_PTR)s->va[k], 8);
        }
        g_hp_applied = 0;   /* stubs stay allocated for threads still inside them */
    }
    return 1;
}
static void extras_tick(void) {
    DWORD v, a;
    if (!g_ok || !g_goldva) return;
    a = pop_va();
    if (g_x_pop  && rd(a, &v, 4) && v < 10000) { v = 10000; wr(a, &v, 4); }
    if (g_x_pop2) {
        if (rd(a + 0x14, &v, 4) && v < 999) { v = 999; wr(a + 0x14, &v, 4); }
        if (rd(a + 0xC, &v, 4) && v < 4000) { v = 4000; wr(a + 0xC, &v, 4); }
    }
    if (g_x_pow && is_extreme() && rd(a + 0x3974, &v, 4) && v < 7000) { v = 7000; wr(a + 0x3974, &v, 4); }
}

/* ---- AI castle: copies C:\\shtrainer\\castle.aiv over every AI lord castle in <game folder>\\aiv (backup kept as .bak), or restores them. ---- */
static const char *lords[] = {"Abbot","caliph","Emir","frederick","marshal","Nizar","phillip","pig","rat","richard","saladin","sheriff","snake","Sultan","wazir","wolf"};
static int g_x_castle = 0, g_castle_applied = 0, g_castle_n = 0;
static char g_cmsg[300] = "";
static char g_castle_lord[32] = "all", g_castle_done[32] = "";   /* wanted lord / lord already installed */
static int castle_apply(int on, const char *only) {
    char src[MAX_PATH], dst[MAX_PATH], bak[MAX_PATH]; int l, v, n = 0;
    if (!g_gamedir[0]) { strcpy(g_cmsg, "game folder unknown"); return 0; }
    sprintf(src, "%scastle.aiv", g_dir);
    if (on && GetFileAttributesA(src) == INVALID_FILE_ATTRIBUTES) { strcpy(g_cmsg, "castle.aiv missing in C:\\shtrainer (reinstall latest APK)"); return 0; }
    for (l = 0; l < (int)(sizeof(lords) / sizeof(lords[0])); l++) {
        if (on && strcmp(only, "all") && _stricmp(only, lords[l])) continue;
        for (v = 1; v <= 8; v++) {
            sprintf(dst, "%saiv\\%s%d.aiv", g_gamedir, lords[l], v);
            sprintf(bak, "%s.bak", dst);
            if (GetFileAttributesA(dst) == INVALID_FILE_ATTRIBUTES && GetFileAttributesA(bak) == INVALID_FILE_ATTRIBUTES) continue;
            if (on) {
                if (GetFileAttributesA(bak) == INVALID_FILE_ATTRIBUTES) CopyFileA(dst, bak, TRUE);
                if (CopyFileA(src, dst, FALSE)) n++;
            } else if (GetFileAttributesA(bak) != INVALID_FILE_ATTRIBUTES) {
                if (CopyFileA(bak, dst, FALSE)) { DeleteFileA(bak); n++; }
            }
        }
    }
    g_castle_n = on ? n : 0;
    if (n > 0) sprintf(g_cmsg, "%s %d files (%s) in %saiv", on ? "replaced" : "restored", n, on ? only : "all", g_gamedir);
    else sprintf(g_cmsg, "no aiv files found in %saiv", g_gamedir);
    return n > 0;
}
/* Desired state = (switch ON ? chosen lord : nothing). Always restores the originals first, then installs the chosen lord. */
static void castle_sync(void) {
    static int cleaned = 0;
    const char *want = g_x_castle ? g_castle_lord : "";
    /* The custom AI castle is no longer offered: put every AI lord's original castle back once per start. */
    if (g_ok && !cleaned) { cleaned = 1; castle_apply(0, ""); }
    if (!g_ok || !strcmp(want, g_castle_done)) return;
    castle_apply(0, "");
    if (want[0]) castle_apply(1, want);
    strcpy(g_castle_done, want);
    g_castle_applied = want[0] ? 1 : 0;
}
static int extras_set(const char *g, int on) {
    if (!strcmp(g, "castle")) { g_x_castle = on; return 1; }
    if (!strcmp(g, "popularity")) { g_x_pop = on; return 1; }
    if (!strcmp(g, "population")) { g_x_pop2 = on; return 1; }
    if (!strcmp(g, "power")) { g_x_pow = on; return 1; }
    if (!strcmp(g, "health")) { g_x_hp = on; return 1; }
    return 0;
}

static void group_set(const char *g, int on) {
    int k, i;
    if (extras_set(g, on)) return;
    for (k = 0; k < (int)(sizeof(groups) / sizeof(groups[0])); k++)
        if (!strcmp(groups[k].g, g)) for (i = groups[k].a; i <= groups[k].b; i++) g_state[i] = on;
}
static void group_give(const char *g) {
    int k, i; DWORD v;
    for (k = 0; k < (int)(sizeof(groups) / sizeof(groups[0])); k++)
        if (!strcmp(groups[k].g, g)) for (i = groups[k].a; i <= groups[k].b; i++)
            if (g_ok && readv(i, &v)) writev(i, v + items[i].give);
}
static void do_scan(int first, DWORD val) {
    if (!g_proc) { strcpy(g_msg, "Game not running."); return; }
    if (first) scan_first(val); else scan_next(val);
    if (pick_gold()) { g_ok = 1; strcpy(g_msg, "Gold found! Trainer ACTIVE."); }
    else sprintf(g_msg, "%d matches. Change gold in game, enter new number, press Next.", g_ncand);
}

static void bridge_poll(void) {
    char p[MAX_PATH], tmp[MAX_PATH], line[160]; FILE *f; int i;
    sprintf(p, "%scmd.txt", g_dir);
    f = fopen(p, "r");
    if (f) {
        long seq = -1;
        if (fgets(line, sizeof(line), f) && sscanf(line, "seq %ld", &seq) == 1 && seq != g_seq) {
            g_seq = seq;
            while (fgets(line, sizeof(line), f)) {
                char c[16], a[32]; long n = 0;
                if (sscanf(line, "%15s %31s %ld", c, a, &n) >= 2) {
                    if (!strcmp(c, "on")) group_set(a, (int)n != 0);
                    else if (!strcmp(c, "give")) group_give(a);
                    else if (!strcmp(c, "castlelord")) { strncpy(g_castle_lord, a, 31); g_castle_lord[31] = 0; }
                    else if (!strcmp(c, "scan")) do_scan(1, (DWORD)strtoul(a, 0, 10));
                    else if (!strcmp(c, "next")) do_scan(0, (DWORD)strtoul(a, 0, 10));
                }
            }
        }
        fclose(f);
    }
    if (g_ok) hp_apply(g_x_hp);
    castle_sync();
    sprintf(p, "%sstatus.txt", g_dir); sprintf(tmp, "%sstatus.tmp", g_dir);
    f = fopen(tmp, "w");
    if (f) {
        fprintf(f, "ok=%d\nmsg=%s\n", g_ok, g_msg);
        for (i = 0; i < (int)(sizeof(groups) / sizeof(groups[0])); i++) {
            DWORD v = 0; int have = g_ok && readv(groups[i].a, &v);
            fprintf(f, "v.%s=%ld\n", groups[i].g, have ? (long)v : -1L);
        }
        {
            DWORD v = 0;
            fprintf(f, "v.popularity=%ld\n", (g_ok && rd(pop_va(), &v, 4)) ? (long)(v / 100) : -1L);
            fprintf(f, "v.population=%ld\n", (g_ok && rd(pop_va() + 0x14, &v, 4)) ? (long)v : -1L);
            fprintf(f, "v.power=%ld\n", (g_ok && is_extreme() && rd(pop_va() + 0x3974, &v, 4)) ? (long)v : -1L);
            fprintf(f, "v.health=%d\n", g_hp_applied);
            fprintf(f, "v.castle=%d\ncmsg=%s\n", g_castle_applied ? g_castle_n : 0, g_cmsg);
        }
        fclose(f);
        MoveFileExA(tmp, p, MOVEFILE_REPLACE_EXISTING);
    }
}

static void show_page(void) {
    int y = 0, i;
    for (i = 0; i < N; i++) {
        int s = items[i].page == g_page ? SW_SHOW : SW_HIDE;
        ShowWindow(g_name[i], s); ShowWindow(g_now[i], s);
        ShowWindow(g_give[i], s); ShowWindow(g_on[i], s);
    }
    for (i = 0; i < N; i++) if (items[i].page == g_page) {
        int top = 128 + y * 60; y++;
        SetWindowPos(g_name[i], 0, 12, top, 170, 24, SWP_NOZORDER);
        SetWindowPos(g_now[i], 0, 12, top + 26, 170, 22, SWP_NOZORDER);
        SetWindowPos(g_give[i], 0, 186, top, 110, 48, SWP_NOZORDER);
        SetWindowPos(g_on[i], 0, 302, top, 80, 48, SWP_NOZORDER);
    }
    InvalidateRect(g_wnd, 0, TRUE);
}

static void refresh(void) {
    char t[64]; int i;
    for (i = 0; i < N; i++) {
        DWORD v;
        if (g_ok && readv(i, &v)) sprintf(t, g_state[i] ? "Unlimited (%u)" : "Now: %u", (unsigned)v);
        else strcpy(t, "Now: ?");
        SetWindowTextA(g_now[i], t);
        SetWindowTextA(g_on[i], g_state[i] ? "ON" : "OFF");
    }
    SetWindowTextA(g_status, g_msg);
}



/* ---- Physical stock: the game derives its totals from goods stored inside building records
   (stride 0x32C, first record at obj+0x410, count at obj+8, record+2 = type, +6 = owner, goods at +0x54+4*resource).
   Switched-ON goods are topped up inside every stockpile / granary / armoury of player 1 so the piles are really full. */
#define STOCK_CAP FLOOR_OTHER
static const int item_rid[] = {14,1,3,5,6,2,8,15,9,10,11,12,13,16,17,18,19,20,21,22,23};
static void fill_stock(void) {
    DWORD cnt = 0; int n, i; int done[64] = {0};
    if (!g_bldva || !rd(g_bldva + 8, &cnt, 4) || cnt < 2 || cnt > 5000) return;
    for (n = 1; n < (int)cnt; n++) {
        DWORD r = g_bldva + 0x410 + (DWORD)(n - 1) * 0x32C;
        WORD hdr[4]; int lo, hi;
        if (!rd(r, hdr, 8) || hdr[0] != 2 || (short)hdr[3] != 1) continue;
        if (hdr[1] == 0x0A) { lo = 1; hi = 15; }
        else if (hdr[1] == 0x13) { lo = 9; hi = 12; }
        else if (hdr[1] == 0x0B) { lo = 16; hi = 23; }
        else continue;
        for (i = 1; i < N; i++) if (g_state[i]) {
            int rid = item_rid[i]; DWORD v;
            if (rid < lo || rid > hi || rid == 14 || done[i]) continue;
            done[i] = 1;
            if (rd(r + 0x54 + 4 * rid, &v, 4) && v < STOCK_CAP) { v = STOCK_CAP; wr(r + 0x54 + 4 * rid, &v, 4); }
        }
    }
}

/* Keeps every switched-ON item at FLOOR_TOTAL. Runs every few ms so the game cannot overwrite it between ticks. */
static DWORD WINAPI freeze_thread(LPVOID unused) {
    int tick = 0;
    for (;;) {
        Sleep(4);
        if (g_ok) {
            int i;
            if (++tick >= 50) { tick = 0; fill_stock(); }
            extras_tick();
            for (i = 0; i < N; i++) if (g_state[i]) {
                DWORD v;
                { DWORD fl = i == 0 ? FLOOR_TOTAL : FLOOR_OTHER; if (readv(i, &v) && v < fl) writev(i, fl); }
            }
        }
    }
    return 0;
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_COMMAND: {
        int id = LOWORD(w), i;
        if (id >= ID_GIVE && id < ID_GIVE + N) {
            DWORD v; i = id - ID_GIVE;
            if (g_ok && readv(i, &v)) writev(i, v + items[i].give);
        } else if (id >= ID_ON && id < ID_ON + N) {
            if (g_ok) g_state[id - ID_ON] ^= 1;
        } else if (id >= ID_PAGE && id < ID_PAGE + 3) {
            g_page = id - ID_PAGE; show_page();
        } else if (id == ID_SCAN || id == ID_NEXT) {
            char t[32]; DWORD val;
            GetWindowTextA(g_edit, t, sizeof(t)); val = (DWORD)strtoul(t, 0, 10);
            if (!g_proc) strcpy(g_msg, "Game not running.");
            else if (!val) strcpy(g_msg, "Type the gold number shown in the game first.");
            else {
                if (id == ID_SCAN) scan_first(val); else scan_next(val);
                if (pick_gold()) { g_ok = 1; sprintf(g_msg, "Gold found! Trainer ACTIVE. Check Wood/Stone match the game."); }
                else sprintf(g_msg, "%d matches. Change your gold in game, type new number, press Next.", g_ncand);
            }
        } else if (id == ID_ALLON || id == ID_ALLOFF) {
            if (g_ok) for (i = 0; i < N; i++) if (items[i].page == g_page) g_state[i] = (id == ID_ALLON);
        }
        refresh();
        return 0; }
    case WM_TIMER: {
        int i;
        attach();
        bridge_poll();
        refresh();
        return 0; }
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)w; SetTextColor(dc, RGB(240, 220, 160)); SetBkColor(dc, RGB(30, 26, 22));
        return (LRESULT)g_bg; }
    case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); FillRect((HDC)w, &r, g_bg); return 1; }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

static HWND mk(const char *cls, const char *txt, DWORD style, int x, int y, int w, int h, int id) {
    HWND c = CreateWindowA(cls, txt, WS_CHILD | style, x, y, w, h, g_wnd, (HMENU)(INT_PTR)id, 0, 0);
    SendMessageA(c, WM_SETFONT, (WPARAM)g_font, TRUE);
    return c;
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE hp, LPSTR cmd, int show) {
    WNDCLASSA wc = {0}; MSG msg; int t, i;
    const char *tabs[3] = {"Resources", "Food", "Weapons"};
    g_bg = CreateSolidBrush(RGB(30, 26, 22));
    g_font = CreateFontA(-20, 0, 0, 0, FW_BOLD, 0, 0, 0, 0, 0, 0, 0, 0, "Arial");
    wc.lpfnWndProc = proc; wc.hInstance = hi; wc.lpszClassName = "SHTrainer";
    wc.hbrBackground = g_bg; wc.hCursor = LoadCursorA(0, IDC_ARROW);
    RegisterClassA(&wc);
    g_wnd = CreateWindowExA(WS_EX_TOPMOST, "SHTrainer", "Stronghold Trainer",
        WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | (strstr(cmd, "/bridge") ? 0 : WS_VISIBLE), 20, 20, 410, 720, 0, 0, hi, 0);
    for (t = 0; t < 3; t++) g_tab[t] = mk("BUTTON", tabs[t], WS_VISIBLE | BS_PUSHBUTTON, 8 + t * 130, 6, 124, 44, ID_PAGE + t);
    mk("BUTTON", "All ON", WS_VISIBLE | BS_PUSHBUTTON, 8, 56, 120, 34, ID_ALLON);
    mk("BUTTON", "All OFF", WS_VISIBLE | BS_PUSHBUTTON, 134, 56, 120, 34, ID_ALLOFF);
    g_status = mk("STATIC", g_msg, WS_VISIBLE | SS_LEFT, 12, 94, 380, 30, 0);
    for (i = 0; i < N; i++) {
        char s[64]; sprintf(s, "[%s] %s", items[i].icon, items[i].name);
        g_name[i] = mk("STATIC", s, SS_LEFT, 0, 0, 10, 10, 0);
        g_now[i]  = mk("STATIC", "Now: ?", SS_LEFT, 0, 0, 10, 10, 0);
        sprintf(s, "Give +%d", items[i].give);
        g_give[i] = mk("BUTTON", s, BS_PUSHBUTTON, 0, 0, 10, 10, ID_GIVE + i);
        g_on[i]   = mk("BUTTON", "OFF", BS_PUSHBUTTON, 0, 0, 10, 10, ID_ON + i);
    }
    g_edit = mk("EDIT", "", WS_VISIBLE | WS_BORDER | ES_NUMBER | ES_AUTOHSCROLL, 12, 560, 110, 40, ID_EDIT);
    mk("BUTTON", "Scan", WS_VISIBLE | BS_PUSHBUTTON, 128, 560, 120, 40, ID_SCAN);
    mk("BUTTON", "Next", WS_VISIBLE | BS_PUSHBUTTON, 254, 560, 120, 40, ID_NEXT);
    mk("STATIC", "Find: type gold shown in game > Scan. Spend/earn gold, type new > Next.", WS_VISIBLE | SS_LEFT, 12, 606, 380, 44, 0);
    show_page(); attach(); refresh();
    SetTimer(g_wnd, 1, 200, 0);
    CreateThread(0, 0, freeze_thread, 0, 0, 0);
    while (GetMessageA(&msg, 0, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    return 0;
}
