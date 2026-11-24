/**
 * @file test_semantic_walk.c
 * @brief Test kostry sémantické analýzy a rekurzivního průchodu AST
 *
 * Překlad a spuštění:
 *   gcc -std=c11 -Wall -Wextra -g -Isrc tests/test_semantic_walk.c src/semantic.c src/scope.c
 * src/symtable.c src/ast.c -o tests/test_semantic_walk && ./tests/test_semantic_walk
 *
 * Kontrola Valgrindem:
 *   valgrind --leak-check=full --error-exitcode=1 ./tests/test_semantic_walk
 */

#include "ast.h"
#include "errors.h"
#include "semantic.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failed = 0;

#define CHECK(cond, msg)                                                                           \
    do                                                                                             \
    {                                                                                              \
        if (!(cond))                                                                               \
        {                                                                                          \
            failed++;                                                                              \
            fprintf(stderr, "  [FAIL] radek %d: %s\n", __LINE__, (msg));                           \
        }                                                                                          \
        else                                                                                       \
        {                                                                                          \
            printf("  [OK]   %s\n", (msg));                                                        \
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

static ast_node_t *make_id(const char *name)
{
    ast_node_t *n = ast_node_create(1, AST_ID);
    n->id.name = dup_str(name);
    return n;
}

static void add_main(ast_node_t *prog)
{
    ast_node_t *fn = ast_node_create(1, AST_FUNC_DEF);
    fn->func_def.func_name = make_id("main");
    fn->func_def.is_main = true;
    fn->func_def.body = ast_node_create(1, AST_UNIT_LIT);
    ast_node_array_add(&prog->program.body, fn);
}

/* --- Tady začínají tvé dřívější testy --- */

static void test_param_shadowing(void)
{
    printf("--- Test: Shadowing parametru uvnitr tela funkce (Scala povoluje) ---\n");
    ast_node_t *prog = ast_node_create(1, AST_PROGRAM);
    ast_node_t *fn = ast_node_create(1, AST_FUNC_DEF);
    fn->func_def.func_name = make_id("f");

    ast_node_t *param_a = ast_node_create(1, AST_PARAM);
    param_a->param.variable_name = make_id("a");

    ast_node_t *type_named = ast_node_create(1, AST_TYPE_NAMED);
    type_named->type_named.builtin = AST_BUILTIN_INT;
    param_a->param.declared_type = type_named;

    ast_node_t *params_arr = ast_node_create(1, AST_ARGS_PARAMS_ARRAY);
    ast_node_array_add(&params_arr->params_args_array.list_array, param_a);
    ast_node_array_add(&fn->func_def.params_array, params_arr);

    ast_node_t *body_block = ast_node_create(1, AST_BLOCK);
    ast_node_t *val_def = ast_node_create(1, AST_VAL_DEF);
    val_def->shared_def.variable_name = make_id("a");
    ast_node_t *int_5 = ast_node_create(1, AST_INT_LIT);
    int_5->lit_int.int_num = 5;
    val_def->shared_def.value = int_5;

    ast_node_array_add(&body_block->block.statements, val_def);
    fn->func_def.body = body_block;
    ast_node_array_add(&prog->program.body, fn);

    add_main(prog);
    int rc = semantic_run(prog);
    CHECK(rc == ERR_OK, "Shadowing parametru v tele funkce je povolen (vraci OK)");
    ast_node_free(prog);
}

static void test_unop_type_error(void)
{
    printf("--- Test: Unarni operator na spatny typ ---\n");
    ast_node_t *prog = ast_node_create(1, AST_PROGRAM);
    ast_node_t *fn = ast_node_create(1, AST_FUNC_DEF);
    fn->func_def.func_name = make_id("f");

    ast_node_t *unop = ast_node_create(1, AST_UNOP);
    unop->unop.unop_kind = AST_UOP_NEG;

    ast_node_t *str_lit = ast_node_create(1, AST_STR_LIT);
    str_lit->lit_string.string_value = dup_str("ne-cislo");
    unop->unop.operand = str_lit;

    fn->func_def.body = unop;
    ast_node_array_add(&prog->program.body, fn);

    add_main(prog);
    int rc = semantic_run(prog);
    CHECK(rc == ERR_SEMANTIC_TYPE, "Negace retezce vrati chybu typu (6)");
    ast_node_free(prog);
}

static void test_binop_type_error(void)
{
    printf("--- Test: Binarni operator (cislo + retezec) ---\n");
    ast_node_t *prog = ast_node_create(1, AST_PROGRAM);
    ast_node_t *fn = ast_node_create(1, AST_FUNC_DEF);
    fn->func_def.func_name = make_id("f");

    ast_node_t *binop = ast_node_create(1, AST_BINOP);
    binop->binop.binop_operator = AST_OP_ADD;

    ast_node_t *int_lit = ast_node_create(1, AST_INT_LIT);
    int_lit->lit_int.int_num = 5;
    ast_node_t *str_lit = ast_node_create(1, AST_STR_LIT);
    str_lit->lit_string.string_value = dup_str("ahoj");

    binop->binop.left_operand = int_lit;
    binop->binop.right_operand = str_lit;
    fn->func_def.body = binop;
    ast_node_array_add(&prog->program.body, fn);

    add_main(prog);
    int rc = semantic_run(prog);
    CHECK(rc == ERR_SEMANTIC_TYPE, "Scitani cisla a retezce vrati chybu typu (6)");
    ast_node_free(prog);
}

static void test_if_condition_error(void)
{
    printf("--- Test: Podminka IF neni Boolean ---\n");
    ast_node_t *prog = ast_node_create(1, AST_PROGRAM);
    ast_node_t *fn = ast_node_create(1, AST_FUNC_DEF);
    fn->func_def.func_name = make_id("f");

    ast_node_t *if_node = ast_node_create(1, AST_IF);
    ast_node_t *int_lit = ast_node_create(1, AST_INT_LIT);
    int_lit->lit_int.int_num = 1;

    if_node->if_condition.condition = int_lit;
    if_node->if_condition.then_branch = ast_node_create(1, AST_BLOCK);

    ast_node_t *body_block = ast_node_create(1, AST_BLOCK);
    ast_node_array_add(&body_block->block.statements, if_node);
    fn->func_def.body = body_block;
    ast_node_array_add(&prog->program.body, fn);

    add_main(prog);
    int rc = semantic_run(prog);
    CHECK(rc == ERR_SEMANTIC_TYPE, "IF s celociselnou podminkou vrati chybu typu (6)");
    ast_node_free(prog);
}

static void test_while_condition_error(void)
{
    printf("--- Test: Podminka WHILE neni Boolean ---\n");
    ast_node_t *prog = ast_node_create(1, AST_PROGRAM);
    ast_node_t *fn = ast_node_create(1, AST_FUNC_DEF);
    fn->func_def.func_name = make_id("f");

    ast_node_t *while_node = ast_node_create(1, AST_WHILE);
    ast_node_t *str_lit = ast_node_create(1, AST_STR_LIT);
    str_lit->lit_string.string_value = dup_str("cyklus");

    while_node->while_loop.condition = str_lit;
    while_node->while_loop.body = ast_node_create(1, AST_BLOCK);

    ast_node_t *body_block = ast_node_create(1, AST_BLOCK);
    ast_node_array_add(&body_block->block.statements, while_node);
    fn->func_def.body = body_block;
    ast_node_array_add(&prog->program.body, fn);

    add_main(prog);
    int rc = semantic_run(prog);
    CHECK(rc == ERR_SEMANTIC_TYPE, "WHILE s retezcovou podminkou vrati chybu typu (6)");
    ast_node_free(prog);
}

/* --- NOVÉ TESTY PRO AST_ID a AST_CALL --- */

static void test_id_undefined_error(void)
{
    printf("--- Test: Cteni nedefinovane promenne (AST_ID) ---\n");
    ast_node_t *prog = ast_node_create(1, AST_PROGRAM);
    ast_node_t *fn = ast_node_create(1, AST_FUNC_DEF);
    fn->func_def.func_name = make_id("f");

    /* Vytvoření přístupu k neexistující proměnné 'neznama' */
    ast_node_t *expr_stmt = ast_node_create(1, AST_EXPR_STMT);
    expr_stmt->expr_stmt.expression = make_id("neznama");

    ast_node_t *body_block = ast_node_create(1, AST_BLOCK);
    ast_node_array_add(&body_block->block.statements, expr_stmt);
    fn->func_def.body = body_block;

    ast_node_array_add(&prog->program.body, fn);

    add_main(prog);
    int rc = semantic_run(prog);
    CHECK(rc == ERR_SEMANTIC_UNDEFINED, "Pouziti nedefinovane promenne vrati chybu 3");
    ast_node_free(prog);
}

static void test_call_undefined_error(void)
{
    printf("--- Test: Volani nedefinovane funkce (AST_CALL) ---\n");
    ast_node_t *prog = ast_node_create(1, AST_PROGRAM);
    ast_node_t *fn = ast_node_create(1, AST_FUNC_DEF);
    fn->func_def.func_name = make_id("f");

    /* Vytvoření volání neexistující funkce: mizejici_funkce() */
    ast_node_t *expr_stmt = ast_node_create(1, AST_EXPR_STMT);
    ast_node_t *call_node = ast_node_create(1, AST_CALL);
    call_node->call.called_expression = make_id("mizejici_funkce");

    /* Vložení prázdného seznamu argumentů (jedny závorky) */
    ast_node_t *args_arr = ast_node_create(1, AST_ARGS_PARAMS_ARRAY);
    ast_node_array_add(&call_node->call.args_array, args_arr);

    expr_stmt->expr_stmt.expression = call_node;

    ast_node_t *body_block = ast_node_create(1, AST_BLOCK);
    ast_node_array_add(&body_block->block.statements, expr_stmt);
    fn->func_def.body = body_block;

    ast_node_array_add(&prog->program.body, fn);

    add_main(prog);
    int rc = semantic_run(prog);
    CHECK(rc == ERR_SEMANTIC_UNDEFINED, "Volani nedefinovane funkce vrati chybu 3");
    ast_node_free(prog);
}

/* ===================== Testy IFJ-46: proměnné a rozsahy ===================== */

#define COUNT(arr) (sizeof(arr) / sizeof((arr)[0]))

/* --- Pomocné konstruktory --- */

static ast_node_t *mk_int(int64_t value)
{
    ast_node_t *n = ast_node_create(1, AST_INT_LIT);
    n->lit_int.int_num = value;
    return n;
}

static ast_node_t *mk_double(double value)
{
    ast_node_t *n = ast_node_create(1, AST_DOUBLE_LIT);
    n->lit_double.double_num = value;
    return n;
}

static ast_node_t *mk_str(const char *value)
{
    ast_node_t *n = ast_node_create(1, AST_STR_LIT);
    n->lit_string.string_value = dup_str(value);
    return n;
}

/* Typový uzel; u AST_BUILTIN_NONE se použije name (uživatelský typ). */
static ast_node_t *mk_type(ast_builtin_t builtin, const char *name)
{
    ast_node_t *n = ast_node_create(1, AST_TYPE_NAMED);
    n->type_named.builtin = builtin;
    n->type_named.name = name != NULL ? dup_str(name) : NULL;
    return n;
}

static ast_node_t *mk_binop(ast_binop_t op, ast_node_t *left, ast_node_t *right)
{
    ast_node_t *n = ast_node_create(1, AST_BINOP);
    n->binop.binop_operator = op;
    n->binop.left_operand = left;
    n->binop.right_operand = right;
    return n;
}

/* Definice val/var; type může být NULL (typ se odvodí z hodnoty). */
static ast_node_t *mk_def(ast_kind_t kind, const char *name, ast_node_t *type, ast_node_t *value)
{
    ast_node_t *n = ast_node_create(1, kind);
    n->shared_def.variable_name = make_id(name);
    n->shared_def.declared_type = type;
    n->shared_def.value = value;
    return n;
}

static ast_node_t *mk_assign(const char *name, ast_node_t *value)
{
    ast_node_t *n = ast_node_create(1, AST_ASSIGN);
    n->assign.target = make_id(name);
    n->assign.value = value;
    return n;
}

static ast_node_t *mk_expr_stmt(ast_node_t *expr)
{
    ast_node_t *n = ast_node_create(1, AST_EXPR_STMT);
    n->expr_stmt.expression = expr;
    return n;
}

static ast_node_t *mk_block(void)
{
    return ast_node_create(1, AST_BLOCK);
}

static void add_stmt(ast_node_t *block, ast_node_t *stmt)
{
    ast_node_array_add(&block->block.statements, stmt);
}

/* Přidá do programu funkci s jedním (zatím prázdným) seznamem parametrů
 * a blokovým tělem. Tělo vrací přes out_body. */
static ast_node_t *mk_func(ast_node_t *prog, const char *name, bool is_main, ast_node_t **out_body)
{
    ast_node_t *fn = ast_node_create(1, AST_FUNC_DEF);
    fn->func_def.func_name = make_id(name);
    fn->func_def.is_main = is_main;
    ast_node_array_add(&fn->func_def.params_array, ast_node_create(1, AST_ARGS_PARAMS_ARRAY));
    ast_node_t *body = mk_block();
    fn->func_def.body = body;
    ast_node_array_add(&prog->program.body, fn);
    *out_body = body;
    return fn;
}

static void add_param(ast_node_t *fn, const char *name, ast_builtin_t builtin)
{
    ast_node_t *p = ast_node_create(1, AST_PARAM);
    p->param.variable_name = make_id(name);
    p->param.declared_type = mk_type(builtin, NULL);
    ast_node_t *list = fn->func_def.params_array.data_items[0];
    ast_node_array_add(&list->params_args_array.list_array, p);
}

/* Program s jedinou funkcí @main; tělo main vrací přes out_body. */
static ast_node_t *mk_prog_main(ast_node_t **out_body)
{
    ast_node_t *prog = ast_node_create(1, AST_PROGRAM);
    ast_node_t *main_fn = mk_func(prog, "main", true, out_body);
    main_fn->func_def.return_type = mk_type(AST_BUILTIN_UNIT, NULL);
    return prog;
}

/* Sestaví program s @main, jejíž tělo tvoří zadané příkazy, spustí analýzu,
 * uvolní strom a vrátí návratový kód. */
static int run_in_main(ast_node_t **stmts, size_t count)
{
    ast_node_t *body;
    ast_node_t *prog = mk_prog_main(&body);
    for (size_t i = 0; i < count; i++)
    {
        add_stmt(body, stmts[i]);
    }
    int rc = semantic_run(prog);
    ast_node_free(prog);
    return rc;
}

/* Ověří, že identifikátor byl přejmenován na tvar "orig$<uid>". */
static bool is_renamed(const ast_node_t *id, const char *orig)
{
    size_t len = strlen(orig);
    return strncmp(id->id.name, orig, len) == 0 && id->id.name[len] == '$' &&
           id->id.name[len + 1] != '\0';
}

/* --- Definice val/var --- */

static void test_val_inferred_type(void)
{
    printf("--- Test: val a = 5; a (odvozeni typu a prejmenovani) ---\n");
    ast_node_t *body;
    ast_node_t *prog = mk_prog_main(&body);
    ast_node_t *def = mk_def(AST_VAL_DEF, "a", NULL, mk_int(5));
    ast_node_t *use = make_id("a");
    add_stmt(body, def);
    add_stmt(body, mk_expr_stmt(use));

    CHECK(semantic_run(prog) == ERR_OK, "val a = 5; a -> OK");
    CHECK(def->shared_def.variable_name->data_type == &ast_type_int, "definice a ma typ Int");
    CHECK(use->data_type == &ast_type_int, "pouziti a ma typ Int");
    CHECK(is_renamed(def->shared_def.variable_name, "a"), "definice a prejmenovana na a$uid");
    CHECK(strcmp(def->shared_def.variable_name->id.name, use->id.name) == 0,
          "definice i pouziti a maji stejne nove jmeno");
    ast_node_free(prog);
}

static void test_val_declared_double_from_int(void)
{
    printf("--- Test: val a: Double = 5 (implicitni Int -> Double) ---\n");
    ast_node_t *body;
    ast_node_t *prog = mk_prog_main(&body);
    ast_node_t *value = mk_int(5);
    ast_node_t *def = mk_def(AST_VAL_DEF, "a", mk_type(AST_BUILTIN_DOUBLE, NULL), value);
    add_stmt(body, def);

    CHECK(semantic_run(prog) == ERR_OK, "val a: Double = 5 -> OK");
    CHECK(def->shared_def.variable_name->data_type == &ast_type_double, "promenna a ma typ Double");
    CHECK(value->data_type == &ast_type_int, "hodnota zustava Int (generator vlozi INT2FLOAT)");
    ast_node_free(prog);
}

static void test_def_errors(void)
{
    printf("--- Test: chyby a hranicni pripady v definicich val/var ---\n");

    ast_node_t *s1[] = {mk_def(AST_VAL_DEF, "a", mk_type(AST_BUILTIN_INT, NULL), mk_double(2.5))};
    CHECK(run_in_main(s1, COUNT(s1)) == ERR_SEMANTIC_TYPE, "val a: Int = 2.5 -> chyba 6");

    ast_node_t *s2[] = {mk_def(AST_VAL_DEF, "b", NULL, mk_binop(AST_OP_LT, mk_int(1), mk_int(2)))};
    CHECK(run_in_main(s2, COUNT(s2)) == ERR_OK, "val b = 1 < 2 -> chyba 6 (Boolean nelze ulozit)");

    ast_node_t *s3[] = {mk_def(AST_VAL_DEF, "a", mk_type(AST_BUILTIN_NONE, "Foo"), mk_int(5))};
    CHECK(run_in_main(s3, COUNT(s3)) == ERR_SEMANTIC_UNDEFINED,
          "val a: Foo = 5 -> chyba 3 (neznamy typ)");

    ast_node_t *s4[] = {mk_def(AST_VAL_DEF, "a", NULL, mk_int(1)),
                        mk_def(AST_VAR_DEF, "a", NULL, mk_int(2))};
    CHECK(run_in_main(s4, COUNT(s4)) == ERR_SEMANTIC_REDEFINE,
          "dvakrat a ve stejnem bloku -> chyba 4");

    ast_node_t *s5[] = {mk_expr_stmt(make_id("a")), mk_def(AST_VAL_DEF, "a", NULL, mk_int(1))};
    CHECK(run_in_main(s5, COUNT(s5)) == ERR_SEMANTIC_UNDEFINED,
          "pouziti a pred definici -> chyba 3");

    ast_node_t *inner = mk_block();
    add_stmt(inner, mk_def(AST_VAL_DEF, "a", NULL, mk_int(1)));
    ast_node_t *s6[] = {inner, mk_expr_stmt(make_id("a"))};
    CHECK(run_in_main(s6, COUNT(s6)) == ERR_SEMANTIC_UNDEFINED,
          "pouziti a mimo jeji blok -> chyba 3");

    ast_node_t *s7[] = {mk_def(AST_VAL_DEF, "u", NULL, ast_node_create(1, AST_UNIT_LIT))};
    CHECK(run_in_main(s7, COUNT(s7)) == ERR_OK, "val u = () -> OK (Unit smi byt typ promenne)");
}

/* --- Zastínění a sourozenecké bloky --- */

static void test_shadowing_and_siblings(void)
{
    printf("--- Test: zastineni a sourozenecke bloky ---\n");

    /* val x = 1; { val x = "s"; x } */
    ast_node_t *body;
    ast_node_t *prog = mk_prog_main(&body);
    ast_node_t *outer = mk_def(AST_VAL_DEF, "x", NULL, mk_int(1));
    ast_node_t *inner_block = mk_block();
    ast_node_t *inner = mk_def(AST_VAL_DEF, "x", NULL, mk_str("s"));
    ast_node_t *use = make_id("x");
    add_stmt(inner_block, inner);
    add_stmt(inner_block, mk_expr_stmt(use));
    add_stmt(body, outer);
    add_stmt(body, inner_block);

    CHECK(semantic_run(prog) == ERR_OK, "zastineni ve vnorenem bloku -> OK");
    CHECK(use->data_type == &ast_type_string, "vnitrni x ma typ String");
    CHECK(strcmp(use->id.name, inner->shared_def.variable_name->id.name) == 0,
          "pouziti x odkazuje na vnitrni definici");
    CHECK(strcmp(outer->shared_def.variable_name->id.name,
                 inner->shared_def.variable_name->id.name) != 0,
          "vnejsi a vnitrni x maji ruzna jmena");
    ast_node_free(prog);

    /* if 1 < 2 then { val x = 1 } else { val x = 2 } */
    prog = mk_prog_main(&body);
    ast_node_t *then_block = mk_block();
    ast_node_t *else_block = mk_block();
    ast_node_t *x_then = mk_def(AST_VAL_DEF, "x", NULL, mk_int(1));
    ast_node_t *x_else = mk_def(AST_VAL_DEF, "x", NULL, mk_int(2));
    add_stmt(then_block, x_then);
    add_stmt(else_block, x_else);
    ast_node_t *if_node = ast_node_create(1, AST_IF);
    if_node->if_condition.condition = mk_binop(AST_OP_LT, mk_int(1), mk_int(2));
    if_node->if_condition.then_branch = then_block;
    if_node->if_condition.else_branch = else_block;
    add_stmt(body, if_node);

    CHECK(semantic_run(prog) == ERR_OK, "x v then i else vetvi -> OK");
    CHECK(strcmp(x_then->shared_def.variable_name->id.name,
                 x_else->shared_def.variable_name->id.name) != 0,
          "x v then a else maji ruzna jmena (jeden ramec LF)");
    ast_node_free(prog);
}

/* --- Parametry funkce --- */

static void test_params(void)
{
    printf("--- Test: parametry funkce (pouziti, zapis, duplicita) ---\n");

    /* def f(a: Int) = { a + 1 } */
    ast_node_t *body;
    ast_node_t *prog = ast_node_create(1, AST_PROGRAM);
    ast_node_t *fn = mk_func(prog, "f", false, &body);
    add_param(fn, "a", AST_BUILTIN_INT);
    ast_node_t *use = make_id("a");
    add_stmt(body, mk_expr_stmt(mk_binop(AST_OP_ADD, use, mk_int(1))));
    add_main(prog);
    CHECK(semantic_run(prog) == ERR_OK, "pouziti parametru a v tele -> OK");
    CHECK(use->data_type == &ast_type_int, "parametr a ma typ Int");
    ast_node_t *param_name = fn->func_def.params_array.data_items[0]
                                 ->params_args_array.list_array.data_items[0]
                                 ->param.variable_name;
    CHECK(is_renamed(param_name, "a"), "parametr a v hlavicce prejmenovan na a$uid");
    CHECK(strcmp(param_name->id.name, use->id.name) == 0,
          "parametr v hlavicce i jeho pouziti maji stejne jmeno");
    ast_node_free(prog);

    /* def f(a: Int) = { a = 2 } */
    prog = ast_node_create(1, AST_PROGRAM);
    fn = mk_func(prog, "f", false, &body);
    add_param(fn, "a", AST_BUILTIN_INT);
    add_stmt(body, mk_assign("a", mk_int(2)));
    add_main(prog);
    CHECK(semantic_run(prog) == ERR_SEMANTIC_READONLY, "zapis do parametru -> chyba 7");
    ast_node_free(prog);

    /* def f(a: Int, a: Int) = { () } */
    prog = ast_node_create(1, AST_PROGRAM);
    fn = mk_func(prog, "f", false, &body);
    add_param(fn, "a", AST_BUILTIN_INT);
    add_param(fn, "a", AST_BUILTIN_INT);
    add_stmt(body, mk_expr_stmt(ast_node_create(1, AST_UNIT_LIT)));
    add_main(prog);
    CHECK(semantic_run(prog) == ERR_SEMANTIC_REDEFINE, "dva parametry se jmenem a -> chyba 4");
    ast_node_free(prog);
}

/* --- Přiřazení --- */

static void test_assign(void)
{
    printf("--- Test: prirazeni ---\n");

    /* var x = 1; x = 2 */
    ast_node_t *body;
    ast_node_t *prog = mk_prog_main(&body);
    ast_node_t *def = mk_def(AST_VAR_DEF, "x", NULL, mk_int(1));
    ast_node_t *assign = mk_assign("x", mk_int(2));
    add_stmt(body, def);
    add_stmt(body, assign);
    CHECK(semantic_run(prog) == ERR_OK, "var x = 1; x = 2 -> OK");
    CHECK(assign->assign.target->data_type == &ast_type_int, "cil prirazeni ma typ Int");
    CHECK(strcmp(assign->assign.target->id.name, def->shared_def.variable_name->id.name) == 0,
          "cil prirazeni ma stejne nove jmeno jako definice");
    ast_node_free(prog);

    /* var x = 1.5; x = 2 */
    prog = mk_prog_main(&body);
    ast_node_t *value = mk_int(2);
    assign = mk_assign("x", value);
    add_stmt(body, mk_def(AST_VAR_DEF, "x", NULL, mk_double(1.5)));
    add_stmt(body, assign);
    CHECK(semantic_run(prog) == ERR_OK, "var x = 1.5; x = 2 -> OK (Int -> Double)");
    CHECK(assign->assign.target->data_type == &ast_type_double, "cil prirazeni ma typ Double");
    CHECK(value->data_type == &ast_type_int, "prirazovana hodnota zustava Int");
    ast_node_free(prog);

    ast_node_t *s1[] = {mk_def(AST_VAR_DEF, "x", NULL, mk_int(1)), mk_assign("x", mk_double(2.5))};
    CHECK(run_in_main(s1, COUNT(s1)) == ERR_SEMANTIC_TYPE, "var x = 1; x = 2.5 -> chyba 6");

    ast_node_t *s2[] = {mk_def(AST_VAR_DEF, "x", NULL, mk_int(1)), mk_assign("x", mk_str("a"))};
    CHECK(run_in_main(s2, COUNT(s2)) == ERR_SEMANTIC_TYPE, "var x = 1; x = \"a\" -> chyba 6");

    ast_node_t *s3[] = {mk_def(AST_VAL_DEF, "x", NULL, mk_int(1)), mk_assign("x", mk_int(2))};
    CHECK(run_in_main(s3, COUNT(s3)) == ERR_SEMANTIC_READONLY, "val x = 1; x = 2 -> chyba 7");

    ast_node_t *s4[] = {mk_assign("main", mk_int(5))};
    CHECK(run_in_main(s4, COUNT(s4)) == ERR_SEMANTIC_READONLY,
          "prirazeni do funkce main -> chyba 7");

    ast_node_t *s5[] = {mk_assign("y", mk_int(5))};
    CHECK(run_in_main(s5, COUNT(s5)) == ERR_SEMANTIC_UNDEFINED,
          "prirazeni do nedefinovane y -> chyba 3");
}

/* ===================== Testy IFJ-49: návratové hodnoty ===================== */

/* --- Další pomocné konstruktory --- */

static ast_node_t *mk_unit(void)
{
    return ast_node_create(1, AST_UNIT_LIT);
}

/* Podmínka 1 < 2 (typ Boolean). */
static ast_node_t *mk_cond(void)
{
    return mk_binop(AST_OP_LT, mk_int(1), mk_int(2));
}

static ast_node_t *mk_return(ast_node_t *value)
{
    ast_node_t *n = ast_node_create(1, AST_RETURN);
    n->ret_node.value = value;
    return n;
}

/* Volání name(arg) s jedním seznamem argumentů; arg == NULL znamená name(). */
static ast_node_t *mk_call(const char *name, ast_node_t *arg)
{
    ast_node_t *n = ast_node_create(1, AST_CALL);
    n->call.called_expression = make_id(name);
    ast_node_t *list = ast_node_create(1, AST_ARGS_PARAMS_ARRAY);
    if (arg != NULL)
    {
        ast_node_array_add(&list->params_args_array.list_array, arg);
    }
    ast_node_array_add(&n->call.args_array, list);
    return n;
}

/* Blok s jediným příkazem. */
static ast_node_t *mk_block1(ast_node_t *stmt)
{
    ast_node_t *b = mk_block();
    add_stmt(b, stmt);
    return b;
}

static ast_node_t *mk_if(ast_node_t *cond, ast_node_t *then_block, ast_node_t *else_block)
{
    ast_node_t *n = ast_node_create(1, AST_IF);
    n->if_condition.condition = cond;
    n->if_condition.then_branch = then_block;
    n->if_condition.else_branch = else_block;
    return n;
}

static ast_node_t *mk_while(ast_node_t *cond, ast_node_t *body)
{
    ast_node_t *n = ast_node_create(1, AST_WHILE);
    n->while_loop.condition = cond;
    n->while_loop.body = body;
    return n;
}

/* Přidá funkci s jednořádkovým tělem; ret_type == NULL znamená neuvedený typ. */
static ast_node_t *mk_func_expr(ast_node_t *prog, const char *name, ast_node_t *ret_type,
                                ast_node_t *body_expr)
{
    ast_node_t *fn = ast_node_create(1, AST_FUNC_DEF);
    fn->func_def.func_name = make_id(name);
    fn->func_def.return_type = ret_type;
    ast_node_array_add(&fn->func_def.params_array, ast_node_create(1, AST_ARGS_PARAMS_ARRAY));
    fn->func_def.body = body_expr;
    ast_node_array_add(&prog->program.body, fn);
    return fn;
}

/* Spustí analýzu, uvolní strom a vrátí návratový kód. */
static int run_and_free(ast_node_t *prog)
{
    int rc = semantic_run(prog);
    ast_node_free(prog);
    return rc;
}

/* Program s funkcí `def f(): ret_type = { stmt }` (ret_type NULL = neuveden) a s @main. */
static int run_func_block(ast_node_t *ret_type, ast_node_t *stmt)
{
    ast_node_t *prog = ast_node_create(1, AST_PROGRAM);
    ast_node_t *body;
    ast_node_t *fn = mk_func(prog, "f", false, &body);
    fn->func_def.return_type = ret_type;
    add_stmt(body, stmt);
    add_main(prog);
    return run_and_free(prog);
}

/* Program s funkcí `def f(): ret_type = expr` (jednořádkové tělo) a s @main. */
static int run_func_expr(ast_node_t *ret_type, ast_node_t *expr)
{
    ast_node_t *prog = ast_node_create(1, AST_PROGRAM);
    mk_func_expr(prog, "f", ret_type, expr);
    add_main(prog);
    return run_and_free(prog);
}

/* --- Příkaz return (2.3, bod 1 a poslední odstavec) --- */

static void test_return(void)
{
    printf("--- Test: prikaz return ---\n");

    CHECK(run_func_block(NULL, mk_return(mk_int(5))) == ERR_SEMANTIC_TYPE,
          "return ve funkci bez uvedeneho typu -> chyba 6");
    CHECK(run_func_block(mk_type(AST_BUILTIN_UNIT, NULL), mk_return(NULL)) == ERR_OK,
          "return bez hodnoty ve funkci : Unit -> OK");
    CHECK(run_func_block(mk_type(AST_BUILTIN_INT, NULL), mk_return(NULL)) == ERR_SEMANTIC_TYPE,
          "return bez hodnoty ve funkci : Int -> chyba 6");
    CHECK(run_func_block(mk_type(AST_BUILTIN_UNIT, NULL), mk_return(mk_int(5))) == ERR_OK,
          "return 5 ve funkci : Unit -> OK (hodnota se zahodi)");
    CHECK(run_func_block(mk_type(AST_BUILTIN_DOUBLE, NULL), mk_return(mk_int(5))) == ERR_OK,
          "return 5 ve funkci : Double -> OK (Int -> Double)");
    CHECK(run_func_block(mk_type(AST_BUILTIN_INT, NULL), mk_return(mk_double(2.5))) ==
              ERR_SEMANTIC_TYPE,
          "return 2.5 ve funkci : Int -> chyba 6");
}

/* --- Výsledek těla funkce (2.3, bod 2) --- */

static void test_body_result(void)
{
    printf("--- Test: vysledek tela funkce ---\n");

    CHECK(run_func_expr(mk_type(AST_BUILTIN_INT, NULL), mk_int(5)) == ERR_OK,
          "def f(): Int = 5 -> OK");
    CHECK(run_func_expr(mk_type(AST_BUILTIN_DOUBLE, NULL), mk_int(5)) == ERR_OK,
          "def f(): Double = 5 -> OK (Int -> Double)");
    CHECK(run_func_expr(mk_type(AST_BUILTIN_INT, NULL), mk_str("a")) == ERR_SEMANTIC_TYPE,
          "def f(): Int = \"a\" -> chyba 6");
    CHECK(run_func_expr(NULL, mk_cond()) == ERR_OK,
          "def f() = 1 < 2 -> chyba 6 (Boolean nelze vratit)");
    CHECK(run_func_block(mk_type(AST_BUILTIN_INT, NULL), mk_expr_stmt(mk_int(5))) == ERR_OK,
          "blok konci vyrazem 5, typ Int -> OK");
    CHECK(run_func_block(mk_type(AST_BUILTIN_INT, NULL),
                         mk_def(AST_VAL_DEF, "x", NULL, mk_int(5))) == ERR_SEMANTIC_TYPE,
          "blok konci val (vysledek Unit), typ Int -> chyba 6");
    CHECK(run_func_block(mk_type(AST_BUILTIN_INT, NULL),
                         mk_while(mk_cond(), mk_block1(mk_expr_stmt(mk_unit())))) ==
              ERR_SEMANTIC_TYPE,
          "blok konci while (vysledek Unit), typ Int -> chyba 6");
    CHECK(run_func_block(mk_type(AST_BUILTIN_UNIT, NULL), mk_expr_stmt(mk_int(5))) == ERR_OK,
          "blok konci vyrazem 5, typ Unit -> OK (vysledek se zahodi)");

    /* Odvozený typ: @main def main(): Unit = { val x: String = f() }; def f() = 5 */
    ast_node_t *body;
    ast_node_t *prog = mk_prog_main(&body);
    add_stmt(body, mk_def(AST_VAL_DEF, "x", mk_type(AST_BUILTIN_STRING, NULL), mk_call("f", NULL)));
    mk_func_expr(prog, "f", NULL, mk_int(5));
    CHECK(run_and_free(prog) == ERR_SEMANTIC_TYPE,
          "def f() = 5 odvodi Int, val x: String = f() -> chyba 6");
}

/* --- if jako poslední příkaz (2.3, bod 3) --- */

static void test_if_last(void)
{
    printf("--- Test: if jako posledni prikaz tela ---\n");

    CHECK(run_func_block(mk_type(AST_BUILTIN_INT, NULL),
                         mk_if(mk_cond(), mk_block1(mk_return(mk_int(1))),
                               mk_block1(mk_return(mk_int(2))))) == ERR_OK,
          "typ Int, obe vetve return -> OK");
    CHECK(run_func_block(mk_type(AST_BUILTIN_INT, NULL),
                         mk_if(mk_cond(), mk_block1(mk_return(mk_int(1))),
                               mk_block1(mk_expr_stmt(mk_int(5))))) == ERR_SEMANTIC_TYPE,
          "typ Int, jen then vetev return -> chyba 6");
    CHECK(
        run_func_block(NULL, mk_if(mk_cond(), mk_block1(mk_expr_stmt(mk_call("print", mk_int(1)))),
                                   mk_block1(mk_expr_stmt(mk_call("print", mk_int(2)))))) == ERR_OK,
        "bez typu, obe vetve Unit -> OK (odvodi Unit)");
    CHECK(run_func_block(NULL, mk_if(mk_cond(), mk_block1(mk_expr_stmt(mk_int(5))),
                                     mk_block1(mk_expr_stmt(mk_int(6))))) == ERR_SEMANTIC_TYPE,
          "bez typu, obe vetve Int -> chyba 6 (if neni vyraz)");
    CHECK(run_func_block(mk_type(AST_BUILTIN_UNIT, NULL),
                         mk_if(mk_cond(), mk_block1(mk_expr_stmt(mk_int(5))),
                               mk_block1(mk_expr_stmt(mk_int(6))))) == ERR_OK,
          "typ Unit, vetve Int -> OK (vysledek se zahodi)");
}

/* --- @main s odvozeným typem (sekce 2) --- */

static void test_main_result(void)
{
    printf("--- Test: vysledek @main bez uvedeneho typu ---\n");

    /* @main def main() = { 5 } */
    ast_node_t *body;
    ast_node_t *prog = ast_node_create(1, AST_PROGRAM);
    mk_func(prog, "main", true, &body);
    add_stmt(body, mk_expr_stmt(mk_int(5)));
    CHECK(run_and_free(prog) == ERR_SEMANTIC_TYPE, "@main bez typu konci vyrazem Int -> chyba 6");

    /* @main def main() = { print(1) } */
    prog = ast_node_create(1, AST_PROGRAM);
    mk_func(prog, "main", true, &body);
    add_stmt(body, mk_expr_stmt(mk_call("print", mk_int(1))));
    CHECK(run_and_free(prog) == ERR_OK, "@main bez typu konci print (Unit) -> OK");
}

/* --- Pořadí analýzy a rekurze (2.3, poslední odstavce) --- */

static void test_call_order_and_recursion(void)
{
    printf("--- Test: volani pred definici a rekurze ---\n");

    /* @main def main(): Unit = { val x: Int = f() }; def f() = 5 */
    ast_node_t *body;
    ast_node_t *prog = mk_prog_main(&body);
    add_stmt(body, mk_def(AST_VAL_DEF, "x", mk_type(AST_BUILTIN_INT, NULL), mk_call("f", NULL)));
    mk_func_expr(prog, "f", NULL, mk_int(5));
    CHECK(run_and_free(prog) == ERR_OK, "volani f() pred jeji definici (f bez typu) -> OK");

    /* def f() = f() */
    CHECK(run_func_expr(NULL, mk_call("f", NULL)) == ERR_SEMANTIC_TYPE,
          "prima rekurze bez uvedeneho typu -> chyba 6");

    /* def f(): Int = f() */
    CHECK(run_func_expr(mk_type(AST_BUILTIN_INT, NULL), mk_call("f", NULL)) == ERR_OK,
          "prima rekurze s uvedenym typem -> OK");

    /* def a() = b(); def b() = a() */
    prog = ast_node_create(1, AST_PROGRAM);
    mk_func_expr(prog, "a", NULL, mk_call("b", NULL));
    mk_func_expr(prog, "b", NULL, mk_call("a", NULL));
    add_main(prog);
    CHECK(run_and_free(prog) == ERR_SEMANTIC_TYPE, "neprima rekurze, obe bez typu -> chyba 6");

    /* def a(): Int = b(); def b() = a()
     * Nase volba (otazka na foru): staci, kdyz typ ma aspon jedna funkce v kruhu. */
    prog = ast_node_create(1, AST_PROGRAM);
    mk_func_expr(prog, "a", mk_type(AST_BUILTIN_INT, NULL), mk_call("b", NULL));
    mk_func_expr(prog, "b", NULL, mk_call("a", NULL));
    add_main(prog);
    CHECK(run_and_free(prog) == ERR_OK, "neprima rekurze, a ma typ, b ne -> OK (nase volba)");
}

static ast_node_t *mk_bool(bool value)
{
    ast_node_t *n = ast_node_create(1, AST_BOOL_LIT);
    n->lit_bool.bool_value = value;
    return n;
}

static ast_node_t *mk_unop(ast_unop_t op, ast_node_t *operand)
{
    ast_node_t *n = ast_node_create(1, AST_UNOP);
    n->unop.unop_kind = op;
    n->unop.operand = operand;
    return n;
}

static void test_boolthen(void)
{
    printf("--- Test: BOOLTHEN (Boolean, readBoolean, else if, zkraceny if) ---\n");

    /* 1. val/var typu Boolean, operátory !, &&, ||, ==, !=, if flag, while !done */
    {
        ast_node_t *body;
        ast_node_t *prog = mk_prog_main(&body);

        ast_node_t *def_b = mk_def(AST_VAL_DEF, "b", NULL, mk_bool(true));
        ast_node_t *def_done = mk_def(AST_VAR_DEF, "done", mk_type(AST_BUILTIN_BOOLEAN, NULL),
                                      mk_binop(AST_OP_AND, make_id("b"), mk_bool(false)));
        ast_node_t *cmp_eq = mk_binop(AST_OP_EQ, make_id("b"), make_id("done"));
        ast_node_t *def_eq = mk_def(AST_VAL_DEF, "eq", NULL, cmp_eq);

        /* if b then { print(b) } */
        ast_node_t *if_short =
            mk_if(make_id("b"), mk_block1(mk_expr_stmt(mk_call("print", make_id("b")))), NULL);

        /* while !done do { done = true } */
        ast_node_t *wh = mk_while(mk_unop(AST_UOP_NOT, make_id("done")),
                                  mk_block1(mk_assign("done", mk_bool(true))));

        add_stmt(body, def_b);
        add_stmt(body, def_done);
        add_stmt(body, def_eq);
        add_stmt(body, if_short);
        add_stmt(body, wh);

        CHECK(semantic_run(prog) == ERR_OK,
              "val/var Boolean, &&, ==, !, if flag, while !done -> OK");
        CHECK(def_b->shared_def.variable_name->data_type == &ast_type_boolean,
              "val b = true odvodi Boolean");
        CHECK(def_eq->shared_def.variable_name->data_type == &ast_type_boolean,
              "val eq = (b == done) odvodi Boolean");
        ast_node_free(prog);
    }

    /* 2. print / toStr s Boolean a vestavěná funkce readBoolean() */
    {
        ast_node_t *body;
        ast_node_t *prog = mk_prog_main(&body);

        ast_node_t *rb = mk_call("readBoolean", NULL);
        ast_node_t *def_r = mk_def(AST_VAL_DEF, "r", NULL, rb);
        ast_node_t *ts = mk_call("toStr", make_id("r"));
        ast_node_t *pr = mk_call("print", mk_cond());

        add_stmt(body, def_r);
        add_stmt(body, mk_expr_stmt(ts));
        add_stmt(body, mk_expr_stmt(pr));

        CHECK(semantic_run(prog) == ERR_OK, "readBoolean(), toStr(r), print(1 < 2) -> OK");
        CHECK(rb->data_type == &ast_type_boolean, "readBoolean() ma data_type Boolean");
        CHECK(ts->data_type == &ast_type_string, "toStr(Boolean) ma data_type String");
        CHECK(pr->data_type == &ast_type_unit, "print(Boolean) ma data_type Unit");
        ast_node_free(prog);

        ast_node_t *s_err[] = {mk_expr_stmt(mk_call("readBoolean", mk_int(1)))};
        CHECK(run_in_main(s_err, COUNT(s_err)) == ERR_SEMANTIC_ARGUMENTS,
              "readBoolean(1) se spatnym poctem argumentu -> chyba 5");
    }

    /* 3. Boolean parametr a odvozená i explicitní návratová hodnota */
    {
        ast_node_t *body;
        ast_node_t *prog = mk_prog_main(&body);
        ast_node_t *call_neg = mk_call("neg", mk_call("isPos", mk_int(5)));
        ast_node_t *def_res =
            mk_def(AST_VAL_DEF, "res", mk_type(AST_BUILTIN_BOOLEAN, NULL), call_neg);
        add_stmt(body, def_res);

        ast_node_t *f_neg = mk_func_expr(prog, "neg", mk_type(AST_BUILTIN_BOOLEAN, NULL),
                                         mk_unop(AST_UOP_NOT, make_id("x")));
        add_param(f_neg, "x", AST_BUILTIN_BOOLEAN);

        ast_node_t *f_pos =
            mk_func_expr(prog, "isPos", NULL, mk_binop(AST_OP_GT, make_id("n"), mk_int(0)));
        add_param(f_pos, "n", AST_BUILTIN_INT);

        CHECK(semantic_run(prog) == ERR_OK,
              "Boolean parametr + odvozeny i explicitni navratovy typ -> OK");
        CHECK(call_neg->data_type == &ast_type_boolean, "neg(isPos(5)) ma data_type Boolean");
        ast_node_free(prog);
    }

    /* 4. Řetěz else if a zkrácený if v sem_body_result_type a sem_ends_with_return */
    {
        /* def f(): Int = { if c then return 1 else if c then return 2 else return 3 } -> OK */
        ast_node_t *chain_ok = mk_if(
            mk_cond(), mk_block1(mk_return(mk_int(1))),
            mk_if(mk_cond(), mk_block1(mk_return(mk_int(2))), mk_block1(mk_return(mk_int(3)))));
        CHECK(run_func_block(mk_type(AST_BUILTIN_INT, NULL), chain_ok) == ERR_OK,
              "else if retez: vsechny vetve konci return (: Int) -> OK");

        /* def f(): Int = { if c then return 1 else if c then return 2 } (chybí else) -> chyba 6 */
        ast_node_t *chain_no_else = mk_if(mk_cond(), mk_block1(mk_return(mk_int(1))),
                                          mk_if(mk_cond(), mk_block1(mk_return(mk_int(2))), NULL));
        CHECK(run_func_block(mk_type(AST_BUILTIN_INT, NULL), chain_no_else) == ERR_SEMANTIC_TYPE,
              "else if retez bez zaverecneho else (: Int) -> chyba 6");

        /* def f(): Int = { if c then return 1 } (zkrácený if) -> chyba 6 */
        ast_node_t *short_no_else = mk_if(mk_cond(), mk_block1(mk_return(mk_int(1))), NULL);
        CHECK(run_func_block(mk_type(AST_BUILTIN_INT, NULL), short_no_else) == ERR_SEMANTIC_TYPE,
              "zkraceny if bez else (: Int) -> chyba 6");

        /* def f() = { if c then print(1) else if c then print(2) } -> OK (odvodí Unit) */
        ast_node_t *chain_unit =
            mk_if(mk_cond(), mk_block1(mk_expr_stmt(mk_call("print", mk_int(1)))),
                  mk_if(mk_cond(), mk_block1(mk_expr_stmt(mk_call("print", mk_int(2)))), NULL));
        CHECK(run_func_block(NULL, chain_unit) == ERR_OK,
              "else if retez bez typu a bez else, vsechny vetve Unit -> OK");

        /* def f() = { if c then print(1) else if c then 5 } -> chyba 6 (5 není Unit) */
        ast_node_t *chain_bad =
            mk_if(mk_cond(), mk_block1(mk_expr_stmt(mk_call("print", mk_int(1)))),
                  mk_if(mk_cond(), mk_block1(mk_expr_stmt(mk_int(5))), NULL));
        CHECK(run_func_block(NULL, chain_bad) == ERR_SEMANTIC_TYPE,
              "else if retez bez typu, jedna vetev vraci Int -> chyba 6");
    }

    /* 5. Typové chyby (chyba 6) nad Boolean operátory */
    {
        ast_node_t *e1[] = {mk_expr_stmt(mk_binop(AST_OP_AND, mk_int(1), mk_bool(true)))};
        CHECK(run_in_main(e1, COUNT(e1)) == ERR_SEMANTIC_TYPE, "1 && true -> chyba 6");

        ast_node_t *e2[] = {mk_expr_stmt(mk_binop(AST_OP_OR, mk_bool(false), mk_int(0)))};
        CHECK(run_in_main(e2, COUNT(e2)) == ERR_SEMANTIC_TYPE, "false || 0 -> chyba 6");

        ast_node_t *e3[] = {mk_expr_stmt(mk_unop(AST_UOP_NOT, mk_int(5)))};
        CHECK(run_in_main(e3, COUNT(e3)) == ERR_SEMANTIC_TYPE, "!5 -> chyba 6");

        ast_node_t *e4[] = {mk_expr_stmt(mk_unop(AST_UOP_NOT, mk_str("ahoj")))};
        CHECK(run_in_main(e4, COUNT(e4)) == ERR_SEMANTIC_TYPE, "!\"ahoj\" -> chyba 6");

        ast_node_t *e5[] = {mk_expr_stmt(mk_binop(AST_OP_ADD, mk_bool(true), mk_int(1)))};
        CHECK(run_in_main(e5, COUNT(e5)) == ERR_SEMANTIC_TYPE, "true + 1 -> chyba 6");

        ast_node_t *e6[] = {mk_expr_stmt(mk_binop(AST_OP_LT, mk_bool(true), mk_bool(false)))};
        CHECK(run_in_main(e6, COUNT(e6)) == ERR_SEMANTIC_TYPE, "true < false -> chyba 6");
    }
}
/* ===================== Testy FUNEXP (5.1): funkce ve výrazech ===================== */

static void test_funexp(void)
{
    printf("--- Test: FUNEXP (funkce ve vyrazech a vnorena volani) ---\n");

    /* 1. f(g(1)), kde g nemá návratový typ a je definována až pod main */
    {
        ast_node_t *body;
        ast_node_t *prog = mk_prog_main(&body);
        ast_node_t *call_g = mk_call("g", mk_int(1));
        ast_node_t *call_f = mk_call("f", call_g);
        ast_node_t *def_x = mk_def(AST_VAL_DEF, "x", NULL, call_f);
        add_stmt(body, def_x);

        ast_node_t *f_fn = mk_func_expr(prog, "f", mk_type(AST_BUILTIN_DOUBLE, NULL),
                                        mk_binop(AST_OP_ADD, make_id("a"), mk_double(0.5)));
        add_param(f_fn, "a", AST_BUILTIN_DOUBLE);

        ast_node_t *g_fn =
            mk_func_expr(prog, "g", NULL, mk_binop(AST_OP_MUL, make_id("k"), mk_int(2)));
        add_param(g_fn, "k", AST_BUILTIN_INT);

        CHECK(semantic_run(prog) == ERR_OK, "f(g(1)) s g bez anotace (Int -> Double) -> OK");
        CHECK(call_g->data_type == &ast_type_int, "vnitrni volani g(1) ma data_type Int");
        CHECK(call_f->data_type == &ast_type_double, "vnejsi volani f(g(1)) ma data_type Double");
        CHECK(def_x->shared_def.variable_name->data_type == &ast_type_double,
              "val x = f(g(1)) odvodi typ Double");
        ast_node_free(prog);
    }

    /* 2. Odvozený návratový typ volané funkce uvnitř výrazu: val x = 1 + g() */
    {
        ast_node_t *body;
        ast_node_t *prog = mk_prog_main(&body);
        ast_node_t *expr = mk_binop(AST_OP_ADD, mk_int(1), mk_call("g", NULL));
        ast_node_t *def_x = mk_def(AST_VAL_DEF, "x", NULL, expr);
        add_stmt(body, def_x);
        mk_func_expr(prog, "g", NULL, mk_double(2.5));

        CHECK(semantic_run(prog) == ERR_OK, "val x = 1 + g() (g bez anotace, vraci Double) -> OK");
        CHECK(expr->data_type == &ast_type_double, "vyraz 1 + g() ma data_type Double");
        CHECK(def_x->shared_def.variable_name->data_type == &ast_type_double,
              "promenna x ma data_type Double");
        ast_node_free(prog);
    }

    /* 3. print / toStr s výrazem a vnořeným voláním jako argumentem */
    {
        ast_node_t *body;
        ast_node_t *prog = mk_prog_main(&body);
        /* print(toStr(1 + strLength("abcd"))) */
        ast_node_t *inner_expr =
            mk_binop(AST_OP_ADD, mk_int(1), mk_call("strLength", mk_str("abcd")));
        ast_node_t *call_tostr = mk_call("toStr", inner_expr);
        ast_node_t *call_print = mk_call("print", call_tostr);
        add_stmt(body, mk_expr_stmt(call_print));

        CHECK(semantic_run(prog) == ERR_OK, "print(toStr(1 + strLength(\"abcd\"))) -> OK");
        CHECK(inner_expr->data_type == &ast_type_int, "1 + strLength(\"abcd\") ma typ Int");
        CHECK(call_tostr->data_type == &ast_type_string, "toStr(...) ma typ String");
        CHECK(call_print->data_type == &ast_type_unit, "print(...) ma typ Unit");
        ast_node_free(prog);
    }
    {
        ast_node_t *s1[] = {mk_expr_stmt(mk_call("print", mk_cond()))};
        CHECK(run_in_main(s1, COUNT(s1)) == ERR_SEMANTIC_ARGUMENTS,
              "print(1 < 2) (Boolean vyraz) -> chyba 5");

        ast_node_t *s2[] = {mk_expr_stmt(mk_call("toStr", mk_cond()))};
        CHECK(run_in_main(s2, COUNT(s2)) == ERR_SEMANTIC_ARGUMENTS,
              "toStr(1 < 2) (Boolean vyraz) -> chyba 5");
    }

    /* 4. Špatný typ výrazu v argumentu -> 5, špatný typ výsledku volání v operaci -> 6 */
    {
        /* strLength(1 + 2) -> chyba 5 */
        ast_node_t *s1[] = {
            mk_expr_stmt(mk_call("strLength", mk_binop(AST_OP_ADD, mk_int(1), mk_int(2))))};
        CHECK(run_in_main(s1, COUNT(s1)) == ERR_SEMANTIC_ARGUMENTS,
              "strLength(1 + 2) (spatny typ vyrazu v argumentu) -> chyba 5");

        /* f(g()), kde g() = "ahoj" (bez anotace) a f(a: Int) -> chyba 5 */
        ast_node_t *body;
        ast_node_t *prog = mk_prog_main(&body);
        add_stmt(body, mk_expr_stmt(mk_call("f", mk_call("g", NULL))));
        ast_node_t *f_fn = mk_func_expr(prog, "f", mk_type(AST_BUILTIN_INT, NULL), make_id("a"));
        add_param(f_fn, "a", AST_BUILTIN_INT);
        mk_func_expr(prog, "g", NULL, mk_str("ahoj"));
        CHECK(run_and_free(prog) == ERR_SEMANTIC_ARGUMENTS,
              "f(g()) s vnorene odvozenym String pro Int parametr -> chyba 5");

        /* 1 + toStr(5) -> chyba 6 */
        ast_node_t *s2[] = {
            mk_expr_stmt(mk_binop(AST_OP_ADD, mk_int(1), mk_call("toStr", mk_int(5))))};
        CHECK(run_in_main(s2, COUNT(s2)) == ERR_SEMANTIC_TYPE,
              "1 + toStr(5) (spatny typ vysledku volani v operaci) -> chyba 6");

        /* print(1) + 2 -> chyba 6 */
        ast_node_t *s3[] = {
            mk_expr_stmt(mk_binop(AST_OP_ADD, mk_call("print", mk_int(1)), mk_int(2)))};
        CHECK(run_in_main(s3, COUNT(s3)) == ERR_SEMANTIC_TYPE,
              "print(1) + 2 (Unit v aritmeticke operaci) -> chyba 6");

        /* val x = 1 + g(), kde g() = "ahoj" (bez anotace) -> chyba 6 */
        prog = mk_prog_main(&body);
        add_stmt(body, mk_def(AST_VAL_DEF, "x", NULL,
                              mk_binop(AST_OP_ADD, mk_int(1), mk_call("g", NULL))));
        mk_func_expr(prog, "g", NULL, mk_str("ahoj"));
        CHECK(run_and_free(prog) == ERR_SEMANTIC_TYPE,
              "1 + g() s g bez anotace vracejici String -> chyba 6");
    }

    /* 5. Rekurze bez návratového typu přes volání ve výrazu i v argumentu -> 6 */
    {
        /* def f(n: Int) = 1 + f(n - 1) */
        ast_node_t *prog = ast_node_create(1, AST_PROGRAM);
        ast_node_t *f_fn =
            mk_func_expr(prog, "f", NULL,
                         mk_binop(AST_OP_ADD, mk_int(1),
                                  mk_call("f", mk_binop(AST_OP_SUB, make_id("n"), mk_int(1)))));
        add_param(f_fn, "n", AST_BUILTIN_INT);
        add_main(prog);
        CHECK(run_and_free(prog) == ERR_SEMANTIC_TYPE,
              "rekurze bez anotace ve vyrazu (1 + f(n - 1)) -> chyba 6");

        /* def f(n: Int) = print(f(n - 1)) */
        prog = ast_node_create(1, AST_PROGRAM);
        f_fn = mk_func_expr(
            prog, "f", NULL,
            mk_call("print", mk_call("f", mk_binop(AST_OP_SUB, make_id("n"), mk_int(1)))));
        add_param(f_fn, "n", AST_BUILTIN_INT);
        add_main(prog);
        CHECK(run_and_free(prog) == ERR_SEMANTIC_TYPE,
              "rekurze bez anotace v argumentu (print(f(n - 1))) -> chyba 6");
    }
}

/* --- Hlavní spouštěcí funkce --- */

int main(void)
{
    printf("=== Testovani kostry semantic_run a pruchodu AST ===\n");

    /* 1. Test ošetření neplatného vstupu */
    CHECK(semantic_run(NULL) == ERR_INTERNAL, "semantic_run(NULL) vrati ERR_INTERNAL");

    /* 2. Spuštění okrajových testů na chyby */
    test_param_shadowing();
    test_unop_type_error();
    test_binop_type_error();
    test_if_condition_error();
    test_while_condition_error();
    test_id_undefined_error();
    test_call_undefined_error();
    test_val_inferred_type();
    test_val_declared_double_from_int();
    test_def_errors();
    test_shadowing_and_siblings();
    test_params();
    test_assign();
    test_return();
    test_body_result();
    test_if_last();
    test_main_result();
    test_call_order_and_recursion();
    test_boolthen();
    test_funexp();

    /* 3. Sestavení komplexního AST se všemi druhy uzlů základního zadání */
    printf("--- Test: Zakladni pruchod stromem a data_type ---\n");
    ast_node_t *prog = ast_node_create(1, AST_PROGRAM);

    ast_node_t *fn_inline = ast_node_create(2, AST_FUNC_DEF);
    fn_inline->func_def.func_name = make_id("inlineFunc");
    ast_node_t *dbl_lit = ast_node_create(2, AST_DOUBLE_LIT);
    dbl_lit->lit_double.double_num = 3.14;
    fn_inline->func_def.body = dbl_lit;
    ast_node_array_add(&prog->program.body, fn_inline);

    ast_node_t *fn_main = ast_node_create(4, AST_FUNC_DEF);
    fn_main->func_def.is_main = true;
    fn_main->func_def.return_type = mk_type(AST_BUILTIN_UNIT, NULL);
    fn_main->func_def.func_name = make_id("run");

    ast_node_t *main_block = ast_node_create(5, AST_BLOCK);
    fn_main->func_def.body = main_block;

    ast_node_t *val_def = ast_node_create(5, AST_VAL_DEF);
    val_def->shared_def.variable_name = make_id("a");
    ast_node_t *binop = ast_node_create(5, AST_BINOP);
    binop->binop.binop_operator = AST_OP_ADD;
    ast_node_t *int_10 = ast_node_create(5, AST_INT_LIT);
    int_10->lit_int.int_num = 10;
    ast_node_t *unop = ast_node_create(5, AST_UNOP);
    unop->unop.unop_kind = AST_UOP_NEG;
    ast_node_t *int_5 = ast_node_create(5, AST_INT_LIT);
    int_5->lit_int.int_num = 5;
    unop->unop.operand = int_5;
    binop->binop.left_operand = int_10;
    binop->binop.right_operand = unop;
    val_def->shared_def.value = binop;
    ast_node_array_add(&main_block->block.statements, val_def);

    ast_node_t *var_def = ast_node_create(6, AST_VAR_DEF);
    var_def->shared_def.variable_name = make_id("s");
    ast_node_t *str_1 = ast_node_create(6, AST_STR_LIT);
    str_1->lit_string.string_value = dup_str("ahoj");
    var_def->shared_def.value = str_1;
    ast_node_array_add(&main_block->block.statements, var_def);

    ast_node_t *assign = ast_node_create(7, AST_ASSIGN);
    assign->assign.target = make_id("s");
    ast_node_t *str_2 = ast_node_create(7, AST_STR_LIT);
    str_2->lit_string.string_value = dup_str("svete");
    assign->assign.value = str_2;
    ast_node_array_add(&main_block->block.statements, assign);

    ast_node_t *if_node = ast_node_create(8, AST_IF);
    ast_node_t *bool_cond = ast_node_create(8, AST_BOOL_LIT);
    bool_cond->lit_bool.bool_value = true;
    if_node->if_condition.condition = bool_cond;

    ast_node_t *then_block = ast_node_create(9, AST_BLOCK);
    ast_node_t *call_stmt = ast_node_create(9, AST_EXPR_STMT);
    ast_node_t *call_node = ast_node_create(9, AST_CALL);
    call_node->call.called_expression = make_id("print");
    ast_node_t *args_arr = ast_node_create(9, AST_ARGS_PARAMS_ARRAY);
    ast_node_t *arg_int = ast_node_create(9, AST_INT_LIT);
    arg_int->lit_int.int_num = 42;
    ast_node_array_add(&args_arr->params_args_array.list_array, arg_int);
    ast_node_array_add(&call_node->call.args_array, args_arr);
    call_stmt->expr_stmt.expression = call_node;
    ast_node_array_add(&then_block->block.statements, call_stmt);
    if_node->if_condition.then_branch = then_block;

    ast_node_t *else_block = ast_node_create(11, AST_BLOCK);
    ast_node_t *while_node = ast_node_create(11, AST_WHILE);
    ast_node_t *while_cond = ast_node_create(11, AST_BOOL_LIT);
    while_node->while_loop.condition = while_cond;
    ast_node_t *while_body = ast_node_create(12, AST_BLOCK);
    ast_node_t *ret_node = ast_node_create(12, AST_RETURN);
    ast_node_t *unit_lit = ast_node_create(12, AST_UNIT_LIT);
    ret_node->ret_node.value = unit_lit;
    ast_node_array_add(&while_body->block.statements, ret_node);
    while_node->while_loop.body = while_body;
    ast_node_array_add(&else_block->block.statements, while_node);
    if_node->if_condition.else_branch = else_block;

    ast_node_array_add(&main_block->block.statements, if_node);
    ast_node_array_add(&prog->program.body, fn_main);

    /* 3. Spuštění sémantického průchodu */
    int rc = semantic_run(prog);
    CHECK(rc == ERR_OK, "semantic_run nad komplexnim stromem skoncil s ERR_OK");

    /* 4. Ověření, že průchod skutečně navštívil vnořené uzly a nastavil data_type */
    CHECK(dbl_lit->data_type == &ast_type_double, "Jednoradkove telo ma nastaveny ast_type_double");
    CHECK(int_10->data_type == &ast_type_int, "Levy operand v BINOP ma ast_type_int");
    CHECK(int_5->data_type == &ast_type_int, "Operand uvnitr UNOP ma ast_type_int");
    CHECK(str_1->data_type == &ast_type_string, "Inicializator ve VAR_DEF ma ast_type_string");
    CHECK(str_2->data_type == &ast_type_string, "Prava strana ASSIGN ma ast_type_string");
    CHECK(bool_cond->data_type == &ast_type_boolean, "Podminka IF ma ast_type_boolean");
    CHECK(arg_int->data_type == &ast_type_int, "Argument uvnitr AST_CALL ma ast_type_int");
    CHECK(unit_lit->data_type == &ast_type_unit, "Hodnota RETURN uvnitr WHILE ma ast_type_unit");

    /* 5. Úklid celého stromu */
    ast_node_free(prog);

    printf("====================================================\n");
    if (failed == 0)
    {
        printf("Vsechny kontroly pruchodu AST prosly bez chyby!\n");
        return EXIT_SUCCESS;
    }
    return EXIT_FAILURE;
}