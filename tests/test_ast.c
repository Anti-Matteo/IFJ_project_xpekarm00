/**
 * @file test_ast.c
 * @brief Jednotkové testy modulu AST (ast.c / ast.h)
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Matouš Pekař [xpekarm00] (test vygenerován AI)
 *
 * Překlad a spuštění (z kořene repozitáře):
 *   gcc -std=c11 -Wall -Wextra -g -Isrc tests/test_ast.c src/ast.c \
 *       -o tests/test_ast
 *   valgrind --leak-check=full --error-exitcode=1 ./tests/test_ast
 *
 * Program vrací 0, pokud všechny kontroly prošly, jinak 1.
 * Úniky paměti a chybné uvolnění hlídá Valgrind.
 */

#include "ast.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Mini testovací rámec                                                 */
/* ------------------------------------------------------------------ */

static int checks_total = 0;
static int checks_failed = 0;

/** Ověří podmínku; při selhání vypíše místo a popis, ale pokračuje dál. */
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

/* ------------------------------------------------------------------ */
/* Pomocné funkce pro stavbu stromu (simulují parser)                   */
/* ------------------------------------------------------------------ */

/** Ukončí test, pokud selže alokace (v testu nemá smysl pokračovat). */
static void *require(void *ptr)
{
    if (ptr == NULL)
    {
        fprintf(stderr, "Selhala alokace, test nelze dokončit.\n");
        exit(99);
    }
    return ptr;
}

/** Alokovaná kopie řetězce (strdup není součástí C11). */
static char *copy_str(const char *s)
{
    size_t len = strlen(s) + 1;
    char *copy = require(malloc(len));
    memcpy(copy, s, len);
    return copy;
}

static ast_node_t *new_node(ast_kind_t kind)
{
    return require(ast_node_create(1, 1, kind));
}

/** Přidá uzel do pole; selhání přidání je v testu fatální. */
static void push(ast_node_array_t *arr, ast_node_t *node)
{
    if (!ast_node_array_add(arr, node))
    {
        fprintf(stderr, "Selhalo ast_node_array_add, test nelze dokončit.\n");
        exit(99);
    }
}

static ast_node_t *mk_id(const char *name)
{
    ast_node_t *n = new_node(AST_ID);
    n->id.name = copy_str(name);
    return n;
}

static ast_node_t *mk_int(int64_t value)
{
    ast_node_t *n = new_node(AST_INT_LIT);
    n->lit_int.int_num = value;
    return n;
}

static ast_node_t *mk_str(const char *value)
{
    ast_node_t *n = new_node(AST_STR_LIT);
    n->lit_string.string_value = copy_str(value);
    return n;
}

/** Vlastní typový uzel, jak ho staví parser z textu ve zdrojáku. */
static ast_node_t *mk_type(ast_builtin_t builtin)
{
    ast_node_t *n = new_node(AST_TYPE_NAMED);
    n->type_named.builtin = builtin;
    return n;
}

static ast_node_t *mk_binop(ast_binop_t op, ast_node_t *l, ast_node_t *r)
{
    ast_node_t *n = new_node(AST_BINOP);
    n->binop.binop_operator = op;
    n->binop.left_operand = l;
    n->binop.right_operand = r;
    return n;
}

static ast_node_t *mk_def(ast_kind_t kind, const char *name, ast_node_t *type, ast_node_t *value)
{
    ast_node_t *n = new_node(kind);
    n->shared_def.variable_name = mk_id(name);
    n->shared_def.declared_type = type;
    n->shared_def.value = value;
    return n;
}

static ast_node_t *mk_assign(const char *target, ast_node_t *value)
{
    ast_node_t *n = new_node(AST_ASSIGN);
    n->assign.target = mk_id(target);
    n->assign.value = value;
    return n;
}

static ast_node_t *mk_expr_stmt(ast_node_t *expr)
{
    ast_node_t *n = new_node(AST_EXPR_STMT);
    n->expr_stmt.expression = expr;
    return n;
}

/** Volání s jedním seznamem argumentů: name(arg) nebo name() pro arg NULL. */
static ast_node_t *mk_call1(const char *name, ast_node_t *arg)
{
    ast_node_t *n = new_node(AST_CALL);
    n->call.called_expression = mk_id(name);
    ast_node_t *list = new_node(AST_ARGS_PARAMS_ARRAY);
    if (arg != NULL)
        push(&list->params_args_array.list_array, arg);
    push(&n->call.args_array, list);
    return n;
}

/* ------------------------------------------------------------------ */
/* Testy dynamického pole                                               */
/* ------------------------------------------------------------------ */

static void test_array_init(void)
{
    ast_node_array_t arr;
    /* naplníme "smetím", init ho musí přepsat */
    memset(&arr, 0xAB, sizeof(arr));
    ast_node_array_init(&arr);
    CHECK(arr.capacity == 0, "init: capacity == 0");
    CHECK(arr.node_count == 0, "init: node_count == 0");
    CHECK(arr.data_items == NULL, "init: data_items == NULL");
}

static void test_array_add_and_growth(void)
{
    ast_node_array_t arr;
    ast_node_array_init(&arr);

    ast_node_t *added[20];
    for (int i = 0; i < 20; i++)
    {
        added[i] = mk_int(i);
        push(&arr, added[i]);

        CHECK(arr.node_count == (size_t)(i + 1), "add: node_count roste o 1");
        CHECK(arr.capacity >= arr.node_count, "add: capacity >= node_count");
        if (i == 0)
            CHECK(arr.capacity == 8, "add: první přidání alokuje kapacitu 8");
        if (i == 8)
            CHECK(arr.capacity == 16, "add: 9. prvek zdvojnásobí kapacitu na 16");
        if (i == 16)
            CHECK(arr.capacity == 32, "add: 17. prvek zdvojnásobí kapacitu na 32");
    }

    int order_ok = 1;
    for (int i = 0; i < 20; i++)
    {
        if (arr.data_items[i] != added[i] || arr.data_items[i]->lit_int.int_num != i)
            order_ok = 0;
    }
    CHECK(order_ok, "add: prvky jsou v poli ve stejném pořadí, jak byly přidány");

    ast_node_array_free(&arr);
    CHECK(arr.capacity == 0 && arr.node_count == 0 && arr.data_items == NULL,
          "array_free: pole je po uvolnění v prázdném stavu");
}

static void test_array_free_empty(void)
{
    ast_node_array_t arr;
    ast_node_array_init(&arr);
    ast_node_array_free(&arr); /* nesmí spadnout ani nic uvolnit */
    CHECK(arr.data_items == NULL, "array_free: prázdné pole zůstane prázdné");
}

/* ------------------------------------------------------------------ */
/* Testy uzlů                                                           */
/* ------------------------------------------------------------------ */

static void test_node_create(void)
{
    ast_node_t *n = require(ast_node_create(12, 34, AST_IF));
    CHECK(n->kind == AST_IF, "create: kind je nastavený");
    CHECK(n->row == 12, "create: row je nastavený");
    CHECK(n->column == 34, "create: column je nastavený");
    CHECK(n->data_type == NULL, "create: data_type je NULL");
    CHECK(n->if_condition.condition == NULL && n->if_condition.then_branch == NULL &&
              n->if_condition.else_branch == NULL,
          "create: potomci jsou NULL");
    ast_node_free(n);

    ast_node_t *b = require(ast_node_create(1, 1, AST_BLOCK));
    CHECK(b->block.statements.capacity == 0 && b->block.statements.node_count == 0 &&
              b->block.statements.data_items == NULL,
          "create: pole ve větvi je prázdné (stav po init)");
    ast_node_free(b);
}

static void test_node_free_null(void)
{
    ast_node_free(NULL); /* nesmí spadnout */
    CHECK(1, "free: NULL je bezpečný");
}

static void test_builtin_globals(void)
{
    CHECK(ast_type_int.kind == AST_TYPE_NAMED && ast_type_int.type_named.builtin == AST_BUILTIN_INT,
          "globály: ast_type_int");
    CHECK(ast_type_double.type_named.builtin == AST_BUILTIN_DOUBLE, "globály: ast_type_double");
    CHECK(ast_type_string.type_named.builtin == AST_BUILTIN_STRING, "globály: ast_type_string");
    CHECK(ast_type_boolean.type_named.builtin == AST_BUILTIN_BOOLEAN, "globály: ast_type_boolean");
    CHECK(ast_type_unit.type_named.builtin == AST_BUILTIN_UNIT, "globály: ast_type_unit");
    CHECK(ast_type_int.type_named.name == NULL, "globály: vestavěný typ nemá jméno");
}

/**
 * data_type je vypůjčený ukazatel. Test simuluje sémantiku, která do něj
 * zapíše sdílený globální typ. Pokud by ast_node_free zkusil data_type
 * uvolnit, program spadne (free na neheapovou paměť) nebo to ohlásí Valgrind.
 */
static void test_data_type_is_borrowed(void)
{
    ast_node_t *l = mk_int(1);
    ast_node_t *r = mk_int(2);
    ast_node_t *sum = mk_binop(AST_OP_ADD, l, r);
    l->data_type = &ast_type_int;
    r->data_type = &ast_type_int;
    sum->data_type = &ast_type_int;
    ast_node_free(sum);
    CHECK(ast_type_int.kind == AST_TYPE_NAMED,
          "data_type: globální typ zůstal po uvolnění stromu netknutý");
}

/** Nepovinné části (NULL) se musí uvolnit bez pádu. */
static void test_optional_children(void)
{
    ast_node_t *ret = new_node(AST_RETURN); /* return bez hodnoty */
    ast_node_free(ret);

    ast_node_t *iff = new_node(AST_IF); /* if bez else (BOOLTHEN) */
    iff->if_condition.condition = mk_binop(AST_OP_LT, mk_id("x"), mk_int(0));
    iff->if_condition.then_branch = new_node(AST_BLOCK);
    push(&iff->if_condition.then_branch->block.statements,
         mk_expr_stmt(mk_call1("print", mk_str("negative"))));
    ast_node_free(iff);

    ast_node_t *def = mk_def(AST_VAL_DEF, "a", NULL, mk_int(5)); /* bez typu */
    ast_node_free(def);

    ast_node_t *unop = new_node(AST_UNOP);
    unop->unop.unop_kind = AST_UOP_NEG;
    unop->unop.operand = mk_id("x");
    ast_node_free(unop);

    CHECK(1, "nepovinné části: uvolnění proběhlo bez pádu");
}

/* ------------------------------------------------------------------ */
/* Celý program ze spec, sekce 2 (factorial + runFoo)                   */
/* ------------------------------------------------------------------ */

static ast_node_t *build_factorial(void)
{
    ast_node_t *f = new_node(AST_FUNC_DEF);
    f->func_def.func_name = mk_id("factorial");
    f->func_def.return_type = mk_type(AST_BUILTIN_INT);

    /* (n: Int) - jeden seznam s jedním parametrem */
    ast_node_t *params = new_node(AST_ARGS_PARAMS_ARRAY);
    ast_node_t *p = new_node(AST_PARAM);
    p->param.variable_name = mk_id("n");
    p->param.declared_type = mk_type(AST_BUILTIN_INT);
    push(&params->params_args_array.list_array, p);
    push(&f->func_def.params_array, params);

    ast_node_t *body = new_node(AST_BLOCK);
    ast_node_array_t *stmts = &body->block.statements;

    push(stmts, mk_def(AST_VAR_DEF, "result", NULL, mk_int(1)));
    push(stmts, mk_def(AST_VAR_DEF, "i", mk_type(AST_BUILTIN_INT), mk_id("n")));

    ast_node_t *loop = new_node(AST_WHILE);
    loop->while_loop.condition = mk_binop(AST_OP_GT, mk_id("i"), mk_int(1));
    ast_node_t *loop_body = new_node(AST_BLOCK);
    push(&loop_body->block.statements,
         mk_assign("result", mk_binop(AST_OP_MUL, mk_id("result"), mk_id("i"))));
    push(&loop_body->block.statements, mk_assign("i", mk_binop(AST_OP_SUB, mk_id("i"), mk_int(1))));
    loop->while_loop.body = loop_body;
    push(stmts, loop);

    push(stmts, mk_expr_stmt(mk_id("result")));

    f->func_def.body = body;
    return f;
}

static ast_node_t *build_run_foo(void)
{
    ast_node_t *f = new_node(AST_FUNC_DEF);
    f->func_def.func_name = mk_id("runFoo");
    f->func_def.return_type = mk_type(AST_BUILTIN_UNIT);
    f->func_def.is_main = true;

    /* () - jeden prázdný seznam parametrů */
    push(&f->func_def.params_array, new_node(AST_ARGS_PARAMS_ARRAY));

    ast_node_t *body = new_node(AST_BLOCK);
    ast_node_array_t *stmts = &body->block.statements;
    push(stmts, mk_def(AST_VAL_DEF, "n", NULL, mk_call1("readInt", NULL)));
    push(stmts, mk_def(AST_VAL_DEF, "result", NULL, mk_call1("factorial", mk_id("n"))));
    push(stmts, mk_expr_stmt(mk_call1("print", mk_id("result"))));
    push(stmts, mk_expr_stmt(mk_call1("print", mk_str("\n"))));

    f->func_def.body = body;
    return f;
}

static void test_full_program(void)
{
    ast_node_t *program = new_node(AST_PROGRAM);
    push(&program->program.body, build_factorial());
    push(&program->program.body, build_run_foo());

    CHECK(program->program.body.node_count == 2, "program: dvě definice funkcí");

    ast_node_t *fact = program->program.body.data_items[0];
    CHECK(fact->kind == AST_FUNC_DEF, "program: první definice je funkce");
    CHECK(strcmp(fact->func_def.func_name->id.name, "factorial") == 0, "factorial: jméno funkce");
    CHECK(fact->func_def.params_array.node_count == 1, "factorial: jeden seznam parametrů");
    CHECK(fact->func_def.params_array.data_items[0]->params_args_array.list_array.node_count == 1,
          "factorial: seznam má jeden parametr");

    ast_node_array_t *fstmts = &fact->func_def.body->block.statements;
    CHECK(fstmts->node_count == 4, "factorial: tělo má 4 příkazy");
    CHECK(fstmts->data_items[0]->kind == AST_VAR_DEF &&
              fstmts->data_items[0]->shared_def.declared_type == NULL,
          "factorial: var result bez uvedeného typu");
    CHECK(fstmts->data_items[2]->kind == AST_WHILE, "factorial: třetí je while");
    CHECK(fstmts->data_items[fstmts->node_count - 1]->kind == AST_EXPR_STMT,
          "factorial: poslední příkaz je výraz (návratová hodnota, spec 2.3)");

    ast_node_t *run = program->program.body.data_items[1];
    CHECK(run->func_def.is_main, "runFoo: je označena @main");
    CHECK(run->func_def.params_array.node_count == 1 &&
              run->func_def.params_array.data_items[0]->params_args_array.list_array.node_count ==
                  0,
          "runFoo: jeden prázdný seznam parametrů");

    ast_node_free(program); /* Valgrind: nesmí nic uniknout */
}

/* ------------------------------------------------------------------ */

int main(void)
{
    test_array_init();
    test_array_add_and_growth();
    test_array_free_empty();
    test_node_create();
    test_node_free_null();
    test_builtin_globals();
    test_data_type_is_borrowed();
    test_optional_children();
    test_full_program();

    printf("AST testy: %d/%d kontrol prošlo\n", checks_total - checks_failed, checks_total);
    return checks_failed == 0 ? 0 : 1;
}