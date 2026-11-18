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