/**
 * @file scope.h
 * @brief Zásobník rozsahů platnosti a tabulka globálních funkcí
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Maňásek [xmanass00]
 */

#ifndef SCOPE_H
#define SCOPE_H

#include "symtable.h"
#include <stdbool.h>
#include <stddef.h>

/**
 * @brief Neprůhledný zásobník rozsahů platnosti.
 *
 * Obsahuje tabulku globálních funkcí a zásobník tabulek symbolů pro bloky.
 * Porušení předpokladů "nesmí" je chyba programátora a hlídá ji assert.
 */
typedef struct scope_stack scope_stack_t;

/**
 * @brief Vytvoří prázdný zásobník (hloubka 0) a prázdnou tabulku funkcí.
 *
 * @return Ukazatel na zásobník, nebo NULL při selhání alokace.
 */
scope_stack_t *scope_init(void);

/**
 * @brief Uvolní zásobník, všechny dosud otevřené bloky a tabulku funkcí
 * včetně všech symbolů.
 *
 * @param stack Ukazatel na zásobník (může být NULL).
 */
void scope_free(scope_stack_t *stack);

/**
 * @brief Vrátí počet právě otevřených bloků.
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL).
 * @return Hloubka zásobníku, 0 při žádném otevřeném bloku.
 */
size_t scope_depth(const scope_stack_t *stack);

/**
 * @brief Otevře nový blok (nová prázdná tabulka symbolů na vrcholu zásobníku).
 *
 * Ukazatele na symboly z otevřených bloků zůstávají platné i po otevření
 * dalšího bloku. Při selhání zůstane zásobník beze změny.
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL).
 * @return true Pokud byl blok otevřen.
 * @return false Při selhání alokace nebo přetečení kapacity zásobníku.
 */
bool scope_push(scope_stack_t *stack);

/**
 * @brief Zavře nejvnitřnější blok a uvolní jeho tabulku symbolů přes
 * symtable_free.
 *
 * Symboly bloku zanikají, takže po zavolání nesmí zůstat žádný ukazatel
 * `symbol_t *` z tohoto bloku.
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL, hloubka musí být > 0).
 */
void scope_pop(scope_stack_t *stack);

/**
 * @brief Deklaruje symbol v nejvnitřnějším bloku.
 *
 * Duplicita se hledá jen v tomto bloku, takže shadowing není chyba.
 * Nová proměnná má `var.type == TYPE_UNKNOWN` a `is_mutable == false`. Parser
 * musí nastavit typ a u `var` i `is_mutable`. Dostane i `var.uid`: číslo
 * unikátní pro každou úspěšnou deklaraci v rámci zásobníku, po scope_pop se
 * znovu nepoužije.
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL, hloubka musí být > 0).
 * @param name Jméno symbolu (nesmí být NULL).
 * @param out Nesmí být NULL. Při SYMTABLE_OK se do `*out` uloží vytvořený
 * symbol, jinak se do `*out` zapíše NULL.
 * @return SYMTABLE_OK při úspěchu.
 * @return SYMTABLE_ERR_ALREADY_EXISTS při duplicitě v tomto bloku (chyba 4).
 * @return SYMTABLE_ERR_ALLOC při selhání alokace.
 */
symtable_result_t scope_declare(scope_stack_t *stack, const char *name, symbol_t **out);

/**
 * @brief Vyhledá symbol od nejvnitřnějšího bloku ke dnu zásobníku a nakonec
 * v tabulce globálních funkcí.
 *
 * Vrací první nález, takže lokální symbol překrývá funkci stejného jména.
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL).
 * @param name Hledané jméno (nesmí být NULL).
 * @return Ukazatel na nalezený symbol, nebo NULL, pokud jméno nikde není
 * (chyba 3).
 */
symbol_t *scope_lookup(const scope_stack_t *stack, const char *name);

/**
 * @brief Deklaruje globální funkci v tabulce funkcí.
 *
 * Nový symbol má `kind == SYMBOL_FUNC` a `return_type == TYPE_UNKNOWN`.
 * Parser musí nastavit návratový typ a parametry.
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL).
 * @param name Jméno funkce (nesmí být NULL).
 * @param out Nesmí být NULL. Při SYMTABLE_OK se do `*out` uloží vytvořený
 * symbol, jinak se do `*out` zapíše NULL.
 * @return SYMTABLE_OK při úspěchu.
 * @return SYMTABLE_ERR_ALREADY_EXISTS při redefinici funkce (chyba 4).
 * @return SYMTABLE_ERR_ALLOC při selhání alokace.
 */
symtable_result_t scope_declare_function(scope_stack_t *stack, const char *name, symbol_t **out);

/**
 * @brief Vyhledá globální funkci jen v tabulce funkcí, proměnné ignoruje.
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL).
 * @param name Hledané jméno (nesmí být NULL).
 * @return Ukazatel na funkci, nebo NULL, pokud neexistuje.
 */
symbol_t *scope_lookup_function(const scope_stack_t *stack, const char *name);

#endif // SCOPE_H