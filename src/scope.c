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
 * Invariant: `depth <= capacity` a platné jsou právě prvky `blocks[0]` až
 * `blocks[depth - 1]`, nejvnitřnější blok je `blocks[depth - 1]`.
 */
struct scope_stack
{
    symtable_t *functions;
    symtable_t **blocks;
    size_t depth;
    size_t capacity;
    size_t next_uid;
};

/* --- Veřejné funkce rozhraní --- */

/**
 * @brief Vytvoří prázdný zásobník (hloubka 0) a prázdnou tabulku funkcí.
 *
 * @return Ukazatel na zásobník, nebo NULL při selhání alokace.
 */
scope_stack_t *scope_init(void)
{
    scope_stack_t *stack = calloc(1, sizeof *stack);
    if (!stack)
    {
        return NULL;
    }

    stack->blocks = malloc(SCOPE_INITIAL_CAPACITY * sizeof *stack->blocks);
    if (!stack->blocks)
    {
        scope_free(stack);
        return NULL;
    }
    stack->capacity = SCOPE_INITIAL_CAPACITY;

    stack->functions = symtable_init(SCOPE_FUNCTIONS_CAPACITY);
    if (!stack->functions)
    {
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
void scope_free(scope_stack_t *stack)
{
    if (!stack)
    {
        return;
    }

    while (stack->depth > 0)
    {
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
size_t scope_depth(const scope_stack_t *stack)
{
    assert(stack != NULL);

    return stack->depth;
}

/**
 * @brief Otevře nový blok.
 *
 * Při selhání zůstane zásobník beze změny (pole může zůstat větší, ale
 * hloubka a obsah se nemění).
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL).
 * @return true Pokud byl blok otevřen.
 * @return false Při selhání alokace nebo přetečení kapacity zásobníku.
 */
bool scope_push(scope_stack_t *stack)
{
    assert(stack != NULL);

    if (stack->depth == stack->capacity)
    {
        if (stack->capacity > SIZE_MAX / 2)
        {
            return false;
        }
        size_t new_capacity = stack->capacity * 2;

        if (new_capacity > SIZE_MAX / sizeof *stack->blocks)
        {
            return false;
        }

        symtable_t **new_blocks = realloc(stack->blocks, new_capacity * sizeof *new_blocks);
        if (!new_blocks)
        {
            return false;
        }
        stack->blocks = new_blocks;
        stack->capacity = new_capacity;
    }

    symtable_t *table = symtable_init(SCOPE_BLOCK_CAPACITY);
    if (!table)
    {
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
void scope_pop(scope_stack_t *stack)
{
    assert(stack != NULL);
    assert(stack->depth > 0);

    stack->depth--;
    symtable_free(stack->blocks[stack->depth]);
}

/**
 * @brief Deklaruje symbol v nejvnitřnějším bloku.
 *
 * Nová proměnná má `var.type == TYPE_UNKNOWN` a `is_mutable == false`, parser
 * musí obojí nastavit. Dostane i unikátní `var.uid` (čísluje se od 0).
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL, hloubka musí být > 0).
 * @param name Jméno symbolu (nesmí být NULL).
 * @param out Nesmí být NULL. Při SYMTABLE_OK se do `*out` uloží vytvořený
 * symbol, jinak se do `*out` zapíše NULL.
 * @return SYMTABLE_OK při úspěchu.
 * @return SYMTABLE_ERR_ALREADY_EXISTS při duplicitě v tomto bloku.
 * @return SYMTABLE_ERR_ALLOC při selhání alokace.
 */
symtable_result_t scope_declare(scope_stack_t *stack, const char *name, symbol_t **out)
{
    assert(stack != NULL);
    assert(name != NULL);
    assert(out != NULL);
    assert(stack->depth > 0);

    symtable_result_t res = symtable_insert(stack->blocks[stack->depth - 1], name, out);
    if (res == SYMTABLE_OK)
    {
        (*out)->data.var.type = TYPE_UNKNOWN;
        (*out)->data.var.uid = stack->next_uid;
        stack->next_uid++;
    }

    return res;
}

/**
 * @brief Vyhledá symbol od nejvnitřnějšího bloku ke dnu zásobníku a nakonec
 * v tabulce globálních funkcí.
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL).
 * @param name Hledané jméno (nesmí být NULL).
 * @return Ukazatel na první nalezený symbol, nebo NULL, pokud jméno nikde není.
 */
symbol_t *scope_lookup(const scope_stack_t *stack, const char *name)
{
    assert(stack != NULL);
    assert(name != NULL);

    for (size_t i = stack->depth; i > 0; i--)
    {
        symbol_t *sym = symtable_search(stack->blocks[i - 1], name);
        if (sym != NULL)
        {
            return sym;
        }
    }

    return symtable_search(stack->functions, name);
}

/**
 * @brief Deklaruje globální funkci v tabulce funkcí.
 *
 * Funguje při libovolné hloubce zásobníku. Nová funkce má
 * `kind == SYMBOL_FUNC` a `return_type == TYPE_UNKNOWN`, parametry a návratový
 * typ nastavuje volající.
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL).
 * @param name Jméno funkce (nesmí být NULL).
 * @param out Nesmí být NULL. Při SYMTABLE_OK se do `*out` uloží vytvořený
 * symbol, jinak se do `*out` zapíše NULL.
 * @return SYMTABLE_OK při úspěchu.
 * @return SYMTABLE_ERR_ALREADY_EXISTS při redefinici funkce.
 * @return SYMTABLE_ERR_ALLOC při selhání alokace.
 */
symtable_result_t scope_declare_function(scope_stack_t *stack, const char *name, symbol_t **out)
{
    assert(stack != NULL);
    assert(name != NULL);
    assert(out != NULL);

    symtable_result_t res = symtable_insert(stack->functions, name, out);
    if (res == SYMTABLE_OK)
    {
        (*out)->kind = SYMBOL_FUNC;
        (*out)->data.func.return_type = TYPE_UNKNOWN;
    }

    return res;
}

/**
 * @brief Vyhledá globální funkci jen v tabulce funkcí, proměnné ignoruje.
 *
 * @param stack Ukazatel na zásobník (nesmí být NULL).
 * @param name Hledané jméno (nesmí být NULL).
 * @return Ukazatel na funkci, nebo NULL, pokud neexistuje.
 */
symbol_t *scope_lookup_function(const scope_stack_t *stack, const char *name)
{
    assert(stack != NULL);
    assert(name != NULL);

    return symtable_search(stack->functions, name);
}