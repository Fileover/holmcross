/* euaddr.c -- what the EU release's code says about where EU has our names (reports/eu-port.md).

   usage: euaddr [-w] [-m module]... > build/euaddr.txt        (then tools/eunames.py; make euaddr does both)

   The EU programs are our source built with another compiler (reports/eucheck.md). Where a function of ours, compiled
   with that compiler, is EU's code, each of its relocations is a place where EU's code has the address of a name of ours:
   a witness. This program only lists them; tools/eunames.py weighs them.

   For each module the EU counterpart of every function is searched as make eucheck does. The function's words then come from
   the object that is nearest to EU's: ours by EU's compiler (build/eu/), its draft (build/eu-nm/), or the US object
   (build/<m>/), which is what there is for the assembly and the libraries. Of a function that is not equal, only the
   instructions that a longest common subsequence pairs are used.

   Output, a line each (addresses in hexadecimal, no contents of either game):
     m MODULE same|relinked|rebuilt EU_GP EU_END      the module and how EU's file differs from ours
     f MODULE NAME US EU US_SIZE EU_SIZE RATIO HOW    a function's counterpart; HOW: exact, or the words outside the pairs;
                                                      then where the words are from: cdk, draft, us
     r MODULE NAME US EU HOW FUNCTION                 a witness: FUNCTION (exact or near) has NAME at EU
     p MODULE PLACE NAME US ADDEND                    a pointer in US data: at PLACE stands the address of NAME, + ADDEND
   -w: also "w MODULE NAME ours|eu WORD NAME-IT-REFERS-TO..." for the game's functions that differ, to compare them by
   hand. That is EU's code, so it stays in build/. */
#include "common.h"

#include <stdlib.h>
#include <string.h>

enum { R_32 = 2, R_26 = 4, R_HI16 = 5, R_LO16 = 6, R_GPREL16 = 7 };

/* ---- the US address of a global name ---- */

static int g_words;     /* -w */
static map_t g_addr; /* of the module at hand: name -> its address + 1 */

static void read_symbols(const module_t *m)
{
    memset(&g_addr, 0, sizeof(g_addr));
    for (int i = 0; i < m->elf->nsym; i++) {
        const elfsym_t *s = &m->elf->sym[i];
        if (s->bind && s->shndx != ELF_SHN_UNDEF && s->value >= 0x80000000u)
            map_put(&g_addr, s->name, (void *)(uintptr_t)((uint64_t)s->value + 1));
    }
}

static uint32_t us_addr(const char *name)
{
    return map_has(&g_addr, name) ? (uint32_t)((uintptr_t)map_get(&g_addr, name) - 1) : 0;
}

/* ---- pairing the instructions of two versions ---- */

/* pair[i]: the word of r that word i of b is, or -1. */
static int pair_words(const uint32_t *b, const uint32_t *mask, int nb, const uint32_t *r, int nr, int *pair)
{
    int same = nb == nr;
    for (int i = 0; i < nb; i++) {
        pair[i] = i < nr ? i : -1;
        same = same && ((b[i] ^ r[i]) & ~mask[i]) == 0;
    }
    if (same)
        return nb;
    uint16_t *L = xcalloc((size_t)(nb + 1) * (nr + 1), sizeof(uint16_t));
    uint32_t *branch = xcalloc(nb + 1, sizeof(uint32_t));
#define AT(i, j) L[(size_t)(i) * (nr + 1) + (j)]
    for (int i = 0; i < nb; i++) {
        uint32_t op = b[i] >> 26;
        branch[i] = mask[i] | (op == 1 || (op >= 4 && op <= 7) ? 0xFFFF : 0); /* a branch may be longer */
    }
#define EQ(i, j) (((b[i] ^ r[j]) & ~branch[i]) == 0)
    for (int i = nb - 1; i >= 0; i--)
        for (int j = nr - 1; j >= 0; j--)
            AT(i, j) = EQ(i, j) ? AT(i + 1, j + 1) + 1 : AT(i + 1, j) > AT(i, j + 1) ? AT(i + 1, j) : AT(i, j + 1);
    int n = AT(0, 0);
    for (int i = 0, j = 0; i < nb; i++) {
        pair[i] = -1;
        while (j < nr && AT(i, j) != AT(i + 1, j) && !EQ(i, j))
            j++;
        if (j < nr && EQ(i, j) && AT(i, j) == AT(i + 1, j + 1) + 1)
            pair[i] = j++;
    }
#undef AT
#undef EQ
    free(L);
    free(branch);
    return n;
}

/* ---- the witnesses of one function ---- */

typedef struct {
    const char *from;      /* cdk, draft, us */
    obj_t *o;
    elfsym_t *sym;
    uint32_t *w, *mask;
    int n, same, *pair;
} version_t;

static int load_version(version_t *v, const char *from, const char *path, const char *name, const uint32_t *r, int nr)
{
    memset(v, 0, sizeof(*v));
    v->from = from;
    if (!path || !eu_obj_func(path, name, &v->w, &v->mask, &v->n))
        return 0;
    v->o = eu_obj_get(path);
    v->sym = map_get(&v->o->sym, name);
    v->pair = xcalloc(v->n + 1, sizeof(int));
    v->same = pair_words(v->w, v->mask, v->n, r, nr, v->pair);
    return 1;
}

static void witnesses(const version_t *v, const char *module, const char *func, const uint32_t *r, uint32_t gp,
                      const char *how)
{
    const elfrel_t *rel = v->o->rels[v->sym->shndx];
    int nrel = v->o->nrels[v->sym->shndx];
    for (int k = 0; k < nrel; k++) {
        const elfsym_t *s = &v->o->e->sym[rel[k].sym];
        int i = ((int)rel[k].off - (int)v->sym->value) / 4;
        if (rel[k].off < v->sym->value || i >= v->n || v->pair[i] < 0 || !s->bind)
            continue; /* a local name: a text or a table of a switch, which the port has itself */
        uint32_t ours = v->w[i], eu = r[v->pair[i]], at;
        if (rel[k].type == R_26)
            at = 0x80000000u | (eu & 0x03FFFFFF) << 2, at -= (ours & 0x03FFFFFF) << 2;
        else if (rel[k].type == R_GPREL16 && gp)
            at = gp + (int16_t)eu - (int16_t)ours;
        else if (rel[k].type == R_LO16) {
            int best = -1; /* its lui: the last one before it that loads the same name into its register */
            for (int q = 0; q < nrel; q++) {
                int h = ((int)rel[q].off - (int)v->sym->value) / 4;
                if (rel[q].type == R_HI16 && rel[q].sym == rel[k].sym && rel[q].off >= v->sym->value && h < i &&
                    h > best && v->pair[h] >= 0 && ((v->w[h] >> 16) & 31) == ((ours >> 21) & 31))
                    best = h;
            }
            if (best < 0)
                continue;
            at = (r[v->pair[best]] << 16) + (int16_t)eu - (v->w[best] << 16) - (int16_t)ours;
        } else
            continue;
        uint32_t us = us_addr(s->name);
        if (us)
            printf("r %s %s %x %x %s %s\n", module, s->name, us, at, how, func);
    }
}

static void print_words(const version_t *v, const char *module, const char *func, const uint32_t *r, int nr)
{
    for (int i = 0; i < v->n; i++) {
        const char *to = "-";
        for (int k = 0; k < v->o->nrels[v->sym->shndx]; k++) {
            const elfrel_t *q = &v->o->rels[v->sym->shndx][k];
            if (q->off == v->sym->value + 4 * i)
                to = v->o->e->sym[q->sym].bind ? v->o->e->sym[q->sym].name : "local";
        }
        printf("w %s %s ours %08x %s\n", module, func, v->w[i], to);
    }
    for (int i = 0; i < nr; i++)
        printf("w %s %s eu %08x\n", module, func, r[i]);
}

/* ---- the data of the module's objects ---- */

/* Every data section of the linked objects, from the linker's map: " .data  0x800c7650  0x10 build/main/x.o". */
static void data_of(const module_t *m)
{
    char *path = xasprintf("build/%s.map", m->name), sec[32], obj[256];
    char *text = (char *)read_file(path, NULL);
    unsigned long at, size;
    if (!text)
        die("%s: missing", path);
    for (char *l = strtok(text, "\n"); l; l = strtok(NULL, "\n")) {
        if (sscanf(l, " %31s 0x%lx 0x%lx %255s", sec, &at, &size, obj) != 4 || at < 0x80000000u || strncmp(obj, "build/", 6))
            continue;
        obj_t *o = eu_obj_get(obj);
        if (!o)
            continue;
        for (int i = 0; i < o->e->nsec; i++) {
            if (strcmp(o->e->sec[i].name, sec) || !strcmp(sec, ".text"))
                continue;
            for (int k = 0; k < o->nrels[i]; k++) {
                const elfrel_t *r = &o->rels[i][k];
                const elfsym_t *s = &o->e->sym[r->sym];
                if (r->type == R_32 && s->bind && us_addr(s->name))
                    printf("p %s %lx %s %x %x\n", m->name, at + r->off, s->name, us_addr(s->name),
                           rd32(o->e->data + o->e->sec[i].off + r->off));
            }
        }
    }
    free(text);
}

/* The $gp a program's start-up code sets: lui gp and, soon after, addiu gp,gp. */
static uint32_t find_gp(const image_t *im)
{
    for (int i = 0; i < im->n; i++)
        for (int j = i + 1; (im->w[i] >> 16) == 0x3C1C && j < i + 4 && j < im->n; j++)
            if ((im->w[j] >> 16) == 0x279C)
                return (im->w[i] << 16) + (int16_t)im->w[j];
    return 0;
}

static void do_module(const char *name)
{
    module_t m;
    module_init(&m, name);
    module_load(&m);
    image_t us = {0}, eu = {0};
    char *path = eu_file(m.exe_path);
    if (!path || !eu_image_load(&us, m.exe_path, m.vram, m.rom) || !eu_image_load(&eu, path, m.vram, m.rom))
        die("%s: no US or no EU file", name);
    read_symbols(&m);
    int rebuilt = us.n != eu.n || memcmp(us.w, eu.w, us.n * 4) != 0, n = 0, nsame = 0, ncp = 0;
    uint32_t gp = find_gp(&eu);

    cpf_t *cp = xcalloc(m.nfunc + 1, sizeof(cpf_t));
    for (int i = 0; i < m.nfunc; i++) {
        const func_t *f = &m.funcs[i];
        if (!f->has_raddr || f->raddr < us.vram || (f->raddr - us.vram) / 4 + f->rsize / 4 > (uint32_t)us.n || f->rsize < 4)
            continue;
        cp[n].name = f->name;
        cp[n].us_i = cp[n].eu_i = (f->raddr - us.vram) / 4;
        cp[n].us_n = cp[n].eu_n = f->rsize / 4;
        cp[n++].ratio = 1;
    }
    if (rebuilt)
        eu_counterparts(cp, n, &us, &eu);
    for (int i = 0; i < n; i++)
        if (cp[i].eu_i >= 0) {
            ncp++;
            nsame += eu_retail_same(us.w + cp[i].us_i, cp[i].us_n, eu.w + cp[i].eu_i, cp[i].eu_n);
        }
    printf("m %s %s %x %x\n", name, !rebuilt ? "same" : nsame == ncp ? "relinked" : "rebuilt", gp, eu.vram + 4 * eu.n);

    for (int i = 0; i < n; i++) {
        const func_t *f = module_func(&m, cp[i].name);
        if (cp[i].eu_i < 0 || !f->obj)
            continue;
        const uint32_t *r = eu.w + cp[i].eu_i;
        version_t v[3], *best = NULL;
        const char *dirs[] = {"eu", "eu-nm", NULL}, *from[] = {"cdk", "draft", "us"};
        for (int k = 0; k < 3; k++) {
            const char *p = dirs[k] ? eu_obj_in(&m, f->obj, dirs[k]) : f->obj;
            if (load_version(&v[k], from[k], p, f->name, r, cp[i].eu_n) && (!best || v[k].same > best->same))
                best = &v[k];
        }
        if (!best)
            continue;
        int exact = best->same == best->n && best->n == cp[i].eu_n;
        int off = (best->n > cp[i].eu_n ? best->n : cp[i].eu_n) - best->same;
        char how[32];
        snprintf(how, sizeof(how), "%d", off);
        printf("f %s %s %x %x %x %x %.2f %s %s%s\n", name, f->name, f->raddr, eu.vram + 4 * cp[i].eu_i, 4 * cp[i].us_n,
               4 * cp[i].eu_n, cp[i].ratio, exact ? "exact" : how, best->from, f->orig_asm ? " library" : "");
        witnesses(best, name, f->name, r, gp, exact ? "exact" : "near");
        if (g_words && !exact && !f->orig_asm)
            print_words(best, name, f->name, r, cp[i].eu_n);
        for (int k = 0; k < 3; k++) {
            free(v[k].w);
            free(v[k].mask);
            free(v[k].pair);
        }
    }
    data_of(&m);
}

int main(int argc, char **argv)
{
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "-m") && i + 1 < argc)
            do_module(argv[++i]);
        else if (!strcmp(argv[i], "-w"))
            g_words = 1;
        else
            die("usage: euaddr [-w] [-m module]...");
    return 0;
}
