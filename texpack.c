#include "texpack.h"
#include "render.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#define SEP '\\'
#else
#include <dirent.h>
#include <sys/stat.h>
#define SEP '/'
#endif

#define NAME_MAX_LEN 128
#define PATH_MAX_LEN 600
#define MAX_SLOTS    32
#define DEFAULT_NAME "Default"

typedef struct {
    char folder[NAME_MAX_LEN];
    char label[TEXPACK_LABEL_MAX + 1];
} Pack;

typedef struct {
    char file[NAME_MAX_LEN];
    uint32_t fallback;
    int id;
} Slot;

static char g_base[PATH_MAX_LEN];
static Pack g_packs[TEXPACK_MAX];
static int g_pack_count = 0;
static int g_current = 0;
static Slot g_slots[MAX_SLOTS];
static int g_slot_count = 0;

static int lower(int c) {
    return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

static int ci_compare(const char *a, const char *b) {
    while (*a && *b && lower((unsigned char)*a) == lower((unsigned char)*b)) { a++; b++; }
    return lower((unsigned char)*a) - lower((unsigned char)*b);
}

static int ends_with_bmp(const char *name) {
    size_t n = strlen(name);
    return n > 4 && ci_compare(name + n - 4, ".bmp") == 0;
}

static int join(char *out, size_t size, const char *a, const char *b, const char *c) {
    size_t la = strlen(a), lb = b ? strlen(b) : 0, lc = c ? strlen(c) : 0;
    size_t need = la + lb + lc + 3;
    if (need > size) return 0;
    memcpy(out, a, la);
    out[la] = 0;
    if (b) {
        size_t n = strlen(out);
        if (n && out[n - 1] != SEP) { out[n++] = SEP; out[n] = 0; }
        strcat(out, b);
    }
    if (c) {
        size_t n = strlen(out);
        if (n && out[n - 1] != SEP) { out[n++] = SEP; out[n] = 0; }
        strcat(out, c);
    }
    return 1;
}

typedef int (*DirCallback)(const char *name, int is_dir, void *user);

static void list_dir(const char *dir, DirCallback cb, void *user) {
#ifdef _WIN32
    WIN32_FIND_DATAA fd;
    HANDLE h;
    char pattern[PATH_MAX_LEN];
    if (!join(pattern, sizeof(pattern), dir, "*", NULL)) return;
    h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        int is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (!cb(fd.cFileName, is_dir, user)) break;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir);
    struct dirent *e;
    if (!d) return;
    while ((e = readdir(d)) != NULL) {
        char full[PATH_MAX_LEN];
        struct stat st;
        int is_dir = 0;
        if (join(full, sizeof(full), dir, e->d_name, NULL) && stat(full, &st) == 0) is_dir = S_ISDIR(st.st_mode);
        if (!cb(e->d_name, is_dir, user)) break;
    }
    closedir(d);
#endif
}

static int found_bmp_cb(const char *name, int is_dir, void *user) {
    if (!is_dir && ends_with_bmp(name)) { *(int *)user = 1; return 0; }
    return 1;
}

static int folder_has_bmp(const char *name) {
    char dir[PATH_MAX_LEN];
    int found = 0;
    if (!join(dir, sizeof(dir), g_base, name, NULL)) return 0;
    list_dir(dir, found_bmp_cb, &found);
    return found;
}

static void make_label(Pack *p, const char *name) {
    size_t i, n = strlen(name);
    if (n > TEXPACK_LABEL_MAX) n = TEXPACK_LABEL_MAX;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        p->label[i] = (c < 32 || c > 126) ? '?' : (char)c;
    }
    p->label[n] = 0;
}

static int scan_cb(const char *name, int is_dir, void *user) {
    int *default_found = (int *)user;
    Pack *p;
    int i;
    if (!is_dir || name[0] == '.' || strlen(name) >= NAME_MAX_LEN) return 1;
    if (!folder_has_bmp(name)) return 1;
    if (ci_compare(name, DEFAULT_NAME) == 0) {
        strcpy(g_packs[0].folder, name);
        *default_found = 1;
        return 1;
    }
    if (g_pack_count >= TEXPACK_MAX) return 1;
    p = &g_packs[g_pack_count];
    strcpy(p->folder, name);
    make_label(p, name);
    g_pack_count++;
    for (i = g_pack_count - 1; i > 1; i--) {
        if (ci_compare(g_packs[i - 1].folder, g_packs[i].folder) <= 0) break;
        {
            Pack tmp = g_packs[i - 1];
            g_packs[i - 1] = g_packs[i];
            g_packs[i] = tmp;
        }
    }
    return 1;
}

static int try_load(int id, const char *pack_folder, const char *file) {
    char path[PATH_MAX_LEN];
    int ok;
    if (pack_folder) ok = join(path, sizeof(path), g_base, pack_folder, file);
    else ok = join(path, sizeof(path), g_base, file, NULL);
    if (!ok) return 0;
    return Render_ReloadTexture(id, path) == 0;
}

static int load_slot(Slot *s) {
    if (g_current > 0 && try_load(s->id, g_packs[g_current].folder, s->file)) return 1;
    if (try_load(s->id, g_packs[0].folder, s->file)) return 1;
    if (try_load(s->id, NULL, s->file)) return 1;
    Render_ReloadCheckerTexture(s->id, 64, s->fallback, 0xFF202020);
    return 0;
}

static void reload_all(void) {
    int i;
    for (i = 0; i < g_slot_count; i++) load_slot(&g_slots[i]);
}

static int scan(void) {
    int default_found = 0;
    char previous[NAME_MAX_LEN];
    int i, changed = 0;

    strcpy(previous, g_packs[g_current].folder);

    g_pack_count = 1;
    strcpy(g_packs[0].folder, DEFAULT_NAME);
    strcpy(g_packs[0].label, DEFAULT_NAME);
    list_dir(g_base, scan_cb, &default_found);

    g_current = 0;
    for (i = 0; i < g_pack_count; i++) {
        if (ci_compare(g_packs[i].folder, previous) == 0) { g_current = i; break; }
    }
    if (ci_compare(g_packs[g_current].folder, previous) != 0) changed = 1;
    return changed;
}

void TexPack_Init(void) {
    g_base[0] = 0;
#ifdef _WIN32
    {
        char exe[PATH_MAX_LEN];
        char *slash;
        DWORD n = GetModuleFileNameA(NULL, exe, (DWORD)sizeof(exe));
        if (n > 0 && n < sizeof(exe)) {
            slash = strrchr(exe, '\\');
            if (slash) { slash[1] = 0; strcpy(g_base, exe); }
        }
    }
#endif
    strcat(g_base, "textures");
    {
        size_t n = strlen(g_base);
        g_base[n] = SEP;
        g_base[n + 1] = 0;
    }
    g_slot_count = 0;
    g_pack_count = 1;
    g_current = 0;
    strcpy(g_packs[0].folder, DEFAULT_NAME);
    strcpy(g_packs[0].label, DEFAULT_NAME);
    scan();
}

int TexPack_Register(const char *file, uint32_t fallback_color) {
    Slot *s;
    int id = Render_CreateCheckerTexture(64, fallback_color, 0xFF202020);
    if (id < 0) return id;
    if (g_slot_count >= MAX_SLOTS || strlen(file) >= NAME_MAX_LEN) return id;
    s = &g_slots[g_slot_count++];
    strcpy(s->file, file);
    s->fallback = fallback_color;
    s->id = id;
    load_slot(s);
    return id;
}

int TexPack_Rescan(void) {
    int changed = scan();
    reload_all();
    return changed;
}

int TexPack_Refresh(void) {
    int changed = scan();
    if (changed) reload_all();
    return changed;
}

int TexPack_Count(void) {
    return g_pack_count;
}

int TexPack_Current(void) {
    return g_current;
}

const char *TexPack_Label(int index) {
    if (index < 0 || index >= g_pack_count) return "";
    return g_packs[index].label;
}

int TexPack_Select(int index) {
    if (index < 0 || index >= g_pack_count) return g_current;
    g_current = index;
    reload_all();
    return g_current;
}

int TexPack_Step(int delta) {
    int n = g_pack_count;
    int next = ((g_current + delta) % n + n) % n;
    return TexPack_Select(next);
}
