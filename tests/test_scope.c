/**
 * @file test_scope.c
 * @brief Test zásobníku rozsahů platnosti přes veřejné rozhraní.
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Maňásek [xmanass00]
 */

#include "../src/scope.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/** @brief Vytvoří zásobník (test spadne při selhání alokace). */
static scope_stack_t *new_stack(void) {
  scope_stack_t *stack = scope_init();
  assert(stack != NULL);
  return stack;
}

/** @brief Otevře blok (test spadne při selhání alokace). */
static void push_block(scope_stack_t *stack) {
  bool pushed = scope_push(stack);
  assert(pushed);
}

/** @brief Deklaruje proměnnou a vrátí symbol. */
static symbol_t *declare_var(scope_stack_t *stack, const char *name) {
  symbol_t *out = NULL;
  symtable_result_t res = scope_declare(stack, name, &out);
  assert(res == SYMTABLE_OK);
  assert(out != NULL);
  return out;
}

/** @brief Hloubka: po init 0, po push 1, po pop zase 0. */
static void test_depth(void) {
  scope_stack_t *stack = new_stack();
  assert(scope_depth(stack) == 0);

  push_block(stack);
  assert(scope_depth(stack) == 1);
  push_block(stack);
  assert(scope_depth(stack) == 2);

  scope_pop(stack);
  assert(scope_depth(stack) == 1);
  scope_pop(stack);
  assert(scope_depth(stack) == 0);

  scope_free(stack);
}

/** @brief Lookup: najde deklarované, nenajde nedeklarované a zaniklé. */
static void test_lookup(void) {
  scope_stack_t *stack = new_stack();
  push_block(stack);
  symbol_t *a = declare_var(stack, "a");

  assert(scope_lookup(stack, "a") == a);
  assert(strcmp(a->name, "a") == 0);
  assert(scope_lookup(stack, "nope") == NULL);

  push_block(stack);
  assert(scope_lookup(stack, "a") == a);

  symbol_t *only_inner = declare_var(stack, "only_inner");
  assert(scope_lookup(stack, "only_inner") == only_inner);
  scope_pop(stack);
  assert(scope_lookup(stack, "only_inner") == NULL);
  assert(scope_lookup(stack, "a") == a);

  scope_free(stack);
}

/** @brief Shadowing: vnitřní x je jiný symbol, po pop se vrátí vnější. */
static void test_shadowing(void) {
  scope_stack_t *stack = new_stack();
  push_block(stack);
  symbol_t *outer_x = declare_var(stack, "x");
  outer_x->data.var.type = TYPE_INT;

  push_block(stack);
  symbol_t *inner_x = declare_var(stack, "x");
  inner_x->data.var.type = TYPE_STRING;
  assert(inner_x != outer_x);

  symbol_t *found = scope_lookup(stack, "x");
  assert(found == inner_x);
  assert(found->data.var.type == TYPE_STRING);

  scope_pop(stack);
  found = scope_lookup(stack, "x");
  assert(found == outer_x);
  assert(found->data.var.type == TYPE_INT);

  scope_free(stack);
}

/** @brief Duplicita: jen ve stejném bloku, podblok smí jméno překrýt. */
static void test_duplicates(void) {
  scope_stack_t *stack = new_stack();
  push_block(stack);
  symbol_t *x = declare_var(stack, "x");

  symbol_t sentinel;
  symbol_t *dup_out = &sentinel;
  symtable_result_t res = scope_declare(stack, "x", &dup_out);
  assert(res == SYMTABLE_ERR_ALREADY_EXISTS);
  assert(dup_out == NULL);
  assert(scope_lookup(stack, "x") == x);

  push_block(stack);
  symbol_t *inner_x = declare_var(stack, "x");
  assert(inner_x != x);

  scope_free(stack);
}

/** @brief Funkce vs. proměnná: lokální f zastíní funkci f jen v lookup. */
static void test_functions(void) {
  scope_stack_t *stack = new_stack();

  symbol_t *g = NULL;
  symtable_result_t res = scope_declare_function(stack, "g", &g);
  assert(res == SYMTABLE_OK);
  assert(g != NULL);
  assert(scope_lookup(stack, "g") == g);
  assert(scope_lookup_function(stack, "g") == g);
  assert(scope_lookup_function(stack, "nope") == NULL);

  push_block(stack);
  symbol_t *f = NULL;
  res = scope_declare_function(stack, "f", &f);
  assert(res == SYMTABLE_OK);
  assert(scope_lookup(stack, "f") == f);

  symbol_t *var_f = declare_var(stack, "f");
  assert(var_f != f);
  assert(scope_lookup(stack, "f") == var_f);
  assert(scope_lookup_function(stack, "f") == f);

  symbol_t *a = declare_var(stack, "a");
  assert(scope_lookup(stack, "a") == a);
  assert(scope_lookup_function(stack, "a") == NULL);

  symbol_t sentinel;
  symbol_t *dup_out = &sentinel;
  res = scope_declare_function(stack, "f", &dup_out);
  assert(res == SYMTABLE_ERR_ALREADY_EXISTS);
  assert(dup_out == NULL);

  scope_free(stack);
}

/** @brief Inicializace: výchozí hodnoty nových symbolů. */
static void test_initial_values(void) {
  scope_stack_t *stack = new_stack();
  push_block(stack);

  symbol_t *var = declare_var(stack, "v");
  assert(var->kind == SYMBOL_VAR);
  assert(var->data.var.type == TYPE_UNKNOWN);
  assert(!var->data.var.is_mutable);

  symbol_t *func = NULL;
  symtable_result_t res = scope_declare_function(stack, "f", &func);
  assert(res == SYMTABLE_OK);
  assert(func->kind == SYMBOL_FUNC);
  assert(func->data.func.return_type == TYPE_UNKNOWN);
  assert(func->data.func.params == NULL);
  assert(func->data.func.param_count == 0);

  scope_free(stack);
}

/**
 * @brief Redeklarace: po pop jde jméno deklarovat znovu a nový symbol nemá
 * starou hodnotu.
 */
static void test_redeclare_after_pop(void) {
  scope_stack_t *stack = new_stack();

  push_block(stack);
  symbol_t *old_x = declare_var(stack, "x");
  old_x->data.var.type = TYPE_STRING;
  old_x->data.var.is_mutable = true;
  scope_pop(stack);
  assert(scope_lookup(stack, "x") == NULL);

  push_block(stack);
  assert(scope_lookup(stack, "x") == NULL);
  symbol_t *new_x = declare_var(stack, "x");
  assert(new_x->data.var.type == TYPE_UNKNOWN);
  assert(!new_x->data.var.is_mutable);
  assert(scope_lookup(stack, "x") == new_x);

  scope_free(stack);
}

/**
 * @brief Realloc: 20 bloků za sebou (počáteční kapacita pole je 8).
 */
static void test_many_blocks(void) {
  scope_stack_t *stack = new_stack();

  push_block(stack);
  symbol_t *first = declare_var(stack, "first");
  for (int i = 1; i < 20; i++) {
    push_block(stack);
    assert(scope_depth(stack) == (size_t)i + 1);
    assert(scope_lookup(stack, "first") == first);
  }
  assert(scope_depth(stack) == 20);
  assert(strcmp(first->name, "first") == 0);

  scope_free(stack);
  scope_free(NULL);
}

int main(void) {
  test_depth();
  test_lookup();
  test_shadowing();
  test_duplicates();
  test_functions();
  test_initial_values();
  test_redeclare_after_pop();
  test_many_blocks();

  puts("test_scope: OK");
  return 0;
}