/**
 * @file test_expr_internal.c
 * @brief Test statických funkcí parseru výrazů.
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

int main(void)
{
    test_stack_init_free();
    test_stack_push_pop();
    test_insert_mark_above_bottom();
    test_insert_mark_shifts_nodes();
    test_insert_mark_at_top();
    test_insert_mark_grows();

    puts("test_expr_internal: OK");
    return 0;
}