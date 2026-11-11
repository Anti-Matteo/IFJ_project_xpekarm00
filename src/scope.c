/**
 * @file scope.c
 * @brief Implementace zásobníku rozsahů platnosti
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Maňásek [xmanass00]
 */

#include "scope.h"
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

/** @brief Počáteční kapacita pole tabulek bloků */
#define SCOPE_INITIAL_CAPACITY 8

/** @brief Počáteční kapacita tabulky globálních funkcí */
#define SCOPE_FUNCTIONS_CAPACITY 16

/** @brief Počáteční kapacita tabulky jednoho bloku (0 = minimum tabulky) */
#define SCOPE_BLOCK_CAPACITY 0

/**
 * @brief Vnitřní struktura zásobníku rozsahů platnosti
 *
 * Invariant: `depth <= capacity`, platné jsou právě prvky `blocks[0]` až
 * `blocks[depth - 1]` a nejvnitřnější blok je `blocks[depth - 1]`.
 */
struct scope_stack {
  symtable_t *functions;
  symtable_t **blocks;
  size_t depth;
  size_t capacity;
};

/* --- Veřejné funkce rozhraní --- */

/**
 * @brief Vytvoří prázdný zásobník (hloubka 0) a prázdnou tabulku funkcí.
 *
 * @return Ukazatel na zásobník, nebo NULL při selhání alokace.
 */
scope_stack_t *scope_init(void) {
  scope_stack_t *stack = calloc(1, sizeof *stack);
  if (!stack) {
    return NULL;
  }

  stack->blocks = malloc(SCOPE_INITIAL_CAPACITY * sizeof *stack->blocks);
  if (!stack->blocks) {
    scope_free(stack);
    return NULL;
  }
  stack->capacity = SCOPE_INITIAL_CAPACITY;

  stack->functions = symtable_init(SCOPE_FUNCTIONS_CAPACITY);
  if (!stack->functions) {
    scope_free(stack);
    return NULL;
  }

  return stack;
}

/**
 * @brief Uvolní zásobník, všechny otevřené bloky a tabulku funkcí.
 *
 * @param stack Ukazatel na zásobník (může být NULL).
 */
void scope_free(scope_stack_t *stack) {
  if (!stack) {
    return;
  }

  while (stack->depth > 0) {
    scope_pop(stack);
  }

  free(stack->blocks);
  symtable_free(stack->functions);
  free(stack);
}

/**
 * @brief Vrátí počet právě otevřených bloků.
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL).
 * @return Hloubka zásobníku, 0 při žádném otevřeném bloku.
 */
size_t scope_depth(const scope_stack_t *stack) {
  assert(stack != NULL);

  return stack->depth;
}

/**
 * @brief Otevře nový blok (nová prázdná tabulka symbolů na vrcholu zásobníku).
 *
 * Při selhání zůstane zásobník beze změny (pole může zůstat větší, ale
 * hloubka a obsah se nemění).
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL).
 * @return true Pokud byl blok otevřen.
 * @return false Při selhání alokace nebo přetečení kapacity zásobníku.
 */
bool scope_push(scope_stack_t *stack) {
  assert(stack != NULL);

  if (stack->depth == stack->capacity) {
    if (stack->capacity > SIZE_MAX / 2) {
      return false;
    }
    size_t new_capacity = stack->capacity * 2;

    if (new_capacity > SIZE_MAX / sizeof *stack->blocks) {
      return false;
    }

    symtable_t **new_blocks =
        realloc(stack->blocks, new_capacity * sizeof *new_blocks);
    if (!new_blocks) {
      return false;
    }
    stack->blocks = new_blocks;
    stack->capacity = new_capacity;
  }

  symtable_t *table = symtable_init(SCOPE_BLOCK_CAPACITY);
  if (!table) {
    return false;
  }

  stack->blocks[stack->depth] = table;
  stack->depth++;
  return true;
}

/**
 * @brief Zavře nejvnitřnější blok a uvolní jeho tabulku symbolů.
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL, hloubka musí být > 0).
 */
void scope_pop(scope_stack_t *stack) {
  assert(stack != NULL);
  assert(stack->depth > 0);

  stack->depth--;
  symtable_free(stack->blocks[stack->depth]);
}