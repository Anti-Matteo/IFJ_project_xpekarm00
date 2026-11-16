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
#include <string.h>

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

/**
 * @brief Najde nejvyšší terminál na zásobníku.
 *
 * @param st Zásobník (nesmí být NULL, musí být inicializovaný).
 * @return Index nejvyššího terminálu.
 */
static size_t stack_top_term(const expr_stack_t *st)
{
    assert(st != NULL);
    assert(st->len > 0);

    for (size_t i = st->len; i > 0; i--)
    {
        if (st->items[i - 1].kind == ITEM_TERM)
        {
            return i - 1;
        }
    }

    assert(false && "na dně zásobníku chybí $");
    return 0;
}

/**
 * @brief Vloží značku začátku handle (`<`) na index `after + 1`.
 *
 * @param st Zásobník (nesmí být NULL).
 * @param after Index položky, nad kterou se značka vloží (`after < st->len`).
 * @return true Pokud byla značka vložena.
 * @return false Při selhání alokace, zásobník je pak beze změny.
 */
static bool stack_insert_mark(expr_stack_t *st, size_t after)
{
    assert(st != NULL);
    assert(after < st->len);

    size_t insert_at = after + 1;

    /* Přidej na vrchol položku navíc, tím vznikne místo (případně se pole zvětší). */
    stack_item_t mark = {.kind = ITEM_MARK};
    if (!stack_push(st, mark))
    {
        return false;
    }

    /* Posuň položky od insert_at o jedno místo výš. */
    size_t moved_count = st->len - 1 - insert_at;
    memmove(&st->items[insert_at + 1], &st->items[insert_at], moved_count * sizeof *st->items);

    st->items[insert_at] = mark;
    return true;
}

/**
 * @brief Převede token na třídu vstupního symbolu precedenční tabulky.
 *
 * @param tok Token (nesmí být NULL).
 * @param prev Třída předchozího vstupního symbolu, `PS_END` před prvním.
 * @param depth Počet dosud otevřených závorek ve výrazu.
 * @return Třída symbolu, tedy sloupec tabulky.
 */
static prec_sym_t token_to_sym(const token *tok, prec_sym_t prev, int depth)
{
    assert(tok != NULL);
    assert(depth >= 0);

    if (prev != PS_END && depth == 0 && tok->had_newline)
    {
        return PS_END;
    }

    switch (tok->type)
    {
    case TOK_ID:
    case TOK_INT:
    case TOK_DOUBLE:
    case TOK_STRING:
        return PS_ID;
    case TOK_STAR:
    case TOK_SLASH:
        return PS_MUL;
    case TOK_PLUS:
    case TOK_MINUS:
        return (prev == PS_ID || prev == PS_RPAR) ? PS_ADD : PS_UN;
    case TOK_LT:
    case TOK_LE:
    case TOK_GT:
    case TOK_GE:
        return PS_REL;
    case TOK_EQ:
    case TOK_NEQ:
        return PS_EQ;
    case TOK_LPAR:
        return PS_LPAR;
    case TOK_RPAR:
        return depth > 0 ? PS_RPAR : PS_END;
    default:
        return PS_END;
    }
}