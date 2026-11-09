/**
 * @file tests/test_symtable.c
 * @brief Test symtable_insert a symtable_search.
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Maňásek [xmanass00]
 */

/* Test kontroluje jen přes assert(); s -DNDEBUG by nic neověřil. */
#undef NDEBUG

#include "../src/symtable.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
  symtable_t *table = symtable_init(8);
  assert(table != NULL);

  const char *keys[] = {"a", "b", "foo", "bar", "baz"};
  const size_t n = sizeof keys / sizeof keys[0];
  symbol_t *inserted[5];

  for (size_t i = 0; i < n; i++) {
    symbol_t *out = NULL;
    symtable_result_t res = symtable_insert(table, keys[i], &out);
    assert(res == SYMTABLE_OK);
    assert(out != NULL);
    assert(strcmp(out->name, keys[i]) == 0);
    /* Tabulka si klíč kopíruje, nesmí ukazovat na původní řetězec. */
    assert(out->name != keys[i]);
    inserted[i] = out;
  }

  /* Sentinel ověří, že insert při chybě opravdu nuluje *out. */
  symbol_t sentinel;
  symbol_t *dup_out = &sentinel;
  symtable_result_t dup_res = symtable_insert(table, "foo", &dup_out);
  assert(dup_res == SYMTABLE_ERR_ALREADY_EXISTS);
  assert(dup_out == NULL);

  symbol_t *found = symtable_search(table, "foo");
  assert(found == inserted[2]);

  for (size_t i = 0; i < n; i++) {
    found = symtable_search(table, keys[i]);
    assert(found == inserted[i]);
  }

  found = symtable_search(table, "nope");
  assert(found == NULL);
  found = symtable_search(table, "");
  assert(found == NULL);

  symtable_free(table);

#ifdef SYMTABLE_HAS_REHASH
  /* Rehash: 100 klíčů do kapacity 8 vynutí růst pole, ukazatele musí zůstat
   * platné. */
  enum { RH_COUNT = 100 };
  symtable_t *big = symtable_init(8);
  assert(big != NULL);

  symbol_t *ptrs[RH_COUNT + 1];
  char key[16];

  for (int i = 1; i <= RH_COUNT; i++) {
    snprintf(key, sizeof key, "x%d", i);
    symbol_t *out = NULL;
    symtable_result_t res = symtable_insert(big, key, &out);
    assert(res == SYMTABLE_OK);
    assert(out != NULL);
    ptrs[i] = out;
  }

  for (int i = 1; i <= RH_COUNT; i++) {
    snprintf(key, sizeof key, "x%d", i);
    found = symtable_search(big, key);
    assert(found == ptrs[i]);
    assert(strcmp(found->name, key) == 0);
  }

  symtable_free(big);
#endif

  puts("test_symtable: OK");
  return 0;
}