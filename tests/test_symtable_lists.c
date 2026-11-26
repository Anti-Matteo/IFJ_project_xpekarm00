/* AI: Claude (Sonnet 5.5), prompt: "napis testy ty" */
/**
 * @file test_symtable_lists.c
 * @brief Testy seznamů parametrů funkcí v tabulce symbolů (IFJ-67 část A).
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 */

/* Include celého semantic.c kvůli statické sem_register_builtins. */
#include "../src/semantic.c"

#include <stdio.h>

static int failures = 0;

#define CHECK(cond)                                                                                \
    do                                                                                             \
    {                                                                                              \
        if (!(cond))                                                                               \
        {                                                                                          \
            fprintf(stderr, "%s:%d: CHECK selhal: %s\n", __FILE__, __LINE__, #cond);               \
            failures++;                                                                            \
        }                                                                                          \
    } while (0)

static char *dup_str(const char *s)
{
    size_t len = strlen(s) + 1;
    char *copy = malloc(len);
    if (copy != NULL)
    {
        memcpy(copy, s, len);
    }
    return copy;
}

/** Invariant ze symtable.h: list_sizes == NULL <=> list_count == 0, součet == param_count. */
static void check_invariant(const symbol_t *sym)
{
    CHECK(sym != NULL);
    if (sym == NULL)
    {
        return;
    }
    CHECK(sym->kind == SYMBOL_FUNC);
    CHECK((sym->data.func.list_sizes == NULL) == (sym->data.func.list_count == 0));
    CHECK((sym->data.func.params == NULL) == (sym->data.func.param_count == 0));

    size_t sum = 0;
    for (size_t i = 0; i < sym->data.func.list_count; i++)
    {
        sum += sym->data.func.list_sizes[i];
    }
    CHECK(sum == sym->data.func.param_count);
}

/** Vloží funkci s danými velikostmi seznamů (parametry p0, p1, ... typu Int). */
static symbol_t *insert_func(symtable_t *t, const char *name, size_t list_count,
                             const size_t *sizes)
{
    symbol_t *sym = NULL;
    CHECK(symtable_insert(t, name, &sym) == SYMTABLE_OK);
    if (sym == NULL)
    {
        return NULL;
    }
    sym->kind = SYMBOL_FUNC;

    size_t total = 0;
    for (size_t i = 0; i < list_count; i++)
    {
        total += sizes[i];
    }

    if (total > 0)
    {
        sym->data.func.params = calloc(total, sizeof(param_t));
        CHECK(sym->data.func.params != NULL);
        for (size_t i = 0; i < total; i++)
        {
            char buf[2] = {(char)('a' + i), '\0'};
            sym->data.func.params[i].name = dup_str(buf);
            sym->data.func.params[i].type = TYPE_INT;
        }
        sym->data.func.param_count = total;
    }
    if (list_count > 0)
    {
        sym->data.func.list_sizes = malloc(list_count * sizeof(size_t));
        CHECK(sym->data.func.list_sizes != NULL);
        memcpy(sym->data.func.list_sizes, sizes, list_count * sizeof(size_t));
        sym->data.func.list_count = list_count;
    }
    return sym;
}

static void test_symtable_lists(void)
{
    symtable_t *t = symtable_init(8);
    CHECK(t != NULL);

    /* def a            -> žádný seznam */
    insert_func(t, "a", 0, NULL);
    /* def b()          -> jeden prázdný seznam */
    size_t s_b[] = {0};
    insert_func(t, "b", 1, s_b);
    /* def c(x)(y, z)   -> dva seznamy */
    size_t s_c[] = {1, 2};
    insert_func(t, "c", 2, s_c);
    /* def d()()(x)     -> prázdné seznamy mezi sebou */
    size_t s_d[] = {0, 0, 1};
    insert_func(t, "d", 3, s_d);

    symbol_t *a = symtable_search(t, "a");
    check_invariant(a);
    CHECK(a->data.func.list_count == 0);

    symbol_t *b = symtable_search(t, "b");
    check_invariant(b);
    CHECK(b->data.func.list_count == 1);
    CHECK(b->data.func.list_sizes[0] == 0);
    CHECK(b->data.func.param_count == 0);

    symbol_t *c = symtable_search(t, "c");
    check_invariant(c);
    CHECK(c->data.func.list_count == 2);
    CHECK(c->data.func.list_sizes[0] == 1 && c->data.func.list_sizes[1] == 2);
    CHECK(c->data.func.param_count == 3);

    symbol_t *d = symtable_search(t, "d");
    check_invariant(d);
    CHECK(d->data.func.list_count == 3);
    CHECK(d->data.func.param_count == 1);

    symtable_free(t); /* ASan/LSan ohlídá uvolnění params, jmen i list_sizes */
}

static void test_builtins(void)
{
    sem_ctx_t ctx;
    memset(&ctx, 0, sizeof ctx);
    ctx.scopes = scope_init();
    CHECK(ctx.scopes != NULL);
    CHECK(sem_register_builtins(&ctx) == ERR_OK);

    static const struct
    {
        const char *name;
        size_t params;
    } expected[] = {
        {"readLine", 0}, {"readInt", 0}, {"readDouble", 0}, {"readBoolean", 0},
        {"print", 1},    {"toInt", 1},   {"toStr", 1},      {"strLength", 1},
        {"subStr", 3},   {"ord", 2},     {"chr", 1},
    };

    for (size_t i = 0; i < sizeof expected / sizeof expected[0]; i++)
    {
        symbol_t *sym = scope_lookup_function(ctx.scopes, expected[i].name);
        check_invariant(sym);
        if (sym == NULL)
        {
            continue;
        }
        /* Vestavěná funkce se volá vždy s právě jedním seznamem. */
        CHECK(sym->data.func.list_count == 1);
        CHECK(sym->data.func.list_sizes[0] == expected[i].params);
        CHECK(sym->data.func.param_count == expected[i].params);
    }

    scope_free(ctx.scopes);
}

int main(void)
{
    test_symtable_lists();
    test_builtins();

    if (failures != 0)
    {
        fprintf(stderr, "test_symtable_lists: %d selhani\n", failures);
        return 1;
    }
    printf("test_symtable_lists: OK\n");
    return 0;
}