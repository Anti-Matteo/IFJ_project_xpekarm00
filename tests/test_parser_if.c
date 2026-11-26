/**
 * @file test_parser_if.c
 * @brief Testy parseru pro BOOLTHEN (IFJ-63): typ Boolean, if bez else, else if
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 */

/* AI: Claude (Opus 5.5), prompt: "testy můžeš v tomto projektu psát ty" (IFJ-63) */

#include "ast.h"
#include "errors.h"
#include "parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
Překlad a spuštění (z kořene repozitáře):
gcc -std=c11 -Wall -Wextra -g -Isrc tests/test_parser_if.c src/parser.c src/parser_lists.c \
    src/parser_types.c src/expr.c src/token_buffer.c src/scanner.c src/ast.c \
    -o tests/test_parser_if && ./tests/test_parser_if

Valgrind:
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes --error-exitcode=1 \
    ./tests/test_parser_if
*/

static int checks_total = 0;
static int checks_failed = 0;

#define CHECK(cond, msg)                                                                           \
    do                                                                                             \
    {                                                                                              \
        checks_total++;                                                                            \
        if (!(cond))                                                                               \
        {                                                                                          \
            checks_failed++;                                                                       \
            fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, (msg));                      \
        }                                                                                          \
    } while (0)

/* --- Pomocné funkce --- */

static FILE *setup_input(const char *text)
{
    FILE *f = tmpfile();
    if (f)
    {
        fputs(text, f);
        rewind(f);
    }
    return f;
}

/** Celý program přes parser_run. Vrací návratový kód parseru, -1 při chybě testu. */
static int parse_src(const char *src, ast_node_t **out_prog)
{
    *out_prog = NULL;
    FILE *f = setup_input(src);
    if (f == NULL)
    {
        return -1;
    }
    parser_t *p = parser_create(f);
    if (p == NULL)
    {
        fclose(f);
        return -1;
    }
    int rc = parser_run(p, out_prog);
    parser_destroy(p);
    fclose(f);
    return rc;
}

#define MAIN_HEADER "import ifj26.*\n@main def run(): Unit =\n"

/** Zabalí tělo (už odsazené o 2 mezery) do @main a naparsuje. */
static int parse_main_body(const char *body, ast_node_t **out_prog)
{
    char buf[2048];
    int n = snprintf(buf, sizeof buf, "%s%s", MAIN_HEADER, body);
    if (n < 0 || (size_t)n >= sizeof buf)
    {
        *out_prog = NULL;
        return -1;
    }
    return parse_src(buf, out_prog);
}

/** Příkazy těla funkce @main, nebo NULL. */
static ast_node_array_t *main_stmts(ast_node_t *prog)
{
    if (prog == NULL || prog->kind != AST_PROGRAM)
    {
        return NULL;
    }
    for (size_t i = 0; i < prog->program.body.node_count; i++)
    {
        ast_node_t *fn = prog->program.body.data_items[i];
        if (fn != NULL && fn->kind == AST_FUNC_DEF && fn->func_def.is_main)
        {
            ast_node_t *body = fn->func_def.body;
            if (body != NULL && body->kind == AST_BLOCK)
            {
                return &body->block.statements;
            }
        }
    }
    return NULL;
}

/** i-tý příkaz, nebo NULL. */
static ast_node_t *stmt_at(ast_node_array_t *stmts, size_t i)
{
    if (stmts == NULL || i >= stmts->node_count)
    {
        return NULL;
    }
    return stmts->data_items[i];
}

/** Je uzel AST_BLOCK s právě `count` příkazy? */
static int is_block_of(const ast_node_t *n, size_t count)
{
    return n != NULL && n->kind == AST_BLOCK && n->block.statements.node_count == count;
}

/** Funkce podle jména, nebo NULL. */
static ast_node_t *find_func(ast_node_t *prog, const char *name)
{
    if (prog == NULL)
    {
        return NULL;
    }
    for (size_t i = 0; i < prog->program.body.node_count; i++)
    {
        ast_node_t *fn = prog->program.body.data_items[i];
        if (fn != NULL && fn->kind == AST_FUNC_DEF && fn->func_def.func_name != NULL &&
            strcmp(fn->func_def.func_name->id.name, name) == 0)
        {
            return fn;
        }
    }
    return NULL;
}

static int is_builtin_type(const ast_node_t *t, ast_builtin_t b)
{
    return t != NULL && t->kind == AST_TYPE_NAMED && t->type_named.builtin == b;
}

/* =========================================================================
 * 1. Typ Boolean
 * ========================================================================= */
static void test_boolean_type(void)
{
    ast_node_t *prog = NULL;
    int rc = parse_src("import ifj26.*\n"
                       "def neg(a: Boolean): Boolean = !a\n"
                       "@main def run(): Unit =\n"
                       "  val b: Boolean = true\n"
                       "  var c: Boolean = false\n",
                       &prog);
    CHECK(rc == ERR_OK, "Boolean: program projde parserem");

    ast_node_t *fn = find_func(prog, "neg");
    CHECK(fn != NULL, "Boolean: funkce neg existuje");
    if (fn != NULL)
    {
        CHECK(is_builtin_type(fn->func_def.return_type, AST_BUILTIN_BOOLEAN),
              "Boolean: navratovy typ neg je Boolean");

        ast_node_t *plist = fn->func_def.params_array.node_count == 1
                                ? fn->func_def.params_array.data_items[0]
                                : NULL;
        ast_node_t *param = (plist != NULL && plist->params_args_array.list_array.node_count == 1)
                                ? plist->params_args_array.list_array.data_items[0]
                                : NULL;
        CHECK(param != NULL && is_builtin_type(param->param.declared_type, AST_BUILTIN_BOOLEAN),
              "Boolean: parametr a je Boolean");
    }

    ast_node_array_t *stmts = main_stmts(prog);
    ast_node_t *s0 = stmt_at(stmts, 0);
    ast_node_t *s1 = stmt_at(stmts, 1);
    CHECK(s0 != NULL && s0->kind == AST_VAL_DEF &&
              is_builtin_type(s0->shared_def.declared_type, AST_BUILTIN_BOOLEAN),
          "Boolean: val b: Boolean");
    CHECK(s1 != NULL && s1->kind == AST_VAR_DEF &&
              is_builtin_type(s1->shared_def.declared_type, AST_BUILTIN_BOOLEAN),
          "Boolean: var c: Boolean");

    ast_node_free(prog);
}

/* =========================================================================
 * 2. if bez else
 * ========================================================================= */
static void test_if_without_else(void)
{
    ast_node_t *prog = NULL;

    /* uprostřed bloku: za if následuje další příkaz */
    int rc = parse_main_body("  if x then\n"
                             "    a()\n"
                             "  b()\n",
                             &prog);
    CHECK(rc == ERR_OK, "if bez else uprostred: projde");
    ast_node_array_t *stmts = main_stmts(prog);
    CHECK(stmts != NULL && stmts->node_count == 2, "if bez else uprostred: 2 prikazy v tele");
    ast_node_t *s0 = stmt_at(stmts, 0);
    CHECK(s0 != NULL && s0->kind == AST_IF, "if bez else uprostred: 1. prikaz je AST_IF");
    if (s0 != NULL && s0->kind == AST_IF)
    {
        CHECK(is_block_of(s0->if_condition.then_branch, 1), "if bez else uprostred: then = blok");
        CHECK(s0->if_condition.else_branch == NULL, "if bez else uprostred: else_branch == NULL");
    }
    ast_node_t *s1 = stmt_at(stmts, 1);
    CHECK(s1 != NULL && s1->kind == AST_EXPR_STMT, "if bez else uprostred: 2. prikaz je b()");
    ast_node_free(prog);

    /* jako poslední příkaz bloku (následuje DEDENT a EOF) */
    rc = parse_main_body("  if x then\n"
                         "    a()\n",
                         &prog);
    CHECK(rc == ERR_OK, "if bez else na konci: projde");
    stmts = main_stmts(prog);
    s0 = stmt_at(stmts, 0);
    CHECK(stmts != NULL && stmts->node_count == 1 && s0 != NULL && s0->kind == AST_IF &&
              s0->if_condition.else_branch == NULL,
          "if bez else na konci: jeden AST_IF bez else");
    ast_node_free(prog);

    /* if bez else, za ním hned další funkce */
    rc = parse_src("import ifj26.*\n"
                   "def f(x: Boolean): Unit =\n"
                   "  if x then\n"
                   "    a()\n"
                   "@main def run(): Unit =\n"
                   "  f(true)\n",
                   &prog);
    CHECK(rc == ERR_OK, "if bez else pred dalsi funkci: projde");
    ast_node_free(prog);
}

/* =========================================================================
 * 3. Klasické if-else beze změny
 * ========================================================================= */
static void test_if_else(void)
{
    ast_node_t *prog = NULL;
    int rc = parse_main_body("  if x then\n"
                             "    a()\n"
                             "  else\n"
                             "    b()\n"
                             "    c()\n",
                             &prog);
    CHECK(rc == ERR_OK, "if-else: projde");
    ast_node_t *s0 = stmt_at(main_stmts(prog), 0);
    CHECK(s0 != NULL && s0->kind == AST_IF, "if-else: AST_IF");
    if (s0 != NULL && s0->kind == AST_IF)
    {
        CHECK(is_block_of(s0->if_condition.then_branch, 1), "if-else: then = blok s 1 prikazem");
        CHECK(is_block_of(s0->if_condition.else_branch, 2), "if-else: else = blok se 2 prikazy");
    }
    ast_node_free(prog);
}

/* =========================================================================
 * 4. else if
 * ========================================================================= */
static void test_else_if(void)
{
    ast_node_t *prog = NULL;

    /* příklad ze spec 5.2 */
    int rc = parse_main_body("  if x < 0 then\n"
                             "    print(\"negative\")\n"
                             "  else if x == 0 then\n"
                             "    print(\"zero\")\n"
                             "  else\n"
                             "    print(\"positive\")\n",
                             &prog);
    CHECK(rc == ERR_OK, "spec 5.2: projde");
    ast_node_array_t *stmts = main_stmts(prog);
    CHECK(stmts != NULL && stmts->node_count == 1, "spec 5.2: v tele je jeden prikaz");
    ast_node_t *s0 = stmt_at(stmts, 0);
    if (s0 != NULL && s0->kind == AST_IF)
    {
        ast_node_t *elif = s0->if_condition.else_branch;
        CHECK(elif != NULL && elif->kind == AST_IF,
              "spec 5.2: else_branch je primo AST_IF (ne blok)");
        if (elif != NULL && elif->kind == AST_IF)
        {
            CHECK(elif->if_condition.condition != NULL, "spec 5.2: else if ma podminku");
            CHECK(is_block_of(elif->if_condition.then_branch, 1), "spec 5.2: else if then = blok");
            CHECK(is_block_of(elif->if_condition.else_branch, 1), "spec 5.2: posledni else = blok");
        }
    }
    else
    {
        CHECK(0, "spec 5.2: prvni prikaz je AST_IF");
    }
    ast_node_free(prog);

    /* řetěz 3x else if + else */
    rc = parse_main_body("  if a then\n"
                         "    x()\n"
                         "  else if b then\n"
                         "    x()\n"
                         "  else if c then\n"
                         "    x()\n"
                         "  else if d then\n"
                         "    x()\n"
                         "  else\n"
                         "    x()\n",
                         &prog);
    CHECK(rc == ERR_OK, "retez else if: projde");
    ast_node_t *cur = stmt_at(main_stmts(prog), 0);
    int depth = 0;
    while (cur != NULL && cur->kind == AST_IF)
    {
        depth++;
        cur = cur->if_condition.else_branch;
    }
    CHECK(depth == 4, "retez else if: 4 vnorene AST_IF");
    CHECK(is_block_of(cur, 1), "retez else if: na konci je blok else");
    ast_node_free(prog);

    /* else if bez koncového else */
    rc = parse_main_body("  if a then\n"
                         "    x()\n"
                         "  else if b then\n"
                         "    y()\n"
                         "  z()\n",
                         &prog);
    CHECK(rc == ERR_OK, "else if bez else: projde");
    stmts = main_stmts(prog);
    CHECK(stmts != NULL && stmts->node_count == 2, "else if bez else: 2 prikazy v tele");
    s0 = stmt_at(stmts, 0);
    if (s0 != NULL && s0->kind == AST_IF && s0->if_condition.else_branch != NULL &&
        s0->if_condition.else_branch->kind == AST_IF)
    {
        CHECK(s0->if_condition.else_branch->if_condition.else_branch == NULL,
              "else if bez else: vnitrni else_branch == NULL");
    }
    else
    {
        CHECK(0, "else if bez else: tvar if -> else if");
    }
    ast_node_free(prog);

    /* else + nový řádek + odsazené if = blok s if uvnitř, ne else if */
    rc = parse_main_body("  if a then\n"
                         "    x()\n"
                         "  else\n"
                         "    if b then\n"
                         "      y()\n",
                         &prog);
    CHECK(rc == ERR_OK, "else + blok s if: projde");
    s0 = stmt_at(main_stmts(prog), 0);
    if (s0 != NULL && s0->kind == AST_IF)
    {
        ast_node_t *eb = s0->if_condition.else_branch;
        CHECK(is_block_of(eb, 1), "else + blok s if: else_branch je blok s 1 prikazem");
        if (is_block_of(eb, 1))
        {
            ast_node_t *inner = eb->block.statements.data_items[0];
            CHECK(inner != NULL && inner->kind == AST_IF && inner->if_condition.else_branch == NULL,
                  "else + blok s if: uvnitr je if bez else");
        }
    }
    else
    {
        CHECK(0, "else + blok s if: prvni prikaz je AST_IF");
    }
    ast_node_free(prog);
}

/* =========================================================================
 * 5. Vnořené if – ke kterému if patří else
 * ========================================================================= */
static void test_nested(void)
{
    ast_node_t *prog = NULL;

    /* else patří vnějšímu if, vnitřní je bez else */
    int rc = parse_main_body("  if a then\n"
                             "    if b then\n"
                             "      x()\n"
                             "  else\n"
                             "    y()\n",
                             &prog);
    CHECK(rc == ERR_OK, "dangling else (vnejsi): projde");
    ast_node_t *outer = stmt_at(main_stmts(prog), 0);
    if (outer != NULL && outer->kind == AST_IF)
    {
        CHECK(is_block_of(outer->if_condition.else_branch, 1),
              "dangling else (vnejsi): vnejsi if ma else");
        ast_node_t *tb = outer->if_condition.then_branch;
        ast_node_t *inner = is_block_of(tb, 1) ? tb->block.statements.data_items[0] : NULL;
        CHECK(inner != NULL && inner->kind == AST_IF && inner->if_condition.else_branch == NULL,
              "dangling else (vnejsi): vnitrni if je bez else");
    }
    else
    {
        CHECK(0, "dangling else (vnejsi): prvni prikaz je AST_IF");
    }
    ast_node_free(prog);

    /* else patří vnitřnímu if, vnější je bez else */
    rc = parse_main_body("  if a then\n"
                         "    if b then\n"
                         "      x()\n"
                         "    else\n"
                         "      y()\n"
                         "  z()\n",
                         &prog);
    CHECK(rc == ERR_OK, "dangling else (vnitrni): projde");
    ast_node_array_t *stmts = main_stmts(prog);
    CHECK(stmts != NULL && stmts->node_count == 2, "dangling else (vnitrni): 2 prikazy v tele");
    outer = stmt_at(stmts, 0);
    if (outer != NULL && outer->kind == AST_IF)
    {
        CHECK(outer->if_condition.else_branch == NULL,
              "dangling else (vnitrni): vnejsi if je bez else");
        ast_node_t *tb = outer->if_condition.then_branch;
        ast_node_t *inner = is_block_of(tb, 1) ? tb->block.statements.data_items[0] : NULL;
        CHECK(inner != NULL && inner->kind == AST_IF &&
                  is_block_of(inner->if_condition.else_branch, 1),
              "dangling else (vnitrni): vnitrni if ma else");
    }
    else
    {
        CHECK(0, "dangling else (vnitrni): prvni prikaz je AST_IF");
    }
    ast_node_free(prog);

    /* else if uvnitř then větve jiného if */
    rc = parse_main_body("  if a then\n"
                         "    if b then\n"
                         "      x()\n"
                         "    else if c then\n"
                         "      y()\n"
                         "  else\n"
                         "    z()\n",
                         &prog);
    CHECK(rc == ERR_OK, "vnorene else if: projde");
    outer = stmt_at(main_stmts(prog), 0);
    if (outer != NULL && outer->kind == AST_IF)
    {
        CHECK(is_block_of(outer->if_condition.else_branch, 1), "vnorene else if: vnejsi else");
        ast_node_t *tb = outer->if_condition.then_branch;
        ast_node_t *inner = is_block_of(tb, 1) ? tb->block.statements.data_items[0] : NULL;
        CHECK(inner != NULL && inner->kind == AST_IF && inner->if_condition.else_branch != NULL &&
                  inner->if_condition.else_branch->kind == AST_IF,
              "vnorene else if: vnitrni if ma else if");
    }
    else
    {
        CHECK(0, "vnorene else if: prvni prikaz je AST_IF");
    }
    ast_node_free(prog);
}

/* =========================================================================
 * 6. Chyby (+ úklid paměti, pouštět pod valgrindem)
 * ========================================================================= */
static void test_errors(void)
{
    struct
    {
        const char *body;
        int expected;
        const char *msg;
    } cases[] = {
        /* else mezi úrovní if (2) a těla (6): odsazení 4 není na zásobníku */
        {"  if a then\n"
         "      x()\n"
         "    else\n"
         "      y()\n",
         ERR_LEXICAL, "else na neexistujici urovni odsazeni -> 1"},
        /* else na stejné úrovni jako tělo then */
        {"  if a then\n"
         "    x()\n"
         "    else\n"
         "      y()\n",
         ERR_SYNTAX, "else odsazene jako telo then -> 2"},
        /* samostatné else bez if */
        {"  x()\n"
         "  else\n"
         "    y()\n",
         ERR_SYNTAX, "else bez if -> 2"},
        /* dvě else za sebou */
        {"  if a then\n"
         "    x()\n"
         "  else\n"
         "    y()\n"
         "  else\n"
         "    z()\n",
         ERR_SYNTAX, "dve else za sebou -> 2"},
        /* else bez bloku na konci souboru */
        {"  if a then\n"
         "    x()\n"
         "  else\n",
         ERR_SYNTAX, "else bez bloku -> 2"},
        /* else if bez then */
        {"  if a then\n"
         "    x()\n"
         "  else if b\n"
         "    y()\n",
         ERR_SYNTAX, "else if bez then -> 2"},
        /* chyba hluboko v řetězu else if (musí uvolnit celý rozpracovaný strom) */
        {"  if a then\n"
         "    x()\n"
         "  else if b then\n"
         "    y()\n"
         "  else if c then\n"
         "    z(\n",
         ERR_SYNTAX, "chyba v treti vetvi retezu -> 2"},
        /* else na stejném řádku jako then (blok musí začít na novém řádku) */
        {"  if a then x() else y()\n", ERR_SYNTAX, "jednoradkove if/else -> 2"},
    };

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++)
    {
        ast_node_t *prog = NULL;
        int rc = parse_main_body(cases[i].body, &prog);
        CHECK(rc == cases[i].expected, cases[i].msg);
        CHECK(prog == NULL, "pri chybe je vystupni program NULL");
        ast_node_free(prog);
    }
}

int main(void)
{
    test_boolean_type();
    test_if_without_else();
    test_if_else();
    test_else_if();
    test_nested();
    test_errors();

    printf("Parser if/Boolean testy: %d/%d kontrol proslo\n", checks_total - checks_failed,
           checks_total);
    return checks_failed == 0 ? 0 : 1;
}