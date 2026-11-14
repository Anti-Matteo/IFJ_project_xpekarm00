/**
 * @file expr.c
 * @brief Parser výrazů: precedenční syntaktická analýza zdola nahoru
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Maňásek [xmanass00]
 */

#include "expr.h"
#include "parser_internal.h"
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

/** @brief Počáteční kapacita zásobníku (počet položek) */
#define EXPR_STACK_INITIAL_CAPACITY 16

/**
 * @brief Třídy vstupních symbolů precedenční tabulky.
 */
typedef enum
{
    PS_UN,   /**< unární + a - */
    PS_MUL,  /**< * a / */
    PS_ADD,  /**< binární + a - */
    PS_REL,  /**< <, <=, >, >= */
    PS_EQ,   /**< ==, != */
    PS_LPAR, /**< ( */
    PS_RPAR, /**< ) */
    PS_ID,   /**< literál nebo identifikátor */
    PS_END,  /**< $ */
    PS_COUNT
} prec_sym_t;

/** @brief Druh položky na zásobníku */
typedef enum
{
    ITEM_TERM, /**< terminál */
    ITEM_NODE, /**< neterminál E, tedy podstrom AST */
    ITEM_MARK  /**< značka < začátku handle */
} item_kind_t;

/**
 * @brief Položka zásobníku.
 *
 * Vlastnictví: node je neNULL jen u ITEM_NODE a u terminálu PS_ID (list AST
 * vytvořený při shiftu). Uzel patří zásobníku, dokud ho nevezme stack_pop,
 * nebo dokud ho neuvolní stack_free.
 */
typedef struct
{
    item_kind_t kind;
    prec_sym_t sym;   /**< jen ITEM_TERM: třída v tabulce */
    token_type tok;   /**< jen ITEM_TERM: původní token operátoru */
    int row;          /**< jen ITEM_TERM: řádek tokenu */
    ast_node_t *node; /**< ITEM_NODE: podstrom, ITEM_TERM typu PS_ID: list */
} stack_item_t;

/**
 * @brief Zásobník precedenčního parseru (dynamické pole položek).
 *
 * Invariant: na dně (index 0) leží vždy terminál PS_END (ukončovač `$`)
 * a `len <= cap`.
 */
typedef struct
{
    stack_item_t *items;
    size_t len;
    size_t cap;
} expr_stack_t;

/* --- Zásobník --- */

/**
 * @brief Uvolní uzly, které jsou na zásobníku, a samotné pole.
 *
 * Uzly, které ze zásobníku odebral stack_pop, už patří volajícímu a tady se
 * neuvolňují.
 *
 * @param st Zásobník (nesmí být NULL).
 */
static void stack_free(expr_stack_t *st)
{
    assert(st != NULL);

    for (size_t i = 0; i < st->len; i++)
    {
        ast_node_free(st->items[i].node);
    }
    free(st->items);
    st->items = NULL;
    st->len = st->cap = 0;
}

/**
 * @brief Vytvoří zásobník a vloží na dno ukončovač `$`.
 *
 * @param st Zásobník (nesmí být NULL).
 * @return true Pokud se zásobník podařilo vytvořit.
 * @return false Při selhání alokace, zásobník je pak prázdný a stack_free nad
 * ním nic neudělá.
 */
static bool stack_init(expr_stack_t *st)
{
    assert(st != NULL);

    st->items = malloc(EXPR_STACK_INITIAL_CAPACITY * sizeof *st->items);
    if (!st->items)
    {
        st->len = 0;
        st->cap = 0;
        return false;
    }
    st->cap = EXPR_STACK_INITIAL_CAPACITY;
    st->items[0] = (stack_item_t){.kind = ITEM_TERM, .sym = PS_END};
    st->len = 1;
    return true;
}

/**
 * @brief Přidá položku na vrchol zásobníku, plné pole zdvojnásobí.
 *
 * Při selhání zůstane zásobník beze změny a položka patří dál volajícímu,
 * včetně uzlu v ní.
 *
 * @param st Zásobník (nesmí být NULL a musí být po stack_init).
 * @param item Přidávaná položka. Při úspěchu přebírá zásobník vlastnictví
 * jejího uzlu.
 * @return true Pokud byla položka přidána.
 * @return false Při selhání alokace nebo přetečení kapacity.
 */
static bool stack_push(expr_stack_t *st, stack_item_t item)
{
    assert(st != NULL);
    assert(st->items != NULL);

    if (st->len == st->cap)
    {
        if (st->cap > SIZE_MAX / 2)
        {
            return false;
        }
        size_t new_cap = st->cap * 2;

        if (new_cap > SIZE_MAX / sizeof *st->items)
        {
            return false;
        }

        stack_item_t *new_items = realloc(st->items, new_cap * sizeof *new_items);
        if (!new_items)
        {
            return false;
        }
        st->items = new_items;
        st->cap = new_cap;
    }

    st->items[st->len] = item;
    st->len++;
    return true;
}

/**
 * @brief Odebere položku z vrcholu zásobníku a vrátí ji.
 *
 * Vlastnictví uzlu v odebrané položce přechází na volajícího, zásobník ho už
 * neuvolní.
 *
 * @param st Zásobník (nesmí být NULL, musí obsahovat víc než dno `$`).
 * @return Odebraná položka.
 */
static stack_item_t stack_pop(expr_stack_t *st)
{
    assert(st != NULL);
    assert(st->len > 1);

    st->len--;
    return st->items[st->len];
}