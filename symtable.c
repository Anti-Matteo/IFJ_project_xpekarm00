/**
 * @file symtable.c
 * @brief Implementace tabulky symbolů
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Maňásek [xmanass00]
 */

#include "symtable.h"
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/** @brief Minimální počáteční kapacita tabulky (mocnina dvou) */
#define SYMTABLE_MIN_CAPACITY 8

/** @brief Čitatel a jmenovatel maximálního faktoru zaplnění (75 %) */
#define SYMTABLE_MAX_LOAD_NUM 3
#define SYMTABLE_MAX_LOAD_DEN 4

/** @brief Kontrola, že minimální kapacita je mocnina 2 */
_Static_assert((SYMTABLE_MIN_CAPACITY & (SYMTABLE_MIN_CAPACITY - 1)) == 0,
               "SYMTABLE_MIN_CAPACITY musi byt mocnina dvou!");

/**
 * @brief Vnitřní struktura tabulky symbolů
 */
struct symtable {
  symbol_t **buckets;
  size_t capacity;
  size_t count;
};

/**
 * @brief Vypočítá platnou kapacitu tabulky jako mocninu dvou.
 *
 * @details Zaokrouhlí požadovanou kapacitu nahoru na nejbližší mocninu dvou.
 * Garantuje, že výstupní kapacita je minimálně
 * `SYMTABLE_MIN_CAPACITY`.
 *
 * @param req_cap Požadovaná počáteční kapacita.
 * @param out_cap Ukazatel na proměnnou pro uložení výsledné kapacity
 * (nesmí být NULL).
 * @return true Pokud byl výpočet úspěšný.
 * @return false Pokud požadovaná kapacita překročí bezpečnou hranici `SIZE_MAX
 * / 2`, kapacita by přetekla v size_t.
 */
static bool calculate_capacity(size_t req_cap, size_t *out_cap) {
  assert(out_cap != NULL);

  if (req_cap <= SYMTABLE_MIN_CAPACITY) {
    *out_cap = SYMTABLE_MIN_CAPACITY;
    return true;
  }

  size_t cap = SYMTABLE_MIN_CAPACITY;
  while (cap < req_cap) {
    if (cap > SIZE_MAX / 2) {
      return false;
    }
    cap <<= 1; // cap *= 2;
  }

  *out_cap = cap;
  return true;
}

/**
 * @brief Alokuje a inicializuje novou tabulku symbolů.
 *
 * @details Zaokrouhlí `initial_capacity` na nejbližší mocninu dvou
 * (min. `SYMTABLE_MIN_CAPACITY`). Při selhání alokace nebo přetečení kapacity
 * vrací `NULL` a uvolní rozpracovanou paměť.
 *
 * @param initial_capacity Požadovaná kapacita (hodnoty pod minimem se zvýší na
 * minimum).
 * @return Ukazatel na inicializovanou tabulku, nebo `NULL` při selhání.
 */
symtable_t *symtable_init(size_t initial_capacity) {
  size_t capacity;
  if (!calculate_capacity(initial_capacity, &capacity)) {
    return NULL;
  }

  symtable_t *table = malloc(sizeof *table);
  if (!table) {
    return NULL;
  }

  table->buckets = calloc(capacity, sizeof(symbol_t *));
  if (!table->buckets) {
    free(table);
    return NULL;
  }

  table->capacity = capacity;
  table->count = 0;

  return table;
}

/**
 * @brief Uvolní veškerou paměť alokovanou pro jeden symbol.
 *
 * @details Rozlišuje druh symbolu (`kind`). U funkcí uvolní jména všech
 * parametrů a pole parametrů. Nakonec uvolní jméno symbolu a samotnou
 * strukturu.
 *
 * @param sym Ukazatel na uvolňovaný symbol (může být NULL).
 */
static void symbol_free(symbol_t *sym) {
  if (!sym) {
    return;
  }

  if (sym->kind == SYMBOL_FUNC && sym->data.func.params) {
    for (size_t i = 0; i < sym->data.func.param_count; i++) {
      free(sym->data.func.params[i].name);
    }
    free(sym->data.func.params);
  }

  free(sym->name);
  free(sym);
}

/**
 * @brief Uvolní tabulku symbolů a veškerou jí vlastněnou paměť.
 *
 * @details Prochází všech `capacity` slotů (obsazené sloty jsou rozptýlené po
 * celém poli podle hashovací funkce) a uvolňuje uložené symboly pomocí
 * `symbol_free`. Nakonec uvolní pole `buckets` a samotnou tabulku.
 *
 * @param table Ukazatel na uvolňovanou tabulku symbolů (může být NULL).
 */
void symtable_free(symtable_t *table) {
  if (!table) {
    return;
  }

  for (size_t i = 0; i < table->capacity; i++) {
    symbol_free(table->buckets[i]);
  }

  free(table->buckets);
  free(table);
}

/**
 * @brief Vypočítá hash řetězce pomocí klasického algoritmu djb2.
 *
 * @details Násobí dosavadní hash číslem 33 (`(hash << 5) + hash`) a přičítá
 * hodnotu bajtu. Vrací plnou hodnotu `size_t`; redukci na kapacitu tabulky
 * `(hash & (capacity - 1))` provádí až volající.
 *
 * @param str Nulou ukončený řetězec. Nesmí být NULL.
 * @return Vypočítaná hodnota hashe.
 */
static size_t hash_function(const char *str) {
  assert(str != NULL);

  size_t hash = 5381;
  while (*str) {
    hash = ((hash << 5) + hash) + (unsigned char)(*str);
    str++;
  }

  return hash;
}