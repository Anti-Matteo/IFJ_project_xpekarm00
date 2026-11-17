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
    ast_node_t *node = ast_node_create(value, 0, AST_INT_LIT);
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
    assert(sum->row == 5 && sum->column == 0);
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

    puts("test_expr_internal: OK");
    return 0;
}