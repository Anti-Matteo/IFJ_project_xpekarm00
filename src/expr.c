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
#include "errors.h"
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
    PS_UN,   /**< unární +, - a ! */
    PS_MUL,  /**< * a / */
    PS_ADD,  /**< binární + a - */
    PS_REL,  /**< <, <=, >, >= */
    PS_EQ,   /**< ==, != */
    PS_AND,  /**< && */
    PS_OR,   /**< || */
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
 * nebo volání funkce, vytvořené při shiftu). Uzel patří zásobníku, dokud ho
 * nevezme stack_pop, nebo dokud ho neuvolní stack_free.
 */
typedef struct
{
    item_kind_t kind;
    prec_sym_t sym;   /**< jen ITEM_TERM: třída v tabulce */
    token_type tok;   /**< jen ITEM_TERM: původní token operátoru */
    int row;          /**< jen ITEM_TERM: řádek tokenu */
    ast_node_t *node; /**< ITEM_NODE: podstrom, ITEM_TERM typu PS_ID: list nebo volání */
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
 * @param in_parens true, pokud výraz leží uvnitř závorek volání. Konec řádku
 * pak výraz neukončuje, párovost `)` se řídí jen `depth`.
 * @return Třída symbolu, tedy sloupec tabulky.
 */
static prec_sym_t token_to_sym(const token *tok, prec_sym_t prev, int depth, bool in_parens)
{
    assert(tok != NULL);
    assert(depth >= 0);

    if (prev != PS_END && depth == 0 && !in_parens && tok->had_newline)
    {
        return PS_END;
    }

    switch (tok->type)
    {
    case TOK_ID:
    case TOK_INT:
    case TOK_DOUBLE:
    case TOK_STRING:
    case TOK_BOOL:
        return PS_ID;
    case TOK_STAR:
    case TOK_SLASH:
        return PS_MUL;
    case TOK_PLUS:
    case TOK_MINUS:
        if (prev == PS_ID || prev == PS_RPAR)
        {
            return PS_ADD;
        }
        return PS_UN;
    case TOK_LT:
    case TOK_LE:
    case TOK_GT:
    case TOK_GE:
        return PS_REL;
    case TOK_EQ:
    case TOK_NEQ:
        return PS_EQ;
    case TOK_NOT:
        return PS_UN;
    case TOK_AND:
        return PS_AND;
    case TOK_OR:
        return PS_OR;
    case TOK_LPAR:
        return PS_LPAR;
    case TOK_RPAR:
        if (depth > 0)
        {
            return PS_RPAR;
        }
        return PS_END;
    default:
        return PS_END;
    }
}

/** @brief Hodnoty precedenční tabulky */
typedef enum
{
    PR_NO, /**< prázdné políčko, syntaktická chyba */
    PR_LT, /**< `<`: vlož značku a ulož vstup (shift) */
    PR_EQ, /**< `=`: ulož vstup bez značky (shift) */
    PR_GT, /**< `>`: redukuj handle */
    PR_OK  /**< `$` proti `$`: výraz je hotový */
} prec_rel_t;

/**
 * @brief Precedenční tabulka. Řádek je nejvyšší terminál na zásobníku,
 * sloupec je vstupní symbol.
 */
static const prec_rel_t prec_table[PS_COUNT][PS_COUNT] = {
    /*          un     *,/    +,-    rel    eq     &&     ||     (      )      id     $ */
    /* un  */ {PR_LT, PR_GT, PR_GT, PR_GT, PR_GT, PR_GT, PR_GT, PR_LT, PR_GT, PR_LT, PR_GT},
    /* *,/ */ {PR_LT, PR_GT, PR_GT, PR_GT, PR_GT, PR_GT, PR_GT, PR_LT, PR_GT, PR_LT, PR_GT},
    /* +,- */ {PR_LT, PR_LT, PR_GT, PR_GT, PR_GT, PR_GT, PR_GT, PR_LT, PR_GT, PR_LT, PR_GT},
    /* rel */ {PR_LT, PR_LT, PR_LT, PR_NO, PR_GT, PR_GT, PR_GT, PR_LT, PR_GT, PR_LT, PR_GT},
    /* eq  */ {PR_LT, PR_LT, PR_LT, PR_LT, PR_NO, PR_GT, PR_GT, PR_LT, PR_GT, PR_LT, PR_GT},
    /* &&  */ {PR_LT, PR_LT, PR_LT, PR_LT, PR_LT, PR_GT, PR_GT, PR_LT, PR_GT, PR_LT, PR_GT},
    /* ||  */ {PR_LT, PR_LT, PR_LT, PR_LT, PR_LT, PR_LT, PR_GT, PR_LT, PR_GT, PR_LT, PR_GT},
    /* (   */ {PR_LT, PR_LT, PR_LT, PR_LT, PR_LT, PR_LT, PR_LT, PR_LT, PR_EQ, PR_LT, PR_NO},
    /* )   */ {PR_NO, PR_GT, PR_GT, PR_GT, PR_GT, PR_GT, PR_GT, PR_NO, PR_GT, PR_NO, PR_GT},
    /* id  */ {PR_NO, PR_GT, PR_GT, PR_GT, PR_GT, PR_GT, PR_GT, PR_NO, PR_GT, PR_NO, PR_GT},
    /* $   */ {PR_LT, PR_LT, PR_LT, PR_LT, PR_LT, PR_LT, PR_LT, PR_LT, PR_NO, PR_LT, PR_OK},
};

/**
 * @brief Vytvoří list AST z tokenu literálu nebo identifikátoru.
 *
 * Uzel se vytvoří dřív, než se z tokenu převezme řetězec, takže při selhání
 * alokace zůstane token beze změny.
 *
 * @param p Parser, token musí být aktuální token v bufferu (nesmí být NULL).
 * @param tok Aktuální token typu TOK_ID, TOK_INT, TOK_DOUBLE, TOK_BOOL nebo TOK_STRING.
 * @param out Výstup, při chybě NULL. Při úspěchu list patří volajícímu.
 * @return ERR_OK při úspěchu, ERR_INTERNAL při selhání alokace nebo když
 *         token řetězec nemá.
 */
static int make_leaf(parser_t *p, const token *tok, ast_node_t **out)
{
    assert(p != NULL);
    assert(tok != NULL);
    assert(out != NULL);

    *out = NULL;

    ast_kind_t kind = AST_ID;
    switch (tok->type)
    {
    case TOK_INT:
        kind = AST_INT_LIT;
        break;
    case TOK_DOUBLE:
        kind = AST_DOUBLE_LIT;
        break;
    case TOK_STRING:
        kind = AST_STR_LIT;
        break;
    case TOK_BOOL:
        kind = AST_BOOL_LIT;
        break;
    default:
        assert(tok->type == TOK_ID);
        break;
    }

    ast_node_t *node = ast_node_create(tok->line, kind);
    if (node == NULL)
    {
        return ERR_INTERNAL;
    }

    if (kind == AST_INT_LIT)
    {
        node->lit_int.int_num = tok->value.int_value;
    }
    else if (kind == AST_DOUBLE_LIT)
    {
        node->lit_double.double_num = tok->value.double_value;
    }
    else if (kind == AST_BOOL_LIT)
    {
        node->lit_bool.bool_value = tok->value.bool_value;
    }
    else
    {
        char *str = tok_buffer_take_str(&p->tb);
        if (str == NULL)
        {
            ast_node_free(node);
            return ERR_INTERNAL;
        }
        if (kind == AST_STR_LIT)
        {
            node->lit_string.string_value = str;
        }
        else
        {
            node->id.name = str;
        }
    }

    *out = node;
    return ERR_OK;
}

/**
 * @brief Zpracuje volání funkce `id(args)(args)…`, tedy jeden nebo více seznamů.
 *
 * @param p Parser, ze kterého se čtou tokeny (nesmí být NULL).
 * @param out_node Výstup: uzel AST_CALL, při chybě NULL (nesmí být NULL).
 * @return ERR_OK při úspěchu, ERR_SYNTAX nebo ERR_LEXICAL z parse_args,
 * ERR_INTERNAL při selhání alokace.
 */
static int parse_call(parser_t *p, ast_node_t **out_node)
{
    assert(p != NULL);
    assert(out_node != NULL);

    *out_node = NULL;

    token tok;
    int rc = tok_buffer_peek(0, &p->tb, &tok);
    if (rc != ERR_OK)
    {
        return rc;
    }
    assert(tok.type == TOK_ID);

    ast_node_t *id = NULL;
    rc = make_leaf(p, &tok, &id);
    if (rc != ERR_OK)
    {
        return rc;
    }
    tok_buffer_consume(&p->tb);

    ast_node_t *call = ast_node_create(tok.line, AST_CALL);
    if (call == NULL)
    {
        ast_node_free(id);
        return ERR_INTERNAL;
    }
    call->call.called_expression = id;

    token next;
    do
    {
        ast_node_t *args = NULL;
        rc = parse_args(p, &args);
        if (rc != ERR_OK)
        {
            ast_node_free(call);
            return rc;
        }

        if (!ast_node_array_add(&call->call.args_array, args))
        {
            ast_node_free(args);
            ast_node_free(call);
            return ERR_INTERNAL;
        }

        rc = tok_buffer_peek(0, &p->tb, &next);
        if (rc != ERR_OK)
        {
            ast_node_free(call);
            return rc;
        }
    } while (next.type == TOK_LPAR && !next.had_newline);

    *out_node = call;
    return ERR_OK;
}

/**
 * @brief Uloží aktuální token na zásobník a zkonzumuje ho.
 *
 * Při chybě je zásobník v neurčitém stavu a řetězec z tokenu už může být převzatý.
 * Volající proto zásobník uvolní přes stack_free a z bufferu dál nečte.
 *
 * @param p Parser, token musí být aktuální token v bufferu (nesmí být NULL).
 * @param st Zásobník (nesmí být NULL).
 * @param tok Aktuální token (nesmí být NULL).
 * @param sym Třída tokenu z token_to_sym (nesmí být `PS_END`).
 * @param with_mark true při relaci `<`, false při `=`.
 * @param is_call true, pokud je token ID začátkem volání funkce (sym == PS_ID).
 * @return ERR_OK při úspěchu, ERR_INTERNAL při selhání alokace, u volání i
 * ERR_SYNTAX nebo ERR_LEXICAL z parse_args.
 */
static int shift(parser_t *p, expr_stack_t *st, const token *tok, prec_sym_t sym, bool with_mark,
                 bool is_call)
{
    assert(p != NULL);
    assert(st != NULL);
    assert(tok != NULL);
    assert(sym < PS_END);
    assert(!is_call || sym == PS_ID);

    stack_item_t item = {.kind = ITEM_TERM, .sym = sym, .tok = tok->type, .row = tok->line};

    if (sym == PS_ID)
    {
        int rc;
        if (is_call)
        {
            rc = parse_call(p, &item.node);
        }
        else
        {
            rc = make_leaf(p, tok, &item.node);
        }

        if (rc != ERR_OK)
        {
            return rc;
        }
    }

    if (with_mark && !stack_insert_mark(st, stack_top_term(st)))
    {
        ast_node_free(item.node);
        return ERR_INTERNAL;
    }

    if (!stack_push(st, item))
    {
        ast_node_free(item.node);
        return ERR_INTERNAL;
    }

    if (!is_call)
    {
        tok_buffer_consume(&p->tb);
    }
    return ERR_OK;
}

/**
 * @brief Převede token binárního operátoru na operátor AST.
 *
 * @param t Typ tokenu (musí to být binární operátor).
 * @return Odpovídající operátor AST.
 */
static ast_binop_t binop_of(token_type t)
{
    switch (t)
    {
    case TOK_PLUS:
        return AST_OP_ADD;
    case TOK_MINUS:
        return AST_OP_SUB;
    case TOK_STAR:
        return AST_OP_MUL;
    case TOK_SLASH:
        return AST_OP_DIV;
    case TOK_LT:
        return AST_OP_LT;
    case TOK_LE:
        return AST_OP_LE;
    case TOK_GT:
        return AST_OP_GT;
    case TOK_GE:
        return AST_OP_GE;
    case TOK_EQ:
        return AST_OP_EQ;
    case TOK_NEQ:
        return AST_OP_NEQ;
    case TOK_AND:
        return AST_OP_AND;
    case TOK_OR:
        return AST_OP_OR;
    default:
        assert(false && "token není binární operátor");
        return AST_OP_ADD;
    }
}

/**
 * @brief Najde nejvyšší značku začátku handle (`<`).
 *
 * @param st Zásobník (nesmí být NULL).
 * @return Index značky, nebo 0, pokud tam žádná není (na indexu 0 leží `$`).
 */
static size_t stack_find_mark(const expr_stack_t *st)
{
    assert(st != NULL);

    for (size_t i = st->len; i > 1; i--)
    {
        if (st->items[i - 1].kind == ITEM_MARK)
        {
            return i - 1;
        }
    }
    return 0;
}

/** @brief Je položka neterminál? */
static bool is_node(const stack_item_t *it)
{
    return it->kind == ITEM_NODE;
}

/** @brief Je položka terminál dané třídy? */
static bool is_term(const stack_item_t *it, prec_sym_t sym)
{
    return it->kind == ITEM_TERM && it->sym == sym;
}

/** @brief Je položka terminál binárního operátoru? */
static bool is_binary_op(const stack_item_t *it)
{
    return is_term(it, PS_MUL) || is_term(it, PS_ADD) || is_term(it, PS_REL) ||
           is_term(it, PS_EQ) || is_term(it, PS_AND) || is_term(it, PS_OR);
}

/** @brief Vytvoří uzel unárního operátoru. Při chybě ERR_INTERNAL a *out zůstává NULL. */
static int make_unop(const stack_item_t *op, const stack_item_t *operand, ast_node_t **out)
{
    ast_node_t *node = ast_node_create(op->row, AST_UNOP);
    if (node == NULL)
    {
        return ERR_INTERNAL;
    }

    node->unop.operand = operand->node;
    if (op->tok == TOK_MINUS)
    {
        node->unop.unop_kind = AST_UOP_NEG;
    }
    else if (op->tok == TOK_NOT)
    {
        node->unop.unop_kind = AST_UOP_NOT;
    }
    else
    {
        node->unop.unop_kind = AST_UOP_PLUS;
    }

    *out = node;
    return ERR_OK;
}

/** @brief Vytvoří uzel binárního operátoru. Při chybě ERR_INTERNAL a *out zůstává NULL. */
static int make_binop(const stack_item_t *left, const stack_item_t *op, const stack_item_t *right,
                      ast_node_t **out)
{
    ast_node_t *node = ast_node_create(op->row, AST_BINOP);
    if (node == NULL)
    {
        return ERR_INTERNAL;
    }
    node->binop.left_operand = left->node;
    node->binop.right_operand = right->node;
    node->binop.binop_operator = binop_of(op->tok);
    *out = node;
    return ERR_OK;
}

/** @brief Vytvoří literál Unit (`( )`). Při chybě ERR_INTERNAL a *out zůstává NULL. */
static int make_unit(const stack_item_t *lpar, ast_node_t **out)
{
    ast_node_t *node = ast_node_create(lpar->row, AST_UNIT_LIT);
    if (node == NULL)
    {
        return ERR_INTERNAL;
    }
    *out = node;
    return ERR_OK;
}

/**
 * @brief Z handle nad značkou na indexu `mark` sestaví uzel AST.
 *
 * Zásobník nemění, potomky přebírá jen ukazatelem. Po úspěchu je volající
 * odebere přes stack_pop, aby je stack_free neuvolnil dvakrát.
 *
 * @param st Zásobník (nesmí být NULL).
 * @param mark Index značky `<`, nad ní musí ležet alespoň jedna položka.
 * @param out Výstup, při chybě NULL.
 * @return ERR_OK při úspěchu, ERR_SYNTAX při neplatném tvaru handle, ERR_INTERNAL při selhání
 * alokace.
 */
static int handle_to_node(const expr_stack_t *st, size_t mark, ast_node_t **out)
{
    assert(st != NULL);
    assert(mark + 1 < st->len);
    assert(out != NULL);

    *out = NULL;

    const stack_item_t *h = &st->items[mark + 1];
    size_t n = st->len - mark - 1;

    if (n == 1 && is_term(&h[0], PS_ID))
    {
        *out = h[0].node; /* list vznikl už při shiftu */
        return ERR_OK;
    }
    if (n == 2 && is_term(&h[0], PS_UN) && is_node(&h[1]))
    {
        return make_unop(&h[0], &h[1], out);
    }
    if (n == 2 && is_term(&h[0], PS_LPAR) && is_term(&h[1], PS_RPAR))
    {
        return make_unit(&h[0], out);
    }
    if (n == 3 && is_node(&h[0]) && is_binary_op(&h[1]) && is_node(&h[2]))
    {
        return make_binop(&h[0], &h[1], &h[2], out);
    }
    if (n == 3 && is_term(&h[0], PS_LPAR) && is_node(&h[1]) && is_term(&h[2], PS_RPAR))
    {
        *out = h[1].node; /* závorky jen zmizí */
        return ERR_OK;
    }
    return ERR_SYNTAX;
}

/**
 * @brief Zredukuje handle na vrcholu zásobníku na jeden neterminál.
 *
 * @param st Zásobník (nesmí být NULL).
 * @return ERR_OK při úspěchu, ERR_SYNTAX při neplatném tvaru handle, ERR_INTERNAL při selhání
 * alokace nebo když na zásobníku chybí značka.
 */
static int reduce(expr_stack_t *st)
{
    assert(st != NULL);

    size_t mark = stack_find_mark(st);
    if (mark == 0)
    {
        return ERR_INTERNAL;
    }
    if (mark + 1 == st->len)
    {
        return ERR_SYNTAX;
    }

    ast_node_t *node = NULL;
    int rc = handle_to_node(st, mark, &node);
    if (rc != ERR_OK)
    {
        return rc;
    }

    while (st->len > mark)
    {
        (void)stack_pop(st);
    }

    if (!stack_push(st, (stack_item_t){.kind = ITEM_NODE, .node = node}))
    {
        ast_node_free(node);
        return ERR_INTERNAL;
    }
    return ERR_OK;
}

/**
 * @brief Zpracuje jeden výraz precedenční analýzou a sestaví jeho podstrom AST.
 *
 * @param p Parser, ze kterého se čtou tokeny.
 * @param out_expr Výstup: při úspěchu kořen podstromu výrazu, který patří volajícímu. Při chybě
 * je NULL a rozpracovaný podstrom funkce sama uvolní.
 * @param in_parens true, pokud výraz leží uvnitř závorek volání.
 * @return ERR_OK při úspěchu, ERR_LEXICAL při lexikální chybě ze scanneru, ERR_SYNTAX při chybné
 * syntaxi výrazu včetně prázdného výrazu, ERR_INTERNAL při selhání alokace.
 */
int parse_expr(parser_t *p, ast_node_t **out_expr, bool in_parens)
{
    assert(p != NULL);
    assert(out_expr != NULL);

    *out_expr = NULL;

    expr_stack_t st;
    if (!stack_init(&st))
    {
        return ERR_INTERNAL;
    }

    prec_sym_t prev = PS_END;
    int depth = 0; /* počet otevřených závorek ve výrazu */
    int rc = ERR_OK;
    bool done = false;

    while (rc == ERR_OK && !done)
    {
        token tok;
        rc = tok_buffer_peek(0, &p->tb, &tok);
        if (rc != ERR_OK)
        {
            continue; /* podmínka smyčky skončí, rc nese chybu */
        }

        prec_sym_t in = token_to_sym(&tok, prev, depth, in_parens);
        prec_sym_t top = st.items[stack_top_term(&st)].sym;
        prec_rel_t rel = prec_table[top][in];

        bool is_call = false;
        if (rel == PR_LT && in == PS_ID && tok.type == TOK_ID)
        {
            token next;
            rc = tok_buffer_peek(1, &p->tb, &next);
            if (rc != ERR_OK)
            {
                continue; /* podmínka smyčky skončí, rc nese chybu */
            }
            is_call = next.type == TOK_LPAR && !next.had_newline;
        }

        if (rel == PR_LT || rel == PR_EQ)
        {
            rc = shift(p, &st, &tok, in, rel == PR_LT, is_call);

            if (rc == ERR_OK)
            {
                prev = in;
                if (in == PS_LPAR)
                {
                    depth++;
                }
                else if (in == PS_RPAR)
                {
                    depth--;
                }
            }
        }
        else if (rel == PR_GT)
        {
            rc = reduce(&st);
        }
        else if (rel == PR_OK && st.len == 2 && st.items[1].kind == ITEM_NODE)
        {
            stack_item_t result = stack_pop(&st);
            *out_expr = result.node;
            done = true;
        }
        else
        {
            rc = ERR_SYNTAX; /* prázdné políčko, nebo `$` bez E */
        }
    }

    stack_free(&st);
    return rc;
}