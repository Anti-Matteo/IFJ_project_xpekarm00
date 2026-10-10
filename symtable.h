/**
 * @file symtable.h
 * @brief Hlavičkový soubor pro tabulku symbolů
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Maňásek [xmanass00]
 */

#ifndef SYMTABLE_H
#define SYMTABLE_H

#include <stdbool.h>
#include <stddef.h>

/**
 * @brief Typ výsledku operací s tabulkou symbolů
 */
typedef enum {
  SYMTABLE_OK,
  SYMTABLE_ERR_ALREADY_EXISTS,
  SYMTABLE_ERR_ALLOC
} symtable_result_t;

/**
 * @brief Typ symbolu (proměnná nebo funkce)
 * @note První hodnota SYMBOL_VAR musí mít hodnotu 0, protože se využívá
 * při nulování nově alokované struktury v `symtable_insert`.
 */
typedef enum { SYMBOL_VAR = 0, SYMBOL_FUNC } symbol_kind_t;

/**
 * @brief Datový typ symbolu
 */
typedef enum {
  TYPE_INT,
  TYPE_DOUBLE,
  TYPE_STRING,
  TYPE_BOOL,
  TYPE_UNIT,
  TYPE_UNKNOWN
} type_t;

/**
 * @brief Reprezentace jednoho parametru funkce
 * @note Vlastníkem řetězce `name` je tabulka symbolů. Při rušení funkce
 * je `name` automaticky uvolněn v `symtable_free`.
 */
typedef struct {
  char *name;
  type_t type;
} param_t;

/**
 * @brief Hlavní struktura symbolu v tabulce symbolů.
 * Platná větev unie `data` se určuje podle `kind`.
 *
 * Vlastnictví paměti (uvolňuje `symtable_free`):
 *  - `name`: Kopíruje `symtable_insert` při vložení.
 *  - `data.func.params`: Pole alokuje a jednorázově nastavuje volající.
 *  - `param_t.name`: Alokuje volající (`malloc` + kopie).
 *
 * Invariant parametrů (`kind == SYMBOL_FUNC`):
 * `params` je `NULL` právě tehdy, když `param_count` je `0`.
 * Jinak má pole přesně `param_count` prvků s platnými `param_t.name`.
 *
 * Ukazatel z `symtable_insert` zůstává platný až do `symtable_free`.
 */
struct symbol {
  char *name;
  symbol_kind_t kind;

  union {
    struct {
      type_t type;
      bool is_mutable;
    } var;

    struct {
      type_t return_type;
      param_t *params;
      size_t param_count;
      bool is_defined;
    } func;
  } data;
};
typedef struct symbol symbol_t;
typedef struct symtable symtable_t;

/**
 * @brief Alokuje a inicializuje novou tabulku symbolů
 * @param initial_capacity Počáteční kapacita tabulky. Je-li předána 0, použije
 * se výchozí interní kapacita tabulky.
 * @return Ukazatel na vytvořenou tabulku, nebo NULL při selhání alokace
 */
symtable_t *symtable_init(size_t initial_capacity);

/**
 * @brief Zruší tabulku symbolů a uvolní veškerou jí alokovanou paměť
 * @details Uvolní tabulku i alokované položky dle pravidel vlastnictví.
 * @param table Ukazatel na rušenou tabulku
 */
void symtable_free(symtable_t *table);

/**
 * @brief Vloží nový klíč do tabulky symbolů a vrátí ukazatel na vytvořenou
 * položku.
 *
 * @details Kopíruje `key` a vynuluje novou strukturu (`kind = SYMBOL_VAR`,
 * `params = NULL`), což zaručuje bezpečný stav pro `symtable_free`.
 *
 * @param table Ukazatel na tabulku symbolů
 * @param key Identifikátor symbolu
 * @param out Výstupní ukazatel na adresu vytvořeného symbolu (při selhání
 * zapíše `NULL`)
 * @return SYMTABLE_OK při úspěšném vložení
 * @return SYMTABLE_ERR_ALREADY_EXISTS pokud klíč v tabulce již existuje
 * @return SYMTABLE_ERR_ALLOC při selhání alokace paměti
 */
symtable_result_t symtable_insert(symtable_t *table, const char *key,
                                  symbol_t **out);

/**
 * @brief Vyhledá symbol v tabulce podle zadaného klíče
 * @param table Ukazatel na tabulku symbolů
 * @param key Vyhledávaný identifikátor
 * @return Ukazatel na nalezený symbol, nebo NULL pokud nebyl nalezen
 */
symbol_t *symtable_search(const symtable_t *table, const char *key);

#endif // SYMTABLE_H