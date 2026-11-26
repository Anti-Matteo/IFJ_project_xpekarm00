/**
 * @file test_expr_internal.c
 * @brief Test statických funkcí parseru výrazů: zásobník a reduce.
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Maňásek [xmanass00]
 */

#include "../src/expr.c"
#include <stdio.h>

/* --- Pomocné funkce --- */

/** @brief Vytvoří list AST s číslem (test spadne při selhání alokace). */
static ast_node_t *new_leaf(int value)
{
    ast_node_t *node = ast_node_create(value, AST_INT_LIT);
    assert(node != NULL);
    node->lit_int.int_num = value;
    return node;
}

/** @brief Vytvoří zásobník (test spadne při selhání alokace). */
static expr_stack_t new_stack(void)
{
    expr_stack_t st;
    bool ok = stack_init(&st);
    assert(ok);
    return st;
}

/** @brief Uloží položku na zásobník (test spadne při selhání alokace). */
static void push(expr_stack_t *st, stack_item_t item)
{
    bool ok = stack_push(st, item);
    assert(ok);
}

/** @brief Položka neterminálu s daným uzlem. */
static stack_item_t node_item(ast_node_t *node)
{
    return (stack_item_t){.kind = ITEM_NODE, .node = node};
}

/** @brief Položka neterminálu s listem `value`, řádek se rovná hodnotě. */
static stack_item_t leaf_item(int value)
{
    stack_item_t item = node_item(new_leaf(value));
    item.row = value;
    return item;
}

/** @brief Položka terminálu bez uzlu (operátor nebo závorka). */
static stack_item_t term_item(prec_sym_t sym, token_type tok, int row)
{
    return (stack_item_t){.kind = ITEM_TERM, .sym = sym, .tok = tok, .row = row};
}

/** @brief Položka se značkou začátku handle. */
static stack_item_t mark_item(void)
{
    return (stack_item_t){.kind = ITEM_MARK};
}

/* --- Zásobník --- */

/** @brief Po init leží na dně `$` a free je bezpečný i opakovaně. */
static void test_stack_init_free(void)
{
    expr_stack_t st = new_stack();
    assert(st.len == 1);
    assert(st.cap == EXPR_STACK_INITIAL_CAPACITY);
    assert(st.items[0].kind == ITEM_TERM);
    assert(st.items[0].sym == PS_END);
    assert(st.items[0].node == NULL);

    stack_free(&st);
    assert(st.items == NULL);
    assert(st.len == 0 && st.cap == 0);
    stack_free(&st);
}

/** @brief push přes hranici kapacity a pop v opačném pořadí. */
static void test_stack_push_pop(void)
{
    expr_stack_t st = new_stack();
    int count = EXPR_STACK_INITIAL_CAPACITY + 1;

    for (int i = 1; i <= count; i++)
    {
        push(&st, leaf_item(i));
    }
    assert(st.cap == 2 * EXPR_STACK_INITIAL_CAPACITY);

    for (int i = count; i >= 1; i--)
    {
        stack_item_t top = stack_pop(&st);
        assert(top.row == i);
        assert(top.node->lit_int.int_num == i);
        ast_node_free(top.node);
    }
    assert(st.len == 1);

    stack_free(&st);
}

/** @brief Značka nad samotným `$`. */
static void test_insert_mark_above_bottom(void)
{
    expr_stack_t st = new_stack();

    bool ok = stack_insert_mark(&st, 0);
    assert(ok);
    assert(st.len == 2);
    assert(st.items[0].sym == PS_END);
    assert(st.items[1].kind == ITEM_MARK);
    assert(st.items[1].node == NULL);

    stack_free(&st);
}

/** @brief Značka pod neterminály nad terminálem, ty se posunou výš. */
static void test_insert_mark_shifts_nodes(void)
{
    expr_stack_t st = new_stack();
    ast_node_t *e1 = new_leaf(1);
    ast_node_t *e2 = new_leaf(2);
    push(&st, term_item(PS_ADD, TOK_PLUS, 3));
    push(&st, node_item(e1));
    push(&st, node_item(e2));

    bool ok = stack_insert_mark(&st, 1);
    assert(ok);
    assert(st.len == 5);
    assert(st.items[0].sym == PS_END);
    assert(st.items[1].kind == ITEM_TERM && st.items[1].sym == PS_ADD);
    assert(st.items[1].row == 3);
    assert(st.items[2].kind == ITEM_MARK);
    assert(st.items[3].kind == ITEM_NODE && st.items[3].node == e1);
    assert(st.items[4].kind == ITEM_NODE && st.items[4].node == e2);

    stack_free(&st);
}

/** @brief Značka úplně nahoře, když není co posouvat. */
static void test_insert_mark_at_top(void)
{
    expr_stack_t st = new_stack();
    ast_node_t *e = new_leaf(1);
    push(&st, node_item(e));

    bool ok = stack_insert_mark(&st, st.len - 1);
    assert(ok);
    assert(st.len == 3);
    assert(st.items[1].node == e);
    assert(st.items[2].kind == ITEM_MARK);

    stack_free(&st);
}

/** @brief Vložení do plného pole zvětší pole a obsah zůstane správně. */
static void test_insert_mark_grows(void)
{
    expr_stack_t st = new_stack();
    while (st.len < st.cap)
    {
        push(&st, leaf_item((int)st.len));
    }
    assert(st.cap == EXPR_STACK_INITIAL_CAPACITY);

    bool ok = stack_insert_mark(&st, 0);
    assert(ok);
    assert(st.len == EXPR_STACK_INITIAL_CAPACITY + 1);
    assert(st.cap == 2 * EXPR_STACK_INITIAL_CAPACITY);
    assert(st.items[1].kind == ITEM_MARK);

    for (int i = 1; i < EXPR_STACK_INITIAL_CAPACITY; i++)
    {
        assert(st.items[i + 1].row == i);
        assert(st.items[i + 1].node->lit_int.int_num == i);
    }

    stack_free(&st);
}

/* --- Redukce --- */

/** @brief reduce na `E + E`: jeden uzel, který převezme oba podstromy. */
static void test_reduce_add(void)
{
    expr_stack_t st = new_stack();
    ast_node_t *e1 = new_leaf(1);
    ast_node_t *e2 = new_leaf(2);
    push(&st, mark_item());
    push(&st, node_item(e1));
    push(&st, term_item(PS_ADD, TOK_PLUS, 5));
    push(&st, node_item(e2));

    int rc = reduce(&st);
    assert(rc == ERR_OK);
    assert(st.len == 2); /* zbylo `$ E` */
    assert(st.items[0].sym == PS_END);
    assert(st.items[1].kind == ITEM_NODE);

    ast_node_t *sum = st.items[1].node;
    assert(sum->kind == AST_BINOP);
    assert(sum->binop.binop_operator == AST_OP_ADD);
    assert(sum->binop.left_operand == e1);
    assert(sum->binop.right_operand == e2);

    stack_free(&st);
}

/** @brief reduce zredukuje jen handle nad nejvyšší značkou: `1 + 2 * 3`. */
static void test_reduce_keeps_lower_handle(void)
{
    expr_stack_t st = new_stack();
    ast_node_t *e1 = new_leaf(1);
    ast_node_t *e2 = new_leaf(2);
    ast_node_t *e3 = new_leaf(3);
    push(&st, mark_item());
    push(&st, node_item(e1));
    push(&st, term_item(PS_ADD, TOK_PLUS, 1));
    push(&st, mark_item());
    push(&st, node_item(e2));
    push(&st, term_item(PS_MUL, TOK_STAR, 1));
    push(&st, node_item(e3));

    int rc = reduce(&st);
    assert(rc == ERR_OK);
    assert(st.len == 5); /* `$ < E1 + E(2*3)` */
    assert(st.items[1].kind == ITEM_MARK);
    assert(st.items[2].node == e1);
    assert(st.items[3].kind == ITEM_TERM && st.items[3].sym == PS_ADD);
    ast_node_t *product = st.items[4].node;
    assert(product->kind == AST_BINOP);
    assert(product->binop.binop_operator == AST_OP_MUL);
    assert(product->binop.left_operand == e2);
    assert(product->binop.right_operand == e3);

    rc = reduce(&st);
    assert(rc == ERR_OK);
    assert(st.len == 2);
    ast_node_t *sum = st.items[1].node;
    assert(sum->binop.binop_operator == AST_OP_ADD);
    assert(sum->binop.left_operand == e1);
    assert(sum->binop.right_operand == product);

    stack_free(&st);
}

/** @brief Neplatný handle `E +` je chyba a zásobník zůstane beze změny. */
static void test_reduce_invalid_handle(void)
{
    expr_stack_t st = new_stack();
    ast_node_t *e1 = new_leaf(1);
    push(&st, mark_item());
    push(&st, node_item(e1));
    push(&st, term_item(PS_ADD, TOK_PLUS, 1));

    int rc = reduce(&st);
    assert(rc == ERR_SYNTAX);
    assert(st.len == 4);
    assert(st.items[1].kind == ITEM_MARK);
    assert(st.items[2].node == e1);

    stack_free(&st);
}

/* AI: Claude (Sonnet 5.5), prompt: "testy muzes napsat klidne ty" */

/* --- Testy volání funkcí ve výrazech --- */

/**
 * @brief Rozparsuje výraz ze zdrojového textu.
 *
 * @param src Zdrojový text výrazu.
 * @param out Výstup parse_expr.
 * @param next Pokud není NULL a parsování uspělo, uloží se sem typ prvního
 * nezkonzumovaného tokenu.
 * @return Návratový kód parse_expr.
 */
static int parse_src(const char *src, ast_node_t **out, token_type *next)
{
    FILE *f = tmpfile();
    assert(f != NULL);
    fputs(src, f);
    rewind(f);

    parser_t p;
    tok_buffer_init(&p.tb, f);
    int rc = parse_expr(&p, out, false);
    if (rc == ERR_OK && next != NULL)
    {
        token tok;
        int prc = tok_buffer_peek(0, &p.tb, &tok);
        assert(prc == ERR_OK);
        (void)prc;
        *next = tok.type;
    }
    tok_buffer_destroy(&p.tb);
    fclose(f);
    return rc;
}

/** @brief Rozparsuje výraz, který musí uspět. Volající strom uvolní. */
static ast_node_t *parse_ok(const char *src)
{
    ast_node_t *out = NULL;
    int rc = parse_src(src, &out, NULL);
    if (rc != ERR_OK)
    {
        fprintf(stderr, "parse_ok selhalo (rc=%d) pro vstup: %s\n", rc, src);
    }
    assert(rc == ERR_OK);
    assert(out != NULL);
    (void)rc;
    return out;
}

/** @brief Rozparsuje výraz, který musí selhat daným kódem a nechat out == NULL. */
static void parse_fail(const char *src, int expected)
{
    ast_node_t *out = (ast_node_t *)0x1;
    int rc = parse_src(src, &out, NULL);
    if (rc != expected || out != NULL)
    {
        fprintf(stderr, "parse_fail: pro vstup \"%s\" čekáno rc=%d, dostal jsem rc=%d, out=%s\n",
                src, expected, rc, out == NULL ? "NULL" : "není NULL");
    }
    assert(rc == expected);
    assert(out == NULL);
    (void)rc;
    (void)expected;
}

static void check_id(const ast_node_t *n, const char *name)
{
    assert(n != NULL && n->kind == AST_ID);
    assert(strcmp(n->id.name, name) == 0);
}

static void check_int(const ast_node_t *n, int64_t value)
{
    assert(n != NULL && n->kind == AST_INT_LIT);
    assert(n->lit_int.int_num == value);
}

/** @brief Ověří volání `name` s jedním seznamem o `argc` argumentech a vrátí ten seznam. */
static const ast_node_array_t *check_call(const ast_node_t *n, const char *name, size_t argc)
{
    assert(n != NULL && n->kind == AST_CALL);
    check_id(n->call.called_expression, name);
    assert(n->call.args_array.node_count == 1);
    const ast_node_t *list = n->call.args_array.data_items[0];
    assert(list != NULL && list->kind == AST_ARGS_PARAMS_ARRAY);
    const ast_node_array_t *args = &list->params_args_array.list_array;
    assert(args->node_count == argc);
    (void)argc;
    return args;
}

static void test_call_simple(void)
{
    ast_node_t *e = parse_ok("f(x)");
    const ast_node_array_t *args = check_call(e, "f", 1);
    check_id(args->data_items[0], "x");
    ast_node_free(e);

    e = parse_ok("f()");
    check_call(e, "f", 0);
    ast_node_free(e);
}

static void test_call_in_operators(void)
{
    ast_node_t *e = parse_ok("2 * f(x)");
    assert(e->kind == AST_BINOP && e->binop.binop_operator == AST_OP_MUL);
    check_int(e->binop.left_operand, 2);
    check_call(e->binop.right_operand, "f", 1);
    ast_node_free(e);

    e = parse_ok("f(x) * 2");
    assert(e->kind == AST_BINOP && e->binop.binop_operator == AST_OP_MUL);
    check_call(e->binop.left_operand, "f", 1);
    check_int(e->binop.right_operand, 2);
    ast_node_free(e);

    e = parse_ok("f(x) - 1"); /* binární odčítání, ne unární minus */
    assert(e->kind == AST_BINOP && e->binop.binop_operator == AST_OP_SUB);
    check_call(e->binop.left_operand, "f", 1);
    check_int(e->binop.right_operand, 1);
    ast_node_free(e);

    e = parse_ok("1 + f(x)"); /* volání na konci výrazu */
    assert(e->kind == AST_BINOP && e->binop.binop_operator == AST_OP_ADD);
    check_int(e->binop.left_operand, 1);
    check_call(e->binop.right_operand, "f", 1);
    ast_node_free(e);

    e = parse_ok("f(1) + g(2)");
    assert(e->kind == AST_BINOP && e->binop.binop_operator == AST_OP_ADD);
    check_call(e->binop.left_operand, "f", 1);
    check_call(e->binop.right_operand, "g", 1);
    ast_node_free(e);
}

static void test_call_unary_and_parens(void)
{
    ast_node_t *e = parse_ok("-f(x)");
    assert(e->kind == AST_UNOP && e->unop.unop_kind == AST_UOP_NEG);
    check_call(e->unop.operand, "f", 1);
    ast_node_free(e);

    e = parse_ok("(f(x))"); /* závorky zmizí, zůstane jen volání */
    check_call(e, "f", 1);
    ast_node_free(e);
}

static void test_call_nested_and_args(void)
{
    ast_node_t *e = parse_ok("f(g(h(1)))");
    const ast_node_array_t *a1 = check_call(e, "f", 1);
    const ast_node_array_t *a2 = check_call(a1->data_items[0], "g", 1);
    const ast_node_array_t *a3 = check_call(a2->data_items[0], "h", 1);
    check_int(a3->data_items[0], 1);
    ast_node_free(e);

    e = parse_ok("f(a, b + 1)");
    const ast_node_array_t *args = check_call(e, "f", 2);
    check_id(args->data_items[0], "a");
    const ast_node_t *sum = args->data_items[1];
    assert(sum->kind == AST_BINOP && sum->binop.binop_operator == AST_OP_ADD);
    check_id(sum->binop.left_operand, "b");
    check_int(sum->binop.right_operand, 1);
    ast_node_free(e);
}

static void test_call_newline_rules(void)
{
    token_type next = TOK_EOF;

    /* ID na novém řádku je už další příkaz, výraz končí u `a`. */
    ast_node_t *e = NULL;
    int rc = parse_src("a\nf(x)", &e, &next);
    assert(rc == ERR_OK);
    check_id(e, "a");
    assert(next == TOK_ID);
    ast_node_free(e);

    /* `(` na novém řádku za ID není volání. */
    e = NULL;
    rc = parse_src("f\n(x)", &e, &next);
    assert(rc == ERR_OK);
    check_id(e, "f");
    assert(next == TOK_LPAR);
    ast_node_free(e);
    (void)rc;
}

static void test_call_errors(void)
{
    parse_fail("1 f(x)", ERR_SYNTAX);
    parse_fail("f(x) g(y)", ERR_SYNTAX);
    parse_fail("f(1 +", ERR_SYNTAX);    /* chyba uvnitř argumentů */
    parse_fail("f(1, 2", ERR_SYNTAX);   /* chybí ')' */
    parse_fail("f(\"abc", ERR_LEXICAL); /* lexikální chyba uvnitř argumentů */
    parse_fail("x $", ERR_LEXICAL);     /* lexikální chyba v peek(1) za ID */
}

static void test_calls(void)
{
    test_call_simple();
    test_call_in_operators();
    test_call_unary_and_parens();
    test_call_nested_and_args();
    test_call_newline_rules();
    test_call_errors();
}

/* AI: Claude (Sonnet 5.5), prompt: "uprav ty ty testy" */
static void test_call_newline_in_args(void)
{
    /* Konec řádku uvnitř závorek je jen bílý znak (spec 1.2). Druhý řádek je
     * odsazený o jednu mezeru, protože scanner zatím neodsazený řádek v závorkách odmítá. */
    ast_node_t *e = parse_ok("(a +\n b)"); /* obyčejné závorky */
    assert(e->kind == AST_BINOP);
    ast_node_free(e);

    e = parse_ok(
        "f(a +\n b)"); /* závorky volání: tady se projeví depth = 0 ve vnořeném parse_expr */
    const ast_node_array_t *args = check_call(e, "f", 1);
    assert(args->data_items[0]->kind == AST_BINOP);
    ast_node_free(e);

    e = parse_ok("f(a\n + b)");
    args = check_call(e, "f", 1);
    assert(args->data_items[0]->kind == AST_BINOP);
    ast_node_free(e);

    e = parse_ok("f(\n 1)");
    args = check_call(e, "f", 1);
    check_int(args->data_items[0], 1);
    ast_node_free(e);

    /* AI: Claude (Sonnet 5.5), prompt: "napis to ty" */
    e = parse_ok("f(g(a +\n b))"); /* vnořené volání, vnitřní parse_args předá true */
    ast_node_free(e);

    e = parse_ok("f((a +\n b))"); /* závorky uvnitř volání */
    ast_node_free(e);

    e = parse_ok("f(1,\n 2)"); /* druhý argument na novém řádku */
    ast_node_free(e);

    parse_fail("f(a\n b)", ERR_SYNTAX); /* bez čárky musí zůstat chyba */
}

/* AI: Claude (Sonnet 5.5), prompt: "testy muzes psat i ty" */

/* --- Testy logických operátorů a literálů true/false --- */

static void check_bool(const ast_node_t *n, bool value)
{
    assert(n != NULL && n->kind == AST_BOOL_LIT);
    assert(n->lit_bool.bool_value == value);
    (void)value;
}

/** @brief Ověří unární operátor daného druhu a vrátí jeho operand. */
static const ast_node_t *check_unop(const ast_node_t *n, ast_unop_t kind)
{
    assert(n != NULL && n->kind == AST_UNOP);
    assert(n->unop.unop_kind == kind);
    (void)kind;
    return n->unop.operand;
}

/** @brief Ověří, že uzel je binární operace daného operátoru. */
static void check_binop(const ast_node_t *n, ast_binop_t op)
{
    assert(n != NULL && n->kind == AST_BINOP);
    assert(n->binop.binop_operator == op);
    (void)op;
}

static void test_bool_literals(void)
{
    ast_node_t *e = parse_ok("true");
    check_bool(e, true);
    ast_node_free(e);

    e = parse_ok("false"); /* hlídá, že se hodnota čte z bool_value */
    check_bool(e, false);
    ast_node_free(e);

    e = parse_ok("true && false");
    check_binop(e, AST_OP_AND);
    check_bool(e->binop.left_operand, true);
    check_bool(e->binop.right_operand, false);
    ast_node_free(e);
}

static void test_not(void)
{
    ast_node_t *e = parse_ok("!a");
    check_id(check_unop(e, AST_UOP_NOT), "a");
    ast_node_free(e);

    e = parse_ok("!!a");
    check_id(check_unop(check_unop(e, AST_UOP_NOT), AST_UOP_NOT), "a");
    ast_node_free(e);

    e = parse_ok("!f(x)"); /* operandem může být volání */
    check_call(check_unop(e, AST_UOP_NOT), "f", 1);
    ast_node_free(e);

    e = parse_ok("!a == b"); /* ! váže pevněji než == */
    check_binop(e, AST_OP_EQ);
    check_id(check_unop(e->binop.left_operand, AST_UOP_NOT), "a");
    check_id(e->binop.right_operand, "b");
    ast_node_free(e);

    e = parse_ok("!(x == 1)");
    const ast_node_t *inner = check_unop(e, AST_UOP_NOT);
    check_binop(inner, AST_OP_EQ);
    check_id(inner->binop.left_operand, "x");
    check_int(inner->binop.right_operand, 1);
    ast_node_free(e);

    e = parse_ok("a == !b");
    check_binop(e, AST_OP_EQ);
    check_id(e->binop.left_operand, "a");
    check_id(check_unop(e->binop.right_operand, AST_UOP_NOT), "b");
    ast_node_free(e);
}

static void test_and_or_precedence(void)
{
    ast_node_t *e = parse_ok("!a && b || c"); /* ((!a) && b) || c */
    check_binop(e, AST_OP_OR);
    const ast_node_t *l = e->binop.left_operand;
    check_binop(l, AST_OP_AND);
    check_id(check_unop(l->binop.left_operand, AST_UOP_NOT), "a");
    check_id(l->binop.right_operand, "b");
    check_id(e->binop.right_operand, "c");
    ast_node_free(e);

    e = parse_ok("a || b && c"); /* a || (b && c) */
    check_binop(e, AST_OP_OR);
    check_id(e->binop.left_operand, "a");
    const ast_node_t *r = e->binop.right_operand;
    check_binop(r, AST_OP_AND);
    check_id(r->binop.left_operand, "b");
    check_id(r->binop.right_operand, "c");
    ast_node_free(e);

    e = parse_ok("a < b && c != d"); /* (a < b) && (c != d) */
    check_binop(e, AST_OP_AND);
    check_binop(e->binop.left_operand, AST_OP_LT);
    check_id(e->binop.left_operand->binop.left_operand, "a");
    check_id(e->binop.left_operand->binop.right_operand, "b");
    check_binop(e->binop.right_operand, AST_OP_NEQ);
    check_id(e->binop.right_operand->binop.left_operand, "c");
    check_id(e->binop.right_operand->binop.right_operand, "d");
    ast_node_free(e);
}

static void test_and_or_associativity(void)
{
    ast_node_t *e = parse_ok("a && b && c"); /* (a && b) && c */
    check_binop(e, AST_OP_AND);
    check_binop(e->binop.left_operand, AST_OP_AND);
    check_id(e->binop.left_operand->binop.left_operand, "a");
    check_id(e->binop.left_operand->binop.right_operand, "b");
    check_id(e->binop.right_operand, "c");
    ast_node_free(e);

    e = parse_ok("a || b || c"); /* (a || b) || c */
    check_binop(e, AST_OP_OR);
    check_binop(e->binop.left_operand, AST_OP_OR);
    check_id(e->binop.left_operand->binop.left_operand, "a");
    check_id(e->binop.left_operand->binop.right_operand, "b");
    check_id(e->binop.right_operand, "c");
    ast_node_free(e);
}

static void test_logic_errors(void)
{
    parse_fail("a !b", ERR_SYNTAX);        /* ! je jen prefixový */
    parse_fail("!", ERR_SYNTAX);           /* chybí operand */
    parse_fail("a &&", ERR_SYNTAX);        /* chybí pravý operand */
    parse_fail("&& a", ERR_SYNTAX);        /* chybí levý operand */
    parse_fail("a || || b", ERR_SYNTAX);   /* dva operátory za sebou */
    parse_fail("a == b == c", ERR_SYNTAX); /* == je bez asociativity (spec) */
    parse_fail("a & b", ERR_LEXICAL);      /* samotné & není token */
    parse_fail("a | b", ERR_LEXICAL);      /* samotné | není token */
}

static void test_logic(void)
{
    test_bool_literals();
    test_not();
    test_and_or_precedence();
    test_and_or_associativity();
    test_logic_errors();
}

/* AI: Claude (Sonnet 5.5), prompt: "napiš testy pro víc seznamů argumentů" */

/** @brief Ověří, že volání `n` má i-tý seznam o `argc` argumentech, a vrátí ho. */
static const ast_node_array_t *call_list(const ast_node_t *n, size_t i, size_t argc)
{
    assert(n != NULL && n->kind == AST_CALL);
    assert(i < n->call.args_array.node_count);
    const ast_node_t *list = n->call.args_array.data_items[i];
    assert(list != NULL && list->kind == AST_ARGS_PARAMS_ARRAY);
    assert(list->params_args_array.list_array.node_count == argc);
    (void)argc;
    return &list->params_args_array.list_array;
}

static void test_paramlists(void)
{
    ast_node_t *e = parse_ok("add(1)(2)(3) + 1");
    check_binop(e, AST_OP_ADD);
    const ast_node_t *call = e->binop.left_operand;
    check_id(call->call.called_expression, "add");
    assert(call->call.args_array.node_count == 3);
    check_int(call_list(call, 0, 1)->data_items[0], 1);
    check_int(call_list(call, 1, 1)->data_items[0], 2);
    check_int(call_list(call, 2, 1)->data_items[0], 3);
    check_int(e->binop.right_operand, 1);
    ast_node_free(e);

    e = parse_ok("offset()(sum) * 2"); /* první seznam prázdný */
    check_binop(e, AST_OP_MUL);
    call = e->binop.left_operand;
    check_id(call->call.called_expression, "offset");
    assert(call->call.args_array.node_count == 2);
    call_list(call, 0, 0);
    check_id(call_list(call, 1, 1)->data_items[0], "sum");
    check_int(e->binop.right_operand, 2);
    ast_node_free(e);

    e = parse_ok("f(1)()"); /* druhý seznam prázdný */
    assert(e->kind == AST_CALL && e->call.args_array.node_count == 2);
    call_list(e, 0, 1);
    call_list(e, 1, 0);
    ast_node_free(e);

    e = parse_ok("answer + 1"); /* holé jméno zůstává AST_ID */
    check_binop(e, AST_OP_ADD);
    check_id(e->binop.left_operand, "answer");
    ast_node_free(e);

    /* `(` na novém řádku už není další seznam, jsou to dva příkazy. */
    token_type next = TOK_EOF;
    e = NULL;
    int rc = parse_src("f(1)\n(2)", &e, &next);
    assert(rc == ERR_OK);
    assert(e->kind == AST_CALL && e->call.args_array.node_count == 1);
    assert(next == TOK_LPAR);
    ast_node_free(e);
    (void)rc;

    parse_fail("f(1)(", ERR_SYNTAX);  /* nedokončený druhý seznam */
    parse_fail("f(1)(2", ERR_SYNTAX); /* chybí ')' */
}

int main(void)
{
    test_stack_init_free();
    test_stack_push_pop();
    test_insert_mark_above_bottom();
    test_insert_mark_shifts_nodes();
    test_insert_mark_at_top();
    test_insert_mark_grows();
    test_reduce_add();
    test_reduce_keeps_lower_handle();
    test_reduce_invalid_handle();
    test_reduce_invalid_handle();
    test_calls();
    test_call_newline_in_args();
    test_logic();
    test_paramlists();

    puts("test_expr_internal: OK");
    return 0;
}