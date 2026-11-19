/**
 * @file semantic.h
 * @brief Hlavičkový soubor pro sémantickou analýzu
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Špaček [xspaces00]
 */

#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "ast.h"
#include "scope.h"

typedef enum
{
    FUNC_NOT_VISITED,
    FUNC_IN_PROGRESS,
    FUNC_DONE
} func_state_t;

/**
 * @brief Kontext sémantické analýzy předávaný při průchodu stromem.
 */
typedef struct
{
    scope_stack_t *scopes;  /**< Zásobník rozsahů platnosti a tabulka funkcí */
    symbol_t *current_func; /**< Právě analyzovaná funkce (pro kontrolu return) */
    ast_node_t *program;
    func_state_t *func_states;
} sem_ctx_t;

/**
 * @brief Provede sémantickou analýzu nad abstraktním syntaktickým stromem.
 *
 * Funkce provádí dvouprůchodovou kontrolu:
 * 1. Zaregistruje vestavěné funkce a všechny uživatelské funkce na nejvyšší úrovni.
 * 2. Rekurzivně projde těla funkcí, bloky, příkazy a výrazy:
 *    - kontroluje sémantické chyby 3, 4, 5, 6, 7 a 10,
 *    - vyplňuje položku `data_type` u všech uzlů výrazů (pomocí sdílených uzlů
 *      `&ast_type_int`, `&ast_type_double`, `&ast_type_string`, `&ast_type_boolean`,
 *      `&ast_type_unit`),
 *    - jednoznačně přejmenovává překryté (shadowed) lokální proměnné pro generátor kódu.
 *
 * Při nalezení první chyby se průchod okamžitě ukončí a chybový kód se propaguje
 * nahoru. Strom `program` při chybě uvolňuje volající pomocí `ast_node_free(program)`.
 *
 * @param program Kořenový uzel AST (musí být typu `AST_PROGRAM`, nesmí být NULL).
 * @return ERR_OK při úspěchu, kód sémantické chyby (3, 4, 5, 6, 7, 10) při porušení
 * pravidel nebo ERR_INTERNAL (99) při selhání alokace paměti nebo neplatném stromu.
 */
int semantic_run(ast_node_t *program);

#endif // SEMANTIC_H