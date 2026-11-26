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
 * @brief Typ výsledku operací s tabulkou symbolů.
 */
typedef enum
{
    SYMTABLE_OK,
    SYMTABLE_ERR_ALREADY_EXISTS,
    SYMTABLE_ERR_ALLOC
} symtable_result_t;

/**
 * @brief Typ symbolu (proměnná nebo funkce).
 * @note První hodnota SYMBOL_VAR musí mít hodnotu 0, protože se využívá
 * při nulování nově alokované struktury v `symtable_insert`.
 */
typedef enum
{
    SYMBOL_VAR = 0,
    SYMBOL_FUNC
} symbol_kind_t;

/**
 * @brief Datový typ symbolu
 */
typedef enum
{
    TYPE_INT,
    TYPE_DOUBLE,
    TYPE_STRING,
    TYPE_BOOL,
    TYPE_UNIT,
    TYPE_UNKNOWN
} type_t;

/**
 * @brief Reprezentace jednoho parametru funkce.
 * @note Vlastnictví paměti viz `struct symbol`.
 */
typedef struct
{
    char *name;
    type_t type;
} param_t;

/**
 * @brief Hlavní struktura symbolu v tabulce symbolů.
 * Platná větev unie `data` se určuje podle `kind`.
 *
 * Vlastnictví paměti (uvolňuje `symtable_free`):
 * `name`: Kopíruje `symtable_insert` při vložení.
 * `data.func.params`: Pole alokuje a jednorázově nastavuje volající.
 * `param_t.name`: Alokuje volající (`malloc` + kopie).
 *
 * Invariant seznamů parametrů (`kind == SYMBOL_FUNC`):
 * `list_sizes` je `NULL` právě tehdy, když `list_count` je `0`.
 * Jinak má pole přesně `list_count` prvků a jejich součet je `param_count`.
 * `params` obsahuje parametry všech seznamů za sebou. Funkce bez seznamu má
 * `list_count == 0`, funkce s jedním prázdným seznamem `()` má `list_count == 1`
 * a `list_sizes[0] == 0`.
 * Ukazatel z `symtable_insert` zůstává platný až do `symtable_free`.
 */
struct symbol
{
    char *name;
    symbol_kind_t kind;

    union
    {
        struct
        {
            type_t type;
            bool is_mutable;
            size_t uid; /**< unikátní číslo deklarace, generuje scope_declare */
        } var;

        struct
        {
            type_t return_type;
            param_t *params;
            size_t param_count;
            size_t list_count;
            size_t *list_sizes;
            bool is_defined;
        } func;
    } data;
};
typedef struct symbol symbol_t;
typedef struct symtable symtable_t;

/**
 * @brief Alokuje a inicializuje novou tabulku symbolů.
 * @param initial_capacity Požadovaná počáteční kapacita tabulky. Hodnoty pod
 * minimem se zvýší na minimum, kapacita se zaokrouhlí na mocninu dvou.
 * @return Ukazatel na vytvořenou tabulku, nebo NULL při selhání alokace či
 * přetečení kapacity.
 */
symtable_t *symtable_init(size_t initial_capacity);

/**
 * @brief Zruší tabulku symbolů a uvolní veškerou paměť, kterou vlastní.
 * Pravidla uvolňování paměti viz `struct symbol`.
 * @param table Ukazatel na rušenou tabulku symbolů (může být NULL).
 */
void symtable_free(symtable_t *table);

/**
 * @brief Vyhledá symbol v tabulce podle zadaného klíče.
 * @param table Ukazatel na tabulku symbolů (nesmí být NULL).
 * @param key Vyhledávaný identifikátor (nesmí být NULL).
 * @return Ukazatel na nalezený symbol, nebo NULL pokud nebyl nalezen.
 */
symbol_t *symtable_search(const symtable_t *table, const char *key);

/**
 * @brief Vloží nový klíč do tabulky symbolů a vrátí ukazatel na vytvořenou
 * položku (zpočátku typu SYMBOL_VAR s vynulovanými daty).
 * @param table Ukazatel na tabulku symbolů (nesmí být NULL).
 * @param key Identifikátor symbolu (nesmí být NULL).
 * @param out Nesmí být NULL. Při SYMTABLE_OK se do *out uloží vytvořený symbol,
 * jinak se do *out zapíše NULL.
 * @return SYMTABLE_OK při úspěšném vložení.
 * @return SYMTABLE_ERR_ALREADY_EXISTS pokud klíč v tabulce již existuje.
 * @return SYMTABLE_ERR_ALLOC při selhání alokace paměti.
 */
symtable_result_t symtable_insert(symtable_t *table, const char *key, symbol_t **out);

#endif // SYMTABLE_H